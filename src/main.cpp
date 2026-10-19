#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "runtime.h"
#include "runtime_arm.h"
#if !defined(SA1_USA_ROM)
#include "sa1_ram_dispatch.h"
#endif
#include "sa1_extended_view.h"
#if defined(SA1_USA_ROM)
#include "game_config_args.h"
#endif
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
#if !defined(SA1_USA_ROM)
    g_runtime_ram_dispatch_hook = &sa1::ram_dispatch;
#endif
    gbarecomp::RunOptions opts;
    std::vector<std::string> args(argv, argv + argc);
#if defined(GBAGAME_NETPLAY)
#if defined(SA1_USA_ROM)
    opts.netplay=gbarecomp::make_gba_netplay_launch("sonic-advance-usa",GBARECOMP_NETPLAY_BUILD_ID,
        "afc29e3325baf68a1822e88b25fcb59c8bdc29b8cdc48fa21c56defbd60ca020");
#else
    opts.netplay=gbarecomp::make_gba_netplay_launch("sonic-advance-eur",GBARECOMP_NETPLAY_BUILD_ID,
        "a57c8c1a3e19a65baadc4a2fb4aa669e5ef462153ae9536634adbe6e03154b08");
#endif
    opts.netplay->view_policy = {true, true, sa1::install_extended_view,
        nullptr, sa1::reset_extended_view};
    try { gbarecomp::parse_gba_netplay_arguments(args,*opts.netplay); }
    catch (const std::exception& e) { std::fprintf(stderr,"netplay: %s\n",e.what()); return 1; }
#endif
#if defined(SA1_USA_ROM)
    opts.builtin_game_name = "Sonic Advance (USA)";
    opts.builtin_rom_sha1 = "d842afa7dd1e84de08addb94a51506f1bcafd551";
    opts.builtin_rom_crc32 = 0x63F70FD8u;
    opts.mod_game_id = "sonic-advance-us";
    opts.launcher_region = "USA";
    opts.launcher_game_config = "game-usa.toml";
    opts.launcher_save_path = "saves/sonic_advance_usa.sav";
    opts.launcher_config_filename = "config-usa.ini";
    opts.launcher_rom_cache_filename = "rom-usa.cfg";
#else
    opts.builtin_game_name = "Sonic Advance (Europe)";
    opts.builtin_rom_sha1 = "eb00f101af23d728075ac2117e27ecd8a4b4c3e9";
    opts.builtin_rom_crc32 = 0x6232839Bu;
    opts.mod_game_id = "sonic-advance-eu";
    opts.launcher_region = "EUR";
    opts.launcher_game_config = "game.toml";
    opts.launcher_save_path = "saves/sonic_advance_europe.sav";
#endif
    // Adaptive widescreen is owned by the Mods package; the view follows the
    // window's aspect up to sa1::kMaxViewWidth.
    opts.mod_owns_adaptive_view = true;
    opts.view_geometry = &sa1::view_geometry;
    opts.max_resize_view_height = 208;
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
#if defined(SA1_USA_ROM)
    game_config_arguments(args, opts.launcher_game_config);
#endif
    // The launcher reads [rom].path and [bios].path from this file when its
    // per-user cache is empty, so the verified local ROM is preselected.

#if defined(GBAGAME_RECOMP_UI)
    if (game_launcher_preboot(args, opts)) return 0;
#endif
    std::vector<char*> av;
    av.reserve(args.size());
    for (auto& arg : args) av.push_back(arg.data());
    return gbarecomp::run_game(static_cast<int>(av.size()), av.data(), opts);
}
