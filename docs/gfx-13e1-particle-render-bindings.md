# GFX 13e.1 — particle render bindings

Route sprite and volume particle bindings in `pointgr.cpp`, streak
bindings in `streakRender.cpp`, and segmented trail bindings in
`seglinerenderer.cpp` through Renderer. The existing DX8 adapter
forwards each request with the original arguments. Both sorted and
immediate submissions keep the same buffer contents and draw order.

The commit uses the binding API already in fork main at `b3541b66e`.
It can be integrated or reverted independently of the mesh, shadow,
terrain and shoreline branches. Terrain-conforming particles already
submit their geometry and bindings through Renderer.

The remaining dependencies include the legacy dynamic buffer storage
and write locks, FVF declarations, color conversion helpers in
DX8Wrapper, and sorting submission. This change preserves all of them.

## Checks

Static validation compares all 20 original binding calls against the
Renderer callers and verifies the adapter signatures and forwards.
The Win32 Release build at `9e99b2a19` built both games and both
World Builders. Both test executables passed 294 tests. The owner
confirmed the particle and trail gameplay check in Contra Invasion 2023
Online RC on the cumulative DX8 test build with executable SHA-256
`355EE46869FF5AA66871DBF2BCAD4E180E6373D30CB28E57C29BC1898FA48B85`.
Editor coverage consists of the two builds.

Use the same battle or replay for the before and after comparison. In
Contra Invasion 2023 Online RC, order «Пегас» from «Аэродром» as
«США - Кибернетические Системы». Check its wingtip trails during flight
and the brief flash at the impact of its ground attack. The mod defines
these as the `JetContrail` streak and `BombTruckDefaultLenzFlare`
volume particle in `WeaponFX_TomahawkMissileDetonation`.

Watch smoke and explosions overlap and pass behind units. Check
textures, opacity and draw order while moving the camera. For the
segmented-line path, compare a scene with an existing segmented trail.
Editor runtime coverage belongs to the separate 13e.1 editor checks.
