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
Build and game validation are pending owner authorization.

Use the same battle or replay before and after the change. Watch smoke
and explosions overlap and pass behind units. Check particle texture,
opacity and draw order with the camera moving. Inspect a colored
particle streak and a segmented trail, including their appearance
against both light and dark terrain. Where available, include an effect
that uses the volume particle path. Use the World Builder particle
preview as a separate check of shared renderer paths.
