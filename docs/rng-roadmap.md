# RNG — determinism and diagnostics roadmap

Owner-directed internal planning, 2026-11-28, baseline main 669bdff725182da2b279bc8f7787a55ddab2f837. RNG reports to MAIN; draft #135 defines scope pending integration. Existing NET 10 task names and issue history are retained. No new issues, no automatic closure/merge, builds or compatibility claims. ZH first, shared Core consumers considered.

| Stage | Issue | Status / dependency | Risk / complexity | Local gate |
| --- | --- | --- | --- | --- |
| RNG Stack A / NET 10a | #131, #5 | Draft #138: candidate schema, bounded capture, offline comparator and fixtures | R1/C3 | Review wire format, C++/Python golden bytes, malformed inputs, collision, overflow |
| RNG Stack B / NET 10a | #131 | After format review; engine hooks, manifest, lifecycle, baseline | R2/C3 | OFF vs BASIC/RNG trace and штатный CRC equality, stock ZH/Invasion/replay/MP, shared Core |
| RNG Stack C / NET 10b | #132 | After verified #131; SPSC, worker, flight recorder | R3/C4 | Race/lifetime/overflow, worker errors, slow/full disk, same CRC |
| NET 10c.1 | #133 | After #132; independent optional compression | R1/C2 | Roundtrip, corruption, RAM/CPU, worker limits |
| NET 10c.2 | #134 | After #132; diagnostic CRC on immutable copies | R3/C4 | Same-snapshot synchronous reference, snapshot cost, no live-state worker read |
| RNG Audit | #2 | Parallel static audit, see rng-call-audit.md; behavior changes blocked by baseline and explicit version decision | R4/C4 for sequence changes | Golden legacy traces, version barrier, gameplay and saves/replays |
| Factions | #4 | Parallel audit, see rng-faction-audit.md; coordinate #6/#69 | R3/C3 for pool changes | Stable pool across clients or pre-start rejection, frame-0 CRC, dynamic factions |

#5 remains umbrella. Stack names are subdivisions, not new issue IDs. Stack A and B share one contract and corpus; C may need schema evolution for interior gaps/rolling windows, not a replacement logger. Compression and diagnostic CRC are independent review gates; do not combine them simply to save builds. Do not combine #2 sequence changes, #4 faction changes or GFX snapshot changes with logging. Constructor fixes separately reversible after default semantics are verified. All code changes require owner-controlled integration.

## Interfaces and responsibilities
- RNG owns RNG/CRC invariants, logging/comparator, authoritative ordinary-match eligibility contract in #4. ZH #6 owns dynamic faction/Challenge data model and consumes this contract once. UI #69 consumes eligibility, sets Random sentinel rather than drawing.
- NET owns transport, start handshake/seed authority, version negotiation and mismatch notification. RNG supplies deterministic inputs and diagnostic invariants. Host fairness is separate from deterministic equality; no protocol changes in #131.
- SIM owns gameplay order/timers and effect semantics; consult on SlowDeath/Weapon/OCL. PERF owns measured non-graphics optimization; jointly measure instrumentation. GFX owns presentation snapshots; no worker reading live simulation or duplicate snapshot system. INI owns validator/provenance, not game semantics.
- MAIN decides cross-direction compatibility gates, release order, overlapping shared files, and version policy. Do not change gameplay/defaults to hide a mismatch.

## Required evidence
No runtime results yet. For #131 obtain baseline replay per checked frame, exact build/config identity, seed/commands, per-stream event count, checkpoint CRC; compare OFF/BASIC/RNG across peers and differing render/audio settings. Record p50/p95/p99 frame/capture, RAM, bytes and drops, no invented budgets. Later preserve same fixtures for #132–134. Separate diagnostic CRC from штатный network CRC, accumulated from independent CRC, and first observed divergence from causality. Local agent owns authorized compilation/test and reports actual results. No automatic upload of traces. Keep legacy simulation behavior until migration explicitly approved.

## Handoff
Review #138 first. Resolve canonical call-site manifest, collision failure, exact seed hash encoding, match identity, lifecycle and schema edge cases before engine wiring. Next prepare Stack B on current main or approved stack base; do not duplicate #138. Audits in this documentation PR are partial source inventories, not complete mod-data audits. Record next update in this roadmap and existing Issues after review.
