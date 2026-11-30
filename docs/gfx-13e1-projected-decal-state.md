# GFX 13e.1 — projected terrain decals

Both games route material, texture, shader and cached state application
for projected terrain decals through Renderer. The existing adapter
preserves the multiplicative, alpha and additive shader presets and
their order. The DX8 buffers, native indexed submission and scoped
depth bias remain in place. Revert `bbaabcc45` and rebuild to restore
the direct callers.

The Win32 Release reference build at `6a6b9e620` built both games and
both World Builders, with 294 passing automated tests per game. The
owner confirmed the projected terrain decal check in Contra Invasion
2023 Online RC, using unit shadows and Spy Satellite on sloped terrain.
The tested cumulative DX8 executable has SHA-256
`CEC77289B919842161399AC30228CC3B423503BF6F87186CF5650A401E546E75`.
The separate mesh decal commit in that build has compile and static
coverage. Runtime mesh decal coverage remains open.
