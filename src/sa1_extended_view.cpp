#include "sa1_extended_view.h"

#include "runtime.h"

namespace sa1 {
namespace { bool g_enabled = false; }
void set_extended_view_enabled(bool enabled) { g_enabled = enabled; }
void install_extended_view(std::uint32_t, std::uint32_t) {}
void reset_extended_view() { g_enabled = false; }
void update_extended_view(const gbarecomp::ExtendedViewFrameInfo*) {}
}  // namespace sa1
