# GFX 13e.1 — DX11 terrain texture passes

These shaders model the four flat terrain pixel programs from the installed
Zero Hour assets. They multiply vertex diffuse by the tile texture and,
where used, shroud and one or two noise textures. Camera-to-texture transforms
generate the noise UVs at stages 2 and 3. The existing RGB write mask keeps
destination alpha available to later passes.

The Win32 probe compares pixels against a DX8 reference that executes the
original four pixel programs from the installed archive. It tests distinct
texels per stage and checks destination alpha. The comparison allows a
one-level UNORM difference for sequential color multiplication. The
fixture covers these shader inputs and output, independent of live terrain
buffers, the material manager and the water composite.

Build and run hardware and WARP as in
[13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Revert this slice to
remove the terrain shader variants and fixture.
