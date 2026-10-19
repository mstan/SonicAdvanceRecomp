#include "stage_view.h"
#include <cstdlib>
#include <iostream>

static void check(bool pass) { if (!pass) std::abort(); }
int main() {
    for (unsigned width = 240; width <= 896; ++width) {
        const unsigned world = 2400;
        unsigned previous_left = 0;
        for (int camera = 0; camera <= int(world - 240); ++camera) {
            const auto view = stage_view::anchor(camera, world, width);
            check(view.valid && view.left + view.right + 240 == width);
            check(camera - int(view.left) >= 0);
            check(unsigned(camera) + 240 + view.right <= world);
            if (camera) check(view.left >= previous_left && view.left - previous_left <= 1);
            previous_left = view.left;
        }
        check(stage_view::anchor(0, world, width).left == 0);
        check(stage_view::anchor(world - 240, world, width).right == 0);
        check(!stage_view::anchor(-1, world, width).valid);
        check(!stage_view::anchor(world - 239, world, width).valid);
        if (width > 240) check(!stage_view::anchor(0, width - 1, width).valid);
    }
    std::cout << "Stage bounds, width conservation and continuous anchoring passed\n";
}
