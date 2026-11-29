# GFX 13c.2 resource validation

Win32 Release standalone tests passed on NVIDIA hardware and Microsoft WARP at feature level 11_0 after each slice and again after the sRGB asset follow-up. The installed mod executable kept its SHA-256 throughout.

| Slice | Tested commit | Verification |
| --- | --- | --- |
| 13c.2g | `d5627c87a` | DXT1–5 payloads and five byte-compatible legacy formats. Short and oversized payloads kept the existing texture. |
| 13c.2h | `d8ab00d40` | All six faces at three levels and a volume with padded rows and slices. Invalid inputs kept the live view. |
| 13c.2i | `0fc9ffbe5` | BGRA target and D24S8, viewport bounds, and independent depth and stencil rejection against actual GPU pixels. |
| 13c.2j | `be6d70522` | Tightly packed BGRA from a nonzero mip crop and a rendered target. An invalid crop kept the earlier CPU image. |
| 13c.2k | `6fb449000` | A real replacement device recreated retained buffer and texture data and the target set. A failed attempt kept the healthy original set. |
| Real sRGB DDS files | `6263ff47d` | BC1, BC2 and BC3 sRGB kept the declared native format and every payload byte on both devices. |

The extracted mod Art directory contained 3,854 files named DDS. Header audit found 3,848 legacy DXT files, four DX10-header sRGB files, and two TGA files named DDS. The four sRGB files were uploaded and read back on both devices: `ABWSDev_L.dds`, `FXSonicShockwaveGreen.dds`, `RingRed.dds` and `RingOrange.dds`. The probe rejected both TGA files. Files were read in place.

Use the standalone commands in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Pass `--dds <absolute-file-path>` for a real sRGB asset. The game and World Builder do not build these adapters at this stage. Actual device removal, in-game ownership, editor preview integration, and visual/replay parity require runtime validation. Each implementation is a separate commit for review and rollback.
