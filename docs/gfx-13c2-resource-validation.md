# GFX 13c.2 resource validation

Fork baseline `b3541b66e183c52e8fb082f993f02b1006db1865`. The standalone Win32 Release tests passed on NVIDIA hardware and Microsoft WARP at feature level 11_0 after each slice and again after the sRGB asset follow-up. The installed mod executable kept its SHA-256 throughout.

| Slice | Tested commit | Verification |
| --- | --- | --- |
| [13c.2a](gfx-13c2a-dx11-immutable-buffers.md) | `b5b658bb3` | Immutable vertex and UInt16 index buffer upload and exact readback. |
| [13c.2b](gfx-13c2b-dx11-streaming-buffers.md) | `a27a9ae79` | Streaming append, capacity checks and restart for both buffer types. |
| [13c.2c](gfx-13c2c-dx11-indexed-draw.md) | `9ccde8e6a` | Indexed draw, nonzero offsets, input layout and queued draws across DISCARD. |
| [13c.2d](gfx-13c2d-dx11-texture-upload.md) | `59de06e81` | Immutable BGRA and NPOT mip upload and readback. Both titles and both World Builders also built after the shared format extraction at `60cc3dcaf`, with 294 passing tests per title. |
| [13c.2e](gfx-13c2e-dx11-dynamic-texture.md) | `91c0cf991` | Full dynamic texture updates and two independent queued readbacks. |
| [13c.2f](gfx-13c2f-dx11-texture-region.md) | `b685be563` | Rectangular updates on two mips preserved surrounding texels and the other mips. |
| 13c.2g | `d5627c87a` | DXT1–5 payloads and five byte-compatible legacy formats. Short and oversized payloads kept the existing texture. |
| 13c.2h | `d8ab00d40` | All six faces at three levels and a volume with padded rows and slices. Invalid inputs kept the live view. |
| 13c.2i | `0fc9ffbe5` | BGRA target and D24S8, viewport bounds, and independent depth and stencil rejection against actual GPU pixels. |
| 13c.2j | `be6d70522` | Tightly packed BGRA from a nonzero mip crop and a rendered target. An invalid crop kept the earlier CPU image. |
| 13c.2k | `6fb449000` | A real replacement device recreated retained buffer and texture data and the target set. A failed attempt kept the healthy original set. |
| Real sRGB DDS files | `6263ff47d` | BC1, BC2 and BC3 sRGB kept the declared native format and every payload byte on both devices. |

The extracted mod Art directory contained 3,854 files named DDS. Header audit found 3,848 legacy DXT files, four DX10-header sRGB files, and two TGA files named DDS. The four sRGB files were uploaded and read back on both devices: `ABWSDev_L.dds`, `FXSonicShockwaveGreen.dds`, `RingRed.dds` and `RingOrange.dds`. The probe rejected both TGA files. Files were read in place.

Use the standalone commands in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Pass `--dds <absolute-file-path>` for a real sRGB asset. The game and World Builder do not build these adapters at this stage. Each implementation is a separate commit for review and rollback. Revert dependent slices in reverse order.

## Pause checkpoint

The autonomous 13c.2 series is complete for this branch. Actual device removal, in-game ownership, editor preview integration, and visual/replay parity require runtime validation under #125.

The terrain atlas in #94 passed the mod gameplay check. Native DX8 failure handling, World Builder runtime and replay CRC remain pending. The standalone device probe in #95 passed on hardware and WARP, including simulated failures. Its live-object report still needs a machine with the DX11 debug layer. Both PRs remain independent drafts.
