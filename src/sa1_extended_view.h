#pragma once

#include <cstdint>

namespace gbarecomp { struct ExtendedViewFrameInfo; struct ViewGeometry; }

namespace sa1 {

// Widest adaptive view the Sonic Advance renderer supports: ~50:9 at 208 lines.
// The engine clamps this to its own PPU limit.
constexpr std::uint16_t kMaxViewWidth = 1165;

void install_extended_view(std::uint32_t extra_left, std::uint32_t extra_right);
void reset_extended_view();
void update_extended_view(const gbarecomp::ExtendedViewFrameInfo* frame);
void set_extended_view_enabled(bool enabled);

void view_geometry(gbarecomp::ViewGeometry*, int drawable_width, int drawable_height);
}  // namespace sa1
