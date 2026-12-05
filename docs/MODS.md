# Mods

Open **Mods** in the recomp-ui launcher. Under **Display**, **Adaptive
Widescreen (Experimental)** is enabled by default with **Aspect ratio → Fit
to screen**. The view follows window and fullscreen aspect changes. You can also
choose a fixed widescreen preset. Native terrain and entity bounds widen with
the view, and the HUD remains anchored. Menus and unsupported modes can stay
native. Detailed behavior and remaining human QA limits: [adaptive view](ADAPTIVE_VIEW.md).

The shipped catalog contains this title's enhancement only. Your selections
persist in the writable mods state. Disable the feature to return to the
original view. This is an elective enhancement; no setting is needed to enable
the underlying native CPU correctness fixes.

Adaptive Widescreen includes a fixed 208-pixel height: normally 12 extra
pixels above and 36 below. Stage edges adjust the framing automatically.
This applies to Fit and every fixed preset, without another setting.
