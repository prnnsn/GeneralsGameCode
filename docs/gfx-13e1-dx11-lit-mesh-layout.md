# GFX 13e.1 — DX11 lit mesh with one UV set

The fixed-function DX11 path accepts the XYZ, NORMAL and UV0 layout used
by a rigid WW3D mesh with one texture coordinate set and no vertex color.
The shader takes diffuse color and opacity from the material and makes
UV0 available to either texture stage. The checked input layout rejects
attributes that do not match the vertex variant.

The standalone Win32 probe uploads packed vertices and 16-bit indices,
draws the triangle with one directional light and a point-sampled texture,
and checks shader output and material alpha by reading back the pixels.
Run on hardware and WARP as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md).
Revert the slice to remove the layout and shader variant.
