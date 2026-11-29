# GFX 13d.1i — camera-space texture source for terrain shroud

Both terrain shroud shaders select two camera-space texture coordinates
through Renderer. The DX8 adapter issues the existing cached coordinate
source and transform-count writes at the same point in each pass. The
view-to-shroud matrix calculation, texture bindings and depth state stay
with the shaders.

In Contra Invasion 2023 Online RC, start a skirmish with shroud enabled and
scout across the boundary of unexplored terrain. Pan and zoom the camera
while the boundary is visible. Check that dark and explored terrain regions
remain aligned with the same map positions. Move the scout away and check
the normal fog transition. Revert the commit and rebuild to restore the
direct DX8 calls.
