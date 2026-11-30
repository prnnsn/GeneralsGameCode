# GFX 13c.2j — DX11 surface crop and preview readback

Readback copies a checked BGRA region from a single-sample 2D mip to a staging texture. It repacks only useful bytes into a top-down CPU image. An invalid crop, incompatible surface, or failed map preserves the caller's existing image.

Run the standalone Win32 probe from [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). It checks a nonzero crop in mip one, the unchanged result after an invalid crop, and actual preview pixels from the rendered color target. The CPU image is available for a future World Builder adapter. Actual editor preview integration and verification are separate. Revert this slice to restore the previous full-resource probe.
