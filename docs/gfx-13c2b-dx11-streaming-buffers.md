# GFX 13c.2b — DX11 streaming vertex and index buffers

Second buffer slice under #125, based on the immutable buffer adapter and standalone test from 13c.2a. Uses the neutral descriptor and checked byte ranges from #88. Creates dynamic GPU vertex or UInt16 index buffers and accepts writes through the creating device's immediate context on the render thread.

The first append maps with `WRITE_DISCARD`. Successive appends advance the cursor and use `WRITE_NO_OVERWRITE` on previously unwritten ranges. An append that would exceed capacity is rejected. Restart explicitly discards the prior contents and begins at zero. The caller must submit draws that use the old ranges before restarting. The class does not expose parallel cursors through copying or reuse ranges silently.

Invalid input and native map failure leave the cursor and the append output unchanged. A successful map followed by an unusable pointer retires the buffer because a discard can already have invalidated old data. Native references are owned by the adapter and the existing game render paths are unchanged.

## Verify and roll back

Build the standalone `gfx_dx11_buffer_smoke` target with the Win32 Release commands in [13c.2a](gfx-13c2a-dx11-immutable-buffers.md). Run it on hardware and again with `--warp`.

Both buffer types must preserve earlier data after an append, fill the exact capacity, reject an empty append and overflow, retain the filled buffer after an invalid restart, and append from the expected offset after a successful restart. Readback compares the entire filled buffer and the four written elements after restarting. The immutable tests run in the same process.

Revert this slice to restore the immutable-only test. Input-layout binding, drawing, management of outstanding reservations, and device-loss recovery remain separate work.

## Local validation

Win32 Release was built at `a27a9ae799ad49884c7524e5c6c3fee1de77b28f`. Both NVIDIA hardware (vendor `0x10de`, device `0x2c02`) and Microsoft WARP (vendor `0x1414`, device `0x008c`) passed at feature level 11_0.

- Readback matched 4,160 vertex bytes and 12 index bytes after appending to exact capacity. After restart and a second append, the 64 written vertex bytes and 8 index bytes also matched.
- Empty and overflowing appends and invalid restart requests were rejected. The checks verified that rejected operations preserved the cursor, the append offset, and the previously written bytes.
- Both immutable buffer cases and all seven immutable input rejections still passed. The installed mod executable kept the same SHA-256.
