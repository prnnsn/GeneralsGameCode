# GFX 31a — SIM and presentation timing baseline

This patch adds named Tracy call-site scopes for both games. The existing `GameLogic::update` and `GameClient::update` zones and frame marks remain in place.

- `GFX31.EngineUpdate` covers the engine update up to the subsequent `FramePacer` wait.
- `GFX31.LogicUpdate` covers calls admitted by the existing readiness check. The call can run scripts and return during a freeze without advancing the simulation. Use the existing `LogicFrame` plot to count tick advances within a continuous replay segment. Report logic calls and tick advances separately.
- `GFX31.ClientUpdate` includes `GFX31.DisplayUpdate` and `GFX31.DisplayDraw`. Report nested zones separately from the inclusive total. `DisplayDraw` measures CPU time in the draw call, including driver work and early returns. Count draw calls separately from any measured presentation rate.
- `GFX31.RadarUpdate` measures the radar subsystem update. `GFX31.RadarOverlayDraw` measures texture refresh during drawing. `GFX31.RadarOverlayRefresh` measures the forced refresh path used on player and observer changes. The display draw zone includes the periodic overlay zone when it runs.
- `GFX31.AudioUpdate`, `GFX31.MessagePropagation`, `GFX31.NetworkUpdate` and `GFX31.ClientStep` cover their existing calls. `VERIFY_CRC` stays in its original block.

## Capture and compare

1. Build both Win32 games and World Builders with Tracy on and off and run both CTest suites. For options compatible with the legacy mod `dbghelp.dll`, see [the existing Tracy setup](render-quad-depth-workers.md). Compare replay CRC at corresponding logic frames and compare tick counts with the uninstrumented baseline.
2. Capture #121 before applying #122. Reuse the same replay segment, FPS cap, resolution, visible radar and Tracy options for both captures. Include a heavy battle, where marker count can expose allocation or capture cost. Use separate runs for forced refresh, pause, multiplayer stalls and a minimized window.
3. Compare overlay call counts and CPU time per call and per engine update, reporting median, P95 and P99. Use matching `LogicFrame` intervals, exclude load/reset from timing summaries and report draw-call and tick rates separately. Keep the timing zones enabled in both captures.

The scopes have no rendering backend dependency. GFX 13 remains the primary migration workstream. Win32 builds, replay checks and captures are pending.
