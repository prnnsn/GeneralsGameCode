# GFX 13e.1 — DX11 shoreline alpha and water composition

The fixture renders the shoreline lookup into destination alpha while
leaving RGB unchanged. A second draw uses destination alpha for the
water source factor. It verifies both inverse-destination-alpha and
additive destination factors while retaining the alpha channel.

The lookup texels use the same capped ARGB ramp as the game. The Win32
probe checks a point-sampled shallow pixel, a pixel above the opacity
cap and an untouched pixel. Alpha is compared exactly, with one UNORM
level of tolerance for the blended RGB. This exercises the DX11 state
and resource contract without the game's water shader or map geometry.

Run on hardware and WARP as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md).
Revert this slice to remove the fixture.
