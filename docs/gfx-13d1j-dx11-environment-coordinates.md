# GFX 13d.1j — DX11 camera normals and environment reflection

The vertex shader accepts the transformed normal or reflection vector as
a coordinate source for either texture stage. Use the vertex path with a
NORMAL input and provide the normal matrix and normalization state. The
reflection path uses the eye-to-vertex direction for a local viewer and
the camera's forward direction for the distant viewer. The existing
material mapper supplies the matrix rows that convert the result to UVs.

The standalone Win32 probe reads back the same camera-normal and reflection
fixture as Direct3D 8. It covers local and distant viewers, a non-unit input
normal normalized by the shader, and control pixels outside the triangle.
Run it on hardware and WARP as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md).
The fixture covers generated UVs for 2D lookup. It does not exercise cube
texture sampling or the WW3D material loader. Revert this change to restore
the previous mesh UV and camera-position sources.
