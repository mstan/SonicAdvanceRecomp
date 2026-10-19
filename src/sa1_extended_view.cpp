// sa1_extended_view.cpp â€” adaptive widescreen for Sonic Advance (Europe).
//
// Everything here is read-only presentation except the opt-in cull widening,
// and all of it is derived from the SAT-R decomp (third_party/sa2, sa1 target)
// whose build reproduces this exact ROM. Nothing runs unless the Mods package
// activates it; with no margins the vanilla renderer path is untouched.
//
// Backgrounds. The stage FG layers (BG1 front, BG2 back) are 256x256 text maps
// that the VBlank streamer (sa2__sub_8002B20, src/background.c) rewrites with
// only the 31x21 tiles the native screen can see, starting at the layer's
// prevScrollX/Y (the last streamed origin). Every other column is stale, so
// margin tiles are decoded on the host from the same level data the streamer
// reads: Background.metatileMap (u8 metatile per 12x12-tile block) and
// Background.layout (144 raw text-map entries per metatile). Each frame the
// decode is checked against the whole streamed VRAM window; any mismatch
// degrades to native pillarboxing instead of drawing guessed tiles. BG0/BG3
// (parallax, weather) are fixed maps the hardware already tiles, so their
// margins keep the authentic wrap.
//
// Sprites. DisplaySprite culls to x in [-w, 240] (0x0800423C/0x08004242) and
// the rings manager to [-8, 248] over camera regions [camX>>8, camX+240)
// (Task_RingsMgrMain). Those limits are widened by exactly the margins. OAM X
// is 9 bits, so a wide view cannot be decoded from OAM alone; instead every
// OamMalloc slot is attributed from its caller (LR) at allocation time â€”
// DisplaySprite (anchor = the sprite's own computed x), the two rings copy
// sites (anchor = the ring's world x held in R10/R9), or the stage HUD â€” and
// ProcessOamBuffers' own order walk maps slots to hardware OAM indices. The
// PPU then receives each entry's true X, verified against live OAM.
//
// HUD. The stage HUD (sub_80530CC called from Task_StageUIMain/sub_8053BAC)
// is anchored to the left edge of the widened view.
//
// Entity activation/removal uses the exact reviewed horizontal operands in
// entity_view_sites.inc. Native full scans, motion strips and object tasks
// execute with matching wider bounds; resizing also requests a native rescan.

#include "sa1_extended_view.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gba_bus.h"
#include "gba_ppu.h"
#include "mod_function_hooks.h"
#include "mod_runtime.h"
#include "runtime.h"
#include "runtime_arm.h"
#include "runtime_bus_bridge.h"
#include "entity_view.h"
#include "stage_view.h"
#include "sonic_view.h"
#include "view_config.h"
#include "vertical_view.h"

extern "C" unsigned g_ws_extra_left;
extern "C" unsigned g_ws_extra_right;

