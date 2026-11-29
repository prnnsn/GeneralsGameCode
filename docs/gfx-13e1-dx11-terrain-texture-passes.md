# GFX 13e.1 — DX11 terrain texture passes

These shaders model the four flat terrain pixel programs from the installed
Zero Hour assets. They multiply vertex diffuse by the tile texture and,
where used, shroud and one or two noise textures. The tile uses the mesh UV.
Camera-to-texture transforms generate the shroud and noise UVs. The existing RGB write mask keeps
destination alpha available to later passes.

The Win32 probe compares pixels against a DX8 reference that executes the
original four pixel programs from the installed archive. It tests distinct
texels per stage and checks destination alpha exactly. The RGB comparison
allows a one-level UNORM difference for sequential multiplication.
Expected colors use DX8 hardware vertex processing. On this machine the
DX8 software vertex processing path selected different texels for the
second generated noise map. The
fixture covers these shader inputs and output, independent of live terrain
buffers, the material manager and the water composite.

Build and run hardware and WARP as in
[13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Revert this slice to
remove the terrain shader variants and fixture.
