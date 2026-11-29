# GFX 13d.1b — DX11 primary texture stage

This slice adds `TEXCOORD0` to the position and diffuse layout and translates three primary DX8 shader paths from `ShaderClass::Apply`: select diffuse with texturing disabled, select texture for decals, and modulate the texture by vertex diffuse. The normal alpha-test path uses the existing greater-or-equal threshold of 0x60. The inverse-source-alpha branch, secondary stages, and sampler policy stay outside this slice.

The Win32 standalone probe samples a BGRA texture with a point sampler. The offscreen comparison verifies distinct texels, color and alpha modulation, and alpha 0x5f versus 0x60. Run on hardware and WARP using [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Revert this commit to restore the transform and diffuse-only probe.

Win32 Release at `e3688041bcee0cc903ee9c7408401a5047f9aca5` passed on NVIDIA hardware and Microsoft WARP at feature level 11_0. Both devices passed the texel, modulation, and threshold comparisons, the transform cases, and the cumulative resource probe. The scope is isolated shader execution. In-game and editor rendering comparisons remain pending.
