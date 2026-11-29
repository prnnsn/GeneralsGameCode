# GFX 13d.1j — environment texture coordinate state through Renderer

The basic classic and reflection environment mappers submit their
camera-space source and matrix through Renderer. The DX8 adapter applies
the same texture matrix, coordinate source and two-component transform in
the original order. The environment map and asset format remain unchanged.

In Contra Invasion 2023 Online RC, start a non-snow match as the Air Force
faction. The `TOWER` mesh in the Command Center's `ABBtCmdAfg.w3d`
uses the reflection mapper. Pan and zoom with the tower in view. Check
that its mapped surface still renders and that the reflection follows the
view without flicker or bleeding into the other building surfaces.

Revert this slice and rebuild to restore the direct DX8 calls.
