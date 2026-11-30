# GFX 13d.1i — DX11 camera-space texture projection

The DX11 texture coordinate adapter accepts camera-space XYZ and the three
WW3D matrix rows for two-dimensional projection. Each stage interpolates
the full S, T, Q coordinates and divides when sampling. Affine input
continues with Q = 1.

The primary fixture uses the same triangle and values as a separate Win32
Direct3D 8 probe with `CAMERASPACEPOSITION` and `PROJECTED | COUNT3`.
At the discriminating sample, dividing at the vertex would select the
other texel. The detail fixture exercises the same projection while
leaving the primary UV and alpha intact. Tests use positive Q in the
projection region. Normal/reflection generation remains a separate path.
The camera-space affine fixture translates the view and cancels the
translation in the projection matrix. Coverage stays fixed while
the sampled texel changes.

Run the DX11 probe as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md).
Revert these changes to retain affine texture sources only.
