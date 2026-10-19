#pragma once

#include <algorithm>
#include <cstdint>
#include <iterator>

// Reviewed horizontal operands in the original ROM. The original entity
// manager, tasks, collisions and destructors still execute through LLE.
namespace entity_view {
enum class Kind : unsigned char { Left, Right, Span, SpanHalf, RightHalf, RightRounded };
struct Site {
    std::uint32_t pc;
    std::uint16_t original;
    Kind kind;
    std::uint16_t opcode; // Primary ROM witness; checked by verify_entity_view.py.
};
#include "entity_view_sites.inc"

inline int immediate(std::uint32_t pc, std::uint32_t original, unsigned left,
                     unsigned right, std::uint32_t *out) {
    if (!out || !(left | right))
        return 0;
    const auto *site = std::lower_bound(std::begin(kSites), std::end(kSites), pc,
        [](const Site &s, std::uint32_t address) { return s.pc < address; });
    if (site == std::end(kSites) || site->pc != pc || site->original != original)
        return 0;
    switch (site->kind) {
    case Kind::Left: *out = original + left; break;
    case Kind::Right: *out = original + right; break;
    case Kind::Span: *out = original + left + right; break;
    // Some native bounds are MOV n; LSL #1. Round their buffer outward by
    // at most one pixel when Fit has an odd width; every visible pixel stays
    // inside the interval without changing guest instruction semantics.
    case Kind::SpanHalf: *out = original + (left + right + 1) / 2; break;
    case Kind::RightHalf: *out = original + (right + 1) / 2; break;
    // SA3's full scan reuses its right-edge constant to derive the Y bound.
    case Kind::RightRounded: *out = original + 2 * ((right + 1) / 2); break;
    }
    return 1;
}

// Ask the native manager for its existing full-rectangle scan on resize or
// rewind. Its normal incremental strips then continue with the same bounds.
// This changes the value of its rescan-flag read, never map initialization
// markers: defeated enemies and collected items remain under native control.
inline unsigned view_left = 0, view_right = 0;
inline std::uint64_t last_frame = 0;
inline bool needs_scan = false;
inline void update(unsigned left, unsigned right, std::uint64_t frame) {
    if (left != view_left || right != view_right ||
        (last_frame && frame != last_frame && frame != last_frame + 1))
        needs_scan = true;
    view_left = left;
    view_right = right;
    last_frame = frame;
}
inline void scanned() { needs_scan = false; }
inline void reset() {
    view_left = view_right = 0;
    last_frame = 0;
    needs_scan = false;
}
inline int rescan_read(std::uint32_t pc, std::uint32_t address, unsigned width,
                       std::uint32_t *out) {
    if (!out || !needs_scan || !(view_left | view_right) || width != 1 ||
        address < 0x03000000 || address >= 0x03008000 ||
        (pc != kRescanReads[0] && pc != kRescanReads[1]))
        return 0;
    *out = 1;
    return 1;
}
} // namespace entity_view
