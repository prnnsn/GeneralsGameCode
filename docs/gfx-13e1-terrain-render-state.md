# GFX 13e.1 — terrain draw and sampler state boundaries

The height-map and flat terrain draw paths submit common geometry,
material, shader and texture bindings through Renderer. The legacy terrain
shaders use Renderer for their address and filtering requests. DX8
receives the original stages, values and pass order. The RGB mask goes
through the existing color-write adapter and preserves destination alpha.
Terrain atlas creation and native shader selection stay on their existing
paths.

In Contra Invasion 2023 Online RC, pan and zoom over a terrain texture
transition and inspect the edge of the fog of war. Compare the same area
with cloud shadows enabled and disabled. Check the land-water boundary
where visible because water composition uses the previous destination
alpha. This build exercises the DX8 reference path.

Revert this change and rebuild to restore direct terrain state calls.
The branch uses the preceding color-write mask adapter.

The Win32 Release branch built both games and both World Builders and
passed 294 automated tests per game. The owner confirmed the visual
test in Contra Invasion 2023 Online RC on the local game baseline with
the same terrain changes. The tested executable has SHA-256
`B71CB81ACAB294AF78448F1DB1CD223276144C4B6B1AB563BA0C047C60C1A867`.
