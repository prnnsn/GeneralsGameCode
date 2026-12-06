# GFX 30b.1 / 32b pilot — radar presentation values

The radar collects marker coordinates and colors into a reusable vector and passes those values to the rasterizer on the same thread. The overlay still uses one checked mip mapping. Refresh cadence, forced refresh, list order, integer coordinates, stealth alpha, clipping and the 2x2 marker footprint follow the existing overlay path.

Collect markers after mapping and clearing the texture. The shroud query can update visibility history and ghost snapshots. A failed map or clear keeps the previous overlay and skips those queries. The vector is cleared for each update and has no serialized state. The change is limited to `W3DRadar.h` and `W3DRadar.cpp` and uses the existing Renderer interface. There are no changes to INI, assets, or replay formats.

## Verification and rollback

1. Compare the old and new overlay pixels for overlapping markers from both lists, clipped edges, stealth alpha, visibility and smaller mapped surfaces. Include an empty radar, forced refresh, an observer switch, and a map reload.
2. Simulate a map or clear failure with an invalidated shroud cache and then retry. Compare the old overlay pixels, visibility history and ghost snapshots before failure and after retry. Build both games and both editors and run the replay CRC and multiplayer visibility checks.
3. Use the same #121 timing zones for the baseline and this change. Compare the first and steady-state refreshes in a heavy battle. The temporary CPU storage can add work while the texture is mapped.

Revert the radar changes and rebuild to restore the previous overlay path. Windows builds, replay checks and timing captures are pending.

## Follow-up

`GameClient::getFrame()` reflects the simulation counter. Multiple display draws can still refresh the overlay at the same qualifying tick. For 30b.2, preserve that trigger until visibility and retry behavior have been verified. Interpolation needs two visible samples for the same stable identity, with history reset on observer or map changes, disappearance and discontinuities. Keep the authoritative radar hit-test and shroud behavior.
