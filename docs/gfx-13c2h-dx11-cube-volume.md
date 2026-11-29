# GFX 13c.2h — DX11 cube and volume textures

The isolated adapter creates immutable BGRA cube and 3D textures using the existing CPU descriptors from #115. A shader-resource view owns the native texture and is published after both allocations succeed. Validation covers face-major order and each source mip, including source row and slice strides for volume textures.

Build and run the standalone probe as in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). It reads every cube face at three levels and two volume levels, including three padded slices. It rejects an incomplete cube and an invalid volume slice stride without replacing the existing view. Revert this slice to retain only 2D upload support.