namespace sa1 {
namespace {

// ---- decomp facts (symbols/imported_*_symbols.tsv) -------------------------
constexpr std::uint32_t kFlags = 0x03001100u;               // gFlags
constexpr std::uint32_t kSpriteOffset = 0x030010B4u;        // gSpriteOffset
constexpr std::uint32_t kOamMallocOrdersStart = 0x03001110u;// [32] s8
constexpr std::uint32_t kOamFreeIndex = 0x030011B0u;        // u8
constexpr std::uint32_t kOamMallocBuffer = 0x03001B80u;     // OamData[128]
constexpr std::uint32_t kStageBackgrounds = 0x030058D0u;    // Background[4]
constexpr std::uint32_t kCamera = 0x030059D0u;              // Camera (s16 coords)
constexpr std::uint32_t kRefCollision = 0x03005A0Cu;        // const Collision*
constexpr std::uint32_t kCurrentLevel = 0x0300514Cu;        // s8 gCurrentLevel

// RenderMetatileLayers (camera.c): The Moon (ACT_THE_MOON) auto-scrolls and
// loops its world as 72 + Mod(x - 72, 28 * 96).
constexpr int kLevelTheMoon = 13;
constexpr int kMoonWrapX0 = 72, kMoonWrapW = 28 * 96;

// BG3 panoramas that do not tile: authored width = 240 + the stage's maximum
// BG3 scroll (backgrounds/zone_6.inc.c:242 x*272/(w-240); zone_7.inc.c:18
// x*56/(w-240)). Margins reflect inside that span instead of wrapping into
// unrelated art. Every other stage BG3/BG0 map is authored to tile.
int bg3_panorama_width(int level, std::uint16_t bg3cnt) {
    if (level == 11) return 240 + 272;  // Egg Rocket act 2
    if (level == 12) return 240 + 56;   // Cosmic Angel act 1
    return (bg3cnt >> 14) & 1u ? 512 : 0;
}

constexpr std::uint32_t kFlagPauseGame = 0x400u;            // FLAGS_PAUSE_GAME
constexpr std::uint32_t kFlag800 = 0x800u;                  // FLAGS_800: already paused
constexpr std::uint32_t kOamFirstPausedIndex = 0x03002380u; // u8
constexpr std::uint32_t kSpriteGlobalOffset = 0x20000u;     // frameFlags bit 17
constexpr std::uint32_t kBackgroundFlag20 = 0x20u;          // level-map streaming

// Function extents (symbols/function_boundaries.tsv).
constexpr std::uint32_t kDisplaySprite = 0x08004158u, kDisplaySpriteEnd = 0x08004453u;
constexpr std::uint32_t kOamMalloc = 0x080047FCu;
constexpr std::uint32_t kProcessOamBuffers = 0x08004894u;
#if defined(SA1_USA_ROM)
// ASOE's independently verified HUD bodies. Graphics/ring seam instructions
// and RAM layout agree with ASOP; relocated ROM literals/calls stay native.
constexpr std::uint32_t kHudText = 0x08053098u, kHudTextEnd = 0x080531E7u;
constexpr std::uint32_t kStageUi = 0x080536B0u, kStageUiEnd = 0x08053887u;
constexpr std::uint32_t kStageUi2 = 0x08053B78u, kStageUi2End = 0x08053CE3u;
#else
constexpr std::uint32_t kHudText = 0x080530CCu, kHudTextEnd = 0x0805321Bu;   // sub_80530CC
constexpr std::uint32_t kStageUi = 0x080536E4u, kStageUiEnd = 0x080538BBu;   // Task_StageUIMain
constexpr std::uint32_t kStageUi2 = 0x08053BACu, kStageUi2End = 0x08053D17u; // sub_8053BAC
#endif
// Rings copy sites: return addresses of their OamMalloc calls.
constexpr std::uint32_t kRingCopyMagnetLr = 0x080084C0u;   // rx in R10
constexpr std::uint32_t kRingCopyLr = 0x08008696u;         // rx in R9

// Cull sites widened by the margins (declared in game.toml).
constexpr std::uint32_t kSpriteCullLeft = 0x0800423Cu;     // cmp r0,#0   (x+w >= 0)
constexpr std::uint32_t kSpriteCullRight = 0x08004242u;    // cmp r1,#240 (x <= 240)
constexpr std::uint32_t kRingCullBias[2] = {0x08008402u, 0x0800861Au};  // adds r0,#8
constexpr std::uint32_t kRingCullSpan[2] = {0x08008404u, 0x0800861Cu};  // movs r1,#128 (<<1)
// The first two checks belong to the magnetic-ring branch. Ordinary rings
// use a separate loop backedge, shared by its initial and subsequent regions.
constexpr std::uint32_t kRingRegionEnd[3] = {0x08008396u, 0x08008546u, 0x08008714u}; // adds r0,#240
constexpr std::uint32_t kRingRegionStartLoad[2] = {0x08008382u, 0x080085C0u}; // ldrh camX

constexpr const char* kPackage = "sonic-advance.enhancement.adaptive-view";
constexpr const char* kHookId = "sonic-advance.adaptive-view.oam";

// ---- state -----------------------------------------------------------------
bool g_enabled = false;
unsigned g_extra_left = 0;
unsigned g_extra_right = 0;
unsigned g_background_left = 0;
bool g_ready = false;
unsigned g_top = 12, g_bottom = 36;

struct Layer {
    enum Kind : std::uint8_t { None, LevelMap, Wrapped, Failed } kind = None;
    int base_px_x = 0;             // world px of VRAM column 0
    int base_px_y = 0;
    const std::uint8_t* map = nullptr;   // metatile indices
    const std::uint8_t* layout = nullptr;// u16 entries
    int map_w = 0, map_h = 0;      // in metatiles
    int x_tiles = 12, y_tiles = 12;
    int world_w_px = 0;
    std::uint32_t map_addr = 0;
    int wrap_x0 = 0, wrap_w = 0;   // world loop (The Moon); 0 = none
};
std::array<Layer, 4> g_layers{};
int g_level = -1;
int g_bg3_span = 0;
int g_matched = 0, g_compared = 0;

// OAM attribution.
enum class SlotKind : std::uint8_t { None, Sprite, Ring, Hud };
struct Slot { SlotKind kind = SlotKind::None; int anchor = 0, anchor_y = 0; };
std::array<Slot, 128> g_slots{};
int g_display_anchor = 0, g_display_anchor_y = 0;
bool g_display_hud = false;
bool g_display_valid = false;
bool g_hud_call = false;

struct HwObj {
    bool valid = false;
    bool hud = false;
    std::uint16_t a0 = 0, a1 = 0, a2 = 0;
    int x = 0, y = 0;
};
std::array<HwObj, 128> g_pending{};
std::array<HwObj, 128> g_pending_prev{};
bool g_pending_fresh = false;
std::array<HwObj, 128> g_hw{};

// Previous presentation hooks, chained.
int (*g_prev_tilemap)(int, int, int, std::uint16_t*) = nullptr;
int (*g_prev_obj_attr_x)(int, std::uint16_t, std::uint16_t, std::uint16_t, int*) = nullptr;
int (*g_prev_bg_x)(int, int, int, int*) = nullptr;
RuntimeThumbAluImmediateOverride g_prev_imm = nullptr;
RuntimeBusReadOverride g_prev_read = nullptr;
int (*g_prev_obj_y)(int, std::uint16_t, std::uint16_t, std::uint16_t, int*) = nullptr;
int (*g_prev_bg_xy)(int, int, int, int*, int*) = nullptr;
unsigned g_prev_bg_xy_layers = 0;
bool g_installed = false;

bool trace_enabled() {
    static const bool on = std::getenv("GBARECOMP_SA1_WS_TRACE") != nullptr;
    return on;
}

// ---- memory helpers --------------------------------------------------------
const std::uint8_t* ptr(const gba::GbaBus& bus, std::uint32_t a, std::size_t n) {
    if (a >= 0x02000000u && a + n <= 0x02040000u) return bus.ewram_ptr() + (a - 0x02000000u);
    if (a >= 0x03000000u && a + n <= 0x03008000u) return bus.iwram_ptr() + (a - 0x03000000u);
    if (a >= 0x06000000u && a + n <= 0x06018000u) return bus.vram_ptr() + (a - 0x06000000u);
    if (a >= 0x08000000u && a < 0x0E000000u) {
        const std::uint32_t off = (a - 0x08000000u) & 0x01FFFFFFu;
        if (off + n <= bus.rom_size()) return bus.rom_ptr() + off;
    }
    return nullptr;
}
std::uint8_t rd8(const gba::GbaBus& b, std::uint32_t a) { auto* p = ptr(b, a, 1); return p ? p[0] : 0; }
std::uint16_t rd16(const gba::GbaBus& b, std::uint32_t a) {
    auto* p = ptr(b, a, 2); return p ? static_cast<std::uint16_t>(p[0] | (p[1] << 8)) : 0;
}
std::uint32_t rd32(const gba::GbaBus& b, std::uint32_t a) {
    auto* p = ptr(b, a, 4);
    return p ? static_cast<std::uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24)) : 0;
}
std::uint16_t le16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint16_t io16(const std::uint8_t* io, unsigned off) { return le16(io + off); }

