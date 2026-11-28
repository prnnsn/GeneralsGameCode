# Engine optimization roadmap (OPT)

Planning revision: 2026-11-28; audited main: `ceb024e`.
Existing PRs #32–52 are open drafts as checked for this revision. This document changes planning only; it does not integrate, close, or supersede their implementation branches.

## Stack plan

| Stack | PRs | Delivery and review |
| --- | --- | --- |
| OPT-A | #35, #40, #36, #39 | First combined implementation/integration stack, preliminary R1/5. Apply #35 before #40 (shared SpecialPower store); #36 and #39 independently. Separate commits, individual review and rollback; one combined validation pass. |
| OPT-B | #42, #43 | Conditional thematic stack. Validate name index and INI override lifecycle before slot iteration. Separate commits and individual tests. |
| OPT-C | #44, #45, #46, #48 | Shared Behavior infrastructure first (#44); each consumer remains independently reviewable. Avoid duplicate caches; preserve original callback order and lifetime semantics. |
| OPT-D | #37, #51, #52 | Keep distinct PRs. Finish local mask optimization, then evaluate disabled-object membership, then expiration scheduling. Check per-frame determinism separately at each stage. |
| OPT-E | #32 | SIM / Perf: occupied weapon-slot iteration; independent implementation PR, standalone harness passed, engine tests outstanding. |
| Independent | #34, #38, #41, #47, #49, #50 | Do not bundle into OPT-A. #34 has code and standalone harness results; engine tests outstanding. #50 is profiling first. |
| SIM / Feature / ZH (not optimization) | #33 | Zero Hour-only eight-slot expansion; independent feature PR, test both combinations with #32. |

## OPT-A implementation contract

- #35: retain original fallback for missing/non-sequential SpecialPower IDs.
- #40: exact name matching, preserve override chains, base vector order and reset semantics.
- #36: derived weapon-presence flag; audit template copying, inheritance, all mutation sites and map overrides.
- #39: derived UpgradeTemplate name-key index; preserve first match, linked-list enumeration, IDs and mask allocation.

Before assembling the stack, rebase against current main and review the original PR patches. Implement design-only #39/#40; verify #35/#36 code individually. Use one integration branch with separate focused commits and record original PR provenance. Do not mark the original PRs superseded or merge them until owner/reviewer approval; avoid double application. Build both game configurations where shared Core is affected and World Builder as appropriate. Compare per-frame CRC/RNG and replay behavior, save/load, map override/reset, CPU cost and memory against baseline. Reject changes without demonstrated benefit or correctness.

## Global gates

Preserve original SIM order, RNG calls, gameplay, limits, Xfer/CRC format, replay/network compatibility and INI/World Builder semantics. Derived indexes must be rebuilt or invalidated on load/reset, and never control nondeterministic iteration. Keep GFX 13/DX11 priority recorded in AGENTS.md; do not mix engine optimization stacks with renderer migration. All risk estimates are preliminary, not benchmark results. #32, #34–37 contain draft code; #38–52 contain design proposals. No engine build or runtime validation is claimed by this roadmap.

This is an AI-assisted planning document for the owner’s fork, not an upstream submission.

## Delivery consolidation — 2026-11-28, main 669bdff

Current implementation candidates: OPT-A #106 includes #35/#40/#36/#39; OPT-B #111 includes #42/#43; OPT-C #112 includes #44/#45/#46/#48. Review component commits and test each behavior within the combined candidate; do not compile/merge original design or code PRs a second time. Retain originals for provenance/fallback until owner/reviewer acceptance. Each stack keeps its own deterministic regression gate; do not combine A/B/C into one large SIM PR.

Independent code candidates: #110 (LocomotorSet/#38), #108 (TurretAI/#41), #113 (Behavior name cache/#47), #109 (SpecialPower cooldown/#49), #114 (ModelConditionState profiling/#50). Do not duplicate the design briefs in implementation. No additional bundling: lifetime, memory/benefit measurement and per-frame CRC isolation differ. #113 and #112 share object lifecycle concerns: integrate sequentially and recheck construction/teardown, not one inseparable change. #114 remains diagnostic-only with baseline measurements. #32 (OPT-E, SIM/Perf) and #34 remain standalone PRs. After individual code review, they may share one local integration build and comprehensive test session if current-main diffs remain independent; preserve per-change CRC/behavior checks and isolate any regression. #33 remains a separate feature and gets cross-combination testing with #32. OPT-D remains deferred/isolated; no new implementation. No additional code merging, runtime or build claims. Reuse build artifacts only from the identical tested commit/configuration; run shared fixture sets once per integration head, not once per original brief.

## Classification convention

