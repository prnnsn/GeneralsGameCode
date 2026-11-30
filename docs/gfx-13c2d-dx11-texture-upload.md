# GFX 13c.2d — DX11 immutable 2D texture upload

First 2D upload slice under #125. The adapter reuses the checked mip and row-span rules from `RenderTexture`. It maps legacy A8R8G8B8 to native B8G8R8A8_UNORM, preserving the bytes and alpha. It validates every supplied mip before calling the driver and replaces the caller's texture only after successful allocation. Source rows may be padded, and the last row needs only its pixel bytes.

The adapter lives in `DX11Texture2D` after the [dynamic texture follow-up](gfx-13c2e-dx11-dynamic-texture.md).

`SurfaceFormat.h` holds the existing format enums, alpha query and uncompressed byte-size table without DX8 header dependencies. The original `Get_Bytes_Per_Pixel` entry point and its invalid-format assertion remain available.

## Verify and roll back

Build the standalone Win32 Release target using [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Run on hardware and with `--warp`. The probe compares active bytes in a 7×3 single-level texture and all four levels of a 13×9 non-power-of-two texture. It checks the native texture and shader-resource view descriptions, including the complete mip range. Rejected uploads cover invalid dimensions, format, mip count, pitch, source span and missing data. The previous texture must survive each rejection.

Build both games and both World Builders and run their GoogleTest suites to verify the shared format refactor. Revert this slice to restore the previous format declarations and the buffer-only standalone target. Dynamic textures, DDS compression, game shader sampling, render targets, and device recovery remain separate work.

## Local validation

The standalone Win32 Release executable built at `59de06e818595e16701213a56e0e2520cd5d2436` passed on NVIDIA hardware (vendor `0x10de`, device `0x2c02`) and Microsoft WARP at feature level 11_0. Each run verified 676 active bytes over the single texture and the four mip levels, accepted different GPU readback pitches, and rejected all nine invalid requests while preserving the old texture. The existing buffer and indexed draw cases also passed.

The shared game and editor build at `60cc3dcafef78cc6f1922bd83bee6ec2a0582c42` adds an explicit include for the legacy pixel-size API used by its regression test. Both games and both World Builders built in Win32 Release, and both GoogleTest suites passed all 294 tests. The standalone source and installed mod executable stayed identical through that verification.