// ---- background decode -----------------------------------------------------
inline bool decode(const Layer& L, int wx, int wy, std::uint16_t* out) {
    if (wx < 0 || wy < 0) return false;
    const int tx = wx >> 3, ty = wy >> 3;
    const int mx = tx / L.x_tiles, my = ty / L.y_tiles;
    if (mx >= L.map_w || my >= L.map_h) return false;
    const int mt = L.map[my * L.map_w + mx];
    const int idx = mt * L.x_tiles * L.y_tiles + (ty - my * L.y_tiles) * L.x_tiles + (tx - mx * L.x_tiles);
    *out = le16(L.layout + idx * 2);
    return true;
}

// Resolve hardware BG `bg` to a verified streamed level map. Returns the
// fraction of the streamed window that matched (for status reporting).
Layer::Kind resolve_layer(const gba::GbaBus& bus, const std::uint8_t* io, int bg, Layer& L) {
    L = Layer{};
    const std::uint16_t cnt = io16(io, 0x08u + 2u * bg);
    const std::uint32_t screen_base = 0x06000000u + ((cnt >> 8) & 0x1Fu) * 0x800u;
    for (int k = 0; k < 4; ++k) {
        const std::uint32_t b = kStageBackgrounds + static_cast<std::uint32_t>(k) * 0x40u;
        const std::uint16_t flags = rd16(bus, b + 0x2Eu);
        if ((flags & 3u) != static_cast<unsigned>(bg) || (flags & kBackgroundFlag20) == 0) continue;
        if (rd32(bus, b + 0x0Cu) != screen_base) continue;
        if ((cnt >> 14) != 0) return Layer::Failed;  // only 256x256 stage maps are streamed row-contiguous
        const std::uint32_t map_addr = rd32(bus, b + 0x38u);
        const std::uint32_t layout_addr = rd32(bus, b + 0x10u);
        L.x_tiles = rd16(bus, b + 0x14u);
        L.y_tiles = rd16(bus, b + 0x16u);
        L.map_w = rd16(bus, b + 0x3Cu);
        L.map_h = rd16(bus, b + 0x3Eu);
        const int target_x = rd16(bus, b + 0x26u), target_y = rd16(bus, b + 0x28u);
        const int off1e = rd16(bus, b + 0x1Eu), off20 = rd16(bus, b + 0x20u);
        const std::uint32_t dest_off = rd16(bus, b + 0x24u) + rd16(bus, b + 0x22u);
        if (L.x_tiles == 0 || L.y_tiles == 0 || L.map_w == 0 || L.map_h == 0 ||
            target_x == 0 || target_x > 32 || target_y == 0 || target_y > 32) return Layer::Failed;
        const std::size_t mt_count = 256;  // u8 metatile index (SA1)
        L.map_addr = map_addr;
        L.map = ptr(bus, map_addr, static_cast<std::size_t>(L.map_w) * L.map_h);
        L.layout = ptr(bus, layout_addr, mt_count * L.x_tiles * L.y_tiles * 2u);
        if (!L.map || !L.layout) return Layer::Failed;
        const int prev_x = rd16(bus, b + 0x34u), prev_y = rd16(bus, b + 0x36u);
        const int tile_x0 = (prev_x >> 3) + off1e, tile_y0 = (prev_y >> 3) + off20;
        L.base_px_x = tile_x0 * 8;
        L.base_px_y = tile_y0 * 8;
        L.world_w_px = L.map_w * L.x_tiles * 8;
        // Verify the whole streamed window against VRAM.
        const std::uint8_t* vram = bus.vram_ptr();
        const std::uint32_t row0 = screen_base - 0x06000000u + dest_off;
        int matched = 0, compared = 0;
        for (int j = 0; j < target_y; ++j) {
            for (int i = 0; i < target_x; ++i) {
                std::uint16_t want;
                if (!decode(L, (tile_x0 + i) * 8, (tile_y0 + j) * 8, &want)) continue;
                const std::uint32_t off = row0 + static_cast<std::uint32_t>(j) * 64u + static_cast<std::uint32_t>(i) * 2u;
                if (off + 1 >= 0x10000u) continue;
                ++compared;
                matched += le16(vram + off) == want;
            }
        }
        g_matched += matched;
        g_compared += compared;
        if (compared < target_x * target_y / 2 || matched != compared) return Layer::Failed;
        L.kind = Layer::LevelMap;
        return Layer::LevelMap;
    }
    return Layer::Wrapped;
}

