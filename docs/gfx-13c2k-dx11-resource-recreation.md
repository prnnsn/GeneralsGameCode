# GFX 13c.2k — DX11 resource recreation probe

The standalone probe rebuilds a representative index buffer, texture and color/depth targets on a second native device. Immutable data comes from retained CPU fixtures. The temporary set is committed after successful creation. A deliberately invalid viewport fails after creating candidate resources, verifies that the old set can still be used on its healthy device, and then retries successfully. The new device must reject readback of a texture owned by the old device. The probe verifies post-recreation data and render-target readback.

Build and run as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). This test replaces a device belonging to the probe. Recovering from actual driver removal, releasing game/window resources, replay validation and editor integration remain runtime gates. Revert this slice to remove the recreation probe.
