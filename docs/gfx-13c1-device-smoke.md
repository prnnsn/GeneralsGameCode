# GFX 13c.1 — standalone D3D11 device smoke test

Independent of 13b.3 resource migration. Follow #82, #86 and roadmap. Baseline f83baba8079d7206527ab313d37c439cc5d6de2e. #97/#99 have advanced DX8 texture staging/mapping but are not device-test dependencies. Standalone implementation candidate. This is not a playable renderer or a change to the shipping executable.

## Scope
Create an opt-in Windows-only standalone test executable/target using Windows SDK D3D11/DXGI, isolated CMake switch default OFF, with no dependency from the four shipping game/editor targets. Keep legacy Win32 D3D8 SDK/build unchanged. Check existing CMake options, supported compiler and SDK; report toolchain prerequisites. Use explicit device/context and windowed swap chain creation, hardware feature-level negotiation and explicit WARP test mode; document chosen feature-level minimum and depth/stencil format with capability checks (initial D24_UNORM_S8_UINT candidate). Handle unsupported hardware clearly, no silent game fallback. Debug layer optional and gracefully absent; report selected adapter, feature level and HRESULT errors.

Create RTV/DSV, set viewport, clear known color and depth/stencil, present. Verify resize releases/unbinds all back-buffer references before ResizeBuffers, recreates views, handles zero/minimized size without spinning, and clean shutdown. Check failure paths for partial initialization, resize and present/device removal; log removal reason; do not claim full game resource recovery. Separate deterministic WARP/headless-capable readback test from interactive window/present smoke where practical. Use scoped COM ownership, render-thread context, no legacy API mixing or native pointer escapes into game interfaces. No game Renderer selection, shader translation, SIM or mod changes in this slice.

## Acceptance
- Default OFF: normal Win32 Release builds of both games and editors remain unchanged, no new D3D11 runtime dependency on them; check link/imports.
- ON: compile and run isolated x86 executable on hardware and WARP where available; record adapter/feature level, clear/readback color, depth/stencil creation, resize/minimize/restore and repeated init/shutdown. Debug layer clean where installed. Explicitly mark unavailable device/debug/runtime cases; do not simulate success.
- Exercise injected init/resize/present failures or test seam and verify cleanup. Document run commands and actual results. Do not merge automatically. Subsequent 13c.2 can be split into VB/IB and texture/target slices after their corresponding neutral contracts are stable. In particular #99's borrowed DX8 void* handle is transitional, not a portable owning GPU resource. Do not integrate a partially capable backend into gameplay.

## Implementation candidate

Standalone target in Tests/DX11Smoke; configure separately with `cmake -S Tests/DX11Smoke -B build-dx11 -A Win32`, or use `-DRTS_BUILD_DX11_SMOKE=ON` with the existing game build. Run `gfx_dx11_smoke.exe --warp --debug` and again without --warp. Requires feature level 11_0. Verifies alternating red/green RGBA readback on every pixel, depth/stencil creation, exact requested client and back-buffer dimensions, zero-size skip retaining views, actual client resize/minimize/restore, and repeated init/shutdown. This is a finite windowed smoke probe, not a game renderer or full interactive device recovery; real driver/device-removal failure, debug-layer live-object checks and Windows execution remain local review gates. No Windows compile/runtime test performed here.

## Follow-up to #120 review (2026-11-28)

Primary GFX, #125. No game/INI/SIM/RNG/NET contracts changed. C/R 3/3 for the standalone smoke stage. On synchronized main b3541b66, the review record asks for stronger resize and failure paths. The candidate now verifies actual requested client size, actual swap buffer format/dimensions/sample count, zero-size retention, and alternating clear/readback colors. Resize invalidates published views/dimensions before attempting reallocation; a failed path cannot draw using stale dimensions. On a real ResizeBuffers failure, log device reason.

Run with `--failures` in addition to ordinary hardware/WARP runs (e.g. `gfx_dx11_smoke.exe --warp --debug --failures`). Five explicit test seams return failure after device creation, after RTV creation, before ResizeBuffers, after successful ResizeBuffers, and before Present after verified readback. A real unexpected failure before the seam is not accepted as a successful injection. Each failure instance is destroyed, then a fresh device/swap chain is created for the same window and verified. This is cleanup/reinitialization testing, not actual driver HRESULT injection or in-place game device recovery. Check actual debug-layer output and live object reporting locally; occluded Present remains distinguished in the log. Exact client size may be constrained by the local window environment; record it rather than claiming success. No builds, compilation, GPU execution or local test results in this update. Verify normal and failure modes on hardware and WARP after authorization. Keep #95 independent of #94 and no shipping backend changes.

## Local review follow-up

Each normal pass and each fresh device created after an injected failure require at least one `Present` result of `S_OK`. An occluded attempt can verify readback, but a series of only occluded attempts leaves presentation unverified. When the debug layer is active, teardown reports live objects to the debugger after releasing the views, swap chain, and context. Inspect that output separately from the smoke executable's exit code.

## Local Windows validation

Win32 Release built the standalone `gfx_dx11_smoke` target at `417e0695a47b14b407baf436dac4e12fc5365efa`. The executable was verified as x86. NVIDIA hardware (vendor `0x10de`, device `0x2c02`) and Microsoft WARP (vendor `0x1414`, device `0x008c`) selected feature level `11_0`.

- Ordinary runs passed on NVIDIA and WARP. Every presentation completed without reporting occlusion. Back-buffer dimensions, depth/stencil creation, readback, minimize/restore, and repeated device creation were verified by the test.
- Both `--failures` runs reached all five injection points and verified a fresh device and presentation after each one.
- Both `--debug --failures` runs reported that the debug layer was unavailable, then passed with the ordinary runtime. Live-object reporting and real driver/device-removal failures remain unverified.

The game executable was unchanged. To roll back the local test follow-up, rebuild the standalone target at `1aa823d69bc4bb71f1c2fe7b98ecac3020617325`.
