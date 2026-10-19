#pragma once
#include <cstdint>
// Exact retail ROM operands: drawing only. The native entity manager and
// cleanup already keep a 128px vertical apron, exceeding our maximum 48px.
namespace vertical_view {
enum class Kind { top, bottom, bias };
struct Site { std::uint32_t pc; unsigned original; Kind kind; unsigned opcode; };
constexpr Site sites[] = {
    {0x0800424C, 0, Kind::top, 0x2800},
    {0x08004254, 160, Kind::bottom, 0x2BA0},
    {0x08008370, 160, Kind::bottom, 0x30A0},
    {0x08008418, 0, Kind::top, 0x2800},
    {0x0800841E, 160, Kind::bottom, 0x28A0},
    {0x08008576, 160, Kind::bottom, 0x30A0},
    {0x080085AE, 160, Kind::bottom, 0x30A0},
    {0x08008630, 0, Kind::top, 0x2800},
    {0x08008636, 160, Kind::bottom, 0x28A0},
    {0x08008734, 160, Kind::bottom, 0x30A0},
};
inline int immediate(unsigned pc, unsigned original, unsigned top, unsigned bottom, unsigned* out) {
    if (!out) return 0;
    for (const auto& site : sites) if (site.pc == pc && site.original == original) {
        *out = site.kind == Kind::top ? unsigned(-int(top)) :
            original + (site.kind == Kind::bias ? top : bottom);
        return 1;
    }
    return 0;
}
inline int camera_read(unsigned pc, unsigned address, unsigned width, unsigned original,
                       unsigned top, unsigned* out) {
    if (!out || !top || address != 0x030059D2 || width != 2 || !(pc == 0x08008340)) return 0;
    const int y = static_cast<short>(original);
    *out = unsigned(y > int(top) ? y - int(top) : 0);
    return 1;
}
}