// ---- providers ---------------------------------------------------------------
int tile_provider(int bg, int hw_x, int screen_y, std::uint16_t* out) {
    if (!g_ready || bg < 0 || bg > 3)
        return g_prev_tilemap ? g_prev_tilemap(bg, hw_x, screen_y, out) : gba::kWsTilemapUnavailable;
    const Layer& L = g_layers[bg];
    gba::GbaBus* bus = gbarecomp::active_bus();
    if (!bus) return gba::kWsTilemapUnavailable;
    const std::uint8_t* io = bus->io().raw();
    // Parallax/weather maps are authored to tile, so they continue past the
    // level edge too; only the level terrain itself ends there (decode()
    // refuses coordinates outside the metatile map).
    if (L.kind == Layer::Wrapped) {
        // The Moon's BG1 is a single Earth over the starfield backdrop, not a
        // tiling map (camera.c draws only unk80 on BG0 there).
        if (g_level == kLevelTheMoon && bg == 1) return gba::kWsTilemapUnavailable;
        return gba::kWsTilemapKeepWrapped;
    }
    if (L.kind != Layer::LevelMap || !out) return gba::kWsTilemapUnavailable;
    const int hofs = io16(io, 0x10u + 4u * bg) & 0x1FF;
    const int vofs = io16(io, 0x12u + 4u * bg) & 0x1FF;
    int wx = L.base_px_x + hw_x + hofs;
    if (L.wrap_w > 0) {
        const int m = (wx - L.wrap_x0) % L.wrap_w;
        wx = L.wrap_x0 + (m < 0 ? m + L.wrap_w : m);
    }
    return decode(L, wx, L.base_px_y + screen_y + vofs, out)
        ? gba::kWsTilemapReplace : gba::kWsTilemapUnavailable;
}

// Wrapped scenery retains the centered sampling origin and the game's own
// raster scroll. Anchoring terrain at a stage edge must not drag the sky as
// the original screen moves within the wide view. Non-tiling BG3 panoramas
// still reflect their margins inside the authored span.
int bg_x_provider(int bg, int output_x, int screen_y, int* out_hw_x) {
    if (!g_ready || bg < 0 || bg > 3 || !out_hw_x)
        return g_prev_bg_x ? g_prev_bg_x(bg, output_x, screen_y, out_hw_x) : 0;
    const bool background = g_layers[bg].kind == Layer::Wrapped;
    const unsigned left = background ? g_background_left : g_extra_left;
    const int hx = output_x - static_cast<int>(left);
    if (bg != 3 || g_bg3_span <= 0 || (hx >= 0 && hx < 240)) {
        if (background && left != g_extra_left) {
            *out_hw_x = hx;
            return 1;
        }
        return g_prev_bg_x ? g_prev_bg_x(bg, output_x, screen_y, out_hw_x) : 0;
    }
    gba::GbaBus* bus = gbarecomp::active_bus();
    if (!bus) return 0;
    const int hofs = io16(bus->io().raw(), 0x1Cu) & 0x1FF;
    const int span = g_bg3_span;
    int m = (hofs + hx) % (2 * span);
    if (m < 0) m += 2 * span;
    if (m >= span) m = 2 * span - 1 - m;
    *out_hw_x = m - hofs;
    return 1;
}

int obj_attr_x(int index, std::uint16_t a0, std::uint16_t a1, std::uint16_t a2, int* out_x) {
    if (g_ready && out_x && index >= 0 && index < 128) {
        const HwObj& e = g_hw[index];
        if (e.valid && e.a0 == a0 && e.a1 == a1 && e.a2 == a2) {
            if (e.hud) {
                int raw = a1 & 0x1FF;
                if (raw >= 256) raw -= 512;
                *out_x = raw - static_cast<int>(g_extra_left);
            } else {
                *out_x = e.x;
            }
            return 1;
        }
    }
    return g_prev_obj_attr_x ? g_prev_obj_attr_x(index, a0, a1, a2, out_x) : 0;
}

