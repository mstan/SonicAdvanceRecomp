# Sonic Advance Recompiled

> [!WARNING]
> **Early preview — playtesters wanted**
>
> This game boots and appears to run well, but hasn’t been fully tested from start to finish.
>
> Build from source or [join RAID](https://discord.gg/Ad9BwSzctP) to request a playtest build.

See the next stretch of Neo Green Hill before you reach it. The stage expands with your window, with rings, enemies and terrain visible beyond the original screen.

| At the shoreline | Running along the pier |
|:---:|:---:|
| ![At the shoreline](docs/screenshots/shore.png) | ![Running along the pier](docs/screenshots/pier.png) |

| Down the slope | Ultrawide view |
|:---:|:---:|
| ![Down the slope](docs/screenshots/slope.png) | ![Ultrawide view](docs/screenshots/ultrawide.png) |

## Features

| Available | Feature | What it adds |
|:---:|---|---|
| ☑ | **Adaptive widescreen** | **Fit to screen** follows the window. Choose a fixed aspect or switch the mod off for the original view. |
| ☑ | **Wider play area** | Items and enemies activate across the wider stage. Menus and transitions can keep their original framing. |
| ☑ | **Save states and rewind** | Retry a jump or return to a saved moment. |

## Getting started

Build from source with your own game image. Use Git, Python 3.11 or later, CMake, Ninja and MinGW-w64 GCC/G++ on Windows. Install SDL2 and OpenGL development libraries and use a C++20 compiler. After cloning, run **one** of the two Python commands. Use `build_europe.py` for Europe or `build_usa.py` for the US.

Clone with submodules, then replace the example paths with your own.

```sh
git clone --recurse-submodules https://github.com/mstan/SonicAdvanceRecomp.git
cd SonicAdvanceRecomp
```

For Europe, run

```sh
python build_europe.py "../europe.gba" "../gba_bios.bin"
```

For the US, run

```sh
python build_usa.py "../usa.gba" "../gba_bios.bin"
```

Open **SonicAdvanceRecomp**, select your matching ROM and BIOS, then choose **Play**.

### Which ROM?

Europe (ASOP) or USA (ASOE), revision 0, plus a 16 KiB retail GBA BIOS. Check the [supported image hashes](baserom.md).

## Controls

Use the arrow keys to move, **X / Z** for A / B, **C / V** for L / R and **Enter / Right Shift** for Start / Select. Change bindings in **Controls**. **Shift+F1–F9** saves a state and **F1–F9** loads one.

## Reporting problems

[Open an issue](https://github.com/mstan/SonicAdvanceRecomp/issues) with the commit you built, operating system, active mods and steps to reproduce the problem. Include where you were in the game, what you expected and what happened. Please leave game images and firmware out of attachments.

<details>
<summary>Build details and references</summary>

See the [Mods guide](docs/MODS.md), [adaptive view notes](docs/ADAPTIVE_VIEW.md) and [cover art credits](recomp/launcher/README.md).

</details>

## License

The [PolyForm Noncommercial License](LICENSE) covers this project’s code. [Additional permissions](PERMISSIONS.md) allow voluntary donations, sponsorships and advertising. Payment must never buy access to the software, games, updates, features, content or early access.

Third-party components retain their own licenses. Game images and game data belong to their respective rights holders and are excluded from the source distribution. This unofficial project is independent of SEGA and Sonic Team.

---

<p align="center">
  <sub><b>R.A.I.D. — Retro AI Development</b> · a Discord for AI-assisted retro reverse-engineering, decomp &amp; recomp</sub>
</p>

<p align="center">
  <a href="https://discord.gg/Ad9BwSzctP"><img src=".github/raid-discord.png" alt="Join the Retro AI Development (R.A.I.D.) Discord" width="200"></a>
</p>
