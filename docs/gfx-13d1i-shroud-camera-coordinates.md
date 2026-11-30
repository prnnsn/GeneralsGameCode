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

The Win32 Release branch based on fork main `b3541b66e` built both games
and both World Builders and passed 294 automated tests per game. The owner
confirmed the gameplay check on the local Contra Invasion 2023 Online RC
baseline with the same shroud routing change. The tested executable has
SHA-256 `F4A399661609BFDC833198D86E5A6B4AF68C607C38ACA59729A16AC97FA07597`.
