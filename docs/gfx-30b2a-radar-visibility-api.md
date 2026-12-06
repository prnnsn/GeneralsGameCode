# GFX 30b.2a — read-only radar shroud gate

Owner-directed AI-assisted internal fork candidate. #128, [MAIN approval](https://github.com/prnnsn/GeneralsGameCode/issues/128#issuecomment-7263696480). Baseline b3541b66e183c52e8fb082f993f02b1006db1865. Primary GFX, mandatory SIM review; RNG/NET invariants, PERF cost. C/R 3/3 (relative estimate). No consumer or existing getter changes; this branch alone has no visual effect. #121/#122 acceptance and #123 audit required before enabling interpolation. No independent SIM implementation.

## Contract and source audit

Both titles get identical methods on PartitionData and Object; the manager readiness predicate is a read-only helper, not a new lifecycle flag. Existing PartitionData::getShroudedStatus may update cache, previous status, everSeen and ghost snapshots. Its invalid-cache result passes the radar shroud gate exactly when at least one covered cell is CLEAR: all fogged/shrouded cells are hidden irrespective of the FOGGED vs SHROUDED historical distinction. PartitionCell::getShroudStatusForPlayer reads only current cell state. Cell looker/shrouder transitions invalidate touching COIs, and updateCellsTouched invalidates all player statuses after replacing coverage. Object registration marks cell coverage dirty; movement and geometry changes require coverage refresh. PartitionManager::update removes the dirty flag before rebuilding coverage and sets updatedSinceLastReset at entry, not completion. TheContactList identifies the contact processing interval but is cleared before pending undo-shroud processing. Hence isRadarVisibilityQueryReady rejects obvious unsafe phases, **not** proof of update completion; caller must use a safe same-thread phase outside all SIM/partition update/reset/load callbacks. No live SIM access from worker.

For a live valid object, retain ALWAYS_VISIBLE and absent partition exceptions at Object level. PartitionData rejects missing/mismatched owner, dirty cell coverage, invalid count or missing COI/cell. Fogged/shrouded or other unsupported cache states hide. For CLEAR/PARTIAL_CLEAR or the applicable invalid-cache states scan current COIs, require at least one clear cell; scan validates each entry, including after the first clear cell. A valid visible cache alone cannot authorize stale visible data. This is intentionally conservative if an inconsistent cache or pending coverage is encountered; measure scan cost before considering a proven-safe fast path. DISABLE_INVALID_PREVENTION follows the legacy conditional. No writes to shroud, previous, everSeen, dirty or ghosts; no calls to legacy getter/invalidate/update. Player validation checks range and player slot. Destroyed objects are denied. This is not the complete radar gate (temporary-hidden, local-only, observer, stealth/detected/disguised remain GFX). Do not change getShroudedStatus call order or cadence including hero icons and failure/retry. No serialized layout, CRC/RNG, gameplay pacing or protocol change.

## Independent API review / local fixtures (not yet executed)

Use equivalent cloned/reset fixtures or controlled replay states for legacy comparisons: calling the mutating getter twice on live state is not a valid comparison. Run in both titles and both DISABLE_INVALID_PREVENTION configurations, where supported. Record expected result, actual result, cache/previous/everSeen/dirty/ghost state before and after repeated query; verify no allocator/ghost callbacks or new mutating getter calls. Cases:

| Fixture | Expected radar shroud eligibility |
| --- | --- |
| invalid player index/slot, no manager, before first update/reset/load | false |
| contact-list update or dirty cell coverage, no COI, missing/mismatched COI | false |
| valid cache CLEAR or PARTIAL_CLEAR, coherent current coverage with clear cell | true |
| cached FOGGED or SHROUDED | false |
| invalid cache with all fogged/shrouded or no cells | false |
| invalid cache with at least one clear cell and coherent coverage | true |
| INVALID_BUT_PREVIOUS_VALID in enabled configuration | same invalid-cache gate |
| inconsistent visible cache with no clear cell | false, escalate mismatch to SIM |
| valid live Object ALWAYS_VISIBLE or no partition data in safe phase | true, full radar predicate still applies |
| destroyed object, invalid player, reset even with exception | false |

Inspect actual partition lifecycle including late dirty updates after GameLogic partition pass, cell invalidation, observer switch, and reset/load. Confirm safe phase with SIM before adding consumers. Compare both game/editor builds and replay per-tick CRC/RNG, MP at differing FPS; PERF measure calls/COIs scanned and frame overhead with #121 baseline. No runtime or compile claim; no test fixtures executed or registered in this change. Local agent must add/execute appropriate fixtures after authorization.

## Next slice — separate consumer review

Once #121 and #122 are accepted and API receives SIM review, implement full read-only radar gate and history as independent candidate on the accepted base. Capture permitted coordinates on consecutive completed ticks only, stable object identity plus map/view epoch; recheck current full visibility on intermediate frames, invalidate history immediately on hidden/unknown/teleport/ID reuse/discontinuity; show only current authorized position on reappearance, never extrapolate. Keep legacy mutating checks in original overlay/hero/forced paths, authoritative clicks unchanged. Separate visual layer must not reuse stale visible overlay on map/clear/upload failure or when a marker disappears. Preserve #122 comparison and old cadence while establishing a separate sample cadence. 128x128 quantization limits smoothness; finer visual representation is separate #30b.3 decision. No thread split or backend-specific changes. Independently test interpolation and visibility loss, reset, map/observer/load, pause/stall, failure/retry and pixel comparison. No builds/compilation/merge without explicit owner permission.
