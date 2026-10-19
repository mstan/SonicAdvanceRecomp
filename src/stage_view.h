#pragma once
#include <algorithm>

namespace stage_view {
struct Anchor { unsigned left, right; bool valid; };
inline Anchor anchor(int camera_x, unsigned world_width, unsigned view_width) {
    const unsigned extra = view_width > 240 ? view_width - 240 : 0;
    Anchor result{extra / 2, extra - extra / 2, false};
    if (view_width < 240 || world_width < view_width || camera_x < 0 ||
        static_cast<unsigned>(camera_x) > world_width - 240)
        return result;
    const unsigned available_left = static_cast<unsigned>(camera_x);
    const unsigned available_right = world_width - available_left - 240;
    const unsigned lower = extra > available_right ? extra - available_right : 0;
    result.left = std::clamp(extra / 2, lower, std::min(extra, available_left));
    result.right = extra - result.left;
    result.valid = true;
    return result;
}
}
