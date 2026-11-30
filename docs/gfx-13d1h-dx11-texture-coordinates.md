# GFX 13d.1h — DX11 texture coordinate selection and affine transforms

Each of the two texture stages can select a mesh UV set and apply a
two-output affine transform before interpolation. The vertex shader
consumes the first two rows of the WW3D matrix with legacy 2D UV input
`(u, v, 1, 0)`. Disabled mapping passes through the selected coordinates.
This covers the passthrough and affine mapper contract. Camera-space
generation and projected texture mapping require separate fixtures.

Run the standalone probe on hardware and WARP as in
[13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Distinct texels expose swapped
primary and detail UV sources. A second draw checks independent scale,
translation and reflection. Revert this slice to use the original UV0
and UV1 bindings directly.
