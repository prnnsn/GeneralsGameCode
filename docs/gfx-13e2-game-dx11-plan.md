# GFX 13e.2 game DX11 bring-up and 13e.3 acceptance

The reference is fork main at `d28c36b2bec4c86b8e8b8c08fc18cf40e03dd0ab` with tree `d6dfbebc88ed192d0ce4d2c729f9c6cea78f1b69`. Use the accepted DX8 runs from PR #148 for historical comparison. For paired performance measurements, use identical data, settings and instrumentation on both backends. Issues #124 and #125 track the migration.

## Current work plan

The local engineering baseline for this update is fddce92156f31f3474e33429566cba5903b7649e on graphics/gfx-13e2-game-dx11. The branch includes the verified GTX 650 shader workaround. DX8 remains the default build and the functional and performance reference. [GFX roadmap](gfx-roadmap.md#phase-c--actual-dx11-backend)

| Stage | Work and completion evidence |
| --- | --- |
| 13e.2f | Finish any required stock render passes and isolate their remaining DX8 dependencies. Compare the outstanding stock game, editor and mod scenarios. Verify clean Win32 Release builds of both DX11 games and both DX11 World Builders from an empty build tree with the DX8 SDK unavailable. |
| 13e.2g | Close known correctness defects and validate resource lifetime, resize, reset and restart. Reproduce the deferred buffer failure on GTX 650, record the rejected size and operation, and verify dense translucent scenes preserve sort order and draws after the fix. Run Debug Layer and live-object checks when available. |
| 13e.3a | Capture matched DX8/DX11 frame times and submission costs on the same machine using the [profiling protocol](#13e3a-comparative-profiling). Record the baseline and its run-to-run variation before changing the implementation. |
| 13e.3b | Fix substantial migration overhead supported by the captures. Keep each change reversible and rerun the same measurements and correctness checks. |
| 13e.3c | CLOSED. [Final acceptance and LAN evidence](#13e3c-closure) for candidate `26b091ce6`. |
| 13f | Obtain the separate owner and MAIN decision after 13e.3c before removing DX8. |
| GFX 30–32 | Continue with Renderer/SIM separation in the agreed order after GFX 13. Keep the existing work under [#128](https://github.com/prnnsn/GeneralsGameCode/issues/128). |

Fix correctness and stability defects as they are found. Keep compatible work in shared verification packages with separate logical commits. Use [#125](https://github.com/prnnsn/GeneralsGameCode/issues/125) for the remaining GFX 13 work. Defer new effects and broad architecture changes. Obtain separate owner authorization for builds, compilation and merges.

## Historical implementation order through 13e.2a–e

| Slice | Work and dependencies | Check after owner authorization |
| --- | --- | --- |
| Shared device creation | Move the windowed D3D11.0 device and swap-chain creation from the device smoke into `DX11SwapChain`. The existing smoke uses the shared implementation and keeps its readback and injected failure checks. | Win32 device smoke on the same hardware and WARP. Check release/debug fallback, first present, resize, minimize/restore and repeated startup. |
| Presentation and device setup | Route WW3D device creation, mode changes and frame availability through the existing renderer boundary. Reuse the shared swap chain and `DX11RenderTargets` depth/target code. Decide the first opt-in game build shape with the architect using the current link-selected `Renderer` contract. | Batch build wiring, backend identification and startup diagnostics with presentation initialization. Check the DX8 default and clean failure of explicit DX11 startup when unsupported. |
| Resource ownership | Migrate the handles owned by textures, surfaces and vertex/index buffers. Reuse `DX11Texture2D`, `DX11TextureSubresources`, `DX11ImmutableBuffer`, `DX11StreamingBuffer` and `DX11SurfaceReadback`. Keep texture/surface ownership and streaming geometry in independently reviewable commits. | Resource smoke plus targeted asset checks. Verify pending texture uploads, balanced references and mappings, BC/legacy DDS, sRGB, mip chains, cube/volume resources and screenshot/readback. |
| Game frame | Bind the existing fixed-function shaders, state cache and indexed draw path to the game device. Bring up the shell/UI and a skirmish, then shadows, terrain/water, world meshes, particles, decals and minimap. Preserve DX8 ordering and asset semantics. | Batch call sites that preserve the same state and ownership contract. Run screenshot comparisons and a gameplay smoke on original Generals, Zero Hour and Contra Invasion before exposing DX11 for wider testing. |
| Window and device lifecycle | Connect resize, fullscreen mode changes, minimize/restore and device removal to the game resource lifecycle. Retest resource recreation on game data. | Independently test failure rollback, repeated map loads and window transitions. Log the failing operation and DXGI removal reason. Keep DX8 selectable as the reference. |

The architect approved one `Renderer` implementation per executable. Normal game builds use DX8. The experimental Zero Hour game build will link DX11 and report the operation and HRESULT if device initialization fails.

### Native dependencies that still gate game startup

- Game and editor device setup, mode changes, registry settings and per-frame availability now use `Renderer`. The linked game implementation is DX8. An opt-in DX11 game target still needs a backend implementation for device setup, color and depth targets, and presentation.
- `TextureBaseClass` owns its resident texture through a backend-tagged reference. Legacy texture creation and binding still use DX8 methods. `SurfaceClass` and the vertex/index buffer classes still own typed DX8 handles.
- Video texture queries, texture bit depth, MSAA, full-frame captures and scene polygon modes now use `Renderer`. The smudge pass uses `Renderer` for back-buffer acquisition, index-buffer setup and draw state. It still depends on native DX8 for render-to-texture probing and typed resource operations. The profiler capture still acquires DX8 back buffers directly. Mesh type registration, decal enqueueing and World Builder mesh-lighting overrides still use the native mesh renderer. Inspect those dependencies before enabling a game or editor selection.
- The water reflection and projector passes use `Renderer` for offscreen target bindings. Water shader creation and texture sampling, the projected-shadow surface copy, and profiler capture target management still use DX8 operations.

The first slice shares creation code with the smoke target. It can be rolled back independently before other slices depend on it. CI #149, PR #94, the mesh decal candidate and GFX 30–32 remain separate. GFX 13f requires a separate decision.

### 13e.2a dependency audit

The source audit covers fork main `d28c36b2bec4c86b8e8b8c08fc18cf40e03dd0ab` and the accepted DX8 integration branch at `c3e9c8ee3214f6829c14040dfa674bd8900cee1d`. The latter uses tree `37b156b62f4383b300b46bfe1674d30cf2f39c4a`. All four Win32 Release game and editor targets include the DX8 implementation. The DX11 smoke targets compile their device and resource code separately. See the [game renderer source list](../Core/Libraries/Source/WWVegas/WW3D2/CMakeLists.txt) and [DX11 smoke targets](../Tests/DX11Smoke/CMakeLists.txt).

The [inventory scanner](tools/gfx-d3d8-inventory.cjs), pinned to the audited branch commit for this run, examined 4,034 source and build files with the current CMake Release graph. It recorded 6,174 candidate lines, including 5,909 with CMake target membership. Within those targets, 715 lines have a typed DX8 call. Counts include backend implementation and optional paths. Target membership overlaps across editions and gives build scope. The table below is based on source call sites and initialization order. The scanner, CMake graph, inventory TSV and scope counts are in project backup `GFX13e2-NativeAudit-20261130-182240Z`.

| Earliest gate | Source finding and required action |
| --- | --- |
| Device startup | The game reaches `Renderer` through `WW3D` for device and mode selection, frame preparation, clear and presentation. The game target still compiles `DX8Backend.cpp` through `corei_ww3d2`. Reuse the existing DX11 swap chain and back-buffer targets for an opt-in Zero Hour executable. Handle partial initialization and failed device creation before any asset loading. [WW3D](../Core/Libraries/Source/WWVegas/WW3D2/ww3d.cpp), [DX11 swap chain](../Core/Libraries/Source/WWVegas/WW3D2/Backend/DX11SwapChain.h) |
| First game frame | Normal display initialization calls `W3DShaderManager::init` after creating the scenes. The shader manager queries the DX8 color/depth targets and builds native shaders. Texture and surface objects store typed DX8 references. The 2D renderer already uses `Renderer` submission, but its vertex/index resources and binding implementation still depend on DX8. Put backend resource ownership and shader setup behind the selected implementation before entering normal display initialization. Use the existing DX11 fixed-function state and indexed submission code for the first textured draw. [Display](../Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DDisplay.cpp), [shader manager](../Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DShaderManager.cpp), [2D renderer](../GeneralsMD/Code/Libraries/Source/WWVegas/WW3D2/render2d.cpp), [texture type](../Core/Libraries/Source/WWVegas/WW3D2/texture.h), [surface type](../Core/Libraries/Source/WWVegas/WW3D2/surfaceclass.h), [indexed submission](../Core/Libraries/Source/WWVegas/WW3D2/Backend/DX11IndexedDraw.h) |
| Full game and editor compatibility | Convert native state and resource paths in terrain, skinning, water, shadow surface copies and stencil passes, postprocessing, legacy formats and cursor modes. Validate each DX11 path against DX8. Treat profiler capture as an optional path for the first frame and enable it once DX11 readback is measurable. Keep device removal, resize, fullscreen and resource recreation in the acceptance matrix. [Hardware cursor](../Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DMouse.cpp), [heat distortion](../Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DSmudge.cpp), [profiler capture](../Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DProfilerFrameCapture.cpp), [World Builder view](../GeneralsMD/Code/Tools/WorldBuilder/src/WorldBuilderView.cpp) |
| DX8 removal | Re-audit SDK link dependencies, legacy Win32 and editor paths, optional diagnostics, build guards and DX8-only APIs after DX11 compatibility is accepted. Keep the DX8 reference executable available until a separate 13f decision. [Renderer source list](../Core/Libraries/Source/WWVegas/WW3D2/CMakeLists.txt) |

The shutdown audit found one direct DX8 texture-manager call in shared `WW3D::Shutdown`. The follow-up moves it into the DX8 implementation of `Renderer::Shutdown`. The texture manager still clears its tracking objects after game assets are freed and before DX8 device shutdown, including the lite path.

After the move, the Win32 Release builds of both games and both World Builders succeeded. CTest passed 588 cases and three strict headless replays completed without CRC mismatches. Generals, Zero Hour and Contra Invasion opened and closed normally. Both World Builders opened Tournament Desert with identical fixture hashes before and after. World Builder Zero Hour exited normally and the Generals editor repeated its baseline exit failure `0xC0000374`. The installed Contra executable passed the windowed startup and shutdown check with SHA-256 `782AD008264252EDDD0BCC16FD858E943A16F8AD3A46842DF73BE6F30A4776AF`. For rollback, restore `mod-rollback/generals.exe.before` from the audit backup with the game closed.

### Shared device creation validation

The standalone `gfx_dx11_smoke` target built in Win32 Release using Visual Studio 2022, MSVC 19.44.35230 and Windows SDK 10.0.26100.0. The executable SHA-256 is `9E10B2E86F290F09D824F069A52F270CC43962CD223A1978FCA3052B6C3AE834`. The build manifest records the four source hashes.

| Driver | Normal | `--failures` | `--debug --failures` |
| --- | --- | --- | --- |
| NVIDIA GeForce RTX 5080, 32.0.16.2140 | PASS | PASS | PASS with fallback. Debug Layer and live objects BLOCKED. |
| Microsoft WARP | PASS | PASS | PASS with fallback. Debug Layer and live objects BLOCKED. |

With feature level 11_0, the smoke passed readback, presentation, resize, minimize/restore, repeated initialization, invalid creation and injected failures. The four source files used by that build matched the manifest after the next slice. DX11 game and World Builder runtime remain NOT TESTED.

### Game device setup and frame availability validation

`WW3D` delegates device selection, mode changes, registry calls and swap interval to `Renderer`. `Prepare_Frame` preserves DX8 device loss handling, including attempting a reset and skipping the current frame when a reset is requested. `W3DDisplay` uses a separate readiness query before updating visible geometry, including repeated render passes. The two queries retain their previous behavior when no native device exists. The slice changes no game file formats and preserves the DX8 default.

Win32 Release builds succeeded for both games, both World Builders and both GoogleTest targets. CTest passed 294 cases per game. Windowed launches of Generals, Zero Hour and Contra Invasion reached responsive main windows and exited with code 0. Both World Builders opened Tournament Desert and the fixture hashes matched before and after. World Builder Zero Hour closed normally. World Builder Generals repeated the baseline exit failure `0xC0000374` after a close request.

Strict headless playback exited with code 0 and reported no CRC mismatch for the Contra control at `04:49/04:49` and for both short mixed-match replays at the baseline log markers `00:23/00:23` and `00:25/00:26`. The two mixed-match runs use the normalized data setup from first-integration validation. The Win32 Release executable and tested source hashes, CTest output and runtime logs are in the project backup `GFX13e2-DeviceBoundary-20261130-150343Z`.

The installed Contra executable passed a windowed startup and shutdown check. Its SHA-256 is `C9631E3C4E3D50804B24E2D521FCA2186CF13B2D317761CAC22DDAD7C995F297`. The previous mod executable and installation hashes are in `mod-rollback` in the same project backup. Restore `generals.exe.before` as `generals.exe` with the game closed to roll back the local installation.

Changing fullscreen resolution from 1920×1080 to 1024×768 in Contra Invasion blocked main menu clicks on the PR #148 reference executable and on the first 13e.2 build. The input trace shows those clicks reaching `ControlBar.wnd:EnvFogEffectParent` after recreating the control bar above the menu. The owner authorized the UI fix within 13e.2. Both games now recreate the control bar before restoring shell layouts when applying or cancelling a resolution change. This restores the startup window order and leaves the mod's UI layout files intact.

In the corrected Win32 Release build, `Options` reopened after confirming 1920×1080 → 1024×768. After applying 800×600 and selecting `Cancel` in the confirmation dialog, the game restored 1024×768 and both `Options` and `Solo Play` responded. Both games and both editors built, CTest passed 588 cases, and three reference replays passed strict CRC validation. Reproduction steps, logs, executable hashes and rollback are in project backup `GFX13e2-Fullscreen-20261130-151412Z`.

The owner accepted the corrected Contra Invasion build, SHA-256 `834DED8F2EF701ECF6773276B4D966991304119503E04CB722B1EEE23463B52C`. They confirmed menu clicks after fullscreen and windowed resolution changes, Alt+Tab and map reload. Separate gameplay HUD input cases and resolution changes in the stock games were not reported. This closes the DX8 device-boundary check for this slice.

### DX11 swap-chain targets validation

`DX11Targets::CreateBackBufferTargets` pairs the existing RGBA swap-chain buffer with matching D24S8 depth and a viewport derived from the buffer. It reuses view and depth allocation with the offscreen target path. A failed request preserves the caller's target set. Callers must unbind the targets and release swap-chain buffer references before resizing. The device smoke now exercises this ownership through initialization, resize, minimize and restore, readback, presentation and shutdown. It also verifies that rejecting a non-renderable texture leaves the active targets usable.

Both standalones built in Win32 Release. The device smoke passed all six hardware and WARP runs, including injected failures and fresh startup. The buffer and texture smoke passed on both drivers, covering the existing offscreen targets and resource recovery. DX11 Debug Layer and live-object validation remain BLOCKED because the SDK layer is unavailable. Executable hashes and eight run logs are in project backup `GFX13e2-DX11Targets-20261130-155420Z`.

### Startup texture options and video validation

`WW3D` delegates texture bit depth and MSAA to `Renderer`. The DX8 backend still uses the same disabled, 2×, 4× and 8× mappings and reports the mode selected after device creation. `W3DDisplay` checks video texture support through the existing `Renderer` query, retaining the same format preference and low-memory fallback. There are no game data format changes.

Both games and both World Builders built in Win32 Release. CTest passed 588 cases, and three strict replays passed without a CRC mismatch. Stock Generals and Zero Hour opened responsive windows and closed normally. Contra Invasion opened and closed with each requested MSAA value 0, 2, 4 and 8. These startup checks do not measure the effective sample count. The Zero Hour intro displayed video frames and transitioned to the shell. Restore the original `Options.ini` after any MSAA comparison. Logs, executable and source hashes are in project backup `GFX13e2-StartupOptions-20261130-155857Z`.

The owner accepted the Contra Invasion executable with SHA-256 `DE4686F2E2C0277A5F07E9237F4F5904A4CBDBF90623E37CD5CA73A8B4E3E140`. The intro video played normally. Textures in a skirmish stayed visible without flickering.

### Frame capture and polygon mode validation

Game JPEG/PNG screenshots and legacy BMP/TGA and AVI capture now request the same lockable back-buffer copy from `Renderer`. The DX8 backend releases its source reference after copying and returns no image if native copying fails. Encoders, pixel formats, naming and destinations remain compatible. `WW3D` routes solid, wireframe and point polygon fills through the existing renderer state setter. DX8 retains all three modes.

Both games and both World Builders built in Win32 Release. CTest passed 588 cases, and three reference replays passed strict CRC validation. Both World Builders displayed Tournament Desert and switched to wireframe and back. The fixture map hashes matched after closing.

A diagnostic Contra Invasion run invoked the regular JPEG and PNG capture functions during rendering. Both outputs decoded at 2560×1440 and contained scene colors. The scripted F12 and Ctrl+F12 checks produced no files in the candidate or comparison run. The owner subsequently verified both shortcuts on the installed DX8 candidate, SHA-256 `08D285645AF0D78C58CC6575072BE9E8578437741760D21BADE8E69D9C9FFCB6`. F12 saved JPEG, Ctrl+F12 saved PNG, and both images contained the map and interface with correct colors. The legacy BMP/TGA and AVI paths were compiled without a runtime capture check. Logs, image samples and rollback are in project backup `GFX13e2-FrameCapture-20261130-160941Z`.

### Heat distortion draw path

`W3DSmudgeManager` uses the current back buffer through `Renderer`, allocates and maps its index buffer through the existing rewritable buffer API, and submits the distortion geometry through the existing renderer state and draw calls. The DX8 render-to-texture probe and texture copy retain their existing operations. If the back buffer or index buffer is unavailable, the pass skips drawing until resources are acquired again. The change keeps the existing render order, UV generation and shader state values. There are no changes to game data or formats.

Win32 Release builds of both games and both editors succeeded, CTest passed 588 cases, and three strict replays passed without CRC mismatches. The installed DX8 candidate, SHA-256 `CA59A82278486A52B20A81CC875198ADD3649192C3CD2163017AE8F720183B98`, opened and closed Contra Invasion in windowed mode. In a skirmish, verify the distortion behind an F-16 XL in flight with Heat Effects enabled. Repeat after Alt+Tab and loading a second map to exercise resource recreation. Use USA - Air Force and build the Levitation pad after the Supply Center. Logs, executable hashes and the previously accepted executable for rollback are in project backup `GFX13e2-Smudge-20261130-162826Z`.

Stock Generals and Zero Hour launched and closed normally. Both World Builders displayed Tournament Desert and the test map hashes matched after closing. The Generals editor repeated the known `0xC0000374` failure on exit. The owner accepted the installed Contra Invasion build after the requested heat distortion checks.

### Mesh pass and cache operations

Both games use `Renderer` for mesh camera selection, flushing pending submissions, clearing deferred deletions and invalidating the mesh cache. The calls remain at their original points relative to opaque and translucent rendering, sorted geometry, water and projected shadows. The DX8 backend forwards the calls to the existing mesh renderer. The shared editor render path receives the same change through `WW3D`. There are no changes to game data or formats.

Win32 Release builds succeeded for both games and both World Builders. CTest passed 588 cases. Three strict headless replays completed at their reference markers without CRC mismatches. The short mixed LAN replay on the normalized data setup displayed buildings, a moving unit and projected shadows on both the accepted and new builds. Both reached identical score tables and exited with code 0 after selecting Exit. The unattended run had timed out because it did not dismiss the score screen.

Generals, Zero Hour and Contra Invasion opened responsive windows and closed normally. Both World Builders opened Tournament Desert. The map hashes were unchanged. World Builder Generals repeated the established exit failure `0xC0000374` and the Zero Hour editor exited normally.

For in-game acceptance, enable shadows and check building and unit geometry and shadows while moving, rotating and zooming the camera. Start another skirmish and check for missing meshes, lingering shadows or delayed draws. No frame times were measured. Win32 Release artifacts, source hashes and run logs are in project backup `GFX13e2-MeshPass-20261130-175805Z`.

The installed Contra Invasion executable passed windowed startup and shutdown. Its SHA-256 is `5B5357279AC7F3AAE6A2834B7E51539B57DC9DE145026D11706C1C55B3F8F309`. To roll back the mod installation, close the game and restore `mod-rollback/generals.exe.before` from the backup as `generals.exe`.

The owner accepted this Contra Invasion build after the requested checks of buildings, the F-16 XL and shadows during camera movement and after loading another skirmish.

### Offscreen targets for shadows and water

Both games create the projected-shadow texture through `Renderer`. The projector and shader-water reflection pass use the same renderer methods to bind a render-target texture and restore the main framebuffer. The DX8 adapter retains display-format selection when the format is unspecified, the shadow allocation fallback, default and explicit depth-buffer binding, and the original points at which the passes restore the framebuffer. The game still uses the existing W3D texture objects and DX8 implementations. Game data and file formats are unchanged.

Win32 Release builds succeeded for both games and both World Builders. CTest passed 588 cases. Three strict headless replays ended at the reference markers without CRC mismatches. Generals, Zero Hour and Contra Invasion opened and closed normally. Both World Builders opened Tournament Desert without changing the test maps. The Generals editor repeated the known exit failure `0xC0000374`.

The original Generals test copy includes both shader files required by `WaterType = 2`. With that setting in a temporary loose INI, the candidate displayed the animated menu scene and exited normally after a 45-second run. The launcher removed the test override afterwards. The stock Zero Hour and Contra Invasion asset sets checked locally lack those two shaders. Contra uses `WaterType = 0`. Shader-water reflection in a stock Generals skirmish and direct visual coverage of the generated projection texture remain NOT TESTED.

For in-game acceptance in Contra, check a shoreline and the shadows of units or buildings in a skirmish with shadow decals enabled. Return from Alt+Tab and load another map. Check that water, shadows and the HUD draw normally after each transition. Build, replay, executable and deployment evidence is in project backup `GFX13e2-RenderTargets-20261130-230000Z`. Close the game and restore `mod-rollback/generals.exe.before` as `generals.exe` to roll back the local installation.

The installed Contra build opened and closed in windowed mode. Its SHA-256 is `624407AE84978E49F63EB4BBB27F41A5308761BB12235D62B9B5E44F0110AD57`.

The owner accepted the installed Contra build after the shoreline, shadow, fullscreen Alt+Tab and map reload checks. This is acceptance of the default Contra water mode. The separate shader-water and generated shadow-texture coverage above still applies.

### Experimental game build

The 13e.2b and 13e.2c startup checkpoint uses a build-time diagnostic option on Zero Hour. The game executable creates the usual window through `initializeAppWindows`, using the Win32 default window procedure for this early exit path. It reuses the shared DX11 swap chain and color/depth target factories, clears the color, depth and stencil buffers, presents one frame, and exits before game asset loading. Creation and presentation errors report the failing operation and HRESULT. The ordinary game path enters `GameMain` with the DX8 `Renderer`.

Set `RTS_BUILD_DX11_STARTUP_CHECK=ON` at CMake configure time and build `z_generals` in Win32 Release. The diagnostic entry point accepts `-dx11-startup-check`, followed optionally by `hardware`, `warp` or `fail`. The failure mode injects `E_ABORT` after targets are bound and cleared and returns exit code 1. Invalid arguments return 2. Run with stdout and stderr redirected to retain the device, first-present and error evidence. Set the option to `OFF` and rebuild to remove the diagnostic and its DX11 imports. The option defaults to `OFF`.

The Win32 Release diagnostic executable with SHA-256 `99B32F0D99B19CDB880306D82B16FE8301F5A4BC36CD106F3D7971B280802536` presented an 800×600 frame at feature level 11_0 on local hardware and WARP. The injected failure returned `0x80004004` and exit code 1. Fresh hardware and WARP processes succeeded afterwards. Both invalid-argument runs returned 2. The diagnostic working directory remained empty. The run exercises cleanup and process restart. Real device removal, same-process recovery and DX11 live-object inspection are outside this run. Logs and binary hashes are in project backup `GFX13e2-DX11GameWindow-20261130-183302Z`.

With the option disabled, both games and both World Builders built in Win32 Release. CTest passed 588 cases. Three strict headless replays reached their reference markers without CRC mismatches. Zero Hour and Contra Invasion opened and closed normally on the default build. The diagnostic build also reached the Zero Hour main menu and closed normally when launched with regular game arguments. The default Zero Hour executable imports neither `d3d11.dll` nor `dxgi.dll`. The diagnostic executable is stored separately from the installed Contra build.

### 13e.2d/e game backend candidate

The approved build contract selects one `Renderer` implementation per executable. Zero Hour DX11 will use a separate opt-in build directory and output name. The default game and editor builds use DX8. The architecture decision is recorded in [issue #125](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7288142752).

| Commit | Scope |
| --- | --- |
| `4a7e06d2dacb1332ee8ee38f7973a79b6f97f772` | Moves `DX8Backend.cpp` out of the common W3D source list. Both edition libraries select the DX8 implementation explicitly. |
| `4957a53bc8073b881ac8d1b7b3e6fff4737a09c2` | Adds the DX11 device owner using the existing swap chain and back-buffer factories. It publishes the device and color/depth targets after successful creation and handles clear, present and shutdown. The existing Zero Hour window diagnostic now uses this owner. |
| `a33438a69742fd2e9077a689b91a317703029f0f` | Adds DX11 ownership for sampled 2D textures, retained BGRA mip readback surfaces and immutable indexed geometry. The standalone resource tests exercise replacement failure and surface retention after releasing the original texture reference. |
| `86daabec35ad782933321fed88b4028f1cb68bb0` | Shares compilation and binding of the existing fixed-function texture-stage pixel shader. The standalone indexed draw tests use it with the existing sampler cache, texture stages and alpha-reference cases. |

The owner authorized combined local validation at `701a2e6bba618ed3debf3fff77d3c010161d9921`. Both games and both editors built in Win32 Release. CTest passed 588 cases and three strict replays completed without CRC mismatches. All seven Zero Hour window-diagnostic cases passed. The standalone device and resource checks passed on hardware and WARP. Debug-layer runs used the non-debug device after the SDK layer was unavailable, so live-object inspection remains blocked. Binary hashes and logs are in project backup `GFX13e2-Combined-20261130-185551Z`.

The DX11 callers at this checkpoint are the window diagnostic and standalone tests. The experimental Zero Hour `Renderer` link target and first textured frame from normal W3D remain open.

| Order | Remaining dependency | Acceptance evidence |
| --- | --- | --- |
| 1 | Attach the DX11 `Renderer` implementation to the experimental Zero Hour build. Route `WW3D::Init`, device selection, frame clear/present and shutdown through the device owner. Validate the `corei_ww3d2` dependency closure and give the experimental EXE a separate output name. | The CMake source graph and link symbols identify exactly one `Renderer` per executable. Explicit initialization failure reports its operation and HRESULT. The DX8 executable passes its startup reference check. |
| 2 | Connect the W3D asset objects to the DX11 owners. In `TextureLoader`, populate CPU mip storage before the render-thread upload and preserve the existing W3D object's identity and replacement order. Connect texture mip acquisition and first-draw VB/IB allocation and binding. Retain the indices' 16-bit layout and element offsets. | A known stock texture loads with the intended format and pitch. A retained surface survives replacement. Failed texture upload or buffer creation preserves the previous resource. A draw with nonzero base and index offsets lands at the expected pixels. |
| 3 | Enter normal `W3DDisplay` initialization with backend-specific shader setup. Connect the first `Render2DClass` texture and dynamic geometry path to DX11. Reuse the fixed-function transforms, texture-stage shader, input layout and state cache. Explicitly gate DX8-only shader initialization and terrain, shadow, water and postprocessing passes before they issue native calls. | `WinMain` enters `GameMain` and ordinary W3D initialization. An existing Zero Hour asset produces a textured frame with the expected color and alpha. Compare the output with DX8 and repeat after a fresh start. |
| 4 | Migrate the remaining game and editor passes, streaming/rewrite paths, legacy asset formats, resize and resource recreation. | Record the 13e.3 functional, lifecycle and performance checks below. Keep device removal and debug-layer live-object checks in the acceptance matrix. |

Use one Win32 Release verification batch for compatible changes. Verify the default game/editor targets, the relevant DX11 tests and the experimental game target once its link closure is complete. Exercise hardware and WARP, failure before present, failed publication, readback and startup with stock assets. Revert the implementation commits in reverse order to roll back the source changes.

### W3D 2D submission

Both edition implementations of `Render2DClass` pass normalized positions, colors, UVs and 16-bit indices to `Renderer::Draw_2D_Triangles`. The DX8 backend retains the existing dynamic FVF layout and shader or grayscale selection. It keeps the original vertex and index binding order and skips submission after an unsuccessful upload.

The DX11 clip-space vertex program consumes a position, packed color and UV in a 24-byte layout. The resource smoke combines it with the shared texture-stage shader, validated streaming VB/IB and existing state cache. The pixel fixture checks texture channels, modulation by vertex alpha and the untouched background. Connecting that draw to a normal Zero Hour launch still requires the separate `Renderer` target and W3D texture publication path.

The combined package built both games and both editors in Win32 Release. CTest passed 588 cases. Three strict replays completed at their reference markers without CRC mismatches. The DX11 resource and pixel tests passed on hardware and WARP. Generals, Zero Hour and the installed Contra candidate opened and closed normally. The installed Contra EXE has SHA-256 `38778130590878C9A20FF4EDB33DE2E6AB7145CC1437A247134978FE4F99BDC6`.

The next acceptance check is visual. In Contra, check the text and icons in the main menu and Options. Open a skirmish and check the radar, command bar, disabled icons and pause menu. Look for misplaced text, color or alpha differences, and missing elements. Logs and rollback for the first 2D build are in project backup `GFX13e2-Render2D-20261130-190103Z`.

### CPU mip staging and texture publication

The W3D 2D texture loader handles failed renderer publication and requests the backend's missing texture. The DX8 backend retains the current missing texture and reference semantics. Cube and volume fallbacks remain in their existing loader paths.

`StagedTexture2D` provides CPU memory, checked row pitches and all-level map/unmap for the DX11 adapter. After unmap, a successful render-thread upload publishes the texture view and frees CPU staging. A failed upload preserves the pending CPU data and the destination view. The resource test writes a four-level chain through the staging pointers and verifies the uploaded pixels at each mip. The normal Zero Hour executable still uses the DX8 renderer. Connecting the DX11 staging owner to W3D texture identity and the experimental renderer remains the next implementation step.

Both games and both editors built in Win32 Release. CTest passed 588 cases and all three strict replays completed without CRC mismatches. The DX11 pixel and mip staging tests passed on local hardware and WARP. The cumulative Contra EXE has SHA-256 `3D91FC6DE90322489780825C7869DA9F7B98775FA60266E11114FF7C68D9239D` and passed windowed startup and shutdown. It includes the 2D changes for the manual visual check above. Build logs and the previous 2D executable are in project backup `GFX13e2-TextureStaging-20261130-190714Z`.

The owner accepted the cumulative Contra DX8 build after the requested visual checks of menus and the skirmish interface. This acceptance applies to the installed EXE hash above.

### W3D texture capabilities

The W3D loader queries texture dimensions, volume extent, aspect ratio, compression and supported formats through `Renderer`. Foreground work, queue ownership and texture publication use the renderer's thread check. The DX8 backend returns the same device caps and main-thread identity. The loader retains its format fallback order, including the legacy DXT1-to-DXT2 capability check, and retains the existing power-of-two and texture-quality rules. No asset files or formats change.

Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed at their reference markers without CRC mismatches. Original Generals, Zero Hour and the installed Contra EXE opened and closed normally. The Contra DX8 EXE has SHA-256 `8F8A5CB05E8414D15B07DCA7A15760AACF65896796E9E1208197D9C2A926F47F`. For visual acceptance, load the same Contra map at two texture quality settings and inspect terrain, building textures and UI icons. Build logs and the previous executable are in project backup `GFX13e2-TextureCaps-20261130-191300Z`.

The first textured game frame still depends on connecting the DX11 resource owner to W3D texture objects and linking the experimental renderer. The DX8 runs in this slice verify the shared loader contract.

The owner accepted the installed Contra DX8 build after the requested visual comparison on Nova Beach at high and low detail.

### W3D resident texture ownership

`TextureBaseClass` owns one resident reference with a backend tag and backend-specific release function. Invalidation and destruction release that reference. The DX8 accessors borrow only DX8 resources. The DX8 replacement path acquires its new reference before releasing the previous one, including when both references name the same texture. The resident check in `TextureClass::Init` keeps the texture access timestamp.

The DX11 staging publisher now transfers the shader resource view into the same owner type. The standalone resource test verifies a successful publication, rejection of a DX8 borrow, preservation after rejected publication and readback of all four mips. The game still needs the DX11 publish and texture-bind methods wired into its experimental `Renderer`.

The old Ninja configuration did not record MSVC's localized include messages and reused an outdated precompiled header. The retry used a clean Win32 Release build with a UTF-8 build console, and the Ninja dependency log confirmed that `texture.h` was recorded. Both games and both editors built. CTest passed 588 cases. The DX11 resource and pixel tests passed on hardware and WARP. Build and runtime evidence is in project backup `GFX13e2-ResidentTexture-20261130-192106Z`.

Three strict replays completed without CRC mismatches. Generals, Zero Hour and the installed Contra EXE opened and closed normally. The installed Contra DX8 EXE has SHA-256 `791731D05A501610B08311B7102CDEA377113409264F15E6422851E6377048E3`. For visual acceptance, check texture restoration after fullscreen Alt+Tab and after loading a second skirmish. Close the game and restore `mod-rollback/generals.exe.before` from the same backup for local rollback.

The owner accepted the installed Contra DX8 build after the requested fullscreen Alt+Tab, second skirmish and shutdown checks.

### DX11 publication and binding of W3D 2D textures

`DX11W3DTexture` commits an initialized regular 2D `TextureClass` after staged upload and shader resource view creation. It records the uploaded dimensions and format while retaining the W3D object's requested mip policy. The DX11 pixel shader binding checks the backend tag, slot, immediate context and owning device. The DX8 accessor uses the same tagged borrow and preserves its access timestamp.

The opt-in Zero Hour startup diagnostic uploads a texture to a `TextureClass`, rejects a second publication from empty staging, submits an indexed draw through the existing shader and state code, and checks two back-buffer pixels. It clears the shader resource slot before invalidating the texture and verifies that the invalidated resource cannot be rebound. An optional stock DDS exercises the existing `DDSFileClass::Try_Read_Packed_2D` and `PackedDDSData::CopyTo` path, including W3D's retained mip count. The check compares the published native descriptor and each retained compressed mip with GPU readback.

Configure Win32 Release with `RTS_BUILD_DX11_STARTUP_CHECK=ON` and build `z_generals` for this diagnostic. Run the separate artifact with `-dx11-startup-check hardware` or `-dx11-startup-check warp`. Append a path to a trusted legacy compressed 2D DDS from the installed game to verify that asset. `-dx11-startup-check fail` expects exit code 1 and `0x80004004` immediately before Present. Run the ordinary DX8 build with `RTS_BUILD_DX11_STARTUP_CHECK=OFF`.

The tested source was `00309dbd8ed1fc9de68557adea11766aeb042489`, dependent on `bf9759233a366f9e276dfe98c58cbfa0bb39644d`. Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed without CRC mismatches. Generals, Zero Hour and the installed Contra DX8 build passed windowed startup and shutdown. DX11 resource smoke and the startup diagnostic passed on hardware and WARP. All six retained mip levels of `aametal.dds` and all seven of `abbarracks.dds` from stock `TexturesZH.big` matched readback byte for byte on both devices. The startup check also verified restart, invalid arguments, a missing DDS file and the injected failure before Present.

The installed Contra executable has SHA-256 `02A64B80CA8CA08004720C33BDC8FC0FFD1D2F0A36F78470238B525AB23A41FD`. The DX11 diagnostic has SHA-256 `346B3F54136015F72CF065B80E060C6524A7F6EE27ED4A1FB9BD7705159F2CE7`. Logs and the prior mod executable are in project backup `GFX13e2-W3DTexture-20261130-193228Z`. For the DX8 visual check, load a skirmish and inspect the terrain, buildings and command icons while changing camera zoom. After closing the game, restore `mod-rollback/generals.exe.before` from that backup for local rollback. Revert the diagnostic source commit before the texture bridge commit for source rollback.

The diagnostic calls the DX11 bridge before `GameMain`. Normal DX11 startup still requires a separate linked `Renderer`, routing `TextureLoader` and regular texture binding through that implementation, and backend-specific setup in `W3DShaderManager`. `SurfaceClass`, legacy texture creation and W3D gameplay VB/IB owners still hold native DX8 dependencies. The stock DDS check covers upload and readback. The presented fixture uses a two-color test texture.

The owner accepted the installed Contra DX8 build after the skirmish visual check of terrain, buildings and command icons while changing camera zoom.

### DX11 indexed submission of W3D 2D batches

Both `Render2DClass` implementations expose the positions, UVs, colors and 16-bit indices already used by the DX8 draw. `DX11Draw::Render2DStream` packs that batch into the clip-space vertex layout. It appends to reusable vertex and index buffers, discards either stream when it runs out of space, and preserves both element offsets in the indexed draw. It rejects an invalid index before mapping either stream. The caller supplies the clip-space shader, texture and render state.

The tested source was `bd272d41dc7bfee97377c1b3bc0f621205a4695f`, based on `854fa41c04d91be6550c8b6d68757f5f09cf7bae`. The startup diagnostic creates two quads with the normal W3D 2D geometry builder. Pixel readback verifies the two texture samples and packed vertex modulation after nonzero offsets and stream rollover. The invalid index check, startup restart and injected failure passed. The two stock DDS uploads and standalone DX11 resource smoke also passed on hardware and WARP. Reproduce the diagnostic using the same build option and arguments as the 2D texture check above.

Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed without CRC mismatches. Generals, Zero Hour and the installed Contra build launched and shut down normally in windowed mode. The normal Zero Hour executable links the DX8 implementation and omits the DX11 diagnostic. The DX11 indexed path runs before `GameMain` in the diagnostic build. Linking a native DX11 game `Renderer` and connecting normal shader/material state and W3D initialization remain open.

The installed Contra executable has SHA-256 `9F1ECC9407A7855AA917F9E419662AEF1F4A4271E1072DC6AFC6FB5312F40939`. The separate DX11 diagnostic has SHA-256 `3A849232BA35E03D918B759041594FFD7EF9AD5B0EE74DD60F0F4B82BDED0098`. Logs and rollback are in project backup `GFX13e2-Render2DStream-20261130-194451Z`. Check menus, radar and command buttons including their disabled state in Contra. Close the game and restore `mod-rollback/generals.exe.before` for local rollback. Revert the DX11 submission commit before the shared W3D batch commit for source rollback.

The owner accepted the installed Contra DX8 build after the requested menu, radar and command button checks.

### W3D shader state for DX11 2D drawing

`RenderShaderOutput.h` shares the blend and alpha-test interpretation of `ShaderClass` between DX8 and the DX11 2D pass. It preserves the legacy source and destination factors, color-write suppression, and the alpha cutoff `0x60`. `Render2DPass` binds the existing clip-space and texture-stage programs, state cache and indexed streams from a W3D batch and shader. The call accepts the sampler and cull direction from the caller. It reports `E_NOTIMPL` for effects outside the 2D pass, including fog, detail stages and N-patches.

The diagnostic uses W3D quad geometry and shader state to check four RGBA samples. It verifies source-alpha blending, modulation, diffuse-only drawing, alpha rejection over an existing pixel and the RGB of disabled-button grayscale. The grayscale shader follows the legacy texture factor and [Direct3D texture operations](https://learn.microsoft.com/en-us/windows/win32/direct3d9/d3dtextureop). Matched screenshots from gameplay are still needed to establish visual parity.

The tested source was `6b5c15702025905d71c419604d571b8c1208a3fb`, dependent on `d4c7461b5d65968f87d5275a66eb6c9e2995d308`. Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed without CRC mismatches. The diagnostic, standalone resource smoke and both stock DDS checks passed on hardware and WARP. Use the same `RTS_BUILD_DX11_STARTUP_CHECK` option and launch arguments as the 2D texture check above.

The Contra DX8 build has SHA-256 `646E2E57FD2324B8C1EB90EACCA3A29CEC6F166FFB9BBDC24A9E568E79C7858C`. The DX11 diagnostic has SHA-256 `3E76396A6032377DC1A320323D2324EA4CE344871091D0784C61BCC519B4B625`. Logs and rollback are in project backup `GFX13e2-Render2DShader-20261130-195413Z`. For the DX8 visual check inspect transparency in the pause menu and in skirmish effects. Close the game and restore `mod-rollback/generals.exe.before` for local rollback. Revert the DX11 shader binding before the shared shader-output change for source rollback.

The DX11 pass is exercised by the diagnostic before `GameMain`. The separate DX11 game renderer and its connection to normal W3D initialization still gate gameplay validation.

The owner accepted the installed Contra DX8 build after the pause menu and skirmish transparency checks.

### W3D 2D texture load task on DX11 staging

`TextureLoadTaskClass` uses its device for regular 2D format and size validation, staging, mapping and publication. The default task uses the link-selected `Renderer` and retains the DX8 texture policy. The DX11 adapter uses feature-level 11.0 limits, queries sampled-format support and provides the existing decode code with CPU mip storage. Pending and resident handles carry backend tags. The regular task sends a failed decode to the missing-texture path after releasing slices instead of publishing the pending buffer. Both adapters share the existing missing-texture dimensions and color.

In the DX11 diagnostic, `Begin_Load` prepares staging on the render thread, a joined worker runs `Load`, and `End_Load` publishes to a named `TextureClass`. The test verifies the native descriptor and each retained mip against the stock file. On hardware and WARP, five mips of `aametal.dds` and seven of `abbarracks.dds` matched GPU readback byte for byte. The game task applies its minimum-dimension mip limit to `aametal.dds`. A missing input and a read failure injected after staging both produced a DX11 fallback texture. The test drives the normal task phases before `GameMain`. Game queue scheduling, thumbnails, cube and volume ownership and normal DX11 scene startup still require separate validation.

The tested source was `26613c179847fa521354027c7f5616e027706d8f`, dependent on `7273c24007492c488c698f6ff40acb8b2c760194`. Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed without CRC mismatches. The DX11 startup and resource checks passed on hardware and WARP. The first diagnostic build exposed a release callback signature error. The verified build uses an explicit release function.

For reproduction, enable `RTS_BUILD_DX11_STARTUP_CHECK` and run the diagnostic with `-dx11-startup-check hardware path.dds` or `-dx11-startup-check warp path.dds`. The installed Contra DX8 build has SHA-256 `3BFD88234249AD76C07C6FBC63F889392165DD052986DBFD89AD32AC43CE8ABD`. The DX11 diagnostic has SHA-256 `30E3FF38407C37276D8B2C8539D2D808AAE248E748ECBCC5C0569A38E0BFDEC3`. Logs and rollback are in project backup `GFX13e2-TextureLoadDevice-20261130-200519Z`. Check texture loading in two consecutive Contra skirmishes. Close the game and restore `mod-rollback/generals.exe.before` for local rollback. Revert the DX11 adapter before the shared texture task commit for source rollback.

The owner accepted the installed Contra DX8 build after the two-skirmish texture loading check.

### DX11 renderer device lifecycle

`DX11RendererLifecycle.cpp` implements the `Renderer` entry points for window initialization, explicit hardware or WARP selection, windowed 32-bit resolution changes, frame preparation, clear, present and shutdown. It reuses the device owner and the swap-chain and target factories. The device owner recreates the default color and depth targets after resize. When DXGI rejects a resize, the implementation tries to rebuild the original targets and restore the old client size. The windowed implementation reports unsupported fullscreen, non-32-bit modes and active device replacement explicitly.

`W3DDisplay` now asks its renderer whether it requires the legacy screen UV bias. `W3DShaderManager` initializes its DX8 tables only when the renderer supports their native programs. DX8 retains both. The independent `Tests/DX11Smoke` target links the DX11 lifecycle implementation. Normal `GameMain` still links DX8. Completing the DX11 renderer link closure and wiring the normal W3D 2D and texture paths remain the next game startup dependencies.

The tested source was `d073baa66867b4ea984275b9c37bffc0aa90b28b`, dependent on `77d6c36d4956c3ab1031afaf85a4e09eeffc0313`. The DX11 smoke passed on hardware and WARP with `--failures`. It verified RGBA readback and successful presentation, resize rollback with an outstanding back-buffer reference, a subsequent resize on the same device, minimize/restore and a fresh device after shutdown. The separate Zero Hour diagnostic retained its 2D and stock DDS results on both devices. Fullscreen DX11, genuine device removal and normal gameplay are open.

Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed without CRC mismatches. Generals, Zero Hour and the installed Contra DX8 executable passed windowed startup and shutdown. The installed Contra EXE has SHA-256 `C5D84FF1E67426BEE46AB3C423DB37871786ED68D726DEC69DC6EC422803ABFB`. Check fullscreen resolution changes, menu click targets and text alignment, then load one skirmish and inspect the HUD. Logs and the prior mod executable are in project backup `GFX13e2-RendererLifecycle-20261130-203902Z`. Close the game and restore `mod-rollback/generals.exe.before` for local rollback. Revert the DX11 lifecycle commit before the W3D capability commit for source rollback.

The owner accepted the installed Contra DX8 build. Menu hit targets, text and icons remained aligned after a fullscreen resolution change.

### DX11 renderer entry points for 2D textures and drawing

Both editions pass the complete 2D draw to `Renderer`, including the viewport, shader and texture. DX8 retains the previous order of material setup, transform changes, indexed drawing and transform restoration. The experimental DX11 implementation validates the viewport and uses the device-owned shader, sampler cache and streaming buffers. Texture filtering follows the game's resolved settings. DX11 uses linear filtering when its anisotropic sampler cannot represent the requested combination of legacy minification, magnification and mip filters.

The selectable DX11 archive implements regular sampled texture staging, mapping, publication, format support and mip descriptions through the existing load adapter. The device owns the reusable missing-texture view. The window diagnostic now uses the same device draw and texture helpers, including the normal W3D winding. On hardware and WARP, it verified four rendered RGBA samples, viewport and index rejection, both stock DDS mip chains, an out-of-range mip request and the fallback shared by two load adapters. The separate device and resource checks also passed.

The tested source was `9594d0d274b0ffeaecc8f3d46bc304358542bf28`, dependent on `ebc3fefb82bf0320a148054c51116aca1912c91d`. The probe rebuilds `z_ww3d2` with `corei_ww3d2_dx11` in place of `corei_ww3d2_dx8`, checks the static archive members and links the normal Zero Hour objects against that archive. The first probe with just the DX11 lifecycle left 112 distinct unresolved `Renderer` names. The combined checkpoint leaves 99. The remaining groups include mode enumeration and settings, render surfaces, gameplay VB/IB and mesh submission, transforms and 3D state. The probe produces no playable DX11 executable. Direct DX8 callers still require startup and pass migration after the link closes.

Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed without CRC mismatches. Generals, Zero Hour and the installed Contra DX8 executable passed windowed startup and shutdown. The installed Contra EXE has SHA-256 `58CE8F05F22E4B8E05CF051DCA002F50AF298FCA090D592EEC488DD9D9173D0F`. The diagnostic has SHA-256 `9BACBE34C7C07EC0A31646793A3C3AB8D767D7CDC80572B1718FBF704FFB8700`. Logs, the link probe configuration and rollback are in project backup `GFX13e2-RendererLink-20261130-204520Z`. For manual acceptance, check menu text, translucent panels, the skirmish radar and the disabled command buttons. Restore `mod-rollback/generals.exe.before` after closing the game for local rollback. Revert the DX11 entry points before the shared W3D draw change for source rollback.

The owner accepted the installed Contra DX8 build. Panel transparency, radar and grayscale command icons displayed correctly in the manual check.

### Frame capture through Renderer

Screenshots and legacy movie capture now consume CPU-owned pixels from `Renderer::Read_Back_Buffer`. The DX8 backend uses the existing back-buffer copy, and the DX11 backend stages its current color target. DX11 normalizes the swap chain's RGBA pixels to the W3D capture layout. The shared converter handles 32-bit and RGB565 input, row pitch, channel order, and optional gamma. JPEG and PNG still use the existing asynchronous writer. The legacy AVI path uses the back-buffer dimensions and DWORD-aligned bottom-up BGR rows. It skips mismatched frames if the capture resolution changes during recording. File extensions, shortcuts and game data formats are unchanged.

The tested source was `39216a4b2e9c6f9f02b3478f5925774110af338d`, dependent on `6e864d4053b89bc585589354f4b55a9a3396a835`. Both games and both editors built in Win32 Release. CTest passed 588 cases. Three strict replays completed at their reference markers with zero CRC mismatches. Generals, Zero Hour and the installed Contra DX8 executable passed windowed startup and shutdown.

The DX11 diagnostic verified the back-buffer readback, pixel colors and alpha, RGB565 conversion and bottom-up padding on hardware and WARP. Startup error and restart cases, both stock DDS checks, and standalone lifecycle and resource checks also passed. Enable `RTS_BUILD_DX11_STARTUP_CHECK` for the diagnostic and run it with `-dx11-startup-check hardware` or `-dx11-startup-check warp`. Use the default build option `OFF` for DX8. With only the DX11 renderer archive selected, the game link probe went from 109 to 108 unresolved decorated `Renderer` symbols. The only removed dependency was `Copy_Back_Buffer`. Normal game startup through DX11 still requires the remaining renderer entries and migration of direct DX8 callers.

The installed Contra DX8 executable has SHA-256 `1AF7967B3CCA73028A3FE903EA9341AEA5DBF97D9C4DB758A1C8A36B5DA0FCBF`. The DX11 diagnostic has SHA-256 `BB8842C4F9312D8F1FB9B5E49BBFF2206D8110536566A0402F0C811BFDB14B17`. Build logs and rollback are in project backup `GFX13e2-FrameReadback-20261130-210238Z`. In a Contra skirmish, use F12 and Ctrl+F12. Check the new JPEG and PNG for the map and HUD, channel order, orientation and dimensions. Legacy AVI encoding was not exercised. Restore `mod-rollback/generals.exe.before` after closing the game for local rollback. Revert the DX11 capture commit before the shared capture commit for source rollback.

The owner accepted the installed Contra DX8 build. F12 saved JPEG and Ctrl+F12 saved PNG. Both screenshots showed the map and HUD with the expected colors, orientation and dimensions.

### Windowed DX11 display modes

`RenderDeviceDescClass` contains presentation data shared by the games and W3DView. DX8 keeps the adapter caps and identifier inside its enumeration and preserves the existing mode order, duplicate filtering and validity checks. The options menu applies the same width and bit-depth filters. The DX11 renderer snapshots the window's monitor modes with `EnumDisplaySettingsW` during initialization. Hardware and WARP share that list of distinct 32-bit resolutions because both present to the desktop in a window. An unspecified selection uses hardware on initial creation and preserves the current driver after creation. Switching drivers and fullscreen remain unsupported in this DX11 implementation. The slice changes no game data or persistent settings formats. [Windows display mode API](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-enumdisplaysettingsw)

The tested source was `1eddec9b941881e412de094279f2c05b8fff077a`, dependent on `5de4490fc153c31725829e2797eb16d80f47e747`. The standalone DX11 renderer smoke passed with `--failures` and `--warp --failures`. Each run enumerated 26 distinct resolutions on this monitor before creating a device. The runs checked profile metadata, first frame, rejection of fullscreen and driver cycling, window resize and rollback, minimize/restore and restart. Smoke EXE SHA-256 is `E2869C5440670B28DBB5CC2905A59576E88539FE621788AF7F3CBF0D2751142A`. The separate Zero Hour diagnostic passed all seven startup cases and all six stock DDS cases. The exclusive game link probe went from 108 to 103 unresolved decorated `Renderer` symbols. This includes explicit rejection entry points for driver cycling and fullscreen toggling. The normal Zero Hour executable still uses DX8.

Both games, both World Builders and both W3DView variants built in Win32 Release. CTest passed 588 cases. Three strict replays completed at their reference markers with zero CRC mismatches. Generals, Zero Hour and the installed Contra DX8 EXE passed windowed startup and shutdown. W3DView runtime and moving the DX11 window between monitors were not exercised. The installed Contra EXE has SHA-256 `F758878224A372318C6242A372CB597F9F43F10590798576D3E0E7E84B51D453`. Logs and rollback are in project backup `GFX13e2-DisplayModes-20261130-211446Z`.

For manual acceptance, open the fullscreen Contra options menu and verify that the current and usual resolutions are listed once. Apply a smaller supported resolution and confirm it, then reopen `Options` and restore the original resolution. Check that the selected resolution matches the active mode and that the menu responds after each change. For local rollback close the game and restore `mod-rollback/generals.exe.before`. For source rollback revert the DX11 mode commit before the shared descriptor commit.

The owner accepted the installed Contra DX8 build. The resolution list had no duplicates, changing and restoring the display mode worked, and menu buttons remained responsive.

### W3D texture sampler states

W3D resolves per-texture minification, magnification, mip filtering and U/V addressing for both backends. DX8 sends the same filter and address settings in the existing order. The DX11 renderer stages sampler changes per W3D slot and binds the pixel-shader slots together at `Apply_Render_State_Changes`. The 2D pass uses the same device-owned state cache with the sampler resolved for its texture. Both DX11 paths translate mixed legacy anisotropic filter combinations to linear where required. The underlying cache retains strict native descriptor validation and preserves the previous binding if a batch cannot be resolved. Sampler settings survive a resize and return to defaults with a new device. The slice changes no game data or persistent settings formats. [D3D11 sampler descriptor](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_sampler_desc)

The tested source was `121f65d289eea89553f1cbd16dce2accd200c109`, dependent on `8f0bd5f2127e88dd45ea405e3f1136bc436fcccb`. The lifecycle smoke verified independent slots, anisotropy, mixed-filter conversion, U/V/W and ARGB border mapping, invalid stage and descriptor rejection, rebinding after resize and defaults on a fresh device. Hardware and WARP passed. The resource smoke passed on both after moving legacy conversion outside the strict cache. The existing diagnostic also passed seven startup cases and six stock DDS cases. The exclusive game link probe went from 103 to 93 unresolved decorated `Renderer` symbols. This includes the sampler implementation of `Apply_Render_State_Changes`. Binding the other 3D states and starting the game through DX11 remain open.

Both games, both World Builders and both W3DView variants built in Win32 Release. CTest passed 588 cases. Three strict replays completed at their reference markers with zero CRC mismatches. Generals, Zero Hour and the installed Contra DX8 EXE passed windowed startup and shutdown. The installed Contra EXE has SHA-256 `A36C81BA2233A5BD77DCFFDC3D686CE9A966898CD22235A88C2B0F7C9B2109AD`. The lifecycle smoke EXE has SHA-256 `B34C25A3FD71444ABD4898BB2B72C712D0C8D2200B656DB810976F0CE8195F0D`. Logs and rollback are in project backup `GFX13e2-SamplerStates-20261130-212501Z`.

For manual acceptance, load the same Contra skirmish with `TextureFilter = Bilinear` and then with `TextureFilter = Anisotropic` and `AnisotropyLevel = 8`. Compare terrain, building textures, and HUD icons while moving and zooming the camera. Restore the original `Options.ini` values after the test. For local rollback close the game and restore `mod-rollback/generals.exe.before`. For source rollback revert the DX11 sampler entry points before the shared sampler and device cache commit.

The owner accepted the installed Contra DX8 build after running Nova Beach with bilinear filtering and 8× anisotropic filtering. Neither run showed flickering or missing textures. The original options were restored to `TextureFilter = Bilinear` and `AnisotropyLevel = 2`.

## Grouped 13e.2 candidate

The candidate continues from `13a11dee1584a01387c10de74ad9fbe79c383ed0` on `graphics/gfx-13e2-game-dx11`. Fork main was `d28c36b2bec4c86b8e8b8c08fc18cf40e03dd0ab` at synchronization. The grouped development decision is recorded on [issue #125](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7292653133).

| Package | Implemented and checked | Remaining dependencies |
| --- | --- | --- |
| A. Resources and device | `c510dc7d9072f0bff404b12d32b8bab01a8676e9` attaches DX11 color and matching D24S8 depth transactionally. `077d92c3bcd4f33161da10a829d829726c87fc36` connects sampled render targets, procedural 2D textures, back-buffer and uncompressed mip surfaces, and partial writes. `62277cd1c13de109dd57a6c8c35885be9db5e336` exercises these paths. | Legacy file-backed and dimension-created `SurfaceClass` constructors, differing-format or scaled copies, and explicit W3D `ZTextureClass` remain native DX8 routes. The experimental DX11 targets use 32-bit color with one sample. The W3D texture loader and material preset lifetimes still need integration with normal DX11 startup. |
| B. World geometry and states | `90146b84b02efe1713efc04ef8b33a6f21074163` binds depth, stencil, blend, write masks and rasterizer through the device state cache. `1df44660e3a0e524315c38540d7c52001e775371` connects the existing W3D rewritable-buffer entry points to DX11 and retains untouched ranges. | Dynamic and mesh VB/IB ownership, layout selection and indexed submission. Apply world/view/projection, material, light, fog, alpha and texture-stage configuration to the existing DX11 shaders. Route texture and draw commands through the selected backend, including the terrain and shadow call sites. |
| C. First game frame | The exclusive archive probe now reports 51 unresolved `Renderer` symbols, down from 93. The link still fails. | Finish the renderer link and audit direct DX8 references reached from `WinMain`, `GameMain`, W3D and map initialization. Enable a separately named Zero Hour DX11 build only after it links. Check that normal game startup loads and presents a textured scene and interface through W3D. |

The A sources built both games and both World Builders in Win32 Release. CTest passed 588 cases and all three strict replay runs completed without CRC mismatches. The DX11 startup diagnostic passed on hardware and WARP, with rejection of a mismatched depth resource, output/read alias handling, restoration of the back buffer, an in-place surface region write and a zero-initialized lower mip. The lifecycle and resource standalones also passed on both drivers. Evidence is in `Backups/GFX13e2-PackageA-20261201-064930Z` under the project root.

For B, the exclusive archive and matching standalones were built at both checkpoints. Both drivers passed native state inspection, resource checks and byte-for-byte readback of rewritten vertex and index ranges. The checks include rejection of deferred-context writes and preservation of the previously submitted contents. The combined manual DX8 check, the complete B runtime and the first game frame remain untested. Evidence and decorated link symbols are in `Backups/GFX13e2-PackageB-Pipeline-20261201-065641Z` and `Backups/GFX13e2-PackageB-Buffers-20261201-070128Z`. The previous accepted Contra EXE is the installed build.

### Combined validation matrix

| Checkpoint | Automated or local verification | Manual acceptance |
| --- | --- | --- |
| A resources | Hardware and WARP target allocation, attachment, invalid depth and rollback, mip mapping and copy, device restart. Preserve existing replay and format checks. | Cover shared DX8 water, projected shadows, radar and texture reload in the combined run. |
| B world draw | Actual indexed drawing from immutable, rewritable and streaming W3D buffers. Compare pixels for transforms, UV, material/fog, texture filtering, alpha, depth/stencil and render-target switches. Run on hardware and WARP. | Cover terrain, shoreline, shadows, static and animated geometry, particles, the interface and both zoom thresholds in the combined run. |
| C first frame | Exclusive game link and separate DX11 executable. Record backend and HRESULT, reach `GameMain`, load a Zero Hour skirmish and present its first frame with map and interface. Check restart and renderer creation failure. | Run the combined comparison against DX8 with matching settings and assets. Apply the 13e.3 acceptance gates below before preparing an integration into main. |

Source rollback proceeds from C to B to A. Within this candidate, revert the B buffers commit, B state commit, A diagnostic, A W3D resources and A device attachments in that order. Maintain the accepted DX8 reference for gameplay comparisons. Device API details are documented in [D3D11 output merger binding](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-omsetrendertargets).

## First rendered Zero Hour match

Win32 Release candidate `08fae6f211b29eedf30451631234af3626655db3` on `graphics/gfx-13e2-game-dx11`. The experimental EXE SHA-256 is `60A658BD62F43177A0091FEBE0A2BFB0FDAF28A0CCF0E181CA38898B6787F7D6`.

| Source commit | Scope |
| --- | --- |
| `a1ed141bfd6be217c9ea8ad8d1fe474938b11105` | Draw indexed W3D geometry with the DX11 fixed-function programs, material, transforms, texture stages and pipeline state. The startup diagnostic passed a textured-triangle pixel check with nonzero VB and IB offsets on hardware and WARP. |
| `eab2a80308765801d2fb8bb0695aa3577aceea10` | Link one DX11 Renderer into a separately named Zero Hour game. Run the normal game startup, initialize W3D materials and texture loading, and allocate the UI's offscreen surfaces. |
| `e40be87ede3e72046dde046997eacd86ea803cbf` | Use the existing W3D terrain atlas and heightmap geometry for two-layer terrain. Submit rigid and CPU-skinned mesh base passes. Upload surface-backed textures, including recolored assets, with CPU-generated mips. |
| `08fae6f211b29eedf30451631234af3626655db3` | Draw status-circle and screen-fade geometry and route staged particle and trail draws away from the legacy CPU sorting queue. Log the first textured UI and world presentation. |

The opt-in build uses `-DRTS_BUILD_ZEROHOUR_DX11_EXPERIMENTAL=ON -DRTS_BUILD_ZEROHOUR_TOOLS=OFF`, targets `z_generals`, and produces `generalszh-dx11.exe`. The default option remains `OFF`. Launch the separate executable from a Zero Hour runtime directory with `-useCwd -win -quickstart -noshellmap`. Add `-jobs -1 -replay "<absolute replay path>"` to replay a match in the standard game. A capture path prefix in `RTS_DX11_CAPTURE_WORLD` saves a BMP before presentation on the 45th frame that submits both textured world geometry and textured UI. Use a short writable prefix.

| Check | Result |
| --- | --- |
| DX11 game launch from the stock runtime | Windowed startup at 2560×1440 with `-noshellmap`, menu rendering, and exit code 0 after window close. The requested MSAA mode was unavailable. |
| Rendered stock Zero Hour replays 3 and 4 | `Present` returned `S_OK` at 800×600 with textured world geometry and UI. In both captures the terrain, 3D models, HUD and minimap are visible. Both ran for 15 seconds without a render error or spontaneous exit. The harness terminated replay mode after the observation window. Full replay completion and CRC equality were outside this check. |
| DX8 default build on the same source | Both games and both World Builders built. Both CTest suites passed, with 294 GoogleTest cases each. Stock Zero Hour DX8 opened its window and closed with exit code 0. |
| Manual Zero Hour acceptance | Pending. Start a fresh stock skirmish, inspect the terrain, buildings, units, minimap, button labels and command panel, move the camera, then open a second match and exit. Some notification backgrounds in the replay captures have no visible text. |

The DX11 candidate covers windowed single-sample rendering. The first-match path lacks full support for the DX8 shadow and occlusion passes, fog of war, water and shoreline, tracks, terrain decals, roads, bridges, trees, heat distortion, terrain noise and three-way terrain blends, and per-polygon transparency sorting. UI text and visual parity, fullscreen, production resource lifecycle, performance, mod and LAN testing remain 13e.3 gates. Logs and captured frames are under project backup `Backups/GFX13e2-WorldDraw-20261201-071951Z`. The tested mod EXE retains its previous SHA-256 `A36C81BA2233A5BD77DCFFDC3D686CE9A966898CD22235A88C2B0F7C9B2109AD`. For source rollback, revert the four source commits above in reverse order. To run the local DX8 reference, use the normal `generalszh.exe` with the same stock game data directory.

## Text and terrain shroud follow-up

The owner confirmed the first DX11 gameplay check and reported missing text and fog of war. The follow-up candidate `ffa8dc11364f276b9ab34a3f6119dd61eed4dee1` is Win32 Release with EXE SHA-256 `FD1DF9EAE94A50E611C5E638D0638FCEA61F2F96D20D2A15F43296AB52FC90AE`.

- `2dfb9d1b492b1c58a31b91d9f421f8c143228aaf` publishes W3D screen dimensions after successful DX11 device selection and resize. The font texture already contained valid glyph alpha. The missing initial dimensions made the sentence geometry non-finite. Cyrillic menu labels, replay HUD and the skirmish results were visible after the fix.
- `84d3c51009fa39ec7675444308f078910384bfd2` projects the existing shroud texture onto the terrain using the same cell dimensions, offsets and border texels as DX8. The terrain-only pass preserves the depth buffer and restores ordinary texture coordinates. Unit visibility rules, renderer-independent shroud data and game file formats are unchanged. Terrain shroud was visible on “Альпийский штурм (2)” around the revealed player base, including after camera zoom. Re-exploration and shading on props near the boundary remain visual acceptance cases.
- `ffa8dc11364f276b9ab34a3f6119dd61eed4dee1` routes `Line3DClass` through the active renderer. The prior skirmish crashed in `DX8Wrapper::Set_Vertex_Buffer` during combat. The new candidate reached the stock skirmish results screen against a standard AI after more than ten minutes of game time and closed normally. The DX11 log contains successful presentations plus the expected unsupported MSAA notice.

Both games and both World Builders built in the default configuration, and both CTest suites passed all 588 GoogleTest cases. The new DX11 EXE and logs are in `Backups/GFX13e2-WorldDraw-20261201-071951Z/font-shroud-candidate`. The previous DX11 EXE remains in the adjacent `candidate-shell` directory and the installed Contra DX8 EXE retains its previous hash. For source rollback revert these three commits in reverse order.

The owner confirmed that the manual checks passed for the DX11 follow-up candidate `ffa8dc11364f276b9ab34a3f6119dd61eed4dee1`.

## Windowed MSAA

Win32 Release candidate `2114c905971e419358e1ba68b0a3cdbc13d01b4d` on `graphics/gfx-13e2-game-dx11`. Experimental EXE SHA-256 `8BFBA19EF46010ED273589FD436A4A86710B7D0DD7B9CC854775B459990FD21B`. Build settings are the same as for the first rendered match. Evidence and the executable are in `Backups/GFX13e2-MSAA-20261201-084016Z`.

The experimental renderer now reads the existing `Options.ini` key `AntiAliasing` at startup. The supported requests are 0, 2, 4 and 8. The window uses the highest supported count at or below the request, or single-sample rendering if multisampling is unavailable. Sample count and quality are matched for the default color and depth/stencil targets. The swap chain and sampled offscreen textures remain single-sample. The backend resolves scene color before presentation and back-buffer readback. A resize preserves the active sample count and restores the previous usable targets when DXGI rejects the resize. The startup log records both requested and active counts. The existing preferences and game data formats are unchanged. [D3D11 sample-count support](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-checkmultisamplequalitylevels) · [D3D11 resolve](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-resolvesubresource)

| Check | Result |
| --- | --- |
| Startup diagnostics on hardware and WARP | Off, 2×, 4× and 8× passed. Readback found no intermediate edge pixels with AA off and found intermediate edge pixels in each active MSAA mode. Same-size offscreen isolation, a mismatched depth rejection, swap-chain resize failure and recovery, and a successful resize passed. Hardware and WARP repeated runs passed after the injected startup failure. |
| Zero Hour DX11 game | The menu presented at 2560×1440 with 2× and closed normally. Stock replay 3 presented at 800×600 with 4×, with terrain, models, minimap and HUD visible in the resolved BMP. The harness terminated replay mode after a 24-second observation. Replay completion and CRC equality were outside this check. |
| Default DX8 | Both games and both World Builders built. All 588 GoogleTest cases passed via CTest. Stock DX8 Zero Hour opened and closed normally. The installed Contra EXE hash was verified against its prior value. |
| Manual | Pending. Compare one fixed view in a stock skirmish with `Анти-Альязинг` set to `Выкл.` and `Высокий` (4×), restarting for each setting. With 4× active, resize the game through the options menu and restore the starting resolution. Check the visible interface and map in F12 JPEG and Ctrl+F12 PNG captures. |

MSAA applies at startup in the windowed experimental game. The stock Russian localization labels 2× as `Низкий` and 4× as `Высокий`. The stock Russian and English CSFs lack `GUI:AntiAliasing3` for 8×. To request 8× for a direct test, set `AntiAliasing = 8` in the user's `Options.ini` with the game closed and restore the previous value afterwards. Fullscreen and Debug Layer validation remain under the 13e.3 acceptance gates. For rollback, use the previous experimental EXE or revert the source commit above and rebuild the experimental target.

The owner confirmed the windowed MSAA manual checks for `2114c905971e419358e1ba68b0a3cdbc13d01b4d`. The same test report identifies visible terrain texture noise at very high camera zoom-out. The exact height and whether DX8 exhibits the same effect remain unverified.

### Follow-up on distant terrain texture shimmer

Track under the GFX 13e.3 visual compatibility gate and issue #125. Reproduce in a fixed scene with matching camera, resolution and game settings on DX8 and DX11. Include camera movement, the existing 2400 and 3000 zoom reference points, and the distance where the effect first appears. Compare bilinear and 8× anisotropic filtering with MSAA off and at 4×. Inspect the terrain atlas mip chain, the sampler bound for each terrain pass and any mip bias or detail-layer contribution before choosing a fix. Acceptance requires reduced distant shimmer while retaining comparable terrain detail at ordinary camera heights.

## Borderless fullscreen game presentation

Win32 Release candidate `8440461d6200a74a3c072c628dfd08da0d1e341f` on `graphics/gfx-13e2-game-dx11`. Experimental EXE SHA-256 `AD355B35E25735C59F4C2CAFD1727D2BB20E86FA2C34CC9AEE37CD8297123FD7`. The executable and local test logs are in `Backups/GFX13e2-Fullscreen-20261201-085541Z`.

The experimental Zero Hour game uses a borderless window for `-fullscreen` and a framed window for `-win`. `Alt+Enter` switches modes on the existing DX11 device and restores the window frame and position on return. The display stays at its desktop mode. The game resolution sets the buffer size and display coordinates, and borderless presentation scales the frame to the monitor. Zero Hour mouse clicks, motion and wheel positions map back to the game resolution. If the aspect ratios differ, the image stretches to fill the screen. The shared Win32 wheel path also decodes signed desktop coordinates. Saved game and preference formats are unchanged. The exclusive DXGI probe returned `DXGI_ERROR_NOT_CURRENTLY_AVAILABLE` on the test display. [DXGI fullscreen availability](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-setfullscreenstate)

| Check | Result |
| --- | --- |
| Game launch | The stock runtime started with `-fullscreen` and `-win` at 1280×720 with 2× MSAA. Both menu launches exited cleanly. The fullscreen client covered 2560×1440. |
| Interactive shell | At 1280×720 and 1024×768 the menu accepted clicks, including confirmation of the resolution change. Alt+Enter switched in both directions at 1024×768. After Alt+Tab and reactivation, the options button opened and 2560×1440 could be selected and confirmed. User options were restored byte-for-byte. |
| Fullscreen game frame | Stock replay 3 presented textured terrain and UI at 1280×720. The captured BMP is 1280×720 and shows terrain, minimap and HUD. The harness stops the replay after 20 seconds. Completion and replay CRC are outside this check. |
| DX11 startup diagnostic | Hardware and WARP pass, including the existing 0/2×/4×/8× MSAA, offscreen isolation and resize rollback cases. The injected startup failure is reported as expected. |
| Default DX8 | Both games and both World Builders build. Both CTest suites pass, 588 GoogleTest cases total. The installed Contra EXE hash matches its prior value. |
| Standalone legacy smoke | Blocked at compile time. The existing target omits game renderer header dependencies and shared definitions such as `MAX`, `MIN` and `ARRAY_SIZE`. The fullscreen lifecycle expectations in its source are updated. |
| Owner acceptance | PASS. The owner confirmed the requested in-game test of the fullscreen candidate `8440461d6200a74a3c072c628dfd08da0d1e341f`. |

Launch from the stock Zero Hour test runtime with `-useCwd -fullscreen -quickstart -noshellmap`. To roll back, run the previously accepted windowed MSAA executable or revert the source commit above and rebuild the experimental target.

## Experimental game device-loss handling

Win32 Release candidate `c0aee6d24f83efdd96302393946f421eaef60805` on `graphics/gfx-13e2-game-dx11`. Experimental EXE SHA-256 `CF67EDCBB67F4E793990BC8AE0AFE6B7DE887582B911E3DE840B49D5DA4B3BFD`. The artifact and test logs are in `Backups/GFX13e2-DeviceLoss-20261201-093359Z`.

The DX11 renderer latches the first device-loss failure and logs the failed operation, its HRESULT and the driver removal reason. Zero Hour exits the game loop, cancels remaining rendered replay playback and releases game and GPU resources before showing the restart dialog. The process returns code 1. This is orderly termination. Device recreation within the same process, automatic backend switching and recovery of an active match are outside this implementation. The experiment adds no game data or preference formats. [D3D11 removal reason](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11device-getdeviceremovedreason)

| Check | Result |
| --- | --- |
| Synthetic reset in fullscreen stock replay 3 | PASS. DX11 logged a successful presentation with textured world and UI, then received the synthetic `DXGI_ERROR_DEVICE_RESET` from the present path. The error dialog showed `0x887A0007` once. Closing it ended the process with code 1 and created no crash dump for its PID. The hardware device stayed active during the test. |
| Fresh ordinary game launch | PASS. The same candidate presented the stock shell and closed with code 0 when launched without fault injection. |
| Hardware and WARP startup diagnostics | PASS. The existing target, MSAA, readback and resize rollback checks passed. The separate injected startup failure returned code 1 and both subsequent fresh runs passed. |
| Standard DX8 | PASS. Both games and both World Builders build. Both CTest suites pass, 588 GoogleTest cases total. The installed Contra EXE hash matches the preceding package. |
| D3D11 Debug Layer and live objects | BLOCKED. The experimental game accepts `RTS_DX11_DEBUG_LAYER=1` and logs the layer status. If enabled, shutdown requests a detailed live-object report in the debugger after releasing the context and device-owned resources. The local runtime reports the SDK layer unavailable. The same requested run presents and shuts down without the layer. |
| Genuine device removal or driver reset | NOT TESTED. The synthetic reset exercises the game boundary and orderly shutdown. It does not exercise hardware invalidation or resource release on a physically removed device. |
| Owner test | PASS. The owner confirmed both scenarios in `Test-DX11-DeviceLoss.cmd` for `c0aee6d24f83efdd96302393946f421eaef60805`. |

For a shell-only synthetic reset, set `RTS_DX11_TEST_DEVICE_REMOVAL=1`. The `world` value waits for a successful present with textured world and UI. Both values simulate a failing HRESULT in the experimental executable and can be used without changing system graphics settings. For rollback, run the accepted fullscreen executable or revert the source commit above and rebuild the experimental target. [D3D11 live-object report](https://learn.microsoft.com/en-us/windows/win32/api/d3d11sdklayers/nf-d3d11sdklayers-id3d11debug-reportlivedeviceobjects)

## Terrain atlas minification

Win32 Release candidate `2af5dd677966ea7b953cdcd8d78db192eaa9ac42` on `graphics/gfx-13e2-game-dx11`. Experimental EXE SHA-256 `1DE968AA8056B152201AE01DA0CC2729CBF0662D7FC2354068BB278FCC1DC6A1`. Baseline DX11 executable is the accepted device-loss candidate. Both executables, the standard DX8 reference, `Compare-Terrain.cmd` and the test logs are in `Backups/GFX13e3-TerrainMips-20261201-095117Z`.

The DX11 terrain atlas previously allocated only mip 0 and forced the sampler to use it for the base and blend passes. DX11 now stages and publishes the three atlas levels using the existing 64, 32 and 16 pixel tile images. The shared atlas writer keeps each class's wrapping border at four, two and one texel respectively. The DX8 path calls the same level-zero writer and retains its existing DX8 mip generation and LOD path. DX11 selects the levels through the same terrain-specific point or trilinear policy as the DX8 base terrain stage. Camera limits, map formats and MSAA settings are unchanged. [Mip filtering](https://learn.microsoft.com/en-us/windows/uwp/graphics-concepts/texture-filtering-with-mipmaps)

| Check | Result |
| --- | --- |
| Matched DX11 frame pairs | Both versions present the map and HUD at 800×600, MSAA off and game time 00:01.15 in stock replays 3 and 4. In the two recorded terrain crops, mean adjacent-pixel luma difference drops from 12.95 to 5.19 on snow and from 16.27 to 5.17 on sand. These are spatial comparisons. |
| Extended zoom in stock replay 3 | Both DX11 versions reach a whole-map view with the same two scroll inputs. Snow and roads appear less grainy in the candidate. A fine pattern remains on the rock border at the farthest view. Both versions report the same pre-existing rendered replay CRC mismatch at frame 110. Use this fixture as visual evidence only. |
| Standard DX8 | Both games and both World Builders build. Both CTest suites pass, 588 GoogleTest cases total. The three strict DX8 replays complete at their reference markers with zero CRC mismatches. Installed Contra EXE hash matches its prior value. |
| Owner test | PASS. The owner confirmed that DX11 terrain mip selection visually matches the DX8 reference in the comparison build for `2af5dd677966ea7b953cdcd8d78db192eaa9ac42`. |

Further reduction at maximum zoom may need additional atlas levels or a different border scheme. Below mip 2 the existing atlas would have less than one texel of border. For rollback use option 1 in the comparison launcher, or revert this code commit and rebuild the experimental target.

## Water, shorelines and weather particles

Zero Hour Win32 Release code candidate `08e13f783eedc8caf02ccc5ced2d931a2ecce573` on `graphics/gfx-13e2-game-dx11`. The candidate contains the independent water commit `699874ab024ee3aa7c92ab24aa52aa267ea7170a` followed by the snow fix. The DX11 executable SHA-256 is `6C718061474B0AF0010BFBBF844395D625FF7091BE662C442972154408322020`. The DX8 reference SHA-256 is `4D435BBB1DCF613C1DB45204957B3A17678698E2C7F5FF4B7F648B6659921BC7`. Both executables, `Compare-Water.cmd` and the logs are in `Backups/GFX13e3-Water-20261201-101035Z`.

- Flat and river surfaces reuse the existing polygon triggers, tessellation and animated UVs in `W3DWater.cpp`. Flat water uses terrain's projected shroud and the existing shoreline depth mask in framebuffer alpha. Rivers reuse per-vertex shroud and the existing edge-alpha texture. Water leaves destination alpha available for subsequent surfaces. The legacy reflective passes, river sparkle/noise shaders and deforming grid remain DX8 dependencies.
- The first DX11 attempt on Winding River failed with access violation `0xc0000005` in `W3DSnowManager::render` when it dereferenced DX8 device capabilities. `river-initial.dmp` and `river-initial-stack.txt` preserve the evidence. DX11 now uses the existing camera-facing snow quad path. It allocates batch indices through `Renderer` and restores the preceding view matrix when done. DX8 continues to use its point sprites on supported configurations. No map, asset, INI or replay format changes are needed.

| Check | Result |
| --- | --- |
| Experimental DX11, Bombardment Beach | The water-only build shows animated water, a smooth sand transition and darkened water under shroud in a stock 1280×720 windowed skirmish. |
| Experimental DX11, Winding River | Final candidate launched through option 1, rendered the river during a stock 1280×720 skirmish, reached the results screen and exited normally through the menu. Snowflake appearance and matching DX8 opacity remain open for owner comparison. |
| Default DX8 | Win32 Release Generals, Zero Hour and both editors link. CTest passes both suites, 588 GoogleTest cases total. The three strict DX8 replays finish at their reference times with zero CRC mismatches. Installed Contra executable SHA-256 matches the accepted prior build. |
| Owner test | PASS. The owner accepted the water, shoreline and weather package after the manual checks for code candidate `08e13f783eedc8caf02ccc5ced2d931a2ecce573`. No additional comparison measurements were provided. |

Both launcher options opened the stock game and returned exit code 0 after exiting through its menu. For source rollback, revert the snow commit and then the water commit, or revert either change independently if only that subsystem needs to be removed.

## Terrain tracks and scorch marks

Win32 Release candidate `f18d1aa3b2243e30569126caa915f0041db4b4f2` on `graphics/gfx-13e2-game-dx11`. The two independent code commits are `9d43f1ec5` for scorches and `f18d1aa3b` for tracks. The DX11 executable SHA-256 is `03FC949CDF2B4E432F4DC56FDFABFDB40EBBC0E2682F36A7463A7798A4FFD876`. The DX8 reference SHA-256 is `50D47604A5F3D45BEC6FA6D2661E8BAACE039F11B8E5E331AF94C9C9BDFDB3BB`. Both binaries, launcher, captures and logs are in `Backups/GFX13e3-TerrainMarks-20261201-103210Z`.

- `HeightMap.cpp` uses the existing persistent and dynamic scorch renderer, then flushes vehicle tracks before the terrain shroud pass. It binds the terrain's mesh state again for the shroud. The terrain pass limits these marks to RGB writes, leaving framebuffer alpha available for the water shoreline.
- `W3DTerrainTracks.cpp` retains the existing strip tessellation, blend, culling and fading. Tracks share a single index pattern and reuse the per-track base vertex. DX11 uploads the visible range through `Renderer`. DX8 retains the dynamic vertex buffer allocation and full-span lock. No game data, file formats, or simulation changes are required.

| Check | Result |
| --- | --- |
| Standard DX8 | Win32 Release games and both editors link. CTest passes both suites, 588 GoogleTest cases total. All three strict DX8 replays end at their reference markers with zero CRC mismatches. Installed Contra EXE SHA-256 matches its previous value. |
| Experimental DX11 | Both comparison CMD options open the appropriate executable and return exit code 0 after closing the game window. Both stock replay scenes present terrain and HUD at 800×600. Captures are from game time 00:01.15 and do not establish track/scorch visibility or complete rendered replay CRC. |
| Owner test | PASS for code candidate f18d1aa3b. Vehicle tracks and scorch marks were visible. Neither flickered when zooming. Both cleared after loading another map. |

Both changes are confined to terrain marks. For source rollback, revert the corresponding code commit and rebuild the experimental executable.

## Zero Hour bridges and construction overlays

Win32 Release code candidate `70d3803ccddb5f07e69107b84e9d4358bab9edd1` on `graphics/gfx-13e2-game-dx11`. DX11 executable SHA-256 `50DE2CE8221FF081F07AC08EACF30B11BB17B94F4B47A1689B491B8CD9BBC529`. DX8 reference SHA-256 `04AF4CB2E54BF5FB95D75D1935DC418AF1F95719CD06868C16624D29676B94E1`. Build artifacts, the comparison CMD and validation logs are in `Backups/GFX13e3-BridgesPlacement-20261201-120331Z`.

- `7b7731aed` opens the Zero Hour bridge pass on DX11. The bridge buffer retains the existing geometry, culling and damage-state updates. The bridge deck writes depth and uses the existing terrain shroud projection. The legacy bridge cloud projection remains separate.
- `dec80d3e6` reuses both existing construction placement textures in DX11. Geometry, alpha blending, and the placement pass order are retained. The pass preserves destination alpha for shorelines.
- `70d3803cc` guards radius decal creation when the projected-shadow manager is absent. A minidump from the previously accepted terrain-marks build records `0xc0000005` reading address zero in `RadiusDecalTemplate::createRadiusDecal`. Its CodeView signature matches the archived EXE and PDB. The guard preserves the logical decal state while omitting its visual marker until the projected-shadow pass is supported. Game data and formats are unchanged.

| Check | Result |
| --- | --- |
| Stock DX11 skirmishes | With both rendering commits, the occupied placement area beside the China command center displays red on Alpine Assault. A nuclear reactor placed on open ground completes. Two successive map loads succeed. Winding River shows bridge decks and supports over the river during high zoom, with shroud visible. |
| Final DX11 candidate | Opens through the comparison CMD and exits with code 0. Both stock replay fixtures present world and HUD. The harness stops each replay after its captured frame. The specific ability-targeting path, bridge traversal, and bridge damage or repair require a manual check. |
| Default DX8 | Both games and both editors link. CTest passes both suites, 588 GoogleTest cases total. The three strict DX8 replays finish at their reference markers with zero CRC mismatches. Installed Contra EXE SHA-256 matches the preceding build. |
| Owner test | PASS for code candidate 70d3803cc. The owner accepted the combined bridge, construction placement and ability-targeting checks. |

For a local comparison use option 2 in `Compare-BridgesPlacement.cmd`. For source rollback revert the corresponding commits and rebuild. The radius decal guard is independent of bridge and building placement rendering.

## Zero Hour roads and the third terrain layer

Win32 Release code candidate `fedd49a8488ee0d11ce508744d29e7d4d1c5a5dc` on `graphics/gfx-13e2-game-dx11`. DX11 executable SHA-256 `1E977C69C7A2E90E56908F64257CF3D05F9D94358C441650B960D656741FFD71`. DX8 reference SHA-256 `707017D17B1D03894A49CA3EDE72CB64808E0D14D7285AA07320E7A30083439D`. The binaries, comparison CMD and validation data are in `Backups/GFX13e3-RoadsTerrainBlend-20261201-122506Z`.

- `469938c1c` draws the existing extra blend geometry in DX11 using the same atlas and filtering as the first two layers. The alpha, tile orientation and draw extent come from the map's original blend data. The diagnostic white-tile mode keeps the same meaning.
- `fedd49a84` draws the existing road segments, curves and junctions in their original stacking order. DX11 creates buffers on demand for visible road types and reuses them across camera movement. Roads and the third terrain layer draw before the terrain shroud and preserve destination alpha. The two legacy cloud and lightmap projections are still absent on these DX11 passes. No changes to formats, game assets or simulation are needed.

| Check | Result |
| --- | --- |
| Matched DX11 frame pairs | Both versions present the terrain and HUD at 800×600 and game time 00:01.15 in stock replays 3 and 4. Replay 3, Tournament B, shows the asphalt curve, lane markings and shoulders in the candidate. A 25,380-pixel crop of that area changes in 16,753 pixels. The stock map contains 125 road segments and 974 tiles with a third blend. Replay 4, Tournament Island, has no road segments and 549 tiles with a third blend. Two unobstructed terrain crops show local changes without an overall brightness shift. These are visual checks and the harness stops each replay after capture. |
| Default DX8 | Win32 Release games and both editors link. CTest passes both suites, 588 GoogleTest cases total. The three strict DX8 replays finish at their reference markers with zero CRC mismatches. Installed Contra EXE SHA-256 matches the accepted prior build. Both launcher options open the appropriate build and exit with code 0. |
| Owner test | PASS for code candidate fedd49a84. The owner accepted the combined road and third terrain layer checks. |

Option 2 in `Compare-RoadsTerrainBlend.cmd` runs the DX8 reference on the same stock game data. For source rollback revert the corresponding commits and rebuild the experimental executable.

## Zero Hour cloud shadows and terrain lighting

Win32 Release code candidate `293cd0926b0d20a0518a185810e49cbd082b0275` on `graphics/gfx-13e2-game-dx11`. DX11 executable SHA-256 `48063B10B8A4A6864D6B6F243F449AA50937073D702BA253BCC25998B3C883F8`. DX8 reference SHA-256 `157BF8F230E227E3AB7955EACE292635AD996B1F841A75BE802093D3A83E1DB8`. Binaries and validation logs are in `Backups/GFX13e3-TerrainProjections-20261201-124200Z`.

- `HeightMap.cpp` uses one RGB-only depth-equal pass for either or both existing textures after the base terrain, third blend and roads. The diagnostic white tiles, scorch marks, bridge decks and shroud draw later. Bridge deck cloud projection and reflection passes remain outside this slice.
- `W3DShaderManager.cpp` and its header expose the projection matrices through the existing Renderer view transform. DX11 reuses the legacy world scale and animated cloud offsets. The existing `UseCloudMap` and `UseLightMap` options keep their meaning. Cloud shadows follow the day/night setting. Assets, map formats, simulation and replay formats are unchanged.

| Check | Result |
| --- | --- |
| Matched DX11 captures | Stock replays 3 and 4 present terrain and HUD at 800×600. Replay 3, Tournament B, exercises all four combinations at game time 00:01.15. With both settings off, a 44,145-pixel land crop and a 2,747-pixel road crop match the previous DX11 build exactly. In the land crop the mean RGB-channel shift is −21.68 for cloud, −20.43 for light and −39.84 for both. In the road crop the shifts are −8.49, −5.22 and −13.41. World and HUD also render on replay 4 with both settings on. The rendered replay harness stops on capture. |
| Configuration isolation | `-replay` uses `Options_Instance02.ini`. The capture harness applies the four combinations there with the Custom preset and checks the restored profile SHA-256. |
| Default DX8 | Both games and both editors link. CTest passes both suites, 588 GoogleTest cases total. The three strict DX8 replays finish at their reference markers with zero CRC mismatches. Both CMD launcher options open the expected binary and exit with code 0. |
| Owner test | PASS for code candidate 293cd0926. The owner confirmed smooth cloud shadow movement, terrain lighting and no flicker while zooming. |

Launch `Compare-TerrainProjections.cmd` from the artifact directory. Option 1 is the experimental DX11 executable. Option 2 is the DX8 reference on the same stock game data. For source rollback revert `293cd0926` and rebuild the experimental executable.



## Zero Hour trees and static scenery

Win32 Release code candidate `aa4330d19b0109bbbd6fb7b8dbc96cb4137e4ce6` on `graphics/gfx-13e2-game-dx11`. DX11 executable SHA-256 `63CFF5B7060EDDC9152604351CA53A0DF17AF474390176883D3EFFE422013F95`. DX8 reference SHA-256 `49C7BA9AFE18B4AFC715FCA54E5B72C0126CD8959D94B01B13726E78EA8AD717`. Binaries and logs are in `Backups/GFX13e3-VegetationProps-20261201-130205Z`.

- `189165a61` enables the late terrain tree pass. `W3DTreeBuffer.cpp` uses the existing tree geometry, texture atlas layout and tile mip data, and publishes them through Renderer. The DX11 tree vertex program applies the original bend and push darkening and projects the shroud from the unbent position. The existing camera culling and client animation update drive this pass.
- `aa4330d19` enables the existing `W3DPropBuffer` from the DX11 terrain pass. Mesh submission supplies the projected shroud through a separate DX11 texture slot while retaining base material textures and alpha testing. Props with projected shroud are submitted directly, including those with a mesh sort level. Map data, gameplay configuration and save/replay formats are unchanged.

| Check | Result |
| --- | --- |
| DX11 Win32 Release | Four stock replay comparisons present the 800×600 world and UI. In Tournament B, the new build draws crates and clutter beside the buildings in the upper-left part of the opening view. On Twilight Flame, moving the camera south of the central bridge shows several cutout trees on the slope. The equivalent view in the prior DX11 build shows the bare slope. |
| Stock replay CRC observation | Interactive replay 1 reaches the same first mismatch in the accepted DX11 baseline and in the tested vegetation build, at tick 110 with game CRC `58718A12` and recorded CRC `10739A1E`. The stock captures are visual checks. Multiplayer playback forces vegetation on through the existing map loader, so its replay option comparison cannot validate the offline trees toggle. |
| Default DX8 | Both games and both editors link. CTest passes both suites, 588 GoogleTest cases total. Three strict DX8 replays finish at the reference markers with zero CRC mismatches. Launcher options 1 and 2 start the expected builds and exit with code 0. The installed Contra EXE hash matches the previous package. |
| Debug Layer | BLOCKED on this machine. Both DX11 builds log that the layer is unavailable. |
| Owner test | PASS for code candidate aa4330d19. The owner accepted the combined tree and static scenery test. |

The trees' projected ground shadows belong to the projected-shadow package. The live test covers tree movement after impact, props at the fog boundary and map reload. Run option 1 in `Compare-VegetationProps.cmd` for the experimental build and option 2 for the DX8 reference. Revert `aa4330d19` to remove the prop pass. For full rollback also revert `189165a61` and rebuild.



## Zero Hour ground shadows and radius decals

Win32 Release code candidate `ddd019eb332eceef40f4ac2c15aa21e27e7f3210` on `graphics/gfx-13e2-game-dx11`. DX11 executable SHA-256 `A8F1C8F773E462F34B9BBABB606E9F7C6D8E37B5AFE33940E9F820FAB0F97A1A`. DX8 reference SHA-256 `B094802E036E0CA1322EA4DEDE5F653FA28BEDEC35052F4708C47AFBF85FA46C`. Binaries and logs are in `Backups/GFX13e3-GroundDecals-20261201-132352Z`.

- `d23d4cd63` enables the Zero Hour projected-shadow manager for ground decals. `W3DProjectedShadow.cpp` uses the existing height-map geometry, culling, textures and multiplicative, alpha and additive blending. DX11 streams the existing batches with terrain depth bias and RGB writes. Object and tree shadows use the 2D Shadows option. Radius decals retain their ability-controlled opacity and lifetime.
- `ddd019eb3` preserves the explicit vertex layout in `DynamicVBAccessClass`. A temporary trace confirmed the runtime created decals while geometry upload rejected the stride because the access object reported the default two-UV layout. The single-UV upload works in the final build. DX8 retains its existing default dynamic vertex layout. No game assets, INI or replay formats change.

| Check | Result |
| --- | --- |
| DX11 stock skirmish | On Tournament B at 1280×720 and MSAA 2×, small ground shadows appear below trees near the curved road. Selecting Spy Satellite from the base USA Command Center shows its white radius across snow and asphalt when the camera is zoomed out. Right-click removes the radius. The live test uses the final candidate. |
| Default DX8 | Both games and both editors link. CTest passes both suites, 588 GoogleTest cases total. All three strict DX8 replays finish at the reference markers with zero CRC mismatches. Launcher options 1 and 2 start the expected builds and exit with code 0. The installed Contra EXE hash matches the previous package. |
| Owner test | PASS for code candidate ddd019eb3. The owner accepted the combined ground shadow and radius decal test. |

Run option 1 in `Compare-GroundDecals.cmd` for the experimental build and option 2 for the DX8 reference. Model-generated projection, volumetric shadows and stencil occlusion stay in the shadow work queue. For source rollback revert `ddd019eb3` and `d23d4cd63` in that order and rebuild.



## Zero Hour model-projected terrain shadows

- `5598a2d7d` uses the existing W3D projector camera and special render traversal to draw DX11 silhouettes from opaque mesh geometry and alpha-tested cutouts. The receiver uses the existing perspective mapping and DX11 texture stages. DX8 uses the same legacy texture-coordinate state through the renderer adapter.
- `b21f95113` caches single-sample color masks by shadow name and orientation. A caster whose orientation differs from the shared mask owns a separate mask for its pose. The game reuses the terrain height map, tile diagonals and decal streams to apply the shadow while preserving destination alpha. Map reset releases the masks. Game data and formats are unchanged.

| Check | Result |
| --- | --- |
| Win32 Release | Experimental Zero Hour DX11, both default DX8 games and both DX8 World Builders built. CTest passed all 588 GoogleTest cases. |
| DX8 replay regression | The Contra reference replay and both sides of the short LAN replay reached their reference markers with zero CRC mismatches. |
| DX11 stock skirmish and replay | The USA Command Center projected its silhouette onto the snow in Tournament B. The final candidate confirmed the effect in the recorded scene at 00:01.15 with MSAA 2×. At pixel (232, 198) the color was (136, 133, 122) with 2D shadows enabled, and (226, 222, 204) with them disabled. The prior DX11 build also measured (226, 222, 204) with shadows enabled. |
| DX8 fixture comparison | The same recorded scene opened on both the previous and current DX8 builds. Neither showed the Command Center projection at the observed camera position. DX8/DX11 visual parity for this fixture remains unconfirmed. |
| Owner test | PASS for code candidate `b21f95113`. The owner completed and accepted the model-projected terrain shadow test. |

The stock object INIs inspected contained no `SHADOW_PROJECTION` entries. The isolated `Test-ModelProjection.big` overrides only the `Shadow` value of `AmericaCommandCenter` and `AmericaVehicleHumvee` in copies of the original INI files. `Compare-ModelProjectedShadows.cmd` supplies this fixture to both renderers via `-mod`. Use Tournament B, base USA, and the War Factory to order the Humvee. Enable 2D Shadows. Remove the launch argument to run with stock data.

Artifacts are under `Backups/GFX13e3-ModelProjectedShadows-20261201-135107Z`. The final DX11 executable SHA-256 is `93DDE817FA68D280CD63E635FADB1B0469F321A89EA6D60265AC1215D479A47F`. The DX8 executable SHA-256 is `24B78C26707D0E884372AE2C4F287153E105081EB0778D96AFD30789608AD427`. The fixture SHA-256 is `3DCE9340DEE843F246280F620E0AB0AD8A85F2F76DD4783819D65C832AC395AD`. Source rollback is `git revert b21f95113` followed by `git revert 5598a2d7d`.

The masks are cached across animation frames until orientation or the light position changes. Terrain is the receiver in this package. Mesh receivers, stencil and volume shadows, performance with many rotating casters, the DX11 Debug Layer and device recreation require separate validation.

## Combined Zero Hour shadow and heat candidate

Code candidate `807f703c5a2f3d1f2b07122ff74d8fd08563d7e3`, tree `57e9ead452ad8c07d578a75ea67c4da02b02a4ab`, branch `graphics/gfx-13e2-game-dx11`. The branch also contains the owner-accepted terrain projection.

| Commit | Change |
| --- | --- |
| `7d81d9cd4` | Streams the existing W3D shadow volumes through the DX11 fixed-function pipeline, then darkens the scene with the stencil count. The quad preserves destination alpha. |
| `199b07282` | Uses the existing stencil ordering for behind-building markers. The color pass uses the player stencil values and preserves destination alpha. |
| `694e5c4ba` | Applies generated shadow masks to opaque and alpha-tested mesh receivers at matching scene depth. The stencil test preserves behind-building markers. |
| `807f703c5` | Retains the W3D heat geometry and opacity. DX11 copies or resolves scene color into a single-sample GPU texture, and draws from it with the original vertex opacity. |

| Verification | Result |
| --- | --- |
| Win32 Release | Built experimental Zero Hour DX11, both default DX8 games and both DX8 World Builders. CTest passed both suites with 588 total cases. |
| Headless replay and CRC | Both backends reached the reference markers for Contra (04:49/04:49) and the two LAN recordings (00:23/00:23 and 00:25/00:26). Six runs exited with code 0 and zero CRC mismatches. |
| DX11 rendered Contra replay | Zone 24 at 800×600 and MSAA 2×. At replay 00:01.15 the base cast a volume shadow with `UseShadowVolumes = yes`. At pixel (303, 286) RGB was (63, 42, 21) with volumes and (127, 80, 35) with volumes disabled. |
| DX11 rendered stock replays | The Tournament B reference displayed volume shadows. The previously accepted projection fixture still displayed the Command Center silhouette. Its sampled dark pixel matched the accepted build at (136, 133, 122). |
| Manual candidate acceptance | Pending in Contra Invasion. The pilot replay smoke establishes scene presentation and the 3D shadow toggle. Behind-building markers, shadows on mesh receivers and the visible heat effect require targeted checks. |
| Lifecycle and performance | DX11 Debug Layer unavailable on this machine. Fullscreen, extended play, save/load, live LAN with DX11, frame-time comparison and live-object inspection are pending for this candidate. |

`Compare-Contra-DX11.cmd` is in `Backups/GFX13e3-ShadowCandidate-20261201-143812Z`. Option 1 opens the DX11 candidate with the installed Contra Invasion game data. Option 2 opens the new DX8 reference with the same data. The optional argument `fullscreen` uses the saved fullscreen preference. The mod's installed `generals.exe` retains SHA-256 `A36C81BA2233A5BD77DCFFDC3D686CE9A966898CD22235A88C2B0F7C9B2109AD`. The game files and formats are unchanged.

### Contra Invasion manual checks

1. On Nova Beach, select USA - Air Force. With 3D Shadows and Behind Buildings on, move a vehicle behind the USA Command Center and out the other side. Check that the player-colored marker is visible only while the unit is hidden. Compare the structure and unit shadows during pan, zoom and rotation. Toggle the two settings independently and verify the corresponding effects.
2. Build the Supply Center and Levitation pad. Order an F-16 XL from the Levitation pad. With Heat Effects on, fly over visible terrain and check the distortion behind the aircraft. Toggle Heat Effects and compare the same view. Reload the map and repeat after Alt+Tab.
3. For the broader comparison, run the same Contra scene in both backends with the same settings. Cross the existing zoom checkpoints at 2400 and 3000, then check shoreline, fog, terrain marks, particles and the HUD. Test save/load and a LAN battle with known FPS limits on both PCs. Measure frame times on the same heavy section of the replay before the result screen.

For source rollback, revert `807f703c5`, `694e5c4ba`, `199b07282` and `7d81d9cd4` in that order. The SHA-256 values for the experimental and reference executables are `32E5ED89101ECFFBF00BB667D436663A02D7AC8F957BBD34167057AFA202DBED` and `20BE4413883E5E15024172AB45D09321BA588477416A5D38695DE97AD466DB76`. The backup directory includes the build, replay and capture logs.

The translated depth-pass volume inherits the legacy camera-inside-volume limitation. Transparent mesh receivers and general per-polygon mesh sorting are still open. The dedicated DX8 shader-water path and experimental DX11 coverage for base Generals and World Builder remain separate. The DX8 default and the separate 13f decision continue to apply.

## DX11 placement preview opacity

Candidate `55d1cd3a46daae2284dd5f64ff82042bb0e7f9f0` on `graphics/gfx-13e2-game-dx11`. The placement UI reads the existing `ObjectPlacementOpacity` value and the scene forwards it in `RenderInfoClass::alphaOverride`. The DX11 mesh renderer now uses that opacity for blending, including the saved value for static-sort meshes. Cutout pixels are tested with the authored texture alpha before the final fade. One-plus-one additive materials keep their blend and scale the emitted color. The two scales apply to each material draw and reset immediately after it. Game data and formats are unchanged.

- Release builds succeeded for experimental DX11 Zero Hour, both default DX8 games and both DX8 World Builders. CTest passed all 588 cases.
- DX11 indexed-draw smoke reads back the 0.45 output opacity, the unchanged alpha-test boundary and additive color attenuation on hardware and WARP.
- Both executables reached the reference markers for all three headless replays without CRC mismatches. Separate rendered DX11 replay checks produced the expected volume-shadow pixels in Contra and the expected terrain-projection pixel in the stock fixture.
- Building placement is a local cursor preview. The recorded matches do not contain this preview. The in-game comparison remains pending.

Run `Compare-Contra-DX11.cmd` from `Backups/GFX13e3-PlacementOpacity-20261201-150003Z`. In the Russian mod localization use `Пляж Нова`, select `США - Военно-Воздушные Силы` and choose `Плазменный реактор` from the `Строительный бульдозер`. Check translucency over open terrain and over an invalid footprint. Check cancellation and the finished building. Compare against option 2 on the same map. The DX11 EXE SHA-256 is `BBCEDF681C81B7CB850B8D3535739B33633D2D19268F235144575A8A30D4AA3C`. The DX8 reference SHA-256 is `09A029E579F6992DFC52BCDDBBD4E046B76984A125DD32EC78D421644BF4E968`. Reverting `55d1cd3a4` rolls back the opacity change and its focused tests.

## Remaining DX11 renderer gaps after the placement fix

The source audit covers the experimental Zero Hour game path and its DX8 reference. Mod asset usage and runtime impact remain to be checked where indicated.

| Area | Source evidence and expected effect |
| --- | --- |
| Additional mesh material passes | [DX11 mesh submission](../Core/Libraries/Source/WWVegas/WW3D2/Backend/DX11RendererMesh.cpp) accepts the projected-shadow override. The general additional-pass loop remains in [the legacy mesh path](../Core/Libraries/Source/WWVegas/WW3D2/mesh.cpp). [Zero Hour scene setup](../GeneralsMD/Code/GameEngineDevice/Source/W3DDevice/GameClient/W3DScene.cpp) uses an additional-only heat-vision material for `STEALTHLOOK_VISIBLE_DETECTED`. A detected stealth model can lack its visible highlight geometry on DX11. The exhaust distortion pass is separate. |
| Material UV animation | The DX11 mesh path submits the mesh UV arrays and applies a mapper for projected shadows. Model material mappers and the per-object UV override are still in [DX8 textured mesh submission](../Core/Libraries/Source/WWVegas/WW3D2/dx8renderer.cpp). [Tank draw](../Core/GameEngineDevice/Source/W3DDevice/GameClient/Drawable/Draw/W3DTankDraw.cpp) and [truck draw](../Core/GameEngineDevice/Source/W3DDevice/GameClient/Drawable/Draw/W3DTankTruckDraw.cpp) both update that override. Tread textures and other dependent animated materials need in-game comparison. Terrain track marks use their already migrated renderer. |
| Transparency ordering | [WW3D](../Core/Libraries/Source/WWVegas/WW3D2/ww3d.cpp) gates per-polygon sorting on legacy shader support. Static-sort buckets and ordinary blending exist on DX11. Intersecting alpha meshes and transparent mesh shadow receivers remain incomplete. |
| Water variants | [Water rendering](../Core/GameEngineDevice/Source/W3DDevice/GameClient/Water/W3DWater.cpp) routes types 0 and 3 through the DX11 surface pass. The separate grid deformation draw, types 1 and 2, and their reflection/shader path stay on DX8. The active Contra GameData specifies `WaterType = 0`. Map-specific water modes require their own fixtures. |
| Less common render objects and resources | [Ring meshes](../Core/Libraries/Source/WWVegas/WW3D2/ringobj.cpp), [generic dynamic meshes](../Core/Libraries/Source/WWVegas/WW3D2/dynamesh.cpp), and [cube/volume W3D texture ownership](../Core/Libraries/Source/WWVegas/WW3D2/texture.cpp) still have direct DX8 paths. DX11 has standalone resource layout tests. Active use of these render-object and texture paths by Contra assets remains unverified. |
| Tools and diagnostics | [The game build switch](../GeneralsMD/Code/Main/CMakeLists.txt) selects the experimental renderer for Zero Hour. Generals and World Builder continue to use DX8. [The cursor path](../Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DMouse.cpp) uses the Windows cursor when the DX8 cursor mode is requested. [Profiler frame capture](../Core/GameEngineDevice/Source/W3DDevice/GameClient/W3DProfilerFrameCapture.cpp) still uses DX8 when compiled in, and DX11 device removal requires restarting the game. |

Live LAN, save/load, performance, current-candidate fullscreen and the remaining visual comparisons in Contra are validation gates. The DX11 Debug Layer is unavailable on the test machine. These statuses are separate from implementation coverage.

## GFX 13e.2f/g combined candidate

Source built in Win32 Release is `735e95df7e601af91e2349e979d65f52bc47c3fb`, tree `3afa868e77914c6145c286a240e1cb24aa5f12c1`. The branch is `graphics/gfx-13e2-game-dx11` and the base main is `d28c36b2bec4c86b8e8b8c08fc18cf40e03dd0ab`. The DX11 switches are opt-in. The default build still selects DX8 for each game and editor. Each executable continues to link one renderer.

- **D — Shadows and occlusion.** Generals uses the shared projected-shadow, ground-decal and native stencil compositing code. Opaque and blended mesh receivers use the shared projection masks. Native selection markers use the existing stencil bits. Key commits `5cb28ee46`, `f4d6e7c88`, `24043ba22`, and `7dc517446`.
- **E — Water, terrain and distortion.** Shoreline tracks and skybox render through the shared renderer. Native water uses the deformed grid strip, the flat-water and river highlight formulas, and the signed UV bump format used by Contra reflection materials. Type 1 follows the original flat-surface draw. The heat distortion pass uses a sampled copy of scene color. The base game reuses the bridge submission and has native road buffers. Key commits `807f703c5`, `bccdcc478`, `3a2ec5e4b`, `7345d76d6`, `6bd5b078b`, `af54a50d6`, and `f36657f5d`.
- **F — Transparency, particles and resources.** Cutout testing and placement alpha remain independent. Native geometry shares the translucent triangle queue across models, billboard quads, streaks and stacked particle layers. The queue retains draw state and reuses an upload buffer. Dynamic meshes, rings, spheres and building foundations use backend-owned buffers. Profiler thumbnails can read DX11 color through the shared readback API. Key commits `55d1cd3a4`, `4139b4d70`, `14f5ac375`, `b9d9d7f12`, `3e070626a`, `5ccd1675f`, `7ef569b67`, `1ee0d0291`, and `735e95df7`.
- **Tools.** Both editor variants use backend-owned overlay buffers and read offscreen object previews through the shared renderer and bitmap conversion. Reference commits `acc48119f`, `8cf206be3`, and `d423dc152`. The editor still uses the existing GDI label fallback on DX11.

The package follows the [architect's issue update](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7315862455). The original separate mesh decals change, #94, CI #149 and GFX 30–32 remain outside this branch's package. No game data format changes. Revert dependent commits in reverse order. A local DX8 build of the same source is the visual reference and rollback option for acceptance runs.

### Combined automated checks

| Check | Result and evidence |
| --- | --- |
| Release builds and unit tests | Both games and both editors link on experimental DX11 and default DX8. Default CTest passes both test executables, 294 cases each. See `candidate-build.log`, `default-build.log`, and `default-ctest.log`. |
| GPU functional smoke | Hardware and WARP pass. Includes projection masks preserving receiver alpha, signed bump displacement, flat-water shroud, river edge alpha and resource replacement readback. See `gpu-smoke-hardware.log` and `gpu-smoke-warp.log`. |
| Replay compatibility | Both ZH executables finish all three recorded runs with exit 0 and zero CRC mismatch messages. Markers are `04:49/04:49`, `00:23/00:23`, and `00:25/00:26`. See `replays.json` and `replays-dx11.json`. |
| Rendering and editor startup | Contra and base Generals produce frames with textured world and HUD. Both experimental editors open a stock map and show its name in the title bar. See `rendered-startup.json` and the two captured game frames. These runs cover startup and first presentation. Pixel parity, previews, overlays and normal editor exit require manual verification. |
| Profiling | The optional DX11 profiler capture translation unit compiles with the pinned Tracy headers. A connected profiling session and measured frame times are pending. |
| DX11 Debug Layer | BLOCKED on the test PC. The runtime reports the SDK layer unavailable. No live-object verdict. |

Builds, `manifest.json` with EXE hashes, comparison launcher and logs are under project backup `GFX13e2fg-20261201-161355Z`. The comparison launcher starts each executable from the backup with the mod as the working directory. It supports a second argument with an absolute mod directory. The working mod's production executable retains its recorded SHA-256.

### Residual DX8 dependencies at the first combined build

- Stock scripted viewport filters in `W3DShaderManager.cpp` are still gated by the legacy initialization table. This affects monochrome/color-tinted view, radial motion blur and circular or framebuffer mask cross-fades. The specialized game wireframe/alpha-mask scene pass still has DX8 state writes. The editor's regular wireframe uses the shared polygon-mode path.
- The legacy type 2 reflected sea references wave shaders and bump patches. It has no DX11 port. Its bump-asset loading is already disabled in the shared legacy source and Contra's active setting uses type 0. Type 3 deformation needs a fixture that actually enables the grid in play.
- The requested DX8 cursor mode uses Win32 cursor handling in the experimental build. Low-level cube and volume texture support has standalone tests. Its W3D material ownership and actual use by shipped assets still need a separate check.
- Native device removal follows the restart path. The current candidate does not establish in-process DX11 device replacement. The existing base World Builder exit defect still needs its separate disposition.

### Manual acceptance matrix

| Fixture | What to check |
| --- | --- |
| Contra Invasion skirmish, `Пляж Нова` | Select `США - Военно-Воздушные Силы`. Use the `Строительный бульдозер` to select `Плазменный реактор`. Inspect translucency over valid and invalid ground, cancel, then build. Move units behind buildings and compare projected and volume shadows, occlusion markers, smoke, exhaust distortion, streaks and ground marks with DX8. |
| Shore and water | Check water reflections and shore blending while moving the camera on `Пляж Нова`. Check waves on `Промзона` or `Турнир A` where a WAK is present. Go across the 2400 and 3000 zoom levels with matched options. Use a map with a river for highlights and edge alpha. |
| Display and resource lifecycle | Switch resolution in windowed and fullscreen presentation, Alt+Tab, load another map, save and load a match, and exit. Confirm input, HUD and F12 JPEG / Ctrl+F12 PNG. Record repeatable DX8/DX11 frame-time differences separately. |
| World Builder Generals and Zero Hour | Open an edition-appropriate copy of `Tournament Desert.map`. Verify terrain, object and brush preview, waypoints, trigger boundaries and the standard 3D wireframe toggle. Save a copy, reopen it and exit the editor normally. |
| Live LAN in Contra Invasion | Run the same DX11 build and matching data on both PCs under battle load. Reuse an unlimited/60 FPS split. Record duration, any disconnect or desync, and both replay files. Test mixed DX8/DX11 with the ordinary compatibility checks if needed. |

## GFX 13e.2f/g camera filters and reflected sea

Win32 Release candidate `d0635cd0a55582d8bb1733846972b344e9d04b78`, tree `d9a12253d461d73b1ec7e455b6da2bc79398427f`. Two changes on `graphics/gfx-13e2-game-dx11` form this acceptance package.

- `f578dd5d8` connects the scripted monochrome and red/green tint, radial blur and camera-pan blur, and the circular and projected framebuffer mask cross-fades. The DX11 compositor uses the existing 2D triangle stream and resolves multisampled scene color before sampling. The fade and blur run the existing game-side timing and camera code. The projected mask renders world geometry to a separate color and depth target. Its alpha blends the retained view over the normal scene. The debug wireframe view can serve as the first frame of the transition. Input, HUD, and replay commands keep their existing paths.
- `d0635cd0a` connects `WaterType = 2` to the 256×256 reflection target, mirrored camera, per-vertex screen projection and animated signed U8V8 height differences from the existing `caust##.tga` frames. The sky quad and patch buffers are backend-owned. A missing caustic frame uses the same reflection without UV displacement. The original `wave.vso` and `wave.pso` bytecodes establish the projection and blend formulas. The color filter uses the original `monochrome.pso` coefficients.

The [BIG filesystem](../Core/GameEngine/Source/Common/System/BIGFileSystem.cpp) loads the original Generals archives referenced by the installed game alongside the Zero Hour archives. Those archives supply the original caustics and `exmask_g` mask in the local setup. Screens that request a circle or framebuffer transition require this mask. The mask path exits the effect when the resource is missing. Contra's active INI selects `WaterType = 0`. The two sea diagnostics use isolated stock fixtures with type 2 to exercise the other path. No runtime configuration or archive changes are required for ordinary play in Contra.

| Check | Evidence |
| --- | --- |
| Release builds and unit tests | Both games and both editors link on DX11 and DX8. Both CTest executables pass all 294 cases each. |
| GPU pixel checks | Hardware and WARP pass screen-space reflection coordinates, viewport copy alpha, tint, circular mask and framebuffer mask, plus the existing signed U8V8 and resource tests. |
| Camera-filter runtime | A separate diagnostic build invokes the ordinary filter setup during replay playback in stock Generals and Contra Invasion. Copy layers for pan blur, the red tint, and both transition masks submit and produce captured frames. The standalone GPU checks cover the compositing formula. Full scripted timing and visual comparisons remain part of manual acceptance. |
| Reflected-sea runtime | Original Generals and Zero Hour fixtures reach the type-2 branch with a loaded caustic frame. The final uninstrumented Generals build also captures a frame with type 2 enabled in the fixture. The high test-water elevation makes the draw visible and differs from normal map authoring. |
| Replay compatibility | Both release Zero Hour executables complete all three replay runs with zero CRC mismatch messages. Markers are `04:49/04:49`, `00:23/00:23`, and `00:25/00:26`. |
| Debug and manual acceptance | The DX11 Debug Layer is unavailable on the test PC. Full mod acceptance, a live LAN match, and frame-time measurements remain open. |

Artifacts, SHA-256 values, and logs are under project backup `GFX13e2fg-FiltersSea-20261201-165712Z`. Launch `Compare-Contra-DX11.cmd` from that directory. Option 1 uses the final experimental executable and option 2 uses the reference DX8 executable. The same candidate binary and game data are required on both LAN clients. Revert `d0635cd0a` before `f578dd5d8` to roll the package back.

## GFX 13e.2 DX8 boundary audit

Tested Win32 Release code at 24a3b729f87a48b60e4092c71405d155a5baf892, tree 8d63c4f7e5f7cb25e88215d46894f65bcee64831, branch graphics/gfx-13e2-game-dx11.

- 01dad4248 preserves the INI cursor mode and submits authored TGA frames through the DX11 2D triangle stream with the existing hotspot and animation cadence. If the art is absent, the game uses the Win32 cursor. When the game draws the authored cursor, its position and animation update at the presentation rate.
- afce8642c routes legacy DDS cubes and volumes through W3D foreground and background loading and native resource ownership. The path accepts the original packed RGB and DXT formats and preserves face, slice, and mip order. Malformed files use a dimension-matched placeholder. The standard material shader still expects 2D coordinates. The original-game and Contra archives examined contain no cube or volume DDS assets. The runtime load check uses generated DXT1 files in a private BIG with no INI changes. DX10 extended DDS, partial cubemaps, and custom material sampling are outside this compatibility check.
- 24a3b729f covers the shared low-detail terrain renderer, including tile geometry, per-tile mip chains and projected cloud, light map, and shroud textures. It keeps the legacy shader path for the DX8 reference. The Contra diagnostic forced TERRAIN_LOD_MIN and captured the textured terrain and HUD. The normal medium-LOD scenario and low-LOD editor overlays were not exercised.

| Check | Result |
| --- | --- |
| Release builds | Both games and both editors link in each backend configuration. The DX8 CTest run passes both suites, 294 cases per executable. |
| GPU smoke | Hardware and WARP pass. Includes exact cube face and mip readback, volume slice pitches, malformed DDS rejection, and backing resource replacement. |
| Contra diagnostic | The normal W3D asset manager loaded a 4x4 cube and a 4x4x2 volume and published a native fallback for a missing volume. Both TGA cursor animation frames were submitted with hotspot offset (2, 3) and a frame capture verifies the cursor pixels and low-LOD terrain. The final candidate excludes the diagnostic hooks and assets. |
| Final rendered runs | Contra, stock Zero Hour, and stock Generals presented textured world and HUD. Both experimental World Builders opened Tournament Desert. The Zero Hour editor closed with code 0. The Generals editor reproduced the previously recorded exit defect 0xC0000374. |
| DLL inspection | All four experimental EXEs import d3d11.dll. None imports d3d8.dll. No d3d8.dll module was loaded in the three rendered game runs or two World Builder runs. The games' DINPUT8.dll import provides DirectInput. |
| Replay compatibility | Both Zero Hour EXEs finished all three replay runs with exit 0 and zero CRC mismatch messages. Markers were 04:49/04:49, 00:23/00:23, and 00:25/00:26. |

### DX8 removal gate

The tested DX11 processes run without the D3D8 graphics runtime. Source and SDK removal remains blocked. DX8Backend.cpp is selected independently, while [the common W3D target](../Core/Libraries/Source/WWVegas/WW3D2/CMakeLists.txt) still compiles dx8wrapper.cpp and shared texture, surface, vertex and index buffer sources retain native D3D8 types. The four DX11 link commands still include static d3dx8.lib and their compilation uses D3D8 SDK headers. The generated link evidence is in dx11-link-graph.json. Separate these dependencies from the four DX11 targets and verify a clean build with the D3D8 graphics SDK absent before marking the backend ready to remove.

The combined visual and same-candidate LAN verification remain pending for 13e.3c. The mixed SIM match is recorded below. The DX11 Debug Layer is unavailable on the test PC and the full device lifecycle check remains open. The pre-existing Generals World Builder exit defect stays separate. Reverse the terrain, spatial DDS, and cursor commits in that order to roll back this package. The comparison launcher, binaries, SHA-256 manifest, captures, and logs are under project backup GFX13e2-DX8Boundary-20261201-174005Z.

## DX11 build without the DX8 SDK

The isolation changes at c16d2a8da24b811779b5d861ec1c84baa1ab1bbe remove the D3DX font and reset-hook calls from both DX11 editors and keep their existing GDI labels. Native terrain and tree textures use the existing mip upload path. Legacy surface copy and filtering code remains in the DX8 configuration.

| Check | Result |
| --- | --- |
| Clean Win32 Release with the existing SDK | PASS. Both games and both editors link from an empty build directory. Both DX11 editors open Tournament Desert without loading d3d8.dll. The Generals editor still reproduces 0xC0000374 on exit. |
| DX8 reference | PASS. Both games and both editors link, and both CTest executables pass all 294 cases each. |
| Replay regression | PASS. Both Zero Hour executables complete the three reference replay runs with no mismatch messages. |
| Clean configure with DX8 SDK absent | BLOCKED at cmake/dx8.cmake. The root still fetches the SDK and the shared engine and WWVegas targets link d3d8lib. |
| Relink while omitting d3dx8.lib | FAIL on all four DX11 targets. Remaining undefined symbols include texture factories in dx8wrapper.cpp, matrix functions in W3DWater.cpp and W3DShaderManager.cpp, and D3DXVec4Transform in the shared game engine. |

## Residual DX8 dependency register

The current candidate d2e5fe335 integrates the approved SIM SSE Vec4 math and drops d3dx8.lib from all four DX11 links. The clean compiler audit records no DX8 SDK includes in GameEngine, the game entry points, or the two World Builder targets. WW3D still has nine SDK-dependent objects per title and GameEngineDevice has 38 for Generals and 39 for Zero Hour. Configuration still provisions the legacy SDK for those graphics sources. Evidence is under GFX13e2f-SIM-SdkBuild in the project backups.

| Dependency | Current evidence | Closure |
| --- | --- | --- |
| SDK provisioning and transitive target usage | [cmake/dx8.cmake](../cmake/dx8.cmake) separates SDK headers and the legacy support libraries from the D3D8 import library. The four DX11 links omit d3d8.lib. WWMath, WWLib and WWDebug compile without the SDK include path. The [root CMake file](../CMakeLists.txt) still includes the SDK for the W3D headers and the Bezier implementation. | Isolate remaining types and the SIM dependency before making SDK provisioning conditional. Verify all four DX11 outputs in an empty build tree with the SDK absent. |
| Native W3D resources and factories | At d2c1fbcc0, all four DX11 relinks without d3dx8.lib have zero graphics D3DX dependencies. At b69b977c2, the native DX11 target and the shared FVF implementation compile without the legacy headers. [The common source list](../Core/Libraries/Source/WWVegas/WW3D2/CMakeLists.txt) still includes dx8wrapper.cpp. [Texture](../Core/Libraries/Source/WWVegas/WW3D2/texture.h), [surface](../Core/Libraries/Source/WWVegas/WW3D2/surfaceclass.h), [VB](../Core/Libraries/Source/WWVegas/WW3D2/dx8vertexbuffer.h) and [IB](../Core/Libraries/Source/WWVegas/WW3D2/dx8indexbuffer.h) still expose typed DX8 handles or accessors. | Both DX11 W3D PCHs and common texture, surface, sorting, shader and model sources compile without the DX8 SDK. The nine residual W3D objects are dx8caps, dx8convert, dx8indexbuffer, dx8polygonrenderer, dx8renderer, dx8texman, dx8vertexbuffer, dx8wrapper and formconv. Separate the native buffer operations and remove the legacy compatibility code from DX11 targets after its callers are isolated. |
| Graphics D3DX matrix calls | At 04c3dc031, all six DX11 object files for water, trees and shader setup have zero undefined D3DXMatrix symbols. The four isolated relinks without d3dx8.lib confirm their absence. D3DX references in TerrainTex.cpp are inside inactive historical blocks. | The owner accepted the focused Contra comparison. Reflected sea still needs a dedicated WaterType 2 comparison. See [the verified slice](#13e2f-isolate-dx8-matrix-callers). |
| Bezier math in SIM | The owner approved the independent SimVec4 change. Commit a5ed86a89 is the cherry-pick of 9af3b30e680784c5455a993f3d448c4554399e24. The four DX11 targets build with RTS_SIM_SSE_VEC4=ON and without d3dx8.lib. The option remains off by default for legacy configurations. | Keep the independent rollback. Verify the matched LAN and replay contracts at the final SDK-free candidate. Mixed-LAN evidence for the prior configurations is below. |
| Both editors and DX8-only tools | Experimental World Builders have a DX11 framebuffer and GDI labels. Shared source/link dependencies remain. The build files for W3DView and max2w3d still depend on d3d8lib and sit outside the four-output clean-build gate. | Check both experimental editors and their optional target dependencies. Keep DX8 tools in the 13f disposition inventory. |
| Stock pass and asset coverage | The experimental branch has native camera filters, reflected sea, cursors, cube/volume texture ownership and low-LOD terrain. Earlier audit entries document the older candidate. Required runtime cases remain open for stock assets, map-specific water, and both editors. | Check targeted pass parity on matched data and record any remaining legacy call sites independently of SDK-link blockers. |

Previous DX11 runtime checks for both games and both editors did not load d3d8.dll. Their successful builds still used the SDK and static d3dx8.lib. For 13e.2f, record clean configure, compile and link results for generalsv-dx11, generalszh-dx11, WorldBuilderV-dx11 and WorldBuilderZH-dx11. Confirm normal render/preview and the expected imports on all four. Keep separate DX8 builds for rollback and comparison. Get separate authorization before 13f.

### 13e.2f isolate DX8 matrix callers

The DX11 builds of both GameEngineDevice libraries already use native dispatch for flat and reflected water, terrain/shroud and trees. Compile the legacy DX8 draw, shroud and terrain shader blocks only for the DX8 build. The shared cloud scroll offsets retain their update rate, wrap calculation and reset points. DX11 projection still uses the existing WWMath path and DX8 still uses its existing D3DX matrices.

Static conditional-source checks preserve the DX8 matrix calls and show no D3DX matrix types or calls in the active DX11 paths of W3DWater.cpp, W3DTreeBuffer.cpp and W3DShaderManager.cpp. TerrainTex.cpp keeps its D3DX matrix references under inactive guards.

The owner-authorized Win32 Release validation used 04c3dc0318f4365e93b6d19f382ffcf34a5930ba.

| Check | Result |
| --- | --- |
| Builds and unit tests | Both games and both World Builders link in DX8 and DX11 with the existing SDK. DX8 CTest passes 588 tests across the two game suites. |
| Link isolation | The six inspected DX11 device objects have zero undefined D3DXMatrix symbols. All four links without d3dx8.lib fail with exactly seven residual symbols. The six W3D texture/surface functions are D3DXCreateTexture, D3DXCreateCubeTexture, D3DXCreateVolumeTexture, D3DXCreateTextureFromFileExA, D3DXLoadSurfaceFromSurface and D3DXFilterTexture. The seventh is D3DXVec4Transform from SIM. The clean SDK-free configuration gate remains open. |
| GPU and replay checks | The buffer/texture smoke passes on hardware and WARP. All six Zero Hour headless runs complete at their reference markers with exit 0 and zero CRC mismatch messages. |
| Game and editor startup | Contra and base Generals reached a rendered world frame. Both DX11 editors opened untouched Tournament Desert fixtures with D3D11 loaded. The Zero Hour editor exits with code 0. Generals World Builder reproduces the existing 0xC0000374 shutdown defect. |
| Standalone lifecycle target | The current gfx_dx11_smoke recipe fails to build. Supplying the DX8 SDK exposes further game-header dependencies in the standalone target. Carry this under the 13e.2g lifecycle validation. |
| Visual checks | The owner confirmed the requested Contra Invasion checks for the paired DX8 and DX11 builds. The requested scope was coastal water, tree sway and shroud, cloud movement and map reload. The owner did not report a separate WaterType 2 scenario. The automated fixture reached a world frame without a view of the sea, so reflected-sea parity remains unverified for this slice. |

Builds, EXE hashes, object and isolated relink results, captures and the paired Compare-Contra.cmd launcher are in the GFX13e2f-MatrixIsolation-04c3dc031 project backup. The launcher uses the current mod data and accepts 11 for DX11 or 8 for DX8. Revert 04c3dc031 to restore the previous source selection. The resource/factory, SDK provisioning and separately reviewed SIM dependencies remain open.

### 13e.2f isolate DX8 texture factories

Compile the D3DX-backed 2D, cube and volume texture factories, compressed surface loading, legacy missing-texture creation, thumbnail task handling and the unused water bump-map factory in the DX8 build. The DX11 build uses the existing native texture and placeholder upload paths. Native 2D and spatial tasks share the existing CPU load queue, and foreground initialization uses the existing full texture load when a native 2D texture is absent. Both games and editors disable legacy thumbnails in their normal setup.

The tested source matches d2c1fbcc0f7467df504085ff01e58c6f5b3bb37b. Executables were built from that source before committing. Revert that commit to restore the previous source selection. This slice keeps the existing game data formats.

| Check | Result |
| --- | --- |
| Win32 Release | Both games and both editors link in DX8 and DX11 with the existing SDK. DX8 CTest passes 588 tests across the two game suites. |
| Link isolation | Omitting d3dx8.lib from each DX11 linker command leaves exactly one undefined symbol, _D3DXVec4Transform@12 from Bezier in SIM. SDK provisioning and DX8 types still prevent a clean SDK-free build. |
| GPU resource stand | The existing buffer and texture stand passes on hardware and WARP. It verifies texture updates and readback, BC1/2/3, legacy formats, cube faces and mips, volume slices and resource recreation. |
| Replays | Six headless runs with both backends exit 0 with zero reported CRC mismatches. The Contra fixture reaches 04:49/04:49. The LAN recordings reach their previous markers 00:23/00:23 and 00:25/00:26. |
| Runtime | Contra renders a textured world frame and Generals starts. Both DX11 editors open Tournament Desert fixtures. All four processes load d3d11.dll without d3d8.dll. Contra was closed by the harness after frame capture. The Zero Hour editor exits normally. Generals World Builder reproduces its existing 0xC0000374 shutdown defect. |
| Owner visual comparison | The owner confirmed the requested Contra Invasion checks on both DX8 and DX11. The requested scope covered menu textures, world textures on matched data and loading a second map in the same process. |

The GFX13e2f-TextureFactories backup contains the paired Compare-Contra.cmd launcher, EXE hashes, native resource logs, replay results, capture and isolated links. It launches the separate EXEs against the installed mod data. The DX11 Zero Hour EXE SHA-256 is 34C530849543718CE13E26DA589B295353E89752777DAA40F2F26F0912581B74.

### 13e.2f isolate the D3D8 import library and DX11 device headers

- 362e4e688b67f4c163b28828b676fea71c44b720 moves the existing D3D matrix conversions from WWMath to the W3D adapter and removes the SDK dependency from the shared WWVegas interface. The DX8 backend retains the import library. The legacy Bezier and DirectInput libraries remain available to both backends.
- 882c5bce69d5a9a38c2bdb9e67b3a85ead8b79f8 separates the existing vertex structures from the FVF declarations. The DX11 device header uses the shared vertex structures. The DX8-only tree, water and texture factory paths retain their D3DX declarations. To roll back the package, revert these two commits in reverse order.

Both builds use the source in tree cb4057af280e4c0f32c941215156005d4e9e1ab2. The DX11 build starts in an empty directory after the earlier cache showed missing Ninja header dependencies.

| Check | Result |
| --- | --- |
| Win32 Release | Both games and both DX11 World Builders compile and link from an empty directory with the SDK available. The four DX8 reference targets also link and DX8 CTest passes 588 tests. |
| Link and header isolation | All four DX11 link commands omit d3d8.lib and retain d3dx8.lib and dinput8.lib. All four DX8 link commands retain d3d8.lib. DX11Backend.cpp and DX11FrameReadback.cpp compile separately with the Windows SDK and no legacy DX8 headers. |
| Absent SDK | A separate fresh configure with an absent SDK directory stops in cmake/dx8.cmake. W3D still exposes native DX8 resource types and Bezier still needs the legacy D3DX8 math path. |
| Replay checks | Both Zero Hour EXEs run the three existing headless replay cases to their reference markers with exit 0 and zero reported CRC mismatches. |
| Game and editor startup | Contra reaches a textured world frame and Generals starts. Both DX11 editors open Tournament Desert fixtures. All four processes load d3d11.dll without d3d8.dll. The Zero Hour editor exits normally. Generals World Builder reproduces its existing 0xC0000374 shutdown defect. |
| Owner visual comparison | The owner confirmed the paired DX8 and DX11 builds in Contra Invasion. Shadows, smoke and trails all looked correct. |

The GFX13e2f-SdkLinkBoundary backup contains the builds, SHA-256 manifests, link and include records, replay logs, DX11 frame and Compare-Contra.cmd launcher. The launcher uses separate executables against the installed mod data. DX11 Zero Hour SHA-256 is 46A7F695EB73FAE5216949C2E958DE5B596C9A0D8B602806DAC9668495237D59.

### 13e.2f isolate W3D vertex metadata and the native DX11 target

- 9ce4d797612e0f68f628d84dd7eff0c4f61bb74b removes the DX8 SDK include from the shared FVF metadata, uses the same legacy bit encodings in both games and makes the DX11 buffer renderer include the vertex and index interfaces directly. The shared water header uses forward declarations for its remaining legacy pointers.
- b69b977c254c641f1f0eeffcac6464cca4383d98 builds 15 native DX11 sources once in core_ww3d2_dx11_native, outside the W3D precompiled header. The W3D-specific sources still compile with their respective game variants. Revert the two commits in reverse order to roll back the package.

The Release artifacts use source tree 6630e6d0b67dd67e8184838583bf41b68e30928e.

| Check | Result |
| --- | --- |
| Native DX11 build | The standalone CMake probe builds core_ww3d2_dx11_native with only the Windows SDK. Ninja compile commands and dependency records contain no DX8 SDK, and the DX8 SDK include path is also absent from the direct compile of dx8fvf.cpp. |
| FVF parity | The SDK comparison confirms 24 flags, both special vertex declarations and all 32 texture-coordinate encodings. The packed color word remains 32 bits. |
| Win32 Release | Both games and both editors link in DX8 and DX11. Both DX8 unit test suites pass all 294 tests each. |
| Replays and runtime | Six headless runs reach their reference markers with exit 0 and zero reported CRC mismatches. Contra reaches a textured DX11 frame, base Generals starts and both DX11 editors open Tournament Desert. Generals World Builder reproduces its existing 0xC0000374 shutdown defect. Adding the final explicit FVF dependency leaves the PE code section identical in all eight outputs. The two delivered Zero Hour EXEs also pass the Contra headless fixture. |
| Owner visual comparison | The owner confirmed the paired DX8 and DX11 builds in Contra Invasion. The requested scope covered building placement overlays, moving and animated models, and geometry after a map change. |

The GFX13e2f-W3DVertexBoundary backup contains the builds, SHA-256 manifests, native probe commands and dependency records, FVF comparison, runtime capture and Compare-Contra.cmd launcher. The DX11 Zero Hour EXE SHA-256 is D8D706BB26892C7B5A7C216F4DA5B6675A058EE0F234BEB2AFAB5DD0DD05ACF1.

### 13e.2f isolate the DX11 W3D precompiled headers

At 2d2d67c024a1cdd65bcb1ebdb966ae3805870987, CMake omits dx8wrapper.h from the W3D precompiled header for each experimental DX11 target. Both DX8 precompiled headers retain it. The DX11 buffer renderer gets the same storage identifiers from RenderBuffer.h. The text renderer and W3D scene reset take their declarations directly from ww3d.h and the buffer headers, respectively. Revert this commit to restore the previous header selection.

The Release artifacts use source tree c0a92ca890601aec540834e3fbab5861f580a043.

| Check | Result |
| --- | --- |
| Compile without DX8 SDK | Both DX11 W3D PCHs compile after removing the legacy SDK search path and BUILD_WITH_D3D8 from their generated commands. For each title, DX11RendererBuffers.cpp, DX11RendererMesh.cpp, render2dsentence.cpp and ww3d.cpp compile against the resulting PCH without a legacy SDK include. |
| Remaining headers | The actual Ninja graph records legacy SDK includes in 46 of 126 Generals W3D source objects and 48 of 127 Zero Hour W3D source objects. Each denominator includes the inactive meshdam.cpp source. Remaining references are in explicit or transitive file includes, including legacy resource wrappers and the surface, texture and sorting code. |
| Win32 Release | Both games and both editors link in DX8 and DX11. The two DX8 CTest suites pass all 294 tests each. |
| Replays and runtime | Six headless runs reach their reference markers with exit 0 and zero reported CRC mismatches. Contra renders a DX11 world frame and Generals starts. Both DX11 editors open Tournament Desert, and the Generals editor reproduces the existing 0xC0000374 shutdown defect. |
| Sampled frame parity | All 474,240 pixels below the top 46 rows match the previous DX11 candidate at the sampled Contra replay frame. The excluded region contains the performance and timing overlay. |
| Owner visual comparison | The owner confirmed both Contra Invasion builds. In-game text and tooltips remained visible in the second match in the same process. |

The GFX13e2f-W3DPch backup contains the builds, SHA-256 manifests, replay and runtime logs, include audit, SDK-free compile probe and Compare-Contra.cmd launcher. DX11 Zero Hour SHA-256 is 0115102B4A97CC595F83D925B2A341E0D3D8DB80AD4A186266436F864F9D293B.

### 13e.2f isolate W3D color, material and geometry code

- a6eda9ca8fd849abceb6e1dcbfed87edd4c77c10 removes unused wrapper includes from matrix, line, streak and particle sources.
- 5c432c803918e039789d48e46d157992b77680db moves DX8 material-pass binding to the DX8 renderer implementation.
- 520b1811749b07ff83724bdc445d1c95d5de5f2a extracts the existing ARGB conversion and clamping code into RenderColor.h. It keeps both the modern and legacy MSVC implementations and updates the W3D callers. Both mesh material loaders query legacy N-patch support only in the DX8 build. The DX11 material mapper checks remain active.

The Release artifacts use source tree 593793c964ee71c4600eb240763254526fa7a357. Revert the three commits in reverse order to roll back the package.

| Check | Result |
| --- | --- |
| SDK-free source compilation | The actual DX11 dependency graph drops from 46 to 26 Generals W3D objects and from 48 to 27 Zero Hour W3D objects with legacy SDK headers. Both PCHs and all 41 newly isolated compilations pass with the DX8 SDK path and BUILD_WITH_D3D8 removed. |
| ARGB parity | The reference probe compares packing, unpacking and clamping against the previous wrapper code. All five operations match on 1,000,000 generated and two boundary cases in both optimized and unoptimized MSVC runs. |
| Win32 Release | Both games and both editors link in DX8 and DX11. The two DX8 CTest suites pass all 294 tests each. |
| Replay and runtime | Six headless runs reach their reference markers with exit 0 and zero reported CRC mismatches. Contra renders a world frame, Generals starts and both DX11 editors open Tournament Desert. The Generals editor reproduces the existing 0xC0000374 shutdown defect. |
| Sampled frame parity | All 474,240 pixels below the top 46 rows match the previous DX11 candidate at the sampled Contra replay frame. The excluded region contains the performance and timing overlay. |
| Owner visual comparison | The owner confirmed both Contra Invasion builds. The requested scope covered team colors, textures and alpha, including smoke, flashes and trails during combat. |

The GFX13e2f-W3DSourceBoundary backup contains the builds, SHA-256 manifests, SDK-free compile probe, ARGB parity probe, replay and runtime logs and Compare-Contra.cmd launcher. DX11 Zero Hour SHA-256 is F69AEAF286160D22425347A4EAA4832E2F840C29AA371EBE41547411DCD387CA.

### 13e.2f isolate vertex material storage and W3D diagnostics

- 6d25df8cc8ac2cb21a3c26a9e847afe1ce1b3441 stores the material color vectors and shininess in a W3D type. The DX8 wrapper checks the field sizes, offsets and color-source values before translating to D3DMATERIAL8. The material pool name and byte order used for material CRC remain compatible.
- bb6a7ef16cb6e367b8ad545edc825e33895705a4 uses the renderer's resident-mip description for DX11 asset diagnostics. Legacy frame-statistics hooks and the hardware N-patch query compile in DX8. The shared frame counters retain their existing use.
- 9f4e1717d85e2c011f0949eb62b609aef66d60e2 fixes the existing stale material CRC on assignment. The previous assignment copied the clean flag without copying or recomputing the cached CRC. The regression test reproduces this with a previously hashed source and verifies the default, edited, copy-constructed and assigned CRC results for both titles.

The Release artifacts use source tree 1d48d5784d32562be0576c39576e97bdd26d525e. Revert the three commits in reverse order to roll back the package.

| Check | Result |
| --- | --- |
| SDK-free source compilation | The actual DX11 graph falls from 26 to 23 Generals objects and from 27 to 24 Zero Hour objects with legacy SDK headers. Both PCHs and all six newly isolated compilations pass with the DX8 SDK path and BUILD_WITH_D3D8 removed. |
| Win32 Release and material CRC | Both games and both editors link in DX8 and DX11. The new material CRC regression test passes in both DX8 test suites. Total CTest coverage is 590 passing cases. |
| Replay and runtime | Six headless runs reach their reference markers with exit 0 and zero reported CRC mismatches. Contra renders a DX11 world frame and Generals starts. Both DX11 editors open Tournament Desert, and the Generals editor reproduces the existing 0xC0000374 shutdown defect. |
| Sampled frame parity | All 474,240 pixels below the top 46 rows match the previous DX11 candidate at the sampled Contra replay frame. The excluded region contains the performance and timing overlay. |
| Owner visual comparison | The owner confirmed the requested Contra Invasion comparison on both DX8 and DX11. The requested scope covered team colors, model lighting, translucent details, and transitions to damaged or repaired materials. |

The GFX13e2f-W3DMaterialBoundary backup contains the builds, SHA-256 manifests, SDK-free compile probe, material CRC test logs, replay and runtime evidence and Compare-Contra.cmd launcher. DX11 Zero Hour SHA-256 is 9B357A0DDFB282A1F29D24D2C61A87DF7D018123C6FA899F7524B317B8B20D15.

### 13e.2f isolate W3D resources, drawing and DirectInput linkage

The owner accepted the previous material candidate on both renderers. The unified 13e.2f candidate for the next manual test uses code commit `c7d0f7c9a877e79b257f560c1d5b66b1b6b12e9b` and tree `67fc367d09f41646aa6bb3c43c8f3f49ffcc6ac3`.

| Commit | Scope |
| --- | --- |
| `29d3c9059` | Read DDS compression tags in common W3D code and use DX11 storage for surfaces and texture loading. Build the legacy missing texture and atlas source files with DX8. |
| `2640bead4` | Route box, dazzle, line group, decal, and scene draw state through Renderer. Use the existing native buffer submission and shader state paths. Keep the legacy state translation inside the DX8 compilation. |
| `41a60f69e` | Compile the DX8 sorting pool and its worker settings with the legacy path. Use the existing DX11 deferred draws, and remove native DX8 headers from the shared model files. |
| `072b50aae` | Move native DX8 texture ownership, descriptors, and surface queries into the legacy texture subsystem. |
| `c7d0f7c9a` | Link DirectInput for the Win32 device target. Use an explicit MSVC D3DX8 library path so the DX11 link does not search the legacy SDK directory for DirectInput. |

| Check | Result |
| --- | --- |
| Win32 Release | Both games and both editors link on DX8 and DX11. The two CTest suites pass all 590 cases. |
| SDK-free source compilation | The DX11 W3D include count falls from 23 to 9 files in Generals and from 24 to 9 in Zero Hour. Two files per title move to DX8-only compilation. Both PCHs and 25 newly isolated source files compile with the DX8 SDK search path and BUILD_WITH_D3D8 removed. |
| Resource coverage | The standalone DX11 buffer and texture tests pass on hardware and WARP. Their coverage includes buffer uploads, mip updates, BC1/2/3, legacy formats, cube faces, volume slices, and resource recreation. |
| Replay and frame coverage | Six headless runs made the expected final command markers with no reported CRC mismatch. Contra Invasion presented its world and UI on DX11 with d3d11.dll loaded. The sampled frame matches the previous DX11 candidate across all 474,240 compared pixels below the timing overlay. |
| Stock startup | Generals presents its DX11 menu. Both DX11 World Builders open the copied Tournament Desert fixture with D3D11 active. The Zero Hour editor exits normally. The Generals editor reproduces the existing 0xC0000374 shutdown defect. |
| Link without D3DX8 | The four independent link probes report only `_D3DXVec4Transform@12` from Bezier. The SIM math candidate `9af3b30e6` remains a separate dependency for approval. |
| Owner visual comparison | The owner confirmed that the manual Contra Invasion checks passed on DX8 and DX11. The requested scope covered textures, highlights and translucent effects, a second map load, and mouse and keyboard input after Alt+Tab. No separate editor wireframe result was reported. |

The GFX13e2f-UnifiedW3DBoundary folder in the project backups contains both game and editor builds, their SHA-256 manifest, Compare-Contra.cmd, and the validation logs. The Zero Hour DX11 SHA-256 is FE9F96D2CD4C85AE63CD290653D195E387DC87F22EB029FD81013AFCAF5ED7E6. The launcher uses the current mod data and accepts 11 for DX11 and 8 for DX8. Source rollback is the reverse order of the five code commits. The remaining W3D compatibility sources and SDK provisioner keep the full four-target SDK-free check open.

### 13e.2f integrate the approved SIM dependency and verify a clean DX11 build

The owner accepted the previous DX8/DX11 Contra Invasion candidate and approved the independent SIM commit. The tree tested here is `d2e5fe335a45ed4cd4fa9909e9f458d1857b22be`, source tree `56de0033577c9743b85f9c835b25c1351d375a9a`.

- `a5ed86a89` cherry-picks `9af3b30e6` without changes to the patch. Enable its existing `RTS_SIM_SSE_VEC4` option in the MSVC Win32 DX11 build.
- `d0ceb9c61` moves the shared renderer startup and headless flags out of the legacy wrapper.
- `d2e5fe335` makes the D3DX8 link conditional on legacy Bezier, keeps SDK header usage private to remaining graphics targets, and isolates reset hooks and native device source includes. Tree changes scope the legacy shader allocation and cleanup to DX8.

| Check | Result |
| --- | --- |
| Clean Win32 Release with SIM | Both games and both editors link from an empty build tree. Expanded linker commands contain neither d3d8.lib nor d3dx8.lib. DirectInput links through the normal Windows SDK library. |
| Header audit | The DX8 SDK path does not occur in the compiler includes for either GameEngine, either game entry point or either World Builder. Nine W3D objects per title still include the SDK. GameEngineDevice is down from 60 to 38 objects in Generals and from 60 to 39 in Zero Hour. This audit includes the compiler's PCH outputs. |
| Clean build with the full DX8 SDK absent | Blocked at FetchContent in cmake/dx8.cmake. A separate empty-provider probe supplies only the named CMake interface, with no headers or libraries, and reaches MSVC. It reports C1083 for d3d8.h and d3d8types.h from the legacy caps, buffer, conversion and wrapper sources. SDK-free acceptance for all four targets remains open. |
| DX8 reference | Both games and both editors link. CTest passes 590 cases with the legacy SIM math. |
| Replay and runtime | Six headless replay runs reach their prior command markers with exit 0 and zero reported CRC mismatches. Contra Invasion renders a DX11 world frame and UI. Both DX11 editors open Tournament Desert, and the Generals editor reproduces the existing 0xC0000374 shutdown defect. |

Artifacts and the exact includes and linker reports are in GFX13e2f-SIM-SdkBuild. The clean Zero Hour DX11 SHA-256 is 6550E9847621475297D3E142E4292DBD4B099A46EB4157B24B5B96A47E96C14C. Revert `d2e5fe335`, `d0ceb9c61` and `a5ed86a89` in that order for rollback. The tree-rendering performance hypothesis is tracked under 13e.3a.

### 13e.2f build both games and both editors without the DX8 SDK

The tested revision is b8ed43b5eda4dcbcec3b28de53c51ce5bd0fa24b and its source tree is 67e81aafd1d6936006f60fe962258f8aca5d6423.

| Commit | Scope |
| --- | --- |
| 5deac9941 | Select the DX8 W3D objects and SDK include paths with the DX8 backend. Compile the existing DX11 draw and resource paths for GameEngineDevice, and implement native material installation through Renderer. Add the SDK-free CMake configuration. |
| b8ed43b5e | Run the DX8 buffer, texture layout and atlas tests on the DX8 targets. Run the common tests on both backends. |

Configure a new MSVC x86 Release build directory with RTS_BUILD_GENERALS_DX11_EXPERIMENTAL, RTS_BUILD_ZEROHOUR_DX11_EXPERIMENTAL, RTS_SIM_SSE_VEC4, and RTS_DX11_NO_DX8_SDK set to ON. Build g_generals, z_generals, g_worldbuilder, and z_worldbuilder. The SDK-free configuration skips the DX8 SDK provider and the legacy standalone W3DView tool. DirectInput uses the Windows SDK. The independent SIM commit a5ed86a89 supplies the approved SSE Bézier path.

| Check | Result |
| --- | --- |
| Clean Win32 Release | All four DX11 executables linked in a new Ninja directory with fetching disabled and no DX8 SDK source directory. The include trace shows zero DX8 SDK headers in all ten audited targets, including both W3D libraries, both GameEngineDevice libraries and the PCHs. Expanded link commands and PE imports contain no D3D8 or D3DX8 libraries. All four EXEs are x86 with D3D11 imports. |
| CTest | The SDK-free DX11 configuration passed 550 cases. The DX8 reference linked all four targets and passed 590 cases, including the DX8-specific coverage. |
| Replay and game runtime | Six headless runs matched the previous command markers with exit 0 and zero reported CRC mismatches. Generals presented its stock menu and Zero Hour rendered Contra Invasion. The sampled Contra frame matched the previous DX11 candidate across 474,240 pixels below the top 46 rows used by the timing overlay. |
| World Builder | Both DX11 editors opened the Tournament Desert fixture with D3D11 active. Zero Hour closed normally. Generals reproduced the existing 0xC0000374 shutdown defect. |
| Owner acceptance | The live same-candidate LAN run passed. The full visual matrix remains pending. |

The logs, EXEs and SHA-256 manifests are in H:\GPT\Generals\Backups\GFX13e2f-NoDx8Sdk. The Zero Hour DX11 SHA-256 is 4CB76811424C35AA52284C9BD4E24B6AEA2C2EC10FA7783492B739E24CEFA006. Compare-Contra.cmd accepts 11 for the DX11 candidate and 8 for the DX8 reference. The launcher uses the current mod data and loads the EXE from the backup directory. Verify terrain and shoreline, projected and stencil shadows, particles and trails, cursor after Alt+Tab, and a second map load. For source rollback, revert b8ed43b5e, then 5deac9941.

#### 13e.2f same-candidate LAN on Intel and AMD

The owner played a sustained Contra Invasion match on [inv] Whiteout using the SDK-free DX11 Zero Hour build at b8ed43b5e. The Intel PC ran with no FPS cap and the AMD PC ran with a 60 FPS cap, as reported by the owner. Both replay headers report normal completion and no desync. All 216 common simulation CRC checkpoints match from tick 108 through tick 21605. The Intel replay has one additional checkpoint at tick 21705.

| Recording | Simulation ticks | Replay game time | INI CRC |
| --- | ---: | ---: | --- |
| Intel | 21762 | 12:05 | FB32BCE6 |
| AMD | 21615 | 12:00 | 439A7D4A |

Both replays record game compatibility CRC 6D017079. Recomputing it from the candidate executable, version number and the two multiplayer script files reproduces that value with each PC's data. The separate DX11 executable on the AMD PC matches the local candidate SHA-256 4CB76811424C35AA52284C9BD4E24B6AEA2C2EC10FA7783492B739E24CEFA006. The INI CRC difference remains consistent with the earlier BIG alias finding. The final acceptance checklist still requires aligned effective data.

The replay snapshots and CRC reports are in H:\GPT\Generals\Backups\GFX13e2f-NoDx8Sdk\LAN-20261202-084347Z.

## GeForce GTX 650 texture stages

On the second LAN PC, DXGI selected a GeForce GTX 650 (PCI 10de:0fc6). Captures taken before Present showed corrupted textured draws on drivers 472.12 and 475.14. The problem also appeared in windowed mode, with MSAA disabled, and at native 1920x1080 resolution. WARP produced a clean capture. On driver 472.12, compiling the original OutputTextureStages entry with D3DCOMPILE_SKIP_OPTIMIZATION restored the menu. A separate optimized UI shader still showed artifacts.

The game uses the verified compile flag for OutputTextureStages on PCI 10de:0fc6. The same shader source serves the UI and world draw paths. Other adapters and shader entry points retain their normal compile flags. Revert this commit to restore the previous compiler flags. Game data and settings use their existing formats.

The owner accepted the Release Zero Hour build in Contra Invasion. The hardware buffer and texture stand passed on the GTX 650 and the game recorded textured UI and world frames at 640x480 and 1920x1080 with MSAA 2x. The checks on the RTX 5080 included the hardware and WARP stands and a rendered Contra replay. The accepted GTX 650 EXE SHA-256 is 68C3C5BC1613A0847478443164B784DEF77FFE9CF3DAEB24492DB7E1BE9F0E28. The test binary and logs are under GFX13e2-SDKSeparation/AMD-Display/GTX650-Fix in the project backups.

The GTX 650 skirmish recorded five deferred vertex allocation failures (0x80070057). The deferred mesh queue can aggregate more vertices than the 65,535-element limit checked by StreamingBuffer::Create. The short local replay comparison did not reproduce the diagnostic with either EXE. The later 13e.2g probe reproduced this allocation failure with 66,000 queued vertices. The exact counts of the five original failures were not captured.

## Mixed LAN SIM evidence

PASS for the tested mixed pair in Contra Invasion. Both clients used DX11 with the GTX 650 shader fix. Intel ran the SimVec4 candidate without an FPS cap. AMD ran the D3DX8 reference with a 60 FPS cap. The owner reported no desync in the 11-minute match on [inv] Whiteout. The two replay recordings agree at all 205 common checks from tick 105 to 20505. All four headless runs on Intel finished with exit 0 and no CRC mismatch messages. Each run reported the second containing its final recorded command.

| Replay | Header duration | Final headless marker on both EXEs | SHA-256 |
| --- | --- | --- | --- |
| Intel | 11:27 | 11:26/11:27 | 206EB823F4422616F038D729283D56A667BE47845C7B1EDC00C47BE6DA902E01 |
| AMD | 11:25 | 11:23/11:25 | 7CC5391AB287EDBAE72C2F0AF1B8306A2BD57C3286745FA7E4CD03DD8F62159F |

The replay headers retain different INI CRCs, FB32BCE6 and 439A7D4A. The earlier .big1 load comparison reproduced the pair. Record the resolved asset set and align it for final acceptance and profiling. The mixed test and captured CRCs cover compatibility for the tested pair. SDK independence and same-candidate LAN passed on the later 13e.2f candidate. Performance parity remains open. The owner observed DX11 FPS drops relative to DX8 during the match. The observation has no matched frame-time capture yet.

Artifacts are under GFX13e2-SDKSeparation/SIM-D3DX8-x86/LAN-GTX650/live-lan in the project backups. The Intel recording pc1.rep is the 13e.3a Whiteout workload. Keep pc2.rep as the second client record and cross-check.

## 13e.2g DX11 lifecycle and deferred vertex allocation

The test candidate is 61bfd805ac2f6066ef698b05bd153d5158cc88cf, tree f710cb771ed0e0c597192b3b740e6bdbd678a488. Commit e7ec1b21d fixes the allocation. Commit 61bfd805a restores the standalone smoke and adds a desktop probe using the production renderer.

The production probe reproduced HRESULT 0x80070057 on the local hardware adapter and WARP. Two translucent batches queued 66,000 vertices (2,904,000 bytes), and the previous renderer discarded both draws. The aggregate vertex buffer was validated against a 65,535-element limit intended for individual draw ranges. On the fixed path the aggregate uses a bounded DX11 vertex allocation. Each draw keeps local UInt16 indices and validates its span from its base vertex. The existing stable depth sort still orders all triangles across batches. The renderer logs the rejected allocation size on failure. Set RTS_DX11_TRACE_DEFERRED_VERTICES=1 to log successful allocations above 65,535 as well.

| Check | Result |
| --- | --- |
| Deferred translucent geometry | PASS on hardware and WARP with 66,000 and 99,000 vertices. Readback verifies the expected blend color and ordering. The 99,000-vertex case exercises a base vertex of 66,000. |
| Production renderer lifecycle | PASS on hardware and WARP. Checks include borderless transitions, a resize with a held back-buffer reference, rollback, minimize/restore, an injected device reset, and restart. |
| Standalone device and resource probes | Eight runs passed across hardware and WARP. Both debug requests fell back because the DX11 Debug Layer is unavailable. Live-object inspection remains blocked. |
| SDK-free Windows x86 Release | All four DX11 game and editor targets link. The standard DX11 CTest suites pass 550 cases. Six reference replay runs match their command markers without CRC mismatch. Contra renders and both editors open Tournament Desert. The existing Generals editor exit defect remains 0xC0000374. |
| Additional replay regression | Both LAN recordings on [inv] Whiteout and the GTX 650 skirmish replay completed headless with exit 0. No CRC mismatch was reported. Recorded command markers were 12:03/12:05, 12:00/12:00, and 00:15/00:15. |
| GTX 650 acceptance | PASS for the portable hardware probe and short [inv] 24ME replay startup on the second PC. The adapter log identifies GeForce GTX 650. Exact blend readback passed at 66,000 and 99,000 vertices, including after the simulated device reset and restart. The game presented its world and interface at fullscreen 800×600 on a 1920×1080 display. The buffer allocation failure count was zero. |

Build gfx_dx11_smoke from Tests/DX11Smoke using the Windows SDK. Build gfx_dx11_renderer_smoke through the main build with RTS_BUILD_OPTION_TESTS and a DX11 game target enabled. Run the latter in a desktop session. Logs and exact executable hashes are in H:\GPT\Generals\Backups\GFX13e2g-Lifecycle. The portable package under its GTX650 directory contains Run-GTX650.cmd. The launcher accepts the Contra Invasion folder path and an optional replay mode, runs the hardware probe, and opens the game with allocation logging. The staged Zero Hour DX11 SHA-256 is 81C9CD36B9D4A8DB802A87DA258BBAA19779E936BEC10FBC028309E9B016D640. Revert 61bfd805a and then e7ec1b21d to restore the prior code.

The second PC's game, probe, scripts and replay match the package SHA-256 manifest. The probe's sampler, pipeline and held-buffer resize errors are the expected negative checks. Original tester logs and parsed results are in H:\GPT\Generals\Backups\GFX13e2g-Lifecycle\GTX650-20261202-091401Z. The replay confirmed presentation. The hardware probe covers the over-limit allocation and ordering.

## 13e.3a comparative profiling

1. Compare Win32 Release DX8 and DX11 builds from the same source revision with the same simulation math selection, data, map, save or replay, instrumentation and driver. Run each comparison on one PC. Record the EXE hashes, adapter/driver, effective render resolution, presentation mode, MSAA, filtering, LOD, shadows, VSync and frame-rate limit. Verify settings as applied in each renderer.
2. Select a light section and a busy section in the Whiteout replay, and keep the existing Contra battle workload as a second workload. Record the start and end simulation ticks and the camera position, angle and zoom. Confirm rendered output parity on those ticks. Use the same playback speed. Measure steady gameplay after loading and the first pause transition, with no fast-forward or results screen in the sampled range.
3. Reuse the profiler and frame-time tooling already in the branch. The first comparison used paired runs with alternating backend order. For subsequent packages, repeat the new package and compare against the stored measurements. Report frame-time p50/p95/p99, CPU render and GPU time, frame count, RAM and VRAM when available, and run-to-run spread. Keep screenshot readback to separately recorded visual runs or apply the same instrumentation cadence to both backends.
4. Collect the counters below for the same windows. Record unavailable metrics as NOT TESTED or BLOCKED and explain the limitation. Report GTX 650 with the accepted shader workaround active. Keep each hardware configuration in its own matched comparison.

| Area | Measure |
| --- | --- |
| Model geometry | CPU preparation, copies, skinning, temporary array allocations and bytes. Count repeated uploads of unchanged model geometry and estimate reuse potential for persistent GPU buffers. |
| Resource updates | VB/IB Map/Unmap frequency, usage mode, bytes uploaded per frame, resource creations, dynamic stream restarts and allocation failures. |
| Draw submission | Draw calls and primitives by pass, constant buffer updates and bytes, and requested versus applied shader, state and resource bindings. |
| Shaders and presentation | CPU and GPU cost by pass where available, fixed-function texture-stage cost, and MSAA resolve or present time. Record which settings and GPU select the GTX 650 shader workaround. |
| GTX 650 deferred meshes | Capture queued counts, buffer request sizes, HRESULTs and dropped draws. Close the correctness defect in 13e.2g before treating the affected workload as valid for performance comparison. |
| Tree rendering | Owner hypothesis for the FPS drops. Compare matched tree-heavy and open views on DX8 and DX11 at the same replay ticks and with matched settings. Record CPU submission and GPU time for trees, tree draw and batch counts, dynamic geometry uploads, shadow cost, and P95/P99 frame times. Treat the cause as unverified until the 13e.3a measurements reproduce it. |

The 13e.3b work list comes from repeatable regressions and attribution to measured costs. Keep optimizations focused on the migration. Verify gains against the same pre-change DX11 run and unchanged DX8 reference. Report remaining substantial differences and address them with the architect before accepting 13e.3c.

### 13e.3 backend optimization review

The local DX11 baseline is `82aa342243cf65652ce69c88d42bb8f1e938eab0`. It includes the validated GTX 650 fix for the deferred vertex arena. The three commits from roadmap PR #147 at `e276d0be` were reviewed against this baseline and applied individually in `review/gfx-13e3-backend-optimization`. The source candidate is `a34d9f9a825dc36b0c033f7818f581e733a47532`.

| Architect commit | Local commit | Review and adaptation |
| --- | --- | --- |
| `b5897e92` | `1b63afc93` | Cache the bytes last uploaded to each private constant buffer. Extend the cache to local screen-space constants and retain both local vertex layouts. The first upload on a new buffer still runs. Bind calls still write the required shader slots on the owning immediate context. The buffer smoke covers initial zero, equal data, signed zero, and buffer replacement. |
| `9f8e4712` | `cd4722ec0` | Reuse an identical shader-resource view already held by the requested stage. Actual shader binding and render-target overlap checks still run in `Cache::Apply`. A changed view is validated against the device and supplies its associated resource. Applied without source conflicts. |
| `8ebeefe5` | `a34d9f9a8` | Keep one spare immediate vertex stream. Preserve the separate deferred arena and CPU copies for sorting. Keep the existing stream until the replacement buffer accepts its first upload. Failed vertex uploads clear the pending access before layout validation. The renderer lifecycle smoke covers alternating strides, the resumed offset, sorting data, and a rejected upload. |

The local stream reuse in `5ccd1675f` serves sorted world draws. The spare buffer serves immediate uploads across vertex strides. The existing texture cache owns texture views and resources. The new fast path skips repeated validation for an identical view in a given stage. The constant upload cache applies to per-program GPU buffers. No equivalent optimization for these paths was found on the local baseline. For rollback, revert `a34d9f9a8`, `cd4722ec0`, then `1b63afc93`. The documentation can be reverted independently.

#### Rigid mesh audit

- [Mesh submission](../Core/Libraries/Source/WWVegas/WW3D2/Backend/DX11RendererMesh.cpp) allocates packed vertex and index staging per submission. Every eligible pass repacks position, normal, color and UVs into a 44-byte vertex, then uploads the full vertex range. Each block of up to 21,845 triangles also copies, validates, and uploads three 16-bit indices per triangle on each pass. The code follows this path for rigid meshes with a per-draw world transform as well as deformed meshes.
- The index sequence comes from the model's polygon array and is independent of pass UVs, colors and transforms. Its lifetime still depends on model geometry. [Geometry reset and W3D loading](../Core/Libraries/Source/WWVegas/WW3D2/meshgeometry.cpp) can replace or populate the array. Sorted draws generate camera-dependent triangle order and require their own indices. Keep device ownership, 16-bit draw limits, geometry invalidation and original material batch ordering explicit.
- If index uploads show meaningful cost, prototype resident model index chunks via [CreateImmutableBuffer](../Core/Libraries/Source/WWVegas/WW3D2/Backend/DX11ImmutableBuffer.cpp). [ImmutableGeometry](../Core/Libraries/Source/WWVegas/WW3D2/Backend/DX11IndexedDraw.cpp) already wraps an immutable vertex and index pair and can serve an eligibility-proven rigid path. A resident vertex cache must also track the relevant model/pass/layout and UV/color variants. Skinning, projector mask colors and sorted staging require their existing behavior. Measure allocation and copy cost before changing the lifetime of CPU scratch arrays.

#### Whiteout measurements

Archived input copies and verified SHA-256 values are in project backup `GFX13e3-BackendReview/baseline.json`. Use `whiteout-intel.rep` for the primary workload. The AMD copy corroborates the LAN match and the newer Whiteout match is a secondary workload. The archived DX11 EXE at `61bfd805ac2f6066ef698b05bd153d5158cc88cf` is the pre-change runtime reference. The archived DX8 EXE has different source and simulation-math options and can serve as a preflight reference.

The first comparison used equivalent Release builds from the pinned baseline and matched SimVec4 settings. Preserve those results for subsequent packages. Use separate, consistently instrumented variants for pass attribution. Save raw traces, run metadata, and the same fixed-camera light and heavy tick ranges per run. Then capture the candidate on the same PC and replay. Record constant upload attempts and actual writes, SRV requests and revalidation, buffer creations and retained bytes by stride, Map/Unmap and bytes, and per-pass mesh packing/submission time alongside frame-time and memory metrics. Include GTX 650 buffer errors and tree-heavy versus open views if the scenario exercises those paths. The older GFX 09b.1 traces use a different workload and build.

Static review and conflict resolution are complete. The owner authorized local builds and profiling. The source candidate and the unoptimized baseline were preserved separately.

#### Whiteout profiling results

The Win32 Release builds of baseline DX8, baseline DX11 and optimized DX11 completed with `RTS_SIM_SSE_VEC4=ON`. The candidate buffer and renderer lifecycle smoke tests passed on NVIDIA RTX 5080 hardware and WARP. All three builds completed the primary Whiteout headless playback with exit 0 and zero CRC mismatch messages. The last reported command time was 11:26 for the 11:27 recording.

PresentMon could not start its ETW session under the current Windows account. The same timing-only diagnostic patch was applied to detached copies of the baseline and candidate. It records QPC intervals between rendered frames and elapsed CPU-side time inside the display draw, including any wait in Present. It records the tick, render size and camera pose per frame. The timing data does not separate GPU time from CPU submission and waiting. Frame samples were buffered and written after each run. The review branch contains neither the diagnostic patch nor the experimental data-directory override used to isolate the game profiles.

The comparisons ran with identical options and map hashes at 1920×1080 in a window, using bilinear filtering, MSAA off and dynamic LOD off on the Intel i7-14700KF and RTX 5080. The built-in replay runner advanced the same Whiteout recording without manual input or a game FPS cap. One rendered frame was captured per simulation tick in the sampled ranges. Camera position, direction and zoom matched at every common tick. The early and middle ranges were measured twice in forward and reverse backend order. The late range had one run per backend.

Append one row per optimization package with its exact source revision and raw evidence location. The frame intervals and display draw measurements in this table are in milliseconds. Use the saved DX8, baseline DX11 and previous package results. Build and measure only the new package, with the archived replay, map, options, camera, sample windows and timing configuration. Keep the timing builds separate from extra pass instrumentation. Record hardware or settings changes with the run and leave unmatched measurements outside the comparison.

| Reference or package | Source SHA | 450–1199 p50 / p95 / p99 | 2400–3599 p50 / p95 / p99 | 14400–17999 p50 / p95 / p99 | Display draw p50 by window | Evidence |
| --- | --- | --- | --- | --- | --- | --- |
| DX8 reference | `82aa34224` | 1.01–1.04 / 1.40–1.50 / 3.66–5.86 | 1.44–1.45 / 2.81–2.82 / 4.14–4.44 | 9.79 / 14.49 / 21.25 | 0.81–0.83 / 0.83–0.84 / 1.67 | Saved baseline |
| DX11 reference | `82aa34224` | 2.25–2.27 / 2.83–2.97 / 4.75–4.94 | 2.44–2.46 / 3.98–4.24 / 5.38–5.94 | 11.21 / 15.96 / 22.43 | 2.03–2.04 / 1.76 / 2.88 | Saved baseline |
| Package 01 — constant uploads, SRV validation, spare stream | `a34d9f9a8` | 2.13–2.19 / 2.75–3.04 / 4.63–5.86 | 2.32–2.38 / 3.87–3.99 / 5.00–6.39 | 11.18 / 16.03 / 22.44 | 1.93–1.95 / 1.66–1.68 / 2.78 | `whiteout-summary.json`, `whiteout-late-summary.json` |
| Package 02 trial — samplers and four streams | `1eaf3638a` | 2.05–2.07 / 2.78–2.98 / 4.76–4.99 | 2.42–2.50 / 4.17–4.73 / 6.44–8.27 | 12.15–12.27 / 17.65–18.57 / 23.45–25.90 | 1.81–1.83 / 1.62–1.65 / 2.87–2.91 | `packet02-timing-summary.json` |
| Package 02 isolation — samplers only | `473b52de4` | 2.12 / 2.95 / 4.95 | 2.58 / 4.76 / 6.78 | 12.21 / 17.99 / 24.80 | 1.88 / 1.70 / 2.93 | `packet02-sampler-summary.json` |
| Package 03 — deferred index chunks | `26b091ce6` | 2.01 / 2.75 / 4.83 | 2.47 / 4.48 / 7.54 | 12.02 / 17.34 / 23.51 | 1.77 / 1.62 / 2.81 | `packet03-release-summary.json` |

Relative to baseline DX11, the optimized median frame interval decreased by 3.7–5.7% in the early window and 2.2–5.9% in the middle window. The late median changed by 0.3% in one run. The measurements show no repeatable P99 improvement. The late optimized median frame interval remains about 14% longer than DX8 in this view. This is a fixed-camera replay workload. It does not characterize the cost of tree-heavy camera views, other resolutions, or a full LAN match.

Timing traces, launch options, hardware metadata, build logs, test logs and replay hashes are under project backup `GFX13e3-BackendReview`. The timing CSVs are in `whiteout-forward`, `whiteout-reverse`, and `whiteout-late` with summaries in `whiteout-summary.json` and `whiteout-late-summary.json`.

#### DX11 diagnostic counters

A separate instrumented pair measured CPU work and API calls on the same ticks and camera. Each value below is a mean per captured frame. The timing table above uses the timing-only builds.

| Whiteout ticks | Constant uploads | SRV device/resource validations | Native streaming-buffer creations | Streaming Map calls | Streaming upload KiB |
| --- | --- | --- | --- | --- | --- |
| 450–1199 | 2821 → 632 | 438 → 96 | 6.05 → 4.05 | 1056.3 → 1056.3 | 437.46 → 437.46 |
| 2400–3599 | 2403 → 536 | 371 → 57 | 5.00 → 4.00 | 868.5 → 871.2 | 307.21 → 307.65 |
| 14400–17999 | 2662 → 535 | 436 → 98 | 5.00 → 4.00 | 868.9 → 868.9 | 306.20 → 306.20 |

Both diagnostics recorded zero native streaming-buffer creation and mapping failures. The packet reduces constant uploads by 78–80%, SRV validations by 78–85% and native streaming-buffer creations by 20–33% across the sampled windows. The byte counts and Map frequency show that the underlying geometry traffic persists. Periodic process samples in this diagnostic pair reached about 444 MiB peak working set and 203 MiB dedicated GPU memory for each build. These observed peaks are sampled estimates.

The later view contains about 83 rigid mesh submissions per frame. On the baseline they used about 95 KiB of packed vertices and 8.3 KiB of copied 16-bit indices per frame. Packing and the immediate vertex/index uploads together cost about 0.10 ms per frame in both diagnostic variants. Total time in rigid mesh submission, including material and draw work, was about 0.31 ms baseline and 0.30 ms optimized on the late window. A resident index buffer can remove some of this work. The measured workload also warrants attribution of the remaining draw cost across terrain, trees, material/state submission and fixed-function emulation before choosing the next optimization. No tree-specific cost or GPU execution time was measured here.

The candidate is ready for further rendering performance review. The Whiteout runs support a local reduction in CPU submission work. The larger DX8/DX11 performance gap remains open, including heavy views, P99 and other GPU/driver configurations. Counter results, the diagnostic patch and the memory samples are in `whiteout-counters-summary.json`, `whiteout-counters-*.diff`, `WhiteoutProfile.h` and `whiteout-counters-memory.csv` in the same backup packet.

### Package 02 — Sampler resolution and vertex stream reuse

The pass probe traced recurring immediate vertex stream creations at strides 12, 20, 24 and 44 bytes. It measured 0.13–0.16 ms per frame in sampler resolution and binding, nested within 0.24–0.29 ms in state application. The native indexed submission call accounted for 0.03–0.04 ms per frame. These are inclusive, CPU-side diagnostic measurements. The instrumentation adds overhead and was omitted from the timing comparison.

- `473b52de4` retains the last resolved D3D11 sampler object for each requested slot and compares all authored sampler fields. Every draw still applies the native bindings. The lifecycle test covers a failed sampler batch, recovery and rebinding the same requests after `ClearState()`.
- `1eaf3638a` retains four immediate vertex streams, evicting the least recently used spare on the fifth stride. The test checks buffer identity, resumed offsets, sorted staging, rejection of an invalid upload and eviction. The deferred arena remains independent.

| Whiteout ticks | Sampler resolution and binding, ms per frame | State application, ms per frame | Native stream creations per frame | Streaming Map calls per frame |
| --- | --- | --- | --- | --- |
| 450–1199 | 0.161 → 0.040 | 0.291 → 0.170 | 4.045 → 0.045 | 1056.3 → 1056.3 |
| 2400–3599 | 0.132 → 0.033 | 0.241 → 0.142 | 4.000 → 0.000 | 868.5 → 868.5 |

The early median frame interval improved over package 01. The middle and late frame intervals rose. Relative to the archived package 01 late run, the combined trial was 8.7–9.8% slower at p50 on two runs. For the late mean frame interval, 86–89% of the difference from the archived run was between calls to the display draw. The frame breakdown does not identify a cause for that time. The sampler-only variant had a late median of 12.21 ms, inside the combined trial range. Removing the extra vertex streams did not restore the historical late frame time. Keep the two-commit packet in review and leave the late performance gate open.

The remaining 44-byte allocations occur in the early diagnostic window. The number of world submissions and streaming Map calls matches the pass probe. No streaming create or Map failures were recorded. The pure timing build and both hardware/WARP smoke programs passed. The sampler-only build also passed the hardware and WARP renderer lifecycle tests. Whiteout headless playback on the package diagnostic reached the 11:26 command marker with exit 0 and zero CRC mismatch messages.

The incremental diagnostic build crashed at start. Its build log showed stale objects after changes to shared backend headers. A clean diagnostic build with English MSVC include dependency messages reproduced the expected runtime behavior. The failed run and its dumps are retained with the evidence. The timing build was clean.

The native tree probe submitted zero triangles in this view. The Whiteout map contains 838 instances of six tree types whose local NatureProp definitions use `W3DModelDraw`. A forest benchmark should measure those model submissions and associated shadow passes. The native tree counter alone does not measure them.

Evidence is under `GFX13e3-BackendReview` in `packet02-passes-summary.json`, `packet02-diagnostics-summary.json`, `packet02-timing-summary.json`, `packet02-sampler-summary.json`, `packet02-late-frame-breakdown.json`, `packet02-whiteout-tree-inventory.json` and the run directories. Revert `1eaf3638a` followed by `473b52de4` to roll back the package source. Archived timing and diagnostic EXEs are kept separately from the review worktree.

### Package 03 — Whiteout frame attribution

Built local DX11 diagnostics from the package 02 source and the package 03 candidate. The engine and GPU attribution probes are isolated from the review branch. The optimization table retains the saved timing data and tracks the timing-only candidate separately.

The DX11 capture records the engine iteration, client update, display draw, game logic, frame pacer and other top-level CPU scopes. D3D11 timestamp queries sampled one frame per 30 replay ticks. Query reads used deferred polling without flushing. The open view returned 585 valid GPU samples and the forest view 105, with zero disjoint failures and zero ring drops. The GPU measurements are elapsed timestamp intervals. Pass intervals can overlap.

The open camera matched the archived pose. The forest camera was fixed at (2025, 1125) before sampling. The two views used the same heading, pitch, zoom, render settings, game data and replay ticks for the early and middle comparisons. The forest counter identifies submissions by Whiteout tree asset name, so it counts draw submissions rather than unique instances.

| View and ticks | CPU iteration mean, ms | Game logic mean, ms | Display draw mean, ms | GPU frame interval mean, ms | Indexed calls/frame | Tree model submissions/frame |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Open 450–1199 | 2.36 | 0.19 | 2.02 | 2.09 | 730 | 3 |
| Forest 450–1199 | 26.29 | 0.32 | 25.63 | 25.64 | 14,049 | 187 |
| Open 2400–3599 | 2.85 | 0.76 | 1.85 | 1.89 | 632 | 3 |
| Forest 2400–3599 | 27.21 | 1.04 | 25.66 | 25.72 | 13,920 | 186 |
| Open 14400–17999 | 12.92 | 8.64 | 3.16 | 3.00 | 697 | 3 |

The open late view spends 8.64 ms in the game logic update out of 9.77 ms between display draws, about 88%. The measured frame pacer costs less than 0.001 ms per frame there. About 1.03 ms is client work outside the display draw. The archived packet 01 profile has no equivalent phase attribution, so these measurements characterize the current late workload and leave the historical difference open.

On the early forest view, mean GPU scene time rose from 0.12 to 20.56 ms while the terrain interval changed from 0.105 to 0.111 ms. Native tree batches remained unused. The scene uses the regular mesh path for the map's pines and spruces. Time in submitting the identified tree models to the renderer is around 0.99 ms and excludes their later deferred flush.

The input, build and capture artifacts are under `GFX13e3-BackendReview`. The two run directories are `packet03-open` and `packet03-forest`. The timing, GPU timestamp and camera validation summary is `packet03-profile-summary.json`.


#### Deferred transparency index uploads

A second diagnostic measured the deferred mesh flush at the same early ticks. The depth sort produces many short runs because adjacent triangles can belong to different models or material passes.

| View, ticks 450–1199 | Deferred triangles/frame | Deferred draws/frame | Deferred index uploads/frame | CPU flush mean, ms | GPU deferred interval mean, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Open, package 02 source | 707 | 223 | 223 | 0.37 | 0.004 |
| Forest, package 02 source | 22,277 | 13,755 | 13,755 | 22.97 | 20.38 |
| Open, package 03 source | 707 | 223 | 1 | 0.29 | 0.004 |
| Forest, package 03 source | 22,277 | 13,755.4 | 2 | 18.34 | 16.04 |

On the forest view the flush accounts for 98% of indexed draws, at about 1.62 triangles per deferred draw. The depth sort itself averages 0.54 ms. The flush repeatedly uploads small index slices and rebuilds draw state for alternating runs. This is separate from the late open-view game logic cost.

Commit `26b091ce6` builds contiguous index chunks from the existing sorted list and reuses the upload for all draw runs in each chunk. It retains the existing 65,535-index limit per chunk, per-run vertex base, state, and triangle order. A failed chunk upload retries the original small per-run uploads. The added lifecycle smoke crosses the index-chunk boundary with blended triangles and confirms the expected pixel. The existing alpha-order and large vertex arena tests also pass on hardware and WARP.

With the same forest position and 750 replay ticks, the mean CPU display draw fell from 25.52 to 20.91 ms, an 18% reduction. The mean GPU frame interval fell from 25.46 to 20.91 ms. The average deferred triangle count is identical. A chunk boundary adds 0.4 draw calls per frame on average. The frame's total streaming Map count fell from 14,597 to 844. Both runs reported zero streaming creates or maps that failed. The CPU and GPU intervals can overlap.

Baseline and post-change measurements are in `packet03-deferred-summary.json` and `packet03-optimized-deferred-summary.json`. The deferred probe sources are archived as `packet03-deferred-probe.diff` and `packet03-optimized-deferred-probe.diff` plus the two profiling headers. The new candidate completed the full Whiteout headless playback with exit 0 and zero CRC mismatch messages, reaching the 11:26 command marker.

In the timing-only open replay, the early median fell to 2.01 ms. The middle result is within the saved package 02 range. One late run produced a 12.02 ms median, compared with 12.15–12.27 ms for the package 02 trial and 11.18 ms for the archived package 01. The historical late gap remains open.

The local Zero Hour candidate is `GFX13e3-BackendReview/profile-packet03-release.exe` under project backups. Its profiling hooks are opt-in. The manual visual checkpoint is the forest view and overlapping alpha-blended geometry in Contra Invasion. Revert `26b091ce6` for source rollback.

#### Package 03 checkpoint and remaining work

The local candidate is `26b091ce6`. The timing-only EXE SHA-256 is `0BA573BD1CAF89E2836BF861A8CD85E53539BAC5AD088FD7B53C1D8AA6A2F52E`. Automated checks passed on RTX 5080 and WARP, including blend order across the index-chunk boundary. The comparative Whiteout runs and full headless replay completed with exit 0 and zero CRC mismatch messages. The matched forest display draw improved from 25.52 to 20.91 ms, with 13,755 to 2 deferred index uploads per frame.

| Checkpoint | Status and remaining evidence |
| --- | --- |
| Package 03 manual visual check | PASS. The owner confirmed the manual Contra Invasion visual checkpoint on Whiteout for candidate `26b091ce6`. The test covered overlapping tree crowns, smoke and trails while turning and zooming the camera. |
| 13e.3b forest submission | The index upload cost decreased and about 13,755 ordered draw calls per frame remain in the measured forest view. Evaluate reductions in repeated state application and compatible adjacent draws. Preserve sorted order, per-model transforms and blend behavior. Compare the next package against archived profiles. |
| 13e.3b late open view | The package 03 median was 12.02 ms versus 11.18 ms in the archived package 01. The current trace places 8.64 ms in the game logic update. The historical difference remains open and merits review with the GFX architect and SIM if the excess is attributed to simulation. |
| 13e.3c final candidate | Complete the combined matrix below for the final SHA, including both games and both editors, visual checks in Contra Invasion, lifecycle on the target hardware, saves and replays, sustained two-PC LAN, and performance tails. |
| 13f | Evaluate DX8 removal after 13e.3c through the separate owner and MAIN decision. |

## 13e.3c combined acceptance

| Gate | Required evidence |
| --- | --- |
| Builds and launch | Both game and both World Builder variants. Record the exact commit, target/build settings, EXE hashes, driver and selected backend. Exercise default DX8, explicit DX11 and an unavailable DX11 startup. |
| Visual compatibility | Match camera, settings, input and game tick for DX8/DX11 screenshots. Cover terrain, shoreline/water, shadows, animated and static meshes, transparency/fog/decals, particles and trails, UI/fonts/minimap and the zoom crossings at 2400 and 3000 in Contra Invasion. Verify both editors open maps unchanged and render waypoints, trigger/boundary overlays, brush previews and wireframe. |
| Resource lifecycle | Verify resize, minimize/restore, Alt+Tab, fullscreen/window transitions, repeated map loads, shutdown and device removal/recovery or clear failure. Run hardware and WARP smoke. Use DX11 Debug Layer and inspect live objects after shutdown, including the injected failure and restart paths. Record a blocked Debug Layer run separately. |
| SIM and compatibility | Verify saved-game loading, strict replay playback and diagnostic SIM CRC/RNG with matched data. After 13e.2f closes, back up each mod EXE outside the mod before installing the final DX11 EXE. Verify identical EXE hashes and aligned effective data. Run a sustained Contra Invasion LAN battle at unlimited and 60 FPS. Record disconnects, desyncs and any first differing tick. Keep both replay files. |
| Performance | Use the 13e.3a paired comparison to verify 13e.3b results. Assess P95/P99 frame times and repeatable DX11 regressions relative to the unchanged DX8 reference. Record the outcome and any architect-approved exceptions. |

Record PASS, FAIL, BLOCKED or NOT TESTED for each gate and cite the logs. Track pre-existing World Builder Generals exit code `0xC0000374` and Win32 `.big1` alias loading in their own reports. Decide any acceptance exceptions with the architect before progressing to DX8 removal.

### Fixed candidate for final acceptance

The owner authorized freezing the package 03 source and proceeding to 13e.3c. The pinned source is `26b091ce6e08cc439fbbd8fa4e557379fb711d83`. Further performance changes are deferred while this build is under acceptance. DX8 remains the archived comparison reference. The release executables were built from the pinned source without the timing instrumentation. Build commands, opt-in diagnostics, hashes and logs are under project backup `GFX13e3c-Final`.

| Acceptance check | Result for the pinned candidate |
| --- | --- |
| Four DX11 targets and SDK audit | PASS. Win32 Release built for Generals, Zero Hour and both World Builders with `RTS_DX11_NO_DX8_SDK=ON` and `RTS_SIM_SSE_VEC4=ON`. The audit found the D3D11 import and no DX8 SDK headers or libraries in the checked compiler commands, include records, link commands and PE dependencies. The first build attempt lacked the MFC include path. Adding the installed x86 MFC include and library paths resolved it. |
| Tests and game startup | PASS. CTest passed both suites, with 275 cases each. Hardware and WARP renderer lifecycle probes passed. Both stock games rendered menus. Zero Hour rendered Whiteout through DX11 in Contra Invasion. The archived DX8 EXE loaded D3D8 in the reference launch. The automated game startup probes stopped processes after capture. Normal close in the final game run remains part of manual acceptance. |
| Editor startup and map opening | PASS for opening Tournament Desert in both DX11 editors. Zero Hour World Builder exited normally. Generals World Builder reproduced the existing shutdown defect `0xC0000374`. The owner accepted the manual checks in both editors. |
| Device lifecycle and Debug Layer | Hardware and WARP resize, window toggle, minimize/restore, error propagation and device restart probes passed. Injected menu device loss returned code 1. The world-injection run logged device removal after rendering the map and was terminated by the harness while waiting for the interactive error path. Debug Layer and live-object inspection are BLOCKED on the local PC because the SDK layer is unavailable. |
| Replays and saves | PASS for archived Intel and AMD Whiteout and the Contra regression replay. All completed with exit 0, matched their established last-command markers and reported no CRC mismatch. The AMD marker is 11:23/11:25, as recorded by both historical math builds for this file. Save and reload passed in the owner test. |
| Live LAN and mod visuals | PASS in the owner test on Whiteout. The final Zero Hour DX11 EXE was installed on the Intel and AMD PCs with SHA-256 `949D7FB724EE3EE42E7E8D961E6E4780536019EDECA2A370492E53A132D86F70`. Both prior EXEs are backed up. All 471 checked mod files matched across the two PCs, including the active BIG files, loose INI and scripts and Whiteout files. |
| Performance disposition | REVIEW. Keep the saved comparisons in the cumulative table. On late Whiteout ticks, package 03 measured 12.02 ms p50 and 23.51 ms p99 versus 9.79 ms and 21.25 ms for DX8. In the matched forest diagnostics, package 03 reduced mean display draw time by 18% against package 02. Assess playability on the two target PCs and record the disposition of the remaining performance gap with the architect. |

For the remaining manual check, start both installed EXEs in their mod folders. Use uncapped render FPS on Intel and 60 FPS on AMD for a sustained Whiteout LAN match under combat load. Keep both replays and report desyncs, hangs, visual artifacts and sustained FPS drops. Exercise save/load in a local skirmish. Check Alt+Tab, resolution changes and a subsequent map load. The final editor binaries are in the backup packet under `runtime/Generals` and `runtime/ZeroHour` alongside isolated stock test data and Tournament Desert. Open the map and inspect waypoints, trigger and boundary overlays, brush previews, and wireframe. Mod EXE rollback is available through `Install-LANCandidate.ps1 -Restore`.

The owner confirmed the manual checks and authorized closing 13e.3c. The 13f decision belongs to the owner and MAIN.

### 13e.3c closure

**CLOSED for candidate `26b091ce6e08cc439fbbd8fa4e557379fb711d83`.** The owner accepted the manual Contra Invasion checks, including a live LAN match on Whiteout, save/load and both World Builders. Acceptance applies to the tested DX11 candidate. Further backend optimization is deferred. The measured DX8 performance gap, the local Debug Layer check, and the known Generals World Builder shutdown defect remain documented.

Both mod installations had the final Zero Hour EXE SHA-256 `949D7FB724EE3EE42E7E8D961E6E4780536019EDECA2A370492E53A132D86F70`. Both GENREP records have the same executable compatibility CRC `1E36E407`, map CRC and seed. The session lasted 11:05–11:06 by the wall clock. Both recordings report normal completion with no desync, early quit or player disconnect flags.

| Recording | Simulation ticks | Recorded game time | Strict headless marker | INI CRC |
| --- | ---: | ---: | --- | --- |
| Intel | 18,216 | 10:07 | 10:06/10:07 | `FB32BCE6` |
| AMD | 18,277 | 10:09 | 10:07/10:09 | `439A7D4A` |

All 182 shared simulation CRC checkpoints match from tick 105 to 18,205. Both strict headless playbacks on the pinned candidate reached their last recorded command and exited with code 0 without CRC mismatch messages. The recurring INI CRC pair matches the earlier BIG alias investigation. The 471 verified mod files and the simulation CRC checkpoints agree. Leave the difference in effective INI loading recorded as an existing configuration discrepancy.

The original replay copies, hashes, parsed CRC evidence and playback logs are in `GFX13e3c-Final/lan-final`. See `acceptance.json` for the verified summary. The DX8 removal decision remains separately tracked as 13f. GFX 30–32 continues under the existing #128 roadmap and its own acceptance gates.

## 13f — removal preparation

The owner authorized starting 13f after 13e.3c. The accepted DX11 backend was merged to fork main as `1b502787ddf955ee9e47d72471466ba39facea03`. The merge has the same tree as the accepted review branch. Its source matches `26b091ce6e08cc439fbbd8fa4e557379fb711d83` outside the acceptance document. The four SDK-free Win32 Release executables and the LAN evidence remain reproducible from that source. This worktree is based on the integrated revision and preserves the 13e.3c acceptance artifacts.

| Area | Finding and decision for 13f |
| --- | --- |
| Generals, Zero Hour and both World Builders | The accepted MSVC Win32 configuration already builds all four using Direct3D 11 and an empty DX8 SDK dependency graph. Default builds still select the legacy path. To change the default, reuse the tested configuration and agree on the output names and installation behavior. The current DX11 variants add `-dx11` to each output name. |
| W3DView | Both tool wrappers still link `d3d8lib`. The SDK-free configuration skips both executables through `if(TARGET d3d8lib)`. `Core/Tools/W3DView` still has native DX8 calls, including the screen cursor and texture dialogs. Decide whether to port the viewer or retain a separately built legacy viewer before deleting the target. |
| Optional exporter | `max2w3d` is enabled when the optional 3ds Max SDK target exists. Its CMake file links `d3d8lib` for the legacy `basetsd.h` include. Verify the supported exporter configurations before changing their include source or build contract. |
| SIM math and toolchains | The tested D3DX-free SimVec4 path is gated to modern MSVC Win32. The legacy Bézier path still consumes `rts_dx8_support` and `d3dx8math.h`. A broader toolchain transition or default change requires the SIM compatibility decision and appropriate replay/LAN evidence. |
| CI and release | GenCI still has VC6 and Win32/MinGW lanes. Replay jobs and the local installation tool expect the legacy executable names. Weekly and historical release workflows have explicit VC6 artifact paths. Coordinate modern DX11 and legacy-reference jobs with MAIN and #149. |
| Platform libraries | DirectInput uses `dinput8` and `dxguid` separately. Those libraries are part of the input path and do not imply a Direct3D 8 graphics dependency. Keep serialized FVF/vertex conventions until their callers have been audited. |

### 13f.1 archive and rollback

The [owner and MAIN decision](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7344523102) approves development in one package with separate commits. The source rollback point and historical W3DView revision are `1b502787ddf955ee9e47d72471466ba39facea03` (tree `f9249992855a52439d0e31f17d469c8a9349a3dd`). Both standalone W3DView targets are excluded from the active build and install. The historical revision retains the viewer source and build rules. Both World Builder targets remain in the active build.

| Archive | Identity and use |
| --- | --- |
| `GFX13e2f-NoDx8Sdk/DX8` | The four historical DX8 game and editor executables. All four hashes match the sibling `SHA256.json`. `generalszh.exe` has SHA-256 `FEF15317B6ADD4792DF61A454B6EC5A6D5AE7AA4A4C9BC88F8077EC8604A0F72`. |
| `GFX13e3-BackendReview` | The matched DX8 timing build is `profile-base-dx8.exe` (SHA-256 `D6ACE340D90F4A7E81DD3BFD719DA7C1BBF9B67FAB59DD38D897DD442992A604`), based on `82aa342243cf65652ce69c88d42bb8f1e938eab0` with the archived timing instrumentation and SimVec4 enabled. Keep `build-base-dx8.cmd`, `whiteout-late-summary.json`, `packet03-release-summary.json` and the cumulative comparison above. The late open-view P50/P95/P99 was 9.79/14.49/21.25 ms for DX8 and 12.02/17.34/23.51 ms for DX11 package 03. |
| `GFX13e3c-Final` | The four accepted DX11 executables, hashes, replay evidence and mod rollback files. The source is `26b091ce6e08cc439fbbd8fa4e557379fb711d83`. Use the saved binaries or a separate worktree at the source rollback point to compare or recover a previous build. |

Archive paths are relative to the project `Backups` directory. For historical W3DView, use a modern MSVC x86 developer shell with x86 MFC, the Windows SDK and Ninja available. From the fork worktree, create a separate detached checkout and build the two viewer targets there. CMake fetches the DX8 SDK at `7bddff8c01f5fb931c3cb73d4aa8e66d303d97bc` on this revision.

```powershell
git worktree add --detach H:/GPT/Generals/gfx13-integration/dx8-history 1b502787ddf955ee9e47d72471466ba39facea03
Set-Location -LiteralPath 'H:\GPT\Generals\gfx13-integration\dx8-history'
cmake --preset win32 -B H:/GPT/Generals/gfx13-integration/dx8-history-build -DRTS_BUILD_GENERALS=ON -DRTS_BUILD_ZEROHOUR=ON -DRTS_BUILD_GENERALS_TOOLS=ON -DRTS_BUILD_ZEROHOUR_TOOLS=ON -DRTS_BUILD_GENERALS_DX11_EXPERIMENTAL=OFF -DRTS_BUILD_ZEROHOUR_DX11_EXPERIMENTAL=OFF -DRTS_DX11_NO_DX8_SDK=OFF
cmake --build H:/GPT/Generals/gfx13-integration/dx8-history-build --config Release --target g_w3dview z_w3dview
```

The archive check reuses the existing builds and measurements. The historical build command is recorded from the target definitions and was not rerun for 13f.1.

### Remaining 13f acceptance gates

13f.2 requires SIM review of the MSVC Win32 SimVec4 default, standard executable names, and alignment with [CI #149](https://github.com/prnnsn/GeneralsGameCode/issues/149). The approved names are `generalsv.exe`, `generalszh.exe`, `WorldBuilderV.exe` and `WorldBuilderZH.exe`, with `RTS_BUILD_OUTPUT_SUFFIX` preserved. Verify this checkpoint before removing DX8 in 13f.3. The final acceptance covers four MSVC targets, MSVC and MSVC+vcpkg presets, editor and install paths, renderer recovery, strict replay/save and two-PC LAN, and the absence of DX8 graphics dependencies in the active include, link and runtime graphs.

The opt-in MinGW-w64 i686 GCC candidate uses the existing SimVec4 implementation. The SSE2 and FP options apply only to `SimVec4.cpp`. The SDK-free configuration omits MinGW's global D3D8 link and D3DX8 alias. The existing MinGW toolchain excludes the MFC tools, so validate the two game targets with MinGW and both editors with MSVC. Use a fresh `mingw-w64-i686` configuration with `RTS_SIM_SSE_VEC4`, both game DX11 options and `RTS_DX11_NO_DX8_SDK` enabled. Keep the existing FP-mode behavior and compare effective x87/MXCSR settings, the archived D3DX8 oracles, modern strict replays and link/import lists. The earlier standalone golden probe matched 512 Transform and 512 Dot results under GCC 16.2.0. Full MinGW game and replay parity is pending.

Both backend configurations use the standard output names and the existing output suffix. Use separate build directories to compare DX8 and DX11. The Zero Hour mod installer and CI replay consumer already look for the standard game names. CI #149 still needs to verify that its modern producers actually supply the expected DX11 artifacts and that replay jobs exercise the required checks.

### 13f.2 local validation

Candidate source `01a79455371f5b0530d51b73845ed2395b2819fa`. Build scripts, hashes and logs are in the project backup `GFX13f2-Validation`. Both configurations explicitly enable DX11, SDK-free mode and SimVec4. The Win32 MSVC build retains its standard local FP options. MinGW GCC 16.2.0 adds its own FP options only to `SimVec4.cpp`.

| Check | Result |
| --- | --- |
| Builds and SDK audit | Four MSVC Release executables and both MinGW Release games build with their standard names. Both include/link audits and x86 import tables show D3D11 and no DX8 SDK or Direct3D 8 graphics dependency. DirectInput retains its SDK-provided `dxguid` definitions. |
| SimVec4 | Both compilers match the D3DX8 oracle on 512 Transform and 512 Dot results. A separate finite-input comparison of the two compiler builds matches across 10,250,000 Transform and Dot pairs, including aliased Transform. Output SHA-256 `ad04283ccee089638773dfc1bb223c889750e4e4fff7e91495009ea8de714011`. The harness used x87 control word `007f` and MXCSR `00001f80` and confirmed unchanged control bits. This evidence covers the isolated routines. |
| CTest and startup | Both MSVC CTest suites and both hardware/WARP lifecycle cases pass. Both games reach the stock menus on each compiler with D3D11 loaded. Both MSVC World Builders open Tournament Desert. Zero Hour World Builder exits normally, and the known Generals World Builder exit `0xC0000374` reproduces. The hidden game startup checks force-close the process after capture. |
| Zero Hour MSVC strict replay | Contra `04:49/04:49`, Whiteout Intel `10:06/10:07` and Whiteout AMD `10:07/10:09`. All exit 0 with zero CRC mismatch messages on audited EXE SHA-256 `0825FBC958205BE4A9AE2B474B641AA273129DD03AE1F13A2EF038DFD974EB9A`. |
| Zero Hour MinGW strict replay | FAIL on the same fixtures and mod data. Contra first mismatches at frame `4700`, both Whiteout recordings at frame `3404`. Each process exits `0xC0000005` after printing the mismatch. The source of the simulation difference and the post-mismatch exception are open. Examined EXE SHA-256 `8E0ADC8FC313807643A73A1C0FA079657DCE038AC834540AEBB81C23D8EF1A50`. |
| Generals strict replay | Both available stock 1.08 fixtures stop at frame `110` on each compiler, matching the earlier modern MSVC reference result. A compatible modern Generals replay is still needed. |

The build fixes guard MSVC-only PDB installs, use the MinGW-supported live-object report flags, include the required C++ header, keep the existing known-folder lookup flags and link DirectInput GUID definitions explicitly. The gameplay and SimVec4 source arithmetic are unchanged by this checkpoint.

### 13f.2 clarified acceptance and switch preparation

This subsection records the previous MinGW acceptance plan. The compiler support decision below supersedes its runtime and replay gates.

[MAIN's clarification](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7345247570) keeps MSVC Win32 as the release and runtime reference. The MinGW acceptance gate covers SDK-free builds, strict repeatable playback of pinned MinGW recordings and crash-free supported use. Cross-toolchain playback remains a separate interoperability investigation with the observed failures recorded. Keep the two MinGW build jobs in [CI #149](https://github.com/prnnsn/GeneralsGameCode/issues/149), separate the required same-toolchain regressions from interoperability diagnostics and treat MinGW binaries as experimental pending runtime acceptance. Keep gameplay, CRC/RNG and admission checks intact.

| Fixture or work item | Scope and next result needed |
| --- | --- |
| MSVC | SIM confirmation of the MSVC Win32 SimVec4 default. Retain the three passing Zero Hour fixtures. The two stock Generals 1.08 files both fail at frame 110 on the previous and current modern builds. Record a compatible modern MSVC Generals fixture. |
| MinGW | The verified i686 binaries in `p3-13f-mingw` provide a fixed recording baseline. Record one local stock skirmish per title, with building, unit movement and combat, and archive the replay, EXE and data hashes, compiler/configuration, map and seed. Run strict playback of each recording on its original EXE twice and keep the same files for later candidates. Use the existing stock fixtures in `GFX13f2-Validation/runtime` and preserve the operator's current user data and auto-replay before recording. The game CLI supports playback, while replay recording starts on the normal skirmish game message. Both MinGW recordings are pending. |
| SIM/RNG diagnostics | Inspect Whiteout near frames 3305–3405 and Contra near 4601–4701 first. The Whiteout recordings agree at checkpoints 3305 `528B4EF8` and 3405 `ABA09E45`, around the playback report at 3404. Contra has checks 4601 `95A37BF0` and 4701 `D33BB3C9`, around the report at 4700. These bound the recorded checkpoints around the report. Finding the first divergent tick and subsystem still needs a local trace. Keep the post-mismatch exception as a separate observation until a stack explains it. |

`GFX13f2-Validation/13f2-sdk-free-default-review.patch` is a reviewable draft that passes `git apply --check` against the local 13f branch. It selects the tested SDK-free DX11 configuration on fresh modern MSVC and MinGW Win32 caches, preserves explicit legacy selection during the checkpoint and keeps the optional DX8-dependent `max2w3d` exporter on the SDK-equipped path. When validating the switch, configure fresh build directories rather than reusing a cache with the old options. The draft stays outside the branch until the SIM confirmation and scoped runtime gates are resolved.

After the default-switch checkpoint, remove `corei_ww3d2_dx8`, its native backend sources, the legacy SDK provider and MinGW's DX8 link and alias. Then collapse alternate source and compile-definition paths for the games and World Builders. The approved SimVec4 path replaces the legacy D3DX-backed Bézier path. Shared FVF and vertex/index buffer code remains in use by `DX11RendererMesh` and `DX11RendererBuffers`, even where its filenames still begin with `dx8`. Preserve those interfaces, W3D format values and DirectInput. Validate the final include, link, PE and loaded-module graphs and rerun the scoped replay and LAN checks.

### 13f.2 MSVC-only support decision

The supported-title decision below supersedes the original Generals acceptance items in this section.

[MAIN and the owner](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7345881670) designate modern MSVC Win32 as the supported compiler, including MSVC with vcpkg. MinGW and VC6 remain historical. MinGW builds, same-toolchain and cross-toolchain replay parity, and MinGW runtime failures are outside the 13f acceptance gate. The earlier GCC replay mismatches, subsequent exceptions and isolated SimVec4 comparison remain recorded above. Cross-toolchain compatibility is unverified.

The requested MinGW recordings were interrupted by access violations or closed before the recorder finalized their headers. `GFX13f2-OwnMinGW` preserves the partial recordings, hashes, session logs and `ZeroHour-record.gdb.log`. The live Zero Hour stack shows an aligned SSE store into an eight-byte-aligned `DeferredBatch` during particle drawing. The focused experiment was `5c3d6c6d8c07764d7ef74bb3103dc042ddaa7feb`. MSVC build and CTest passed during the experiment. Generals reached construction with the experiment enabled but produced no complete replay. No equivalent MSVC runtime failure was reproduced. The experiment is reverted in the active package and remains available through Git history. The live draw failure does not establish a cause for headless CRC divergence or the following exception. No strict run was made on those incomplete recordings. Both local user profiles were restored.

The review draft `GFX13f2-Validation/13f2-msvc-default-review.patch` replaces the earlier two-compiler draft. It selects SDK-free DX11 only on fresh modern MSVC Win32 caches, including the vcpkg presets. SIM confirmation, a complete replay recorded by a modern MSVC Generals build and the MSVC default-switch validation remain open. Record a local Generals skirmish with a pinned executable and fixed data, preserve the replay and its last fully read command or clean terminal evidence, and run it strictly before acceptance. Reuse the three MSVC Zero Hour fixtures and the prior profiling and rollback artifacts. Final LAN verification still covers Intel and AMD at different FPS with matched data on supported MSVC builds.

CI #149 tracks active compiler coverage separately. Its local matrix retains 12 MSVC and MSVC+vcpkg configurations plus two ReleaseLog jobs. Existing replay jobs and their checks remain in place. Historical presets and workflow sources remain accessible. [CI decision](https://github.com/prnnsn/GeneralsGameCode/issues/149#issuecomment-7345882548)

### 13f.2 Zero Hour support and local checkpoint

[The owner and MAIN](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7346158059) limit active support to Zero Hour 1.04, World Builder Zero Hour and compatible mods on modern MSVC Win32. CMake defaults to `RTS_BUILD_ZEROHOUR=ON` and `RTS_BUILD_GENERALS=OFF`. Original Generals sources, shared Core and base game resources remain available. Recording a new Generals 1.08 replay and testing its game and editor exit the acceptance scope. Earlier results remain historical.

The local [CI #149](https://github.com/prnnsn/GeneralsGameCode/issues/149#issuecomment-7346159122) candidate `8663154fa` keeps six Zero Hour configurations, one ReleaseLog build and both Release and ReleaseLog replay checks. Active Weekly packages only Zero Hour. The ZH replay workflow still downloads both original game data archives. The workflow graph and presets pass static checks. Publication and hosted CI validation remain pending.

The source revision on the local GFX branch is `1e206173a04a3b63327ae44f6be1ee160507ab5b`. Archives are under `GFX13f2-ZH-MSVC`. The fresh MSVC Win32 Release builds use explicit SDK-free DX11 and SimVec4. The vcpkg configuration uses the x86 Windows triplet and the manifest's base features.

| Check | MSVC Release and MSVC Release with vcpkg |
| --- | --- |
| `z_generals` and `z_worldbuilder` | Both configurations build `generalszh.exe` and `WorldBuilderZH.exe`. Include dependencies, link commands and PE headers show D3D11 and no DX8 SDK. The fixture startups load D3D11 and do not load D3D8. |
| CTest and lifecycle | 275/275 tests in each build. Both DX11 lifecycle cases pass on hardware and WARP in each build. |
| Stock startup | Zero Hour shows the menu in each build. The hidden startup harness ends the game process after capture. World Builder opens Tournament Desert and exits with code 0 in each build. |
| Strict Zero Hour replays | Contra reaches `04:49/04:49`, Whiteout Intel `10:06/10:07` and Whiteout AMD `10:07/10:09`. All six runs reach their archived terminal time markers and exit 0 with zero CRC mismatch messages. |

Logs, executable hashes and runtime evidence are in `sdk-audit-msvc.json`, `sdk-audit-msvc-vcpkg.json`, `replays-msvc.json`, `replays-vcpkg-msvc.json`, `runtime.json` and `runtime-vcpkg.json`. Other CI presets, vcpkg FFmpeg and a new live LAN run remain validation items for the applicable checkpoints.

The reviewed draft `GFX13f2-ZH-MSVC/13f2-zh-msvc-default-review.patch` prepared the same SDK-free DX11 build for fresh supported configurations. The combined manual acceptance still covers Invasion, save/load, the editor, resolution and device recovery, and a matched-data Intel/AMD LAN run with different FPS limits.

### 13f.2 Zero Hour DX11 default

The owner confirmed the MSVC Win32 SimVec4 default. `2b80276057090c8ed1728d2b1530eb94897d2604` applies the reviewed build switch without changing the Bézier source. Fresh `win32` and `win32-vcpkg` caches select Zero Hour, SDK-free DX11 and SimVec4 with the standard executable names. Existing CMake caches retain their saved choices. Use a fresh build directory when checking defaults.

`025fb3679` stages the vcpkg runtime DLLs from the build output during installation. Previously `z.dll` was present beside the built executables and absent from the install directory. The regular MSVC build uses its existing built-in compression dependency. The vcpkg check uses the base manifest features.

| Check | Result |
| --- | --- |
| Fresh `win32` and `win32-vcpkg` Release | Default builds, standard game/editor EXE names and the current ZH tool targets pass. Cache, header, link and PE audits confirm SDK-free DX11 in both. |
| CTest and DX11 lifecycle | Both builds pass 275/275 tests and the hardware/WARP lifecycle cases. One first WARP window-restore check failed during concurrent graphical checks and passed on a serial rerun. |
| Modern strict replay | Both binaries exit 0 without CRC errors on Contra and the two Whiteout recordings and reach their expected terminal markers. |
| Install and startup | Both staged games reach their stock menus. Both World Builder copies open Tournament Desert and exit 0. The vcpkg install includes the build's `z.dll`. The game startup harness ends the game after capture. |

Archives and launchers are under `GFX13f2-ZH-Default`. The local acceptance launchers use the installed MSVC build with the existing Invasion working directory and an isolated ZH World Builder map fixture. Confirm gameplay, resolution and Alt+Tab, map reload and editor behavior before removing the active DX8 backend. Save/load and matched-data live LAN remain part of the final 13f acceptance.

The source rollback point for this checkpoint is `4abae9427`. The archived DX8 reference and historical W3DView instructions remain under 13f.1. Preserve the DX8 renderer and provider until acceptance of the DX11 default checkpoint.

The owner accepted the manual Invasion and World Builder Zero Hour checks for the default DX11 candidate recorded in `df4ba02c0`. This closes the 13f.2 checkpoint and enables 13f.3. The final LAN and combined acceptance apply to the 13f.3 candidate.

### 13f.3 active DX8 retirement and LAN candidate

Candidate `2428c05a939c7a4fe6496e4f3882d0cd36bdd950` removes the DX8 renderer target, SDK provisioning, backend selection options and the legacy Bézier API from the active build. Zero Hour and World Builder ZH link DX11. The validated SimVec4 path retains its operation order and compiler flags. The `USE_DETERMINISTIC_MATH` branch retains its original sequential arithmetic with API-independent storage. Both Bézier objects compile in that alternate configuration, and the regular object references SimVec4. Both configurations lack D3DX8 references in the inspected object. DirectInput and shared buffer and FVF code stay in use. Historical renderer sources and toolchains can be built from `1b502787ddf955ee9e47d72471466ba39facea03`.

Fresh MSVC Win32 Release and MSVC Win32 Release with vcpkg build the game, editor, tools and extras. The plain MSVC build also builds the benchmark. Each CTest run passes 275 tests. Compile and link audits confirm that the active graph excludes the DX8 backend sources, SDK headers and libraries. Both game and editor PE files import D3D11 and have no D3D8/D3DX8 imports. The install directories contain the active ZH tools and the vcpkg install includes `z.dll`. Logs and checksums are under `GFX13f3-LAN` in the project backups. The vcpkg build uses base manifest features. Hosted CI and vcpkg FFmpeg are separate checks.

Both configurations pass the hardware and WARP renderer lifecycle cases. Both staged game executables show the stock menu, and both editors open Tournament Desert and exit normally. The graphical startup harness ends the game after capture. Both game EXEs finish Contra and the Intel and AMD Whiteout recordings at their expected terminal markers. All six strict runs exit 0 with zero CRC mismatch messages.

The two mod folders have 471 matching checked files. Win32 wildcard enumeration of Intel's normal working directory still returns two disabled `.big1` files as `.BIG` aliases. The Intel LAN launcher uses `gfx13-integration/ini-probe` as the working directory. Its 18 `*.big` results and all 471 checked data files match the AMD mod folder. Keep the existing disabled archives in place. The main Intel mod folder remains suitable for the separate visual checks with its existing data.

The plain MSVC candidate is installed as `generals.exe` in both mod folders. Both copies match SHA-256 `04F2D0C718186107C245A80E4BFFF1B2B4A2A9619A20901B9F3CDB53FFEEB237`. The installers verify the previous EXE hashes and back them up separately. Access ACLs match those before replacement. Run `Run-LAN-Intel.cmd` on Intel and the deployed `generals.exe` from the mod folder on AMD. Keep the two new Whiteout recordings for header and simulation CRC comparison. Live gameplay, save and load, editor overlays and repeat load, and the two-PC LAN match remain the final manual acceptance.

The source rollback point is `b754cf29f`. Revert `2428c05a9`, then `d73e30664`, to restore the accepted default-switch checkpoint. `GFX13f3-LAN/Install-LANCandidate.ps1 -Restore` restores the two separately backed-up executables.

### 13f.3 final owner acceptance

The owner confirmed the final manual Invasion and World Builder Zero Hour checks and reported a completed two-PC LAN match without desync. Both installed executable hashes still match the accepted 13f.3 MSVC binary.

| Whiteout LAN evidence | Result |
| --- | --- |
| Match duration | 12:31 on Intel and 12:33 on AMD by replay timestamps. Simulation duration 11:01 and 11:02, respectively. |
| Match identity | Both recordings share map CRC `04C392A9`, seed `23462625`, executable CRC `DC6CF4E4` and INI CRC `439A7D4A`. The recorded start times differ by one second and the files represent different local slots. |
| Recorded simulation CRC | All 198 shared checkpoints agree, from tick 108 through 19805. Both recordings contain 396 CRC records with no internal differences. Neither reports a desync, disconnect or early quit. |
| Strict playback on the installed candidate | Intel reaches `11:00/11:01` and AMD reaches `11:01/11:02`, the expected markers derived from the last recorded command. Both processes exit 0 with zero CRC mismatch messages. |

Archived originals, hashes, parsed CRC values and playback logs are in `GFX13f3-LAN/final-replays`. The replay headers do not record each client's external render FPS cap.

**Local acceptance complete for `2428c05a939c7a4fe6496e4f3882d0cd36bdd950`.** Main integration must account for CI #149. The old active workflows still request VC6, MinGW and original Generals builds. The separate CI candidate `8663154fa` updates that matrix to supported Zero Hour MSVC builds and retains both replay checks.

### 13f integration with CI #149

The combined candidate `b994db83f575f1245b2b48d8b24f41d5899e03e6` has the accepted 13f engine source and the reviewed Zero Hour CI matrix. It retains six MSVC Win32 configurations, including vcpkg, the ReleaseLog producer, both Zero Hour Replay Checks and the base game data required by Zero Hour. The active Weekly workflow packages Zero Hour. Historical VC6, MinGW and Generals 1.08 files and revisions remain available.

The local ReleaseLog build of the combined candidate builds `generalszh.exe`, `WorldBuilderZH.exe` and the ZH tools and extras. CTest passes 275 tests, and the game and editor pass the DX8 dependency audit. The pre-existing final Release builds, strict replays and LAN evidence apply to the accepted engine source. The workflow and script static checks pass. Logs are in the project backup `GFX13f-CI149`.

GitHub rejected GenCI dispatch with HTTP 422 and no run was created. Replay Check still requires authorized runner data and verified terminal evidence. The owner explicitly allowed this integration once on the local acceptance evidence, with hosted CI recorded as unverified. Keep both Zero Hour replay checks and their failure conditions. This exception applies only to this combined candidate and its documentation.