`SIM` identifies the affected simulation subsystem, `Perf`/`Feature` the purpose of the change, `OPT-*` the performance roadmap group, and `ZH` the Zero Hour target scope rather than a thematic category. PR #33 is `[SIM][Feature][ZH]`; it is not part of OPT-E. Preserve independent review and serialization/network/replay compatibility gates. Shared Core changes still require relevant base Generals regression coverage.

## PERF Architect handoff — 2026-11-28

Audited main `669bdff725182da2b279bc8f7787a55ddab2f837`; coordination proposal #135 at `5e17833` is open, not yet integrated. Owner → MAIN → PERF Architect → PERF local agent. This section supersedes outdated planning/status text above; no change to project-wide priorities or other directions' ownership.

**Scope:** measured non-graphics performance improvements preserving gameplay. PERF prepares remote code and static reviews; local agent reviews/adapts and performs builds/tests only with explicit owner authorization. RNG reviews deterministic invariants; SIM reviews mechanic contracts; MAIN resolves cross-direction changes. No automatic merge or closure.

**Status:** #32/#34/#106/#108–114 are ten open implementation/diagnostic drafts, no merge or local review result found in their PR discussions. #104 is planning only. #106, #111, #112 are the combined delivery paths; #108/#109/#110/#113/#114 correspond respectively to #41/#49/#38/#47/#50. Do not apply original and replacement implementation paths together. Preserve original history until owner-approved disposition. OPT-D (#37/#51/#52) is excluded from active work. #33 belongs to SIM, not PERF. #114 remains profiling-only; ask MAIN/GFX to confirm primary ownership of further model-state/render optimization before further changes.

### Integration queue and local-agent handoff

| Wave | Candidate | Gate / scope |
| --- | --- | --- |
| 1 | #106, #110, #109 | Individual static review; check override/reset and copy/load lifetime. Locomotor fast paths only; do not introduce query cache without measured need. |
| 2 | #32, #34 | Independently review; coordinate #33 with SIM. Shared regression fixtures; reconcile #34 against #106 in ThingTemplate before combined build. |
| 3 | #108, #111 | Review active turret membership and dynamic script command overrides. Reconcile shared AIUpdate.cpp; consult UI on command contracts. |
| 4 | #112, then #113 | Review stable interface/name membership, mutable module-array access, construction, teardown and save/load. Preserve callback order and test memory overhead; sequential integration. |
| Diagnostic | #114 | Existing Tracy cache-hit and transition profiling only; coordinate with GFX and #128 timing work, avoid duplicated instrumentation. |

Wave ordering is a proposed PERF review order, not a merge authorization. Parallel static review is allowed; independent patches may share a local build/test session only after owner authorization and compatibility checks, with individual regression attribution and rollback. No combined A/B/C mega-PR.

### Cross-direction overlap audit

Changed-filename intersection of existing PRs (not a textual conflict or runtime compatibility result):
- #32/#33: WeaponSet.h, WeaponSet.cpp, Object.cpp. SIM owns expansion; retain independent behavior-preserving #32, verify both orders and combined behavior.
- #32/#112/#113: Object.h/Object.cpp; #33 also touches Object.cpp. Reconcile lifecycle and slot paths, consult SIM/RNG.
- #34/#106: ThingTemplate.h/.cpp. Review combined copy, inheritance and cache invalidation.
- #108/#111: AIUpdate.cpp. Independent functions must remain independently reviewable.
- #112/#113: Object.h/.cpp. Sequential integration; common lifecycle and cache invalidation.
- #33/#114: W3DModelDraw.cpp. Coordinate SIM/GFX; no backend or feature work by PERF.

INI #59/#61/#62 and #67: coordinate validation and reference-cache contracts, no duplicate implementation. GFX #128: PERF may provide measurement requirements, not own renderer/presentation separation. RNG #131–134: PERF consults on logging overhead and bounded memory, not a second logger. NET consult for network/replay regression testing.

**Remote next work:** static audit of candidate diffs against current main, pairwise shared-function review, cache lifecycle/invalidation and memory-cost inventory, preparation of deterministic comparison and profiling test matrix. Fix verified defects in existing PERF branches rather than creating duplicate delivery PRs; coordinate with MAIN where contracts cross directions. Do not expand unmeasured caches or new optimization backlog while existing candidates await baseline evidence.

**Local gates:** owner-authorized builds, stock ZH and Invasion Panel, shared Core/base Generals and World Builder where relevant, map overrides and reset, save/load, golden replay per-tick CRC/RNG and multiplayer, matched CPU timing and memory baseline. No new build, compile, package, engine change or measured speedup claimed in this coordination update.
