// Standalone, portable test/probe: compile once per supported ROM profile.
#include "entity_view.h"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

static void require(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}
int main(int argc, char **argv) {
    using namespace entity_view;
    if (argc == 4 && std::string(argv[1]) == "--dump") {
        const auto left = unsigned(std::stoul(argv[2]));
        const auto right = unsigned(std::stoul(argv[3]));
        for (const auto &s : kSites) {
            std::uint32_t out = s.original;
            const int handled = immediate(s.pc, s.original, left, right, &out);
            std::cout << s.pc << ' ' << s.original << ' ' << s.opcode << ' '
                      << out << ' ' << handled << '\n';
        }
        return 0;
    }
    std::uint32_t out = 0x12345678;
    for (std::size_t i = 0; i < std::size(kSites); ++i) {
        const auto &s = kSites[i];
        require(!i || kSites[i - 1].pc < s.pc, "duplicate or unsorted seam");
        require(!immediate(s.pc, s.original, 0, 0, &out), "native view changed");
        require(out == 0x12345678, "declined hook wrote output");
        require(!immediate(s.pc, s.original ^ 0x80000000u, 324, 325, &out), "operand drift accepted");
        require(!immediate(s.pc + 1, s.original, 324, 325, &out), "wrong PC accepted");
        require(!immediate(s.pc, s.original, 324, 325, nullptr), "null output accepted");
    }
    reset();
    update(324, 325, 100);
    require(rescan_read(kRescanReads[0], 0x03001010, 1, &out), "resize did not rescan");
    require(rescan_read(kRescanReads[1], 0x03001010, 1, &out), "rescan lost between native flag reads");
    require(!rescan_read(kRescanReads[0] + 2, 0x03001010, 1, &out), "unrelated read changed");
    require(!rescan_read(kRescanReads[0], 0x02001010, 1, &out), "wrong memory changed");
    require(!rescan_read(kRescanReads[0], 0x03001010, 4, &out), "wrong access width changed");
    scanned();
    update(324, 325, 101);
    require(!rescan_read(kRescanReads[0], 0x03001010, 1, &out), "full scan repeated every frame");
    update(324, 325, 99);
    require(rescan_read(kRescanReads[0], 0x03001010, 1, &out), "rewind did not rescan");
    scanned();
    update(324, 325, 500);
    require(rescan_read(kRescanReads[0], 0x03001010, 1, &out), "forward state jump did not rescan");
    scanned();
    update(324, 325, 500);
    require(!rescan_read(kRescanReads[0], 0x03001010, 1, &out), "duplicate frame callback forced rescan");
    update(0, 0, 102);
    require(!rescan_read(kRescanReads[0], 0x03001010, 1, &out), "native view forced scan");
    update(22, 22, 103);
    require(rescan_read(kRescanReads[0], 0x03001010, 1, &out), "stationary growth did not rescan");
    std::cout << "entity view state/guard tests passed: " << std::size(kSites) << " ROM seams\n";
}
