# Sonic Advance family adaptive view

Each title builds a separate executable. `SONIC_ADVANCE_TITLE` defaults to 1;
`SA1_USA_ROM` defaults to OFF, preserving the existing Europe build and renderer.

| Build | ROM code | Revision | SHA-1 |
|---|---|---|---|
| Sonic Advance Europe | ASOP | 0 | `eb00f101af23d728075ac2117e27ecd8a4b4c3e9` |
| Sonic Advance USA | ASOE | 0 | `d842afa7dd1e84de08addb94a51506f1bcafd551` |
| Sonic Advance 2 USA | A2NE | 0 | `7bcd6a07af7c894746fa28073fe0c0e34408022d` |
| Sonic Advance 3 USA | B3SE | 0 | `30db467effa5014806d42db57e2299398a51355b` |

The game-owned mod appears in recomp-ui's Mods tab. Enable Adaptive Widescreen
and choose **Fit to screen**. Fit follows the drawable aspect ratio, from the
native 240x160 view up to 896 pixels wide. Fixed 16:9, 21:9, 32:9 and 50:9
choices remain available. Menus, transitions and unsupported video modes use
the native view.

Sonic Advance 1 retains its existing renderer, including streamed metatiles,
panoramas, rings, sprite attribution and HUD handling. USA has separately
bound HUD addresses and its own ROM identity; the Europe symbol overlay and
RAM function aliases are confined to the Europe build.

Sonic Advance 2/3 decode their actual 16-bit level metatile maps. Before
extending a terrain layer, the adapter compares it with the game's streamed
VRAM window. A mismatch returns to the native view. OAM allocation hooks
observe the native sprite anchor and hardware order, preserving positions
beyond the hardware's 9-bit X coordinate. HUD attribution uses actual USA
call sites. Ring loops and sprite clipping expand with the selected margins.
No generated code is edited to implement the renderer.

All three USA configurations use general recompiler discovery, without
transplanting Europe function seeds. The BIOS is recompiled and dispatched.
ROMs and BIOS images are private inputs and are never packaged.

## Validation scope

The owner requested surface QA and deferred deeper gameplay QA to humans.
Automated checks cover strict native execution, gameplay image loading,
adaptive window changes and retained rendered frames. Completed stage/boss
coverage evidence is retained separately; it does not imply every mechanic,
alternate route, special stage or exit has passed.

Entity activation/destruction still needs human review at very wide aspects.
In particular, Sonic Advance 1's pre-existing native entity activation window
extends 128 pixels beyond the original screen; widening that window remains
tracked separately. Terrain and ring extension can reach farther.
