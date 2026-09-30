# Sonic Advance Recomp

> **Experimental preview.** A static recompilation of **Sonic Advance** built
> on [gbarecomp](https://github.com/mstan/gbarecomp).

Static recompilation of **Sonic Advance (Europe)** for Windows, with an
optional Adaptive Widescreen mod that fits the view to the window — up to about
50:9 — instead of stretching the original 240×160 image.

The game ROM and Nintendo GBA BIOS are **not included**. You must provide your
own legally obtained dumps. Only the Europe (En,Ja,Fr,De,Es) ROM is supported;
see [`baserom.md`](baserom.md).

## Controls

| GBA control | Keyboard |
|---|---|
| D-Pad | Arrow keys |
| A / B | X / Z |
| Start | Enter |
| Select | Right Shift |
| L / R | C / V |

Use **Shift+F1-F9** to save a state and **F1-F9** to load one.

## Building from source

Windows development requires CMake, Ninja, MSYS2 MinGW64, and SDL2:

```powershell
git clone --recurse-submodules https://github.com/mstan/SonicAdvanceRecomp.git
cd SonicAdvanceRecomp

cmake -S gbarecomp -B gbarecomp/build -G Ninja
cmake --build gbarecomp/build --target gba_recompile
powershell -File tools/regen.ps1
cmake -S . -B build -G Ninja
cmake --build build --target SonicAdvanceRecomp
```

### Decomp symbols and static coverage

Function seeds, names, the code/data split and the IWRAM code copies come from
the [SAT-R](https://github.com/SAT-R/sa2) Sonic Advance decompilation, pinned
as the `third_party/sa2` submodule (its `sa1` target). The tracked files under
[`symbols/`](symbols/) are already imported and `tools/regen.ps1` layers them
automatically. Because the decomp enumerates every function, static coverage
comes from it directly rather than from runtime dispatch-miss manifests.

To re-import after bumping the submodule, run `tools/decomp/import-symbols.sh`
under WSL. It builds `sa1` at the pinned revision and refuses to import unless
the build reproduces this project's ROM SHA-1 exactly.

The decomp is used only as a source of facts (names, addresses, sizes, layout
formats). None of its source or data enters this repository or the build.

## License

PolyForm Noncommercial 1.0.0 — see [`LICENSE`](LICENSE). Third-party
components retain their own licenses.

## Legal

This is an unofficial, non-commercial preservation and research project. It
is not affiliated with or endorsed by SEGA or Sonic Team. Sonic the Hedgehog
and related names, characters, artwork, and game data are trademarks or
copyrights of their respective owners.