int obj_attr_y(int index, std::uint16_t a0, std::uint16_t a1, std::uint16_t a2, int* out) {
    if (g_ready && out && index >= 0 && index < 128) {
        const auto& e = g_hw[index];
        if (e.valid && e.a0 == a0 && e.a1 == a1 && e.a2 == a2) {
            *out = e.hud ? sonic_view::hud_y(a0 & 255, g_top) : e.y;
            return 1;
        }
    }
    return g_prev_obj_y ? g_prev_obj_y(index, a0, a1, a2, out) : 0;
}
int bg_xy(int bg, int x, int y, int* sx, int* sy) {
    if (g_ready && bg >= 0 && bg < 4 && g_layers[bg].kind == Layer::Wrapped &&
        (y < 0 || y >= 160) && sx && sy) {
        *sx = x; *sy = std::clamp(y, 0, 159);
        // XY remapping replaces the PPU's X-only hook. Keep the established
        // centered panorama/reflection origin in these extra rows as well.
        const int action = bg_x_provider(bg, x + int(g_extra_left), *sy, sx);
        return action < 0 ? action : 1;
    }
    return g_prev_bg_xy && (g_prev_bg_xy_layers & (1u << bg))
        ? g_prev_bg_xy(bg, x, y, sx, sy) : 0;
}

// ---- guest-side widening -----------------------------------------------------
int immediate_override(std::uint32_t pc, std::uint32_t original, std::uint32_t* out) {
    if (g_enabled && out && vertical_view::immediate(pc, original, g_top, g_bottom, out)) return 1;
    if (g_enabled && out && (g_extra_left | g_extra_right)) {
        const std::uint32_t l = g_extra_left, r = g_extra_right;
        if (entity_view::immediate(pc, original, l, r, out)) return 1;
        if (pc == kSpriteCullLeft && original == 0u) { *out = static_cast<std::uint32_t>(-static_cast<int>(l)); return 1; }
        if (pc == kSpriteCullRight && original == 240u) { *out = 240u + r; return 1; }
        for (int i = 0; i < 2; ++i) {
            if (pc == kRingCullBias[i] && original == 8u) { *out = 8u + l; return 1; }
            if (pc == kRingCullSpan[i] && original == 128u) { *out = (256u + l + r + 1u) / 2u; return 1; }
        }
        for (const auto site : kRingRegionEnd)
            if (pc == site && original == 240u) { *out = 240u + r; return 1; }
    }
    return g_prev_imm ? g_prev_imm(pc, original, out) : 0;
}

int read_override(std::uint32_t pc, std::uint32_t address, std::uint32_t width,
                  std::uint32_t original, std::uint32_t* out) {
    if (g_enabled && vertical_view::camera_read(pc, address, width, original, g_top, out)) return 1;
    if (g_enabled && entity_view::rescan_read(pc, address, width, out)) return 1;
    if (g_enabled && out && width == 2u && address == kCamera && g_extra_left != 0 &&
        (pc == kRingRegionStartLoad[0] || pc == kRingRegionStartLoad[1])) {
        // The rings draw loop starts at region (camX >> 8); start it at the
        // region holding the left margin instead (never negative: the loop's
        // unsigned bound would otherwise end it immediately).
        const int cam_x = static_cast<std::int16_t>(original);
        *out = static_cast<std::uint16_t>(std::max(0, cam_x - static_cast<int>(g_extra_left)));
        return 1;
    }
    return g_prev_read ? g_prev_read(pc, address, width, original, out) : 0;
}

// ---- OAM attribution hooks (observe only: always decline) --------------------
int on_display_sprite(std::uint32_t, int, ArmCpuState* cpu) {
    gba::GbaBus* bus = gbarecomp::active_bus();
    g_display_valid = false;
    if (!bus || !cpu) return 0;
    const std::uint32_t s = cpu->R[0];
    const std::uint32_t dims = rd32(*bus, s + 0x0Cu);
    if (dims == 0xFFFFFFFFu || !ptr(*bus, dims, 12)) return 0;
    const std::uint32_t flags = rd32(*bus, s + 0x10u);
    int x = static_cast<std::int16_t>(rd16(*bus, s + 0x16u));
    if (flags & kSpriteGlobalOffset) x -= static_cast<std::int16_t>(rd16(*bus, kSpriteOffset));
    int width = rd16(*bus, dims + 4u);
    const int offset_x = static_cast<std::int16_t>(rd16(*bus, dims + 8u));
    if (flags & 0x20u) {
        if (flags & 0x40u) { x -= width / 2; width *= 2; }
    } else if (flags & 0x400u) {
        x -= width - offset_x;
    } else {
        x -= offset_x;
    }
    int y = static_cast<std::int16_t>(rd16(*bus, s + 0x18u));
    if (flags & kSpriteGlobalOffset) y -= static_cast<std::int16_t>(rd16(*bus, kSpriteOffset + 2));
    int height = rd16(*bus, dims + 6u);
    const int offset_y = static_cast<std::int16_t>(rd16(*bus, dims + 10u));
    if (flags & 0x20u) { if (flags & 0x40u) { y -= height / 2; height *= 2; } }
    else if (flags & 0x800u) y -= height - offset_y;
    else y -= offset_y;
    g_display_anchor_y = y + height / 2;
    const auto lr = cpu->R[14] & ~1u;
    g_display_hud = lr >= kHudText && lr <= kStageUi2End;
    g_display_anchor = x + width / 2;
    g_display_valid = true;
    return 0;
}

