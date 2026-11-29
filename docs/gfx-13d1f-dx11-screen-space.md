# GFX 13d.1f — DX11 pretransformed diffuse vertices

The XYZRHW and packed diffuse vertex path serves the screen-space format used
in the Zero Hour stencil shadow and occlusion composites. The shader restores
clip coordinates using reciprocal W and the bound viewport. It compensates
for the half-pixel difference between legacy screen coordinates and DX11,
retains packed diffuse color, and preserves post-viewport depth. The expected
input is positive, finite RHW with a matching viewport. Textured or
specular-fog transformed vertices require their own fixtures.

Run the standalone probe on hardware and WARP as in
[13c.2a](gfx-13c2a-dx11-immutable-buffers.md). It tests pixel coverage on either
side of fractional edges, an offset viewport, a restricted depth range and
a depth reject. Revert the slice to retain only object-space DX11 vertices.
