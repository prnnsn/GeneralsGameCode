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

## Integration and validation

This branch follows the terrain branch at `378128d86` and uses the
color-write adapter from `79a932773`. The shoreline and flat-water code
change is `3efe53315`. Revert the shoreline change before reverting the
color-write adapter.

The reference branch built both games and both World Builders in Win32
Release. Both test executables passed 294 tests. The owner confirmed the
shoreline test in Contra Invasion 2023 Online RC on the cumulative DX8
game build, with executable SHA-256
`EF4F37C06082123B2FF8240575E43B265A4624AC1BA75A212AD0DC2AE965111D`.
The standalone DX11 ramp and blend fixture at `15842145c` passed on
hardware and WARP. It checks destination alpha, ordinary blending, and
additive blending. The World Builder check covered compilation.

Direct DX8 dependencies remain in shoreline texture allocation and
mapping, terrain and water shader selection, and flat-water cull-state
capture and restore. Other water passes retain their original DX8 paths.
