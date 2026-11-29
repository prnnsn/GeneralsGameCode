# GFX 13c.2g — packed DDS and legacy texture storage

The DX11 2D adapter accepts packed DXT1–5 mip payloads after their DDS header has already been decoded. The existing CPU layout validates the exact byte count, including the sub-block mip tail. DXT2 and DXT4 retain premultiplied-alpha semantics in the neutral descriptor. The native allocation uses byte-compatible BC1, BC2 or BC3.

The immutable path also accepts X8R8G8B8, R5G6B5, A1R5G5B5, A4R4G4B4 and A8. Formats requiring conversion, palette reconstruction or shader emulation are left to a separate caller-specific decision. The existing DDS file parser and gameplay paths remain in use.

Build and run the standalone Win32 output as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). The tests verify native storage and staging bytes, the four mip levels for each DXT variant, and rejection of short or oversized payloads without replacing the live texture. Revert this slice to restore BGRA-only immutable uploads.

The sRGB follow-up accepts DX10-header BC1/2/3 sRGB DDS files with one ordinary 2D item and unspecified alpha mode. It creates the native sRGB view format and retains the existing texture on malformed input. Run the probe with `--dds <absolute-file-path>` and optionally `--warp` to verify a file's compressed payload. This is a separate DX11 loader path, independent of the existing game file parser.
