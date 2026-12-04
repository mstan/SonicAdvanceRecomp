cmake_minimum_required(VERSION 3.20)
project(SonicAdvanceRecomp VERSION 0.1.0 LANGUAGES C CXX)
set(GBARECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/gbarecomp" CACHE PATH "Shared engine")
include("${GBARECOMP_ROOT}/cmake/GbaGame.cmake")

option(SA1_USA_ROM "Select Sonic Advance (USA) instead of Europe" OFF)
if(ANDROID)
    set(_netplay_default OFF)
else()
    set(_netplay_default ON)
endif()
option(GBARECOMP_NETPLAY "Build the existing link-cable feature" ${_netplay_default})
if(GBARECOMP_NETPLAY)
    set(_netplay NETPLAY)
endif()
if(SA1_USA_ROM)
    set(_config game-usa.toml)
    set(_identity DEFINITIONS SA1_USA_ROM=1)
else()
    set(_config game.toml)
    set(_generation CONFIG_OVERLAYS symbols/ASOP_symbols.toml
        SYMBOLS symbols/imported_symbols.tsv DATA_SYMBOLS symbols/imported_data_symbols.tsv)
endif()
gbarecomp_add_game(SonicAdvanceRecomp ${_netplay}
    CONFIG ${_config} ${_generation} ${_identity}
    DEBUG_PORT 19895 WINDOW_TITLE "SonicAdvanceRecomp" STACK 16777216
    BOXART recomp/launcher/boxart.tga
    SOURCES src/main.cpp src/sa1_extended_view.cpp)
if(GBARECOMP_NETPLAY AND NOT ANDROID)
    gbarecomp_target_netplay_view_probe(SonicAdvanceRecomp tests/netplay_view_probe.cpp)
endif()
