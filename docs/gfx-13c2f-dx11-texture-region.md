# GFX 13c.2f — DX11 rectangular texture updates

Continues #125 with partial updates of ordinary A8R8G8B8 textures. The adapter creates a shader-readable DEFAULT-usage texture through the checked mip upload path. Rectangular updates validate the target mip, bounds, source pitch and available bytes before submitting UpdateSubresource. An immediate context is required to avoid the deferred-context destination-offset behavior documented by Microsoft.

The destination box uses a texel origin and exclusive right and bottom bounds. The source starts at the first pixel of the supplied patch. Success reports submission of the validated command. GPU readback verifies the effect of that command.

## Verify and roll back

Build and run the standalone Win32 Release probe from [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). The probe checks rejection of invalid destinations, coordinates, mip levels and input spans. It then updates an interior rectangle in mip zero and a rectangle ending at the right and bottom edges of mip one. The readback compares all pixels in all four mips. Existing static and dynamic texture tests run in the same process.

Revert this slice to restore the existing immutable and full-update paths. This stage uses the same resource format and leaves the game and editor targets on their current paths. Block compression and other texture types remain later slices.
