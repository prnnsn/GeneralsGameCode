# SIM — simulation and gameplay roadmap

Owner-directed internal fork planning, 2026-11-28. Primary owner: SIM Architect; local SIM agent reviews and validates; MAIN coordinates interfaces and the owner authorizes builds and merges. AI-assisted planning in this fork, not an upstream submission. Baseline main: 669bdff725182da2b279bc8f7787a55ddab2f837. Coordination: [PR #135](https://github.com/prnnsn/GeneralsGameCode/pull/135), still draft at review; after integration follow AGENTS.md and docs/main-architect-coordination.md.

## Priority and scope

Owner clarification 2026-11-28: eight WeaponSlots is an early probable feature, **not a top priority or a release/critical-path blocker**. Prepare/review its existing draft without accelerating integration or displacing MAIN's current priorities. SIM is active; feature implementation is not automatically authorized by candidate status. Critical simulation correctness defects are escalated to MAIN when evidence warrants. Preserve deterministic ordering, network/replay and save contracts; intentional incompatibilities require owner/MAIN decisions. PERF owns equivalent-behavior optimization, RNG owns deterministic diagnostics, NET owns transport, INI owns validation, GFX owns presentation, ZH owns title-specific compatibility. No duplicate implementations.

| Stage | Work | C/R (1–5) | State / next gate |
|---|---|---|---|
| SIM 00 | Roadmap / boundaries | 1/1 | Draft for review |
| SIM 01a | [#33](https://github.com/prnnsn/GeneralsGameCode/pull/33) slot-consumer inventory | 3/1 | Targeted source audit recorded; full local search outstanding |
| SIM 01b | Existing eight-slot draft #33 | 4/4 | Remote follow-up 0d8207f85b135527489abe5f237bd2057c7560f4; not compiled |
| SIM 01c | Save/Xfer/CRC, replay/version policy | 4/3 | Static audit; explicit compatibility decision + authorized tests |
| SIM 01d | Cross-check PERF, INI and shared consumers | 3/2 | Targeted diffs reviewed; combined branch verification outstanding |
| SIM 01e | Local review, build/test after permission | 3/2 | Deferred until authorized/prioritized |
| SIM 02 | More WeaponSet conditions | TBD | Candidate only; separate feature approval |
| SIM 03 | More ArmorSet conditions | TBD | Candidate only; existing #34 optimization is PERF, no expansion approved |
| SIM 04 | Damage type expansion / design | TBD | Candidate only |
| SIM 05 | Armor type expansion / design | TBD | Candidate only |

SIM 01a–d share one review record and existing #33. Do not create replacement implementation PRs or duplicate Issues. Keep #32 separate and independently reversible; share fixtures and test matrix rather than merging semantic and optimization changes. No new mechanics are started without owner approval. Candidates are not a commitment to implement.

## Interfaces

- GFX #128 / PRs #121/#123: GFX owns presentation snapshot and timing; SIM specifies authoritative tick/order, values and lifetimes; no renderer-side gameplay mutation or duplicate snapshot.
- NET #1/#130: SIM supplies tick semantics; NET owns pacing; no change to simulation frequency or command order without agreement.
- RNG #2/#5/#131–134: preserve existing slot traversal and RNG call order for A–C; do not change CRC coverage or introduce a logger independently. Golden replay comparisons require baseline/version agreement.
- INI #61/#66/#67: SIM supplies parser semantics and D–H names; INI owns validator/schema implementation. No expanded INI accepted by legacy engine by assumption.
- PERF #32/#34/#106/#108/#111/#112/#113/#114: review semantics, masks, cache/lifecycle and overlaps. #36/#41 remain provenance where replaced by #106/#108 per #135; do not apply duplicate paths.
- ZH: eight slots intended for Zero Hour only; base Generals/shared Core build gate. Faction/Challenge #6 not SIM-owned.

## Acceptance and local handoff

See [SIM 01 audit and local handoff](sim-01-weapon-slots-audit.md). Before authorized integration recheck current main and open PRs. Keep scope separate from armor/damage expansion, AI redesign, protocol and rendering changes. Retain original IDs A–C and order. Explicitly approve compatibility policy before merge (new save format vs retail, replays, MP engine/content identity, cache rebuild). Report actual results and regressions; no performance or compatibility claim from static inspection. No builds, compilation, packaging or merges performed in this update.
