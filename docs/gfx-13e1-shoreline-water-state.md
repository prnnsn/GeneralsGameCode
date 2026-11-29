# GFX 13e.1 — shoreline and flat water states

The shoreline passes for the game and editor bind their buffers through
Renderer and use it for alpha-only drawing and restoring RGB writes.
The flat water pass uses Renderer for the buffer bindings and blend
factors. The DX8 adapter retains the original order and values for both
additive and ordinary water. The capped 256-texel ARGB lookup is shared
with the standalone graphics fixture.

In Contra Invasion 2023 Online RC, use an existing map with a shallow
shore and the Smooth Water option. Compare the same bank with the option
enabled and disabled. Check that the alpha transition stays attached to
the shoreline while moving the camera. Revert this slice and rebuild
to restore the direct DX8 calls and the original lookup generator.