int on_hud_text(std::uint32_t, int, ArmCpuState* cpu) {
    const std::uint32_t lr = cpu ? (cpu->R[14] & ~1u) : 0u;
    g_hud_call = (lr >= kStageUi && lr <= kStageUiEnd) || (lr >= kStageUi2 && lr <= kStageUi2End);
    return 0;
}

int on_oam_malloc(std::uint32_t, int, ArmCpuState* cpu) {
    gba::GbaBus* bus = gbarecomp::active_bus();
    if (!bus || !cpu) return 0;
    const unsigned slot = rd8(*bus, kOamFreeIndex);
    if (slot >= 128) return 0;
    const std::uint32_t lr = cpu->R[14] & ~1u;
    Slot s{};
    if (lr > kDisplaySprite && lr <= kDisplaySpriteEnd) {
        if (g_display_valid) s = {g_display_hud ? SlotKind::Hud : SlotKind::Sprite, g_display_anchor, g_display_anchor_y};
    } else if (lr == kRingCopyMagnetLr || lr == kRingCopyLr) {
        const int rx = static_cast<std::int16_t>(lr == kRingCopyMagnetLr ? cpu->R[10] : cpu->R[9]);
        const int ry = lr == kRingCopyMagnetLr ? static_cast<int>(cpu->R[7]) >> 16 : static_cast<std::int16_t>(cpu->R[7]);
        s = {SlotKind::Ring, rx - static_cast<std::int16_t>(rd16(*bus, kCamera)),
             ry - static_cast<std::int16_t>(rd16(*bus, kCamera + 2))};
    } else if (lr > kHudText && lr <= kHudTextEnd) {
        if (g_hud_call) s = {SlotKind::Hud, 0};
    }
    g_slots[slot] = s;
    return 0;
}

int on_process_oam(std::uint32_t, int, ArmCpuState*) {
    gba::GbaBus* bus = gbarecomp::active_bus();
    if (!bus) return 0;
    g_pending_prev = g_pending;
    g_pending.fill(HwObj{});
    const unsigned free_index = rd8(*bus, kOamFreeIndex);
    unsigned n = 0;
    std::array<int, 128> final_of{};
    final_of.fill(-1);
    for (int layer = 0; layer < 32; ++layer) {
        int idx = static_cast<std::int8_t>(rd8(*bus, kOamMallocOrdersStart + layer));
        int guard = 0;
        while (idx >= 0 && idx < 128 && guard++ < 128) {
            final_of[idx] = static_cast<int>(n++);
            idx = static_cast<std::int8_t>(rd8(*bus, kOamMallocBuffer + idx * 8u + 6u));
        }
    }
    // Mirror ProcessOamBuffers' pause handling. The first paused frame pushes
    // the frame's entries to the end of OAM (index j -> 128 - free + j); while
    // FLAGS_800 stays set, new entries map normally and the pushed block at
    // [gOamFirstPausedIndex, 128) is left frozen in gOamBuffer, so its
    // attribution carries over from the previous table.
    const std::uint32_t flags = rd32(*bus, kFlags);
    const bool frozen = (flags & kFlag800) != 0;
    const bool push = !frozen && (flags & kFlagPauseGame) != 0;
    if (frozen) {
        const unsigned first_paused = rd8(*bus, kOamFirstPausedIndex);
        for (unsigned i = first_paused; i < 128; ++i) g_pending[i] = g_pending_prev[i];
    }
    for (unsigned slot = 0; slot < 128; ++slot) {
        const Slot& s = g_slots[slot];
        if (s.kind == SlotKind::None || final_of[slot] < 0) continue;
        int hw = final_of[slot];
        if (push) hw = static_cast<int>(128u - free_index) + hw;
        if (hw < 0 || hw >= 128) continue;
        const std::uint32_t e = kOamMallocBuffer + slot * 8u;
        HwObj o;
        o.valid = true;
        o.a0 = rd16(*bus, e);
        o.a1 = rd16(*bus, e + 2u);
        o.a2 = rd16(*bus, e + 4u);
        o.hud = s.kind == SlotKind::Hud;
        const int raw = o.a1 & 0x1FF;
        o.x = s.anchor + (((raw - s.anchor) + 256) & 0x1FF) - 256;
        o.y = sonic_view::unwrap_y(o.a0 & 255, s.anchor_y);
        g_pending[hw] = o;
    }
    g_slots.fill(Slot{});
    g_pending_fresh = true;
    return 0;
}

void set_hooks_enabled(bool on) { gba_mod_set_function_hook_enabled(kHookId, on ? 1 : 0); }

