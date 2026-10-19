#pragma once
#include <filesystem>
#include <string>
#include <vector>

// The runtime is a shared library; the executable's compile definitions do
// not change its default game.toml. Select the variant before boot, preserving
// an explicitly supplied config and locating packaged/development configs.
inline void game_config_arguments(std::vector<std::string>& args, const char* filename) {
    for (const auto& arg : args) {
        if (arg == "--config" || arg.rfind("--config=", 0) == 0 ||
            (arg.size() >= 5 && arg.substr(arg.size() - 5) == ".toml"))
            return;
    }
    const auto executable = std::filesystem::absolute(args.front()).parent_path();
    const std::filesystem::path candidates[] = {filename, executable / filename,
                                               executable.parent_path() / filename};
    for (const auto& path : candidates) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) {
            args.push_back("--config");
            args.push_back(std::filesystem::absolute(path).string());
            return;
        }
    }
}
