# GFX 13d.1c — DX11 primary and detail texture stages

Translates the non-bump primary and detail color operations in `ShaderClass::Apply`. A second checked Float2 UV supplies the detail stage. Color and alpha can independently retain the preceding result, and the final alpha test covers the normal and inverse-source-alpha thresholds. Native capability fallback, bump mapping, texture coordinate transforms, and the Voodoo-specific third-stage path remain outside these variants.

Build and run the standalone Win32 Release probe from [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). It executes 19 combinations and checks two texels and clear pixels for each. The primary and detail UVs select different columns. The checks are exact for texture selection and discarded pixels. Arithmetic comparisons allow one UNORM step, after the initial NVIDIA and WARP runs differed by one green value for a current-alpha blend. Back out both commits for this slice to restore the primary-only probe.
