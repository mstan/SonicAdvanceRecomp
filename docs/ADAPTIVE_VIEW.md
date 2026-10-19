# Sonic Advance adaptive view

The game-owned mod appears in recomp-ui's Mods tab. Enable Adaptive Widescreen
and choose **Fit to screen**. Fit follows the drawable aspect ratio, from the
expanded 208-pixel height up to 1165 pixels wide. Fixed 16:9, 21:9, 32:9 and 50:9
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

Sonic Advance 1 anchors the expanded view inside the authored stage boundaries,
moving the original screen's position smoothly near either edge. Terrain,
sprites, rings and the HUD share that origin. Wrapped background scenery keeps
its centered sampling origin and native raster scroll, so it does not drift
while the terrain anchor settles at stage start. The Moon keeps its looping view;
stages narrower than the selected view retain the native fallback. Both the
ordinary and magnetic ring loops scan every region intersecting the view.

All three USA configurations use general recompiler discovery, without
transplanting Europe function seeds. The BIOS is recompiled and dispatched.
ROMs and BIOS images are private inputs and are never packaged.

Widescreen always uses a 208-pixel logical height. The original 160-pixel
view gains 12 pixels above and 36 below, revealing more of upcoming drops.
Near the top or bottom of a stage, that extra space shifts inside the authored
map. Fit recalculates width from the window aspect at this height; fixed
presets keep their selected aspect. The HUD stays attached to the visible
edges, and attributed sprites and rings render in the added rows. Wrapped
background scenery extends its edge sampling vertically. There is no separate
vertical setting. Disabling Adaptive Widescreen restores the original view.

## Validation scope

The owner requested surface QA and deferred deeper gameplay QA to humans.
Automated checks cover strict native execution, gameplay image loading,
adaptive window changes and retained rendered frames. Completed stage/boss
coverage evidence is retained separately; it does not imply every mechanic,
alternate route, special stage or exit has passed.

Entity activation and removal follow the adaptive horizontal view. The original
manager scans a rectangle extending 128 pixels past each native edge, then
scans newly exposed strips as the camera moves. The adapter widens both the
rectangle/strips and the compiled object removal checks by the current left
and right margins. A resize or rewind requests the manager's native full scan,
including when the camera is stationary. Native map initialization markers,
item collection and enemy defeat remain intact.

The exact ROM operands are listed in `src/entity_view_sites.inc`, together with
their original opcodes. Some bounds use a doubled immediate; their preload
buffer rounds outward by at most one pixel at odd widths. The native entity
manager retains its 128-pixel vertical preload apron, which covers the added
rows. Drawing and ring-region bounds include the new vertical margins; SA3's
shared platform bounds are guarded separately. An unused SA2 particle API with
no callers is excluded; no discovery seeds are added for the mod.

Build the portable guard/rescan tests with `cmake -S tests -B build-entity-tests`,
then build that directory and run CTest there. `tools/verify_entity_view.py`
checks a private matching ROM against every listed opcode and hook declaration,
and executes representative original Thumb bounds using the compiled test
probe's actual override values. Those development checks require Unicorn;
the production game has no such dependency. Live task/visibility checks and
their exact build hashes are retained with the private validation evidence.

Broad gameplay QA at extreme aspects remains human-deferred. These bounds do
not promise that every scripted encounter, boss arena or timed object behaves
ideally when visible earlier than on the original screen.

The fixed vertical framing is checked by the portable `sonic_view` test.
`tools/verify_vertical_view.py --rom <private-ROM>` verifies its exact drawing
operands; add `--usa` for Sonic Advance 1 USA. These checks extend the focused
window, margin-content and HUD checks, while broader gameplay QA remains
human-deferred.
