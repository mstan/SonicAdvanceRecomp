#include "advance_extended_view.h"
#include "game_config_args.h"
#include "launcher_seam.h"
#include "runtime.h"
#include <string>
#include <vector>

int main(int argc, char **argv) {
    gbarecomp::RunOptions options;
#if SONIC_ADVANCE_TITLE == 2
    options.builtin_game_name = "Sonic Advance 2 (USA)";
    options.builtin_rom_sha1 = "7bcd6a07af7c894746fa28073fe0c0e34408022d";
    options.builtin_rom_crc32 = 0x7EFEE7F7u;
    options.mod_game_id = "sonic-advance-2-us";
    options.launcher_game_config = "game2-usa.toml";
    options.launcher_save_path = "saves/sonic_advance_2_usa.sav";
    options.launcher_config_filename = "config2.ini";
    options.launcher_rom_cache_filename = "rom2.cfg";
#else
    options.builtin_game_name = "Sonic Advance 3 (USA)";
    options.builtin_rom_sha1 = "30db467effa5014806d42db57e2299398a51355b";
    options.builtin_rom_crc32 = 0x49DDA5E6u;
    options.mod_game_id = "sonic-advance-3-us";
    options.launcher_game_config = "game3-usa.toml";
    options.launcher_save_path = "saves/sonic_advance_3_usa.sav";
    options.launcher_config_filename = "config3.ini";
    options.launcher_rom_cache_filename = "rom3.cfg";
#endif
    options.launcher_region = "USA";
    options.mod_owns_adaptive_view = true;
    options.resize_driven_view = true;
    options.max_view_width = advance::kMaxViewWidth;
    options.max_resize_view_width = advance::kMaxViewWidth;
    options.extended_view_init = advance::install_view;
    options.extended_view_frame = advance::update_view;
    options.launcher_expose_widescreen = false;
    options.launcher_expose_adaptive_view = false;
    options.launcher_expose_sharp_filter = true;
    options.launcher_default_sharp_filter = true;
    options.launcher_expose_affine_filter = true;
    options.launcher_default_affine_filter = true;
    std::vector<std::string> arguments(argv, argv + argc);
    game_config_arguments(arguments, options.launcher_game_config);
    if (gbarecomp_launcher_preboot(arguments, options))
        return 0;
    std::vector<char *> raw;
    for (auto &argument : arguments)
        raw.push_back(argument.data());
    return gbarecomp::run_game(static_cast<int>(raw.size()), raw.data(), options);
}
