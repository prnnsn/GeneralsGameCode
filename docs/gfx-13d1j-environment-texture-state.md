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

The Win32 Release branch based on fork main `b3541b66e` built both games
and both World Builders and passed 294 automated tests per game. The owner
confirmed the gameplay check on the local Contra Invasion 2023 Online RC
baseline with the same mapper change. The tested executable has SHA-256
`876DC0217EC6208103A1DFF226766F7577E59043E91F5C1850A6A23802C65B28`.
