# Sonic Advance Recompiled

A standalone native PC recompilation of **Sonic Advance**, built with
[gbarecomp](https://github.com/mstan/gbarecomp) and
[recomp-ui](https://github.com/mstan/recomp-ui). Adaptive widescreen reveals
real stage content at the original pixel scale and follows your window with
**Fit to screen**. Enemies and items activate throughout the expanded view.

**Status: functioning WIP.** This is suitable for continued playtesting;
comprehensive gameplay QA is still outstanding.

![Sonic Advance running in adaptive widescreen](docs/screenshots/widescreen.png)

![Sonic Advance items and terrain in the widescreen margins](docs/screenshots/widescreen-items.png)

These are actual captures of this recompilation. This repository builds only
Sonic Advance. The other games have their own private repositories:
[Sonic Advance](https://github.com/mstan/SonicAdvanceRecomp),
[Sonic Advance 2](https://github.com/mstan/SonicAdvance2Recomp), and
[Sonic Advance 3](https://github.com/mstan/SonicAdvance3Recomp).

## Getting started

1. Extract the Windows ZIP, or make the Linux AppImage executable and open it.
2. Select your own matching Sonic Advance ROM and retail GBA BIOS in recomp-ui.
   See [supported ROMs and BIOS](baserom.md) for exact hashes.
3. **Mods > Display > Adaptive Widescreen** is enabled by default with
   **Aspect ratio > Fit to screen**. Fixed widescreen presets are also available.
4. Configure your controller or keyboard in **Controls**, then choose **Play**.

Each download includes this game's cover art, the shared recomp-ui launcher,
and its own Mods catalog. ROMs, BIOS images and saves are never included.
The enhancement is optional; turn it off in **Mods** for the original view.

See the [Mods guide](docs/MODS.md) for the launcher controls.

## Features

| Feature | Behavior |
|---|---|
| Adaptive widescreen | Fits window/fullscreen changes, 208 logical pixels tall, up to 1165 pixels wide |
| Native margin content | Stage terrain, sprites, rings and HUD placement follow the expanded view |
| Entity lifecycle | Native spawn strips, removal bounds and resize/rewind rescans follow the view |
| recomp-ui | ROM/BIOS verification, own cover art, Mods, display and control settings |
| Save states and rewind | Shared rb-engine integration; cartridge saves stay title-specific |
| Native execution | Statically recompiled game and real BIOS; focused tests report zero interpreter misses |

Menus, transitions and unsupported video modes can retain the original view.
See [adaptive view details and QA limits](docs/ADAPTIVE_VIEW.md). Focused native
coverage and margin checks have passed; wider gameplay QA is deferred to humans.

## Validation and remaining work

Windows and Linux builds, strict native boots with the real recompiled BIOS,
adaptive aspect changes and focused margin checks have passed. Sonic Advance's
stage-edge anchoring and ordinary rings have also received owner playtesting.
The latest stage-start background regression was replayed on USA; a fresh
Europe visual pass remains outstanding.

Still unvalidated or incomplete:

- Full playthroughs with every character, alternate route and exit. Stage-entry
  and cheat/warp coverage establish native execution, rather than complete
  validation of collision, checkpoints, death/retry, bosses or progression.
- Complete special/bonus-stage, scripted encounter, transition and extreme-aspect
  presentation checks. Menus and unsupported modes can retain the native view;
  views wider than an authored stage use the native fallback. The Moon retains
  its looping presentation.
- End-to-end save-state/rewind and netplay testing across every stage and aspect,
  and broad controller, Linux distribution and graphics-driver testing.

Only the Europe and USA ROMs listed in [baserom.md](baserom.md) are supported.
Further widescreen edge cases may remain; see [adaptive view details](docs/ADAPTIVE_VIEW.md).

## Controls

| GBA control | Keyboard |
|---|---|
| D-Pad | Arrow keys |
| A / B | X / Z |
| Start / Select | Enter / Right Shift |
| L / R | C / V |

Use **Shift+F1-F9** to save a state and **F1-F9** to load one.
Controls and hotkeys can be remapped in recomp-ui.

## Building from source

Initialize the pinned engine, front end and their nested dependencies:

```sh
git clone --recurse-submodules https://github.com/mstan/SonicAdvanceRecomp.git
cd SonicAdvanceRecomp
```

Use Python 3.11+, CMake, Ninja, a C++20 compiler and SDL2/OpenGL development
libraries. Windows builds use the MSYS2 MinGW64 toolchain. The engine's shared
entry point validates the original inputs and pins, then generates guest code
inside the build tree and builds the title:

```sh
python gbarecomp/tools/consumer_build.py --project-root . --rom <original.gba> --bios <gba_bios.bin> --build-dir build --profile quick --jobs 2
```

Supply the supported original ROM listed in `baserom.md` or the title config.
The original file remains unchanged. The engine selects its native execution
and rendering paths by default; LLE is a separate named engine build.

To create a distributable from the default branch, use the shared release
build and packager:

```sh
python gbarecomp/tools/consumer_build.py --project-root . --rom <original.gba> --bios <gba_bios.bin> --build-dir build-release --profile release --package --jobs 2
```

Packaging checks the release profile and stages the shared runtime, front end,
licenses and title-owned data described by `release.json`. Original inputs,
ROM-derived source, saves, caches and local paths stay out of the package.

## Credits and license

For this project's code covered by the [PolyForm Noncommercial License](LICENSE),
[PERMISSIONS.md](PERMISSIONS.md) grants standing permission for voluntary
donations, sponsorships, and advertising revenue, including support for broader
development initiatives. Payment must not buy access to the software, games
built with it, or their updates, features, or game content, including early access.

Matthew Stanley has authority from the relevant copyright holders to grant
these permissions for the project's PolyForm-covered code. Third-party
components and code explicitly licensed under other terms retain those terms.

Split from [the original family implementation](https://github.com/mstan/SonicAdvanceRecomp/commit/7e71df90e995f2bcb0eda2815983c043f0d5a251),
retaining its Git history and reviewed renderer/entity code. ROM/decomp resources
provide address and layout facts; native game behavior comes from the user's ROM.
[Cover art source](recomp/launcher/README.md).

PolyForm Noncommercial 1.0.0; see [LICENSE](LICENSE). Third-party components
retain their own licenses. This unofficial project is not affiliated with SEGA
or Sonic Team. Game names, characters and artwork belong to their owners.