void install_providers() {
    if (g_installed) return;
    g_installed = true;
    if (gba::g_ws_tilemap_provider != tile_provider) {
        g_prev_tilemap = gba::g_ws_tilemap_provider;
        gba::g_ws_tilemap_provider = tile_provider;
    }
    if (gba::g_ws_obj_attr_x_provider != obj_attr_x) {
        g_prev_obj_attr_x = gba::g_ws_obj_attr_x_provider;
        gba::g_ws_obj_attr_x_provider = obj_attr_x;
    }
    if (gba::g_ws_bg_x_provider != bg_x_provider) {
        g_prev_bg_x = gba::g_ws_bg_x_provider;
        gba::g_ws_bg_x_provider = bg_x_provider;
    }
    g_prev_obj_y = gba::g_ws_obj_attr_y_provider;
    gba::g_ws_obj_attr_y_provider = obj_attr_y;
    g_prev_bg_xy = gba::g_ws_bg_xy_provider;
    g_prev_bg_xy_layers = gba::g_ws_bg_xy_provider_layers;
    gba::g_ws_bg_xy_provider = bg_xy;
    gba::g_ws_bg_xy_provider_layers |= 0xFu;
    gba::g_ws_bg_x_provider_layers |= 0xFu;
    if (g_runtime_thumb_alu_imm_override != immediate_override) {
        g_prev_imm = g_runtime_thumb_alu_imm_override;
        g_runtime_thumb_alu_imm_override = immediate_override;
    }
    if (g_runtime_bus_read_override != read_override) {
        g_prev_read = g_runtime_bus_read_override;
        g_runtime_bus_read_override = read_override;
    }
    // Provider-authored margins stand on their own beside the stage's WIN0
    // (0..240) mask; sprites keep hardware placement in the widened view.
    gba::g_ws_authored_margin_layers = 1;
    gba::g_ws_obj_native_clip = 0;
    gba::g_ws_pillarbox = 1;
    gba::g_ws_pillarbox_left = gba::g_ws_pillarbox_right = 0;
}

void activate() {
    const char* aspect = gba_mod_option_value(kPackage, "adaptive-view", "aspect");
    const bool fit = !aspect || std::strcmp(aspect, "fit") == 0;
    int width = 284;  // 16:9 at 160 lines
    if (aspect && std::strcmp(aspect, "21:9") == 0) width = 373;
    if (aspect && std::strcmp(aspect, "32:9") == 0) width = 569;
    if (aspect && std::strcmp(aspect, "50:9") == 0) width = 889;
    g_enabled = true;
    set_hooks_enabled(true);
    gba_mod_set_adaptive_view_enabled(fit ? 1 : 0);
    gba_mod_set_view_width(width);
}

}  // namespace

void set_extended_view_enabled(bool enabled) {
    g_enabled = enabled;
    set_hooks_enabled(enabled);
}

void install_extended_view(std::uint32_t extra_left, std::uint32_t extra_right) {
    g_extra_left = extra_left;
    g_extra_right = extra_right;
    g_background_left = extra_left;
    if (!g_enabled) return;
    install_providers();
}

void reset_extended_view() {
    entity_view::reset();
    g_enabled = false;
    g_ready = false;
    gba::g_ws_native_view_left = -1;
    set_hooks_enabled(false);
    g_slots.fill(Slot{});
    g_pending.fill(HwObj{});
    g_hw.fill(HwObj{});
    g_pending_fresh = false;
    if (g_installed) {
        if (gba::g_ws_tilemap_provider == tile_provider) gba::g_ws_tilemap_provider = g_prev_tilemap;
        if (gba::g_ws_obj_attr_x_provider == obj_attr_x) gba::g_ws_obj_attr_x_provider = g_prev_obj_attr_x;
        if (gba::g_ws_bg_x_provider == bg_x_provider) gba::g_ws_bg_x_provider = g_prev_bg_x;
        if (gba::g_ws_obj_attr_y_provider == obj_attr_y) gba::g_ws_obj_attr_y_provider = g_prev_obj_y;
        if (gba::g_ws_bg_xy_provider == bg_xy) {
            gba::g_ws_bg_xy_provider = g_prev_bg_xy;
            gba::g_ws_bg_xy_provider_layers = g_prev_bg_xy_layers;
        }
        if (g_runtime_thumb_alu_imm_override == immediate_override) g_runtime_thumb_alu_imm_override = g_prev_imm;
        if (g_runtime_bus_read_override == read_override) g_runtime_bus_read_override = g_prev_read;
        gba::g_ws_authored_margin_layers = 0;
        gba::g_ws_pillarbox = 0;
        g_installed = false;
    }
    gba_mod_set_adaptive_view_enabled(0);
    gba_mod_set_view_width(0);
}

void view_geometry(gbarecomp::ViewGeometry* view, int w, int h) {
    sonic_view::geometry(view, w, h, g_enabled);
}

