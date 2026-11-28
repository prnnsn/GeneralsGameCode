# GFX 13c.2a — DX11 immutable vertex and index buffers

First buffer slice under #125. The DX11 adapter uses the checked resource descriptions from #88. It validates the vertex layout or UInt16 index format and creates the corresponding native GPU buffer from complete source data. The function retains the caller's existing buffer after invalid input or native allocation failure. The caller remains responsible for retaining or regenerating the source.

`DX11ImmutableBuffer.cpp` handles native creation in the DX11 backend. The standalone `Tests/DX11BufferSmoke` target checks the buffer descriptor, copies both buffers to staging memory, and compares the bytes. Its invalid-input cases cover missing or mismatched data, CPU storage, streaming intent, overlapping vertex attributes, and an invalid index format. Both data and ownership checks are required for acceptance.

## Verification

From the repository root with Visual Studio 2022 and the Windows SDK installed:

```powershell
cmake -S Tests/DX11BufferSmoke -B build-dx11-buffers -G "Visual Studio 17 2022" -A Win32
cmake --build build-dx11-buffers --config Release --target gfx_dx11_buffer_smoke
.\build-dx11-buffers\Release\gfx_dx11_buffer_smoke.exe
.\build-dx11-buffers\Release\gfx_dx11_buffer_smoke.exe --warp
```

Both runs should report feature level 11_0, verify 4,160 vertex bytes and 12 index bytes, reject every invalid request, and exit with code zero. Record actual results per adapter. At this revision the code has been reviewed statically. Win32 compilation and device tests are pending.

The standalone target has no window and is independent of #95's swap-chain smoke. The game, editors, INI, assets, and replay formats keep their existing paths. Streaming, input layout binding, draw calls, and device-loss recovery are separate slices. To roll back this slice, revert the commit that adds the adapter and its standalone test.
