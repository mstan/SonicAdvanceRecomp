#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "runtime.h"
#include "runtime_arm.h"
#include "sa1_ram_dispatch.h"
#include "sa1_extended_view.h"
#if defined(GBAGAME_NETPLAY)
#include "multiplayer_launch.h"
#include "gba_netplay_build_identity.h"
#endif

#if defined(GBAGAME_RECOMP_UI)
#include "game_launcher_boot.h"
#endif

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 ||
            std::strcmp(argv[i], "-h") == 0) {
            std::printf(
                "SonicAdvanceRecomp [--bios <path>] [--rom <path>] [game.toml]\n");
            return 0;
        }
    }
    g_runtime_ram_dispatch_hook = &sa1::ram_dispatch;
    gbarecomp::RunOptions opts;
    std::vector<std::string> args(argv, argv + argc);
#if defined(GBAGAME_NETPLAY)
    opts.netplay=gbarecomp::make_gba_netplay_launch("sonic-advance-eur",GBARECOMP_NETPLAY_BUILD_ID,
        "a57c8c1a3e19a65baadc4a2fb4aa669e5ef462153ae9536634adbe6e03154b08");
    opts.netplay->view_policy = {true, true, sa1::install_extended_view,
        nullptr, sa1::reset_extended_view};
    try { gbarecomp::parse_gba_netplay_arguments(args,*opts.netplay); }
    catch (const std::exception& e) { std::fprintf(stderr,"netplay: %s\n",e.what()); return 1; }
#endif
    opts.builtin_game_name = "Sonic Advance (Europe)";
    opts.builtin_rom_sha1 = "eb00f101af23d728075ac2117e27ecd8a4b4c3e9";
    opts.builtin_rom_crc32 = 0x6232839Bu;
    opts.mod_game_id = "sonic-advance-eu";
    // Adaptive widescreen is owned by the Mods package; the view follows the
    // window's aspect up to sa1::kMaxViewWidth.
    opts.mod_owns_adaptive_view = true;
    opts.max_view_width = sa1::kMaxViewWidth;
    opts.max_resize_view_width = sa1::kMaxViewWidth;
    opts.resize_driven_view = true;
    opts.extended_view_init = &sa1::install_extended_view;
    opts.extended_view_frame = &sa1::update_extended_view;
    opts.launcher_expose_widescreen = false;
    opts.launcher_expose_adaptive_view = false;
    opts.launcher_expose_sharp_filter = true;
    opts.launcher_default_sharp_filter = true;
    opts.launcher_expose_affine_filter = true;
    opts.launcher_default_affine_filter = true;
    opts.launcher_region = "EUR";
    // The launcher reads [rom].path and [bios].path from this file when its
    // per-user cache is empty, so the verified local ROM is preselected.
    opts.launcher_game_config = "game.toml";
    opts.launcher_save_path = "saves/sonic_advance_europe.sav";

#if defined(GBAGAME_RECOMP_UI)
    if (game_launcher_preboot(args, opts)) return 0;
#endif
    std::vector<char*> av;
    av.reserve(args.size());
    for (auto& arg : args) av.push_back(arg.data());
    return gbarecomp::run_game(static_cast<int>(av.size()), av.data(), opts);
}
