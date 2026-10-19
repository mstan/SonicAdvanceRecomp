// Game-owned presentation adapter for the exact USA Sonic Advance 2/3 ROMs.
// Decode real level metatiles, verify their streamed VRAM window, and attribute
// OAM to its actual sprite/HUD caller. CPU execution and terrain stay native.
#include "advance_extended_view.h"
#include "gba_bus.h"
#include "gba_ppu.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"
#include "runtime.h"
#include "runtime_arm.h"
#include "runtime_bus_bridge.h"
#include "entity_view.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace advance {
namespace {
#if SONIC_ADVANCE_TITLE == 2
constexpr unsigned kBackgrounds = 0x03005850, kCollision = 0x030059C8, kFlags = 0x03001840;
constexpr unsigned kOrders = 0x03001850, kFree = 0x030018F0, kBuffer = 0x030022D0,
                   kPaused = 0x03002AE0;
constexpr unsigned kOffset = 0x030017F4, kSpriteX = 0x16, kSpriteFlags = 0x10;
constexpr unsigned kDisplay = 0x080051E8, kDisplayEnd = 0x0800550C, kMalloc = 0x080058B4,
                   kProcess = 0x0800594C;
constexpr unsigned kCullLeft = 0x080052CC, kCullRight = 0x080052D2;
constexpr unsigned kCamera = 0x03005960, kRingBias[] = {0x0800852E, 0x0800872E};
constexpr unsigned kRingEnds[] = {0x080084C4, 0x0800865C, 0x080086D8, 0x0800881E};
constexpr unsigned kRingLoads[] = {0x080084BA, 0x080086CE}, kRingCalls[] = {0x080085DE, 0x080087A2};
constexpr int kRingWorldRegister = 8;
constexpr const char *kPackage = "sonic-advance-2.enhancement.adaptive-view";
constexpr const char *kPlugin = "sonic-advance-2.adaptive-view";
constexpr const char *kHook = "sonic-advance-2.adaptive-view.oam";
#else
constexpr unsigned kBackgrounds = 0x03001D80, kCollision = 0x03001E80, kFlags = 0x03002B40;
constexpr unsigned kOrders = 0x03002B50, kFree = 0x03002C00, kBuffer = 0x03003750,
                   kPaused = 0x03003B80;
constexpr unsigned kOffset = 0x03002AF4, kSpriteX = 0x10, kSpriteFlags = 0x08;
constexpr unsigned kDisplay = 0x080BFFB4, kDisplayEnd = 0x080C0458, kMalloc = 0x080C0D04,
                   kProcess = 0x080C0D9C;
constexpr unsigned kCullLeft = 0x080C0160, kCullRight = 0x080C0166;
constexpr unsigned kCamera = 0x03001D10, kRingBias[] = {0x0802A15A, 0x0802A5B0};
constexpr unsigned kRingEnds[] = {0x0802A104, 0x0802A286, 0x0802A562, 0x0802A6A0};
constexpr unsigned kRingLoads[] = {0x0802A0FA, 0x0802A558}, kRingCalls[] = {0x0802A208, 0x0802A624};
constexpr int kRingWorldRegister = 7;
constexpr const char *kPackage = "sonic-advance-3.enhancement.adaptive-view";
constexpr const char *kPlugin = "sonic-advance-3.adaptive-view";
constexpr const char *kHook = "sonic-advance-3.adaptive-view.oam";
#endif
bool enabled = false, installed = false, ready = false, pending_fresh = false;
unsigned left = 0, right = 0;
struct Layer {
    int kind = 0, base_x = 0, base_y = 0, xt = 0, yt = 0, mw = 0, mh = 0;
    unsigned map = 0, layout = 0;
};
std::array<Layer, 4> layers;
struct Obj {
    bool valid = false, hud = false;
    int anchor = 0, x = 0;
    unsigned a0 = 0, a1 = 0, a2 = 0;
};
std::array<Obj, 128> slots, pending, hardware;
Obj current;
int (*prev_tiles)(int, int, int, std::uint16_t *) = nullptr;
int (*prev_obj)(int, std::uint16_t, std::uint16_t, std::uint16_t, int *) = nullptr;
RuntimeThumbAluImmediateOverride prev_imm = nullptr;
RuntimeBusReadOverride prev_read = nullptr;

const unsigned char *ptr(const gba::GbaBus &bus, unsigned a, unsigned n) {
    if (a >= 0x02000000 && n <= 0x40000 && a - 0x02000000 <= 0x40000 - n)
        return bus.ewram_ptr() + a - 0x02000000;
    if (a >= 0x03000000 && n <= 0x8000 && a - 0x03000000 <= 0x8000 - n)
        return bus.iwram_ptr() + a - 0x03000000;
    if (a >= 0x08000000 && a < 0x0E000000) {
        const unsigned off = (a - 0x08000000) & 0x1FFFFFF;
        if (n <= bus.rom_size() && off <= bus.rom_size() - n)
            return bus.rom_ptr() + off;
    }
    return nullptr;
}
unsigned le16(const unsigned char *p) {
    return p[0] | (unsigned(p[1]) << 8);
}
unsigned rd16(const gba::GbaBus &b, unsigned a) {
    const auto *p = ptr(b, a, 2);
    return p ? le16(p) : 0;
}
unsigned rd32(const gba::GbaBus &b, unsigned a) {
    const auto *p = ptr(b, a, 4);
    return p ? le16(p) | (le16(p + 2) << 16) : 0;
}
unsigned rd8(const gba::GbaBus &b, unsigned a) {
    const auto *p = ptr(b, a, 1);
    return p ? *p : 0;
}

bool decode(const gba::GbaBus &bus, const Layer &l, int x, int y, unsigned short *out) {
    if (x < 0 || y < 0 || l.xt <= 0 || l.yt <= 0)
        return false;
    const int tx = x / 8, ty = y / 8, mx = tx / l.xt, my = ty / l.yt;
    if (mx >= l.mw || my >= l.mh)
        return false;
    const auto *map = ptr(bus, l.map + 2u * (my * l.mw + mx), 2);
    if (!map)
        return false;
    const unsigned mt = le16(map);
    const unsigned index = mt * l.xt * l.yt + (ty % l.yt) * l.xt + tx % l.xt;
    const auto *tile = ptr(bus, l.layout + 2u * index, 2);
    if (!tile)
        return false;
    *out = static_cast<unsigned short>(le16(tile));
    return true;
}
int resolve(const gba::GbaBus &bus, const unsigned char *io, int bg, Layer &l) {
    l = {};
    const unsigned cnt = le16(io + 8 + 2 * bg), screen = 0x06000000 + ((cnt >> 8) & 31) * 0x800;
    for (int i = 0; i < 4; ++i) {
        const unsigned b = kBackgrounds + i * 0x40, flags = rd16(bus, b + 0x2E);
        if ((flags & 3) != unsigned(bg) || !(flags & 0x20) || rd32(bus, b + 12) != screen)
            continue;
        if (cnt >> 14)
            return -1;
        l.map = rd32(bus, b + 0x38);
        l.layout = rd32(bus, b + 0x10);
        l.xt = rd16(bus, b + 0x14);
        l.yt = rd16(bus, b + 0x16);
        l.mw = rd16(bus, b + 0x3C);
        l.mh = rd16(bus, b + 0x3E);
        const int nx = rd16(bus, b + 0x26), ny = rd16(bus, b + 0x28);
        if (l.xt <= 0 || l.xt > 32 || l.yt <= 0 || l.yt > 32 || !l.mw || !l.mh || nx <= 0 ||
            nx > 32 || ny <= 0 || ny > 32)
            return -1;
        const int tx = (rd16(bus, b + 0x34) >> 3) + rd16(bus, b + 0x1E),
                  ty = (rd16(bus, b + 0x36) >> 3) + rd16(bus, b + 0x20);
        l.base_x = tx * 8;
        l.base_y = ty * 8;
        const unsigned row = screen - 0x06000000 + rd16(bus, b + 0x24) + rd16(bus, b + 0x22);
        int compared = 0;
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) {
                unsigned short want;
                if (!decode(bus, l, (tx + x) * 8, (ty + y) * 8, &want))
                    continue;
                const unsigned off = row + y * 64 + x * 2;
                if (off + 1 >= 0x10000 || le16(bus.vram_ptr() + off) != want)
                    return -1;
                ++compared;
            }
        return compared >= nx * ny / 2 ? 1 : -1;
    }
    return 2;
}
int tiles(int bg, int hx, int sy, unsigned short *out) {
    if (!ready || bg < 0 || bg > 3)
        return prev_tiles ? prev_tiles(bg, hx, sy, out) : gba::kWsTilemapUnavailable;
    const Layer &l = layers[bg];
    if (l.kind == 2)
        return gba::kWsTilemapKeepWrapped;
    auto *bus = gbarecomp::active_bus();
    if (!bus || l.kind != 1 || !out)
        return gba::kWsTilemapUnavailable;
    const auto *io = bus->io().raw();
    const int sx = le16(io + 0x10 + bg * 4) & 511, syoff = le16(io + 0x12 + bg * 4) & 511;
    return decode(*bus, l, l.base_x + hx + sx, l.base_y + sy + syoff, out)
               ? gba::kWsTilemapReplace
               : gba::kWsTilemapUnavailable;
}
int obj_x(int i, unsigned short a0, unsigned short a1, unsigned short a2, int *out) {
    if (ready && out && i >= 0 && i < 128) {
        const auto &o = hardware[i];
        if (o.valid && o.a0 == a0 && o.a1 == a1 && o.a2 == a2) {
            *out = o.x - (o.hud ? int(left) : 0);
            return 1;
        }
    }
    return prev_obj ? prev_obj(i, a0, a1, a2, out) : 0;
}
int immediate(unsigned pc, unsigned original, unsigned *out) {
    if (enabled && out && (left | right)) {
        if (entity_view::immediate(pc, original, left, right, out))
            return 1;
        if (pc == kCullLeft && original == 0) {
            *out = unsigned(-int(left));
            return 1;
        }
        if (pc == kCullRight && original == 240) {
            *out = 240 + right;
            return 1;
        }
        for (auto site : kRingBias) {
            if (pc == site && original == 8) {
                *out = 8 + left;
                return 1;
            }
            if (pc == site + 2 && original == 128) {
                *out = (256 + left + right + 1) / 2;
                return 1;
            }
        }
        for (auto site : kRingEnds)
            if (pc == site && original == 240) {
                *out = 240 + right;
                return 1;
            }
    }
    return prev_imm ? prev_imm(pc, original, out) : 0;
}
int read_override(unsigned pc, unsigned address, unsigned width, unsigned original, unsigned *out) {
    if (enabled && entity_view::rescan_read(pc, address, width, out))
        return 1;
    if (enabled && out && width == 4 && address == kCamera && left &&
        (pc == kRingLoads[0] || pc == kRingLoads[1])) {
        *out = unsigned(std::max(0, static_cast<int>(original) - int(left)));
        return 1;
    }
    return prev_read ? prev_read(pc, address, width, original, out) : 0;
}
bool hud_caller(unsigned lr) {
#if SONIC_ADVANCE_TITLE == 2
    return lr >= 0x0802CCE0 && lr < 0x0802D25C;
#else
    // Actual USA DisplaySprite BL return sites in the two stage UI bodies.
    constexpr unsigned calls[] = {
        0x08021B84, 0x08021BB4, 0x08021BD6, 0x08021C06, 0x08021C36, 0x08021C52,
        0x08021C7A, 0x08021C9C, 0x08021D10, 0x08021D34, 0x08021D5A, 0x08021DC2,
        0x08021DFA, 0x08021E14, 0x08021E26, 0x08021E4A, 0x08021E88, 0x08021EAA,
        0x08021EC2, 0x08021EDE, 0x08021F00, 0x08022324, 0x08022354, 0x08022376,
        0x080223A6, 0x080223D6, 0x080223F2, 0x0802241A, 0x08022492, 0x080224B6,
        0x080224E2, 0x080225CE, 0x0802261C, 0x0802264C, 0x08022664, 0x0802267E};
    return std::find(std::begin(calls), std::end(calls), lr) != std::end(calls);
#endif
}
int display(unsigned, int, ArmCpuState *cpu) {
    current = {};
    auto *b = gbarecomp::active_bus();
    if (!b || !cpu || !ptr(*b, cpu->R[0], 0x28))
        return 0;
    const auto s = cpu->R[0];
    int x = static_cast<short>(rd16(*b, s + kSpriteX));
    const unsigned flags = rd32(*b, s + kSpriteFlags);
    if (flags & 0x20000)
        x -= static_cast<short>(rd16(*b, kOffset));
#if SONIC_ADVANCE_TITLE == 2
    const unsigned dims = rd32(*b, s + 0x0C);
#else
    const unsigned frame = rd32(*b, s + 4);
    if (frame == 0xFFFFFFFF)
        return 0;
    const unsigned table = rd32(*b, rd32(*b, 0x03003C04) + 4);
    const unsigned dims =
        rd32(*b, table + rd16(*b, s + 12) * 4) + frame * ((frame >> 28) ? 16u : 12u);
#endif
    if (!ptr(*b, dims, 12))
        return 0;
    int width = rd16(*b, dims + 4);
    const int offset = static_cast<short>(rd16(*b, dims + 8));
    if (flags & 0x20) {
        if (flags & 0x40) {
            x -= width / 2;
            width *= 2;
        }
    } else if (flags & 0x400)
        x -= width - offset;
    else
        x -= offset;
    current.valid = true;
    current.anchor = x + width / 2;
    current.hud = hud_caller(cpu->R[14] & ~1u);
    return 0;
}
int malloc_entry(unsigned, int, ArmCpuState *cpu) {
    auto *b = gbarecomp::active_bus();
    if (!b || !cpu)
        return 0;
    const unsigned i = rd8(*b, kFree), lr = cpu->R[14] & ~1u;
    if (i >= 128)
        return 0;
    slots[i] = {};
    if (lr > kDisplay && lr <= kDisplayEnd)
        slots[i] = current;
    else if (lr == kRingCalls[0] || lr == kRingCalls[1]) {
        slots[i].valid = true;
        slots[i].anchor =
            static_cast<int>(cpu->R[kRingWorldRegister]) - static_cast<int>(rd32(*b, kCamera));
    } else if (hud_caller(lr)) {
        slots[i].valid = true;
        slots[i].hud = true;
        slots[i].anchor = 0;
    }
    return 0;
}
int process_entry(unsigned, int, ArmCpuState *) {
    auto *b = gbarecomp::active_bus();
    if (!b)
        return 0;
    const auto previous = pending;
    pending = {};
    const unsigned flags = rd32(*b, kFlags), free = rd8(*b, kFree);
    const bool frozen = flags & 0x800, push = !frozen && (flags & 0x400);
    if (frozen)
        for (unsigned i = rd8(*b, kPaused); i < 128; ++i)
            pending[i] = previous[i];
    int index = 0;
    for (int layer = 0; layer < 32; ++layer) {
        int slot = static_cast<signed char>(rd8(*b, kOrders + layer)), guard = 0;
        while (slot >= 0 && slot < 128 && guard++ < 128) {
            const unsigned e = kBuffer + slot * 8;
            int hw = index++;
            if (push)
                hw += 128 - int(free);
            if (hw >= 0 && hw < 128 && slots[slot].valid) {
                Obj o = slots[slot];
                o.a0 = rd16(*b, e);
                o.a1 = rd16(*b, e + 2);
                o.a2 = rd16(*b, e + 4);
                const int raw = o.a1 & 511;
                o.x = o.anchor + (((raw - o.anchor) + 256) & 511) - 256;
                pending[hw] = o;
            }
            slot = static_cast<signed char>(rd8(*b, e + 6));
        }
    }
    slots = {};
    pending_fresh = true;
    return 0;
}
void activate() {
    const char *aspect = gba_mod_option_value(kPackage, "adaptive-view", "aspect");
    enabled = true;
    gba_mod_set_function_hook_enabled(kHook, 1);
    gba_mod_set_adaptive_view_enabled(!aspect || !std::strcmp(aspect, "fit"));
    int width = 284;
    if (aspect && !std::strcmp(aspect, "21:9"))
        width = 373;
    if (aspect && !std::strcmp(aspect, "32:9"))
        width = 569;
    if (aspect && !std::strcmp(aspect, "50:9"))
        width = 889;
    gba_mod_set_view_width(width);
}
} // namespace
void install_view(unsigned l, unsigned r) {
    left = l;
    right = r;
    if (!enabled || installed)
        return;
    installed = true;
    prev_tiles = gba::g_ws_tilemap_provider;
    gba::g_ws_tilemap_provider = tiles;
    prev_obj = gba::g_ws_obj_attr_x_provider;
    gba::g_ws_obj_attr_x_provider = obj_x;
    prev_imm = g_runtime_thumb_alu_imm_override;
    g_runtime_thumb_alu_imm_override = immediate;
    prev_read = g_runtime_bus_read_override;
    g_runtime_bus_read_override = read_override;
    gba::g_ws_authored_margin_layers = 1;
    gba::g_ws_obj_native_clip = 0;
    gba::g_ws_pillarbox = 1;
}
void reset_view() {
    entity_view::reset();
    enabled = ready = false;
    slots = {};
    pending = {};
    hardware = {};
    pending_fresh = false;
    gba_mod_set_function_hook_enabled(kHook, 0);
    if (installed) {
        if (gba::g_ws_tilemap_provider == tiles)
            gba::g_ws_tilemap_provider = prev_tiles;
        if (gba::g_ws_obj_attr_x_provider == obj_x)
            gba::g_ws_obj_attr_x_provider = prev_obj;
        if (g_runtime_thumb_alu_imm_override == immediate)
            g_runtime_thumb_alu_imm_override = prev_imm;
        if (g_runtime_bus_read_override == read_override)
            g_runtime_bus_read_override = prev_read;
        gba::g_ws_authored_margin_layers = 0;
        gba::g_ws_pillarbox = 0;
        installed = false;
    }
    gba_mod_set_adaptive_view_enabled(0);
    gba_mod_set_view_width(0);
}
void update_view(const gbarecomp::ExtendedViewFrameInfo *f) {
    if (!enabled || !f)
        return;
    entity_view::update(f->extra_left, f->extra_right, f->frame_count);
    left = f->extra_left;
    right = f->extra_right;
    install_view(left, right);
    if (pending_fresh) {
        hardware = pending;
        pending_fresh = false;
    }
    auto *b = gbarecomp::active_bus();
    if (!b || !f->io)
        return;
    const auto *io = f->io;
    const unsigned dc = le16(io);
    bool valid = (dc & 7) == 0;
    bool stage = false;
    const auto coll = rd32(*b, kCollision), map0 = rd32(*b, coll + 12), map1 = rd32(*b, coll + 16);
    for (int bg = 0; bg < 4; ++bg) {
        auto &l = layers[bg];
        l = {};
        if (!(dc & (0x100u << bg)))
            continue;
        l.kind = resolve(*b, io, bg, l);
        if (l.kind < 0)
            valid = false;
        if (l.kind == 1 && (l.map == map0 || l.map == map1))
            stage = true;
    }
    const bool old = ready;
    ready = valid && stage && (left | right);
    gba::g_ws_pillarbox = ready ? 0 : 1;
    if (old != ready)
        std::fprintf(stderr, "[advance%d:view] %s frame=%llu width=%u layers=%d%d%d%d\n",
                     SONIC_ADVANCE_TITLE, ready ? "extended" : "native",
                     static_cast<unsigned long long>(f->frame_count), f->view_width, layers[0].kind,
                     layers[1].kind, layers[2].kind, layers[3].kind);
}
} // namespace advance
namespace {
int advance_entities_scanned(unsigned, int, ArmCpuState*) {
    entity_view::scanned();
    return 0;
}
}
GBA_MOD_CONSTRUCTOR(register_advance_view) {
    gba_mod_register_function_entry_plugin(advance::kHook, entity_view::kSpawn, 1,
                                           advance_entities_scanned);
    gba_mod_register_function_entry_plugin(advance::kHook, advance::kDisplay, 1, advance::display);
    gba_mod_register_function_entry_plugin(advance::kHook, advance::kMalloc, 1,
                                           advance::malloc_entry);
    gba_mod_register_function_entry_plugin(advance::kHook, advance::kProcess, 1,
                                           advance::process_entry);
    gba_mod_register_reset_callback(advance::reset_view);
    gba_mod_register_activation_plugin(advance::kPlugin, advance::activate);
}
