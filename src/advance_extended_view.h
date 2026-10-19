#pragma once
#include <cstdint>
namespace gbarecomp {
struct ExtendedViewFrameInfo;
}
namespace advance {
constexpr std::uint16_t kMaxViewWidth = 896;
void install_view(std::uint32_t left, std::uint32_t right);
void update_view(const gbarecomp::ExtendedViewFrameInfo *frame);
void reset_view();
} // namespace advance
