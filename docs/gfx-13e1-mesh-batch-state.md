# GFX 13e.1 — mesh batch bindings through Renderer

Use the renderer interface for the geometry bindings in rigid, skinned
and delayed mesh batches. Submit the texture, material, shader and
normalization state through the same interface. The DX8 backend forwards
the original calls with equivalent arguments. The batch order, mesh
uploads, material restore and sort decisions stay in the existing code.

In Contra Invasion 2023 Online RC, order a Cyborg and a Sentry drone
from the Cybernetic faction. Watch both in motion and in combat. Check
the infantry animation and the drone's rigid geometry and textures.
This build exercises the DX8 reference path. Revert this commit and
rebuild to restore the raw mesh batch calls.

The Win32 Release branch based on fork main `b3541b66e` built both games
and both World Builders and passed 294 automated tests per game. The owner
confirmed the gameplay check on the local Contra Invasion 2023 Online RC
baseline with the same mesh batch changes. The tested executable has
SHA-256 `1C978E05E5A390F609B95E518019165D3E2C4E171D23B2789134AD681F1D12D3`.
