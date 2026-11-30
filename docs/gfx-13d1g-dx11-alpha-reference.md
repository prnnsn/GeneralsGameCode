# GFX 13d.1g — per-draw DX11 alpha reference

The DX11 shader accepts the legacy 8-bit alpha reference per draw. Inclusive
greater-or-equal and less-or-equal comparisons run on the combined alpha
after both texture stages. The compare can be disabled independently of the
reference. This covers the two comparisons set by `ShaderClass` and allows
the changing thresholds used by the mesh opacity override.

Run the standalone probe on hardware and WARP as in
[13c.2a](gfx-13c2a-dx11-immutable-buffers.md). It compares adjacent texel alpha
values at the two default thresholds and a changed threshold, then verifies
that disabling the test accepts both texels. Runtime mesh state and
fractional alpha parity with DX8 remain part of the game comparison.

Revert the slice to restore the two fixed thresholds.