void update_extended_view(const gbarecomp::ExtendedViewFrameInfo* frame) {
    if (!g_enabled || !frame) return;
    g_extra_left = frame->extra_left;
    g_extra_right = frame->extra_right;
    g_background_left = frame->extra_left;
    gba::g_ws_native_view_left = -1;
    if (frame->extra_left == 0 && frame->extra_right == 0 &&
        frame->extra_top == 0 && frame->extra_bottom == 0) {
        entity_view::update(0, 0, frame->frame_count);
        g_ready = false;
        return;
    }
    install_providers();
    gba::GbaBus* bus = gbarecomp::active_bus();
    if (!bus || !frame->io) return;

    if (g_pending_fresh) {
        g_hw = g_pending;
        g_pending_fresh = false;
    }

    const std::uint8_t* io = frame->io;
    const std::uint16_t dispcnt = io16(io, 0x00u);
    g_matched = g_compared = 0;
    const unsigned mode = dispcnt & 7u;
    bool ready = mode <= 1u;  // mode 1 (The Moon) adds an affine BG2
    for (int bg = 0; bg < 4; ++bg) {
        Layer& L = g_layers[bg];
        if ((dispcnt & (0x100u << bg)) == 0 || (mode == 1u && bg >= 2)) { L = Layer{}; continue; }
        L.kind = resolve_layer(*bus, io, bg, L);
    }
    // Only the current stage's own terrain counts: menus (zone select, etc.)
    // also stream level-style maps through gStageBackgroundsRam.
    g_level = static_cast<std::int8_t>(rd8(*bus, kCurrentLevel));
    const std::uint32_t coll = rd32(*bus, kRefCollision);
    const std::uint32_t coll_map0 = rd32(*bus, coll + 0x0Cu), coll_map1 = rd32(*bus, coll + 0x10u);
    bool stage_layer = false;
    for (Layer& L : g_layers) {
        if (L.kind == Layer::Failed) ready = false;
        if (L.kind != Layer::LevelMap) continue;
        if (L.map_addr == coll_map0 || L.map_addr == coll_map1) stage_layer = true;
        if (g_level == kLevelTheMoon) { L.wrap_x0 = kMoonWrapX0; L.wrap_w = kMoonWrapW; }
    }
    ready = ready && stage_layer;
    // Collision.pxWidth is the authored stage edge (u16 in SA1), not a
    // temporary boss/transition lock on the original gameplay camera. The
    // Moon deliberately wraps its world and retains its centered viewport.
    if (ready && g_level != kLevelTheMoon) {
        const auto anchored = stage_view::anchor(
            static_cast<std::int16_t>(rd16(*bus, kCamera)),
            rd16(*bus, coll + 0x1Cu), frame->view_width);
        ready = anchored.valid;
        if (ready) {
            gba::g_ws_native_view_left = static_cast<int>(anchored.left);
            g_extra_left = anchored.left;
            g_extra_right = anchored.right;
        }
    }
    g_top = ready ? sonic_view::top(static_cast<std::int16_t>(rd16(*bus, kCamera + 2)), rd16(*bus, coll + 0x1Eu)) : 12;
    g_bottom = sonic_view::extra_y - g_top;
    if (auto* ppu = gbarecomp::active_ppu(); ppu && ppu->render_height() == sonic_view::height)
        ppu->set_view_margins(frame->extra_left, frame->extra_right, g_top, g_bottom);
    entity_view::update(g_extra_left, g_extra_right, frame->frame_count);
    g_bg3_span = bg3_panorama_width(g_level, io16(io, 0x0Eu));
    const bool was_ready = g_ready;
    g_ready = ready;
    gba::g_ws_pillarbox = ready ? 0 : 1;
    gba::g_ws_pillarbox_left = gba::g_ws_pillarbox_right = 0;
    if (ready != was_ready || trace_enabled()) {
        std::fprintf(stderr, "[sa1:view] %s frame=%llu width=%u tile-check=%d/%d layers=%d%d%d%d\n",
                     ready ? "extended" : "native (pillarbox)",
                     static_cast<unsigned long long>(frame->frame_count), frame->view_width,
                     g_matched, g_compared, g_layers[0].kind, g_layers[1].kind,
                     g_layers[2].kind, g_layers[3].kind);
        std::fflush(stderr);
    }
}

}  // namespace sa1

namespace {
int sa1_entities_scanned(std::uint32_t, int, ArmCpuState*) {
    entity_view::scanned();
    return 0;
}
}

GBA_MOD_CONSTRUCTOR(sa1_register_extended_view_hooks) {
    gba_mod_register_function_entry_plugin(sa1::kHookId, entity_view::kSpawn, 1, sa1_entities_scanned);
    gba_mod_register_function_entry_plugin(sa1::kHookId, sa1::kDisplaySprite, 1, sa1::on_display_sprite);
    gba_mod_register_function_entry_plugin(sa1::kHookId, sa1::kHudText, 1, sa1::on_hud_text);
    gba_mod_register_function_entry_plugin(sa1::kHookId, sa1::kOamMalloc, 1, sa1::on_oam_malloc);
    gba_mod_register_function_entry_plugin(sa1::kHookId, sa1::kProcessOamBuffers, 1, sa1::on_process_oam);
    gba_mod_register_reset_callback(sa1::reset_extended_view);
    gba_mod_register_activation_plugin("sonic-advance.adaptive-view", sa1::activate);
}
