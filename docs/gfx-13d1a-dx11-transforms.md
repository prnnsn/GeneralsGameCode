# GFX 13d.1a — DX11 fixed-function position and diffuse

The first shader slice under #125 uses the checked POSITION and packed diffuse layout from 13c.2c. The vertex shader consumes WW3D matrix rows directly and applies world, view, then projection to the position. The projection must already use Direct3D clip depth. DX8 sends transposed matrices through `To_D3DMATRIX` for its row-vector API. This shader gives the same mathematical transform with column-vector multiplication. The pixel shader outputs the unpacked diffuse color and alpha.

The smoke applies asymmetric translation, scale and a camera-style perspective projection, verifies the covered and clear pixels, and changes depth to check clipping at the near and far planes. The identity case continues through the existing indexed draw, depth/stencil and resource probes.

## Verify and roll back

Build and run the Win32 Release standalone target from [13c.2a](gfx-13c2a-dx11-immutable-buffers.md) on hardware and WARP. Expect the fixed-function success line and all resource tests to pass. Revert this slice to restore the original indexed draw probe. The shader handles ordinary XYZ and diffuse only. Pretransformed vertices, lighting, fog, texture stages, projection bias and in-game migration remain later work.

Win32 Release at `302e936816f6268e348987d88f0203e8c2521f07` passed on NVIDIA hardware and Microsoft WARP at feature level 11_0. The asymmetric transform and both depth clipping cases passed. The cumulative 13c.2 resource smoke also passed on both devices.
