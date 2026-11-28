# GFX 13c.2e — DX11 dynamic 2D texture replacement

Continues #125 and uses the same checked A8R8G8B8 layout as 13c.2d. The adapter creates a single-level, shader-readable dynamic texture from validated bytes. Each update writes every row of the same texture through WRITE_DISCARD on the creating device's immediate context. The source pitch and mapped pitch are handled independently.

Invalid input and failed native maps leave the live texture intact. If a map succeeds with an invalid destination, the wrapper unmaps and retires the texture because its previous content may already have been discarded. Partial updates, multiple dynamic mip levels, and swapping resources in live game code are separate work.

## Verify and roll back

Build and run the standalone Win32 Release probe as described in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). It checks the initial 9×5 texture, the same pixels after rejected updates, and two full replacements with distinct row pitches. A GPU copy is queued after each replacement before either staging texture is mapped, so the two results are verified independently. The native texture identity must be preserved. The buffer, draw and immutable texture checks still run.

Revert this slice to restore the immutable-only texture adapter. The game and editor targets continue using their existing texture paths.
