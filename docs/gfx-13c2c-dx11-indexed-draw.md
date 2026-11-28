# GFX 13c.2c — DX11 input layout and indexed draw smoke

Continues #125 and builds on the immutable and streaming buffers in 13c.2a/b. The DX11 layout converter accepts the checked POSITION and packed diffuse pair from #88. It uses the supplied byte offsets. The standalone shader swizzles the normalized BGRA bytes to RGBA.

The probe binds an R16_UINT index buffer and uses the checked first-index and base-vertex addresses in elements. It draws on an offscreen RGBA8 target with both immutable and streamed geometry. Each incorrect zero offset selects a degenerate triangle. The two nonzero offsets must yield the known center color while the corner remains clear. Draws must reject ranges outside the uploaded data, even if the buffer allocation is larger.

A separate test draws the original streamed geometry into the left viewport, restarts both buffers with DISCARD, and draws replacement geometry in the right viewport. There is no readback or flush between the two draws. The final readback verifies the original and replacement colors independently.

## Verify and roll back

From the repository root, use the standalone Win32 Release commands in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Run the resulting executable on hardware and with `--warp`. The target now links the Windows SDK shader compiler. Compare the pixel checks, both sets of nonzero offsets, range rejections, and the existing buffer upload results.

Revert this slice to restore the buffer-only smoke. This work leaves the shipping renderer, editor targets, assets and replay formats on their existing paths. A general vertex declaration and the game's shader migration remain later work.

## Local validation

Win32 Release at `9ccde8e6a031ed985adb32c22ecb3b5bd9d3dde2` passed on NVIDIA hardware (vendor `0x10de`, device `0x2c02`) and Microsoft WARP at feature level 11_0. Both runs checked the center and corner pixels, each zero-offset decoy, rejected draws outside the uploaded range, and the two queued draws on either side of DISCARD. The existing immutable and streaming upload cases also passed. The installed game executable kept the same SHA-256.
