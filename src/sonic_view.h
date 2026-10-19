#pragma once
#include <algorithm>
#include <cstdint>

namespace sonic_view {
constexpr unsigned height = 208, preferred_top = 12, extra_y = height - 160;
// Preserve the previous ~50:9 aspect ceiling at the larger world height.
constexpr std::uint16_t max_width = 1165;
// Accept the runtime geometry by its fields so portable policy tests do not
// need the engine or its dependencies. Production instantiates ViewGeometry.
template<class Geometry>
inline void geometry(Geometry* view, int dw, int dh, bool enabled) {
    if (!view || !enabled) return;
    unsigned width = view->width;
    if (dw > 0 && dh > 0)
        width = static_cast<unsigned>((std::uint64_t(dw) * height + dh / 2) / dh);
    else if (view->height != height)
        width = (width * height + view->height / 2) / view->height;
    view->width = std::clamp(width, 240u, unsigned(max_width));
    view->height = height;
    const auto extra = view->width - 240;
    view->extra_left = extra / 2;
    view->extra_right = extra - extra / 2;
    view->extra_top = preferred_top;
    view->extra_bottom = extra_y - preferred_top;
}
inline unsigned top(int camera_y, unsigned world_height) {
    if (camera_y < 0 || world_height < height ||
        unsigned(camera_y) > world_height - 160) return preferred_top;
    const auto below = world_height - unsigned(camera_y) - 160;
    return std::clamp(preferred_top, extra_y > below ? extra_y - below : 0,
                      std::min(extra_y, unsigned(camera_y)));
}
inline int unwrap_y(unsigned raw, int anchor) {
    return anchor + (((int(raw) - anchor) + 128) & 255) - 128;
}
inline int hud_y(unsigned raw, unsigned top) {
    int y = int(raw);
    if (y >= 224) y -= 256;
    return y < 80 ? y - int(top) : y + int(extra_y - top);
}
}
