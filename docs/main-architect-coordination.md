# MAIN — development coordination and ownership

Owner-directed internal fork planning, 2026-11-28. Applies to this fork only; upstream CONTRIBUTING.md and AI_POLICY.md remain unchanged. Main Architect coordinates with the owner; no autonomous upstream submissions. This is a planning snapshot, not a runtime validation report.

## Roles and scope

Owner → MAIN → one specialist architect per active direction → its local agent. The specialist plans, audits, prepares focused changes where remotely possible, and directs its local agent. Local agent reviews, adapts, and performs authorized local builds/tests. Agents must not independently change another direction. MAIN resolves dependencies and cross-direction decisions with the owner; it does not replace specialist owners. GitHub is the shared handoff record, not a mechanism to automatically launch separate chats.

| Direction | Status | Primary scope | Excluded / consult |
|---|---|---|---|
| MAIN | Active | Cross-direction roadmap, dependencies, review coordination, integration policy | Owner decides strategy, merges and builds |
| GFX | Active | Renderer, graphics resources, DX11, presentation snapshots, visual effects, render performance | SIM owns authoritative simulation; RNG and NET review invariants |
| PERF | Active | Measured non-graphics optimization preserving semantics | GFX owns graphics optimization; SIM owns feature changes |
| NET | Active | Transport, pacing, LAN, sessions, host authority, network compatibility | RNG owns deterministic behavior and mismatch diagnosis |
| INI | Active | IIV/MIV, provenance including BIG archive, schema/reference diagnostics, validator tests | Rule semantics owned by relevant specialist |
| SIM | Active (new) | Authoritative simulation, mechanics, weapon/armor features, gameplay data contracts | No behavior-preserving PERF duplicate; no presentation ownership |
| RNG | Active (new) | Determinism, RNG streams, CRC invariants, replay/mismatch diagnostics | NET owns protocol and transport; SIM owns gameplay semantics |
| UI | Deferred; architect not assigned | User-facing menu, controls, HUD, lobby QoL | NET owns host authorization/commands; GFX owns rendering infrastructure |
| ZH | Deferred; architect not assigned | Zero Hour-specific behavior, faction/Challenge compatibility and fixes | ZH target alone is not an ownership category; SIM/NET/UI retain domain ownership |
| AI / CORE / TOOLS | Future | AI gameplay; x64/core; developer tools respectively | No new implementation queue until owner approves activation |

One primary owner per task. Secondary directions are required reviewers when their contracts change. Preserve existing task IDs and issue/PR history; do not create replacement issues solely to change owner. A label can denote a target or concern rather than ownership. Reuse existing labels/milestones after verifying them; do not invent duplicates.

## Initial work allocation (existing tickets)

| Work | Primary | Consult / acceptance |
|---|---|---|
| #124, #125, #126, #127, #128 and GFX PRs | GFX | #128 SIM/RNG/NET/PERF; presentation-only first |
| #1 / PR #130, #3 / PR #136 | NET | RNG for CRC, SIM for cadence; LAN independently |
| #53–68 and INI PRs #76–78, #129, #137 | INI | #61 SIM/PERF; #63 GFX; #67 PERF/SIM; #66 relevant mechanic owner |
| PR #32, #34–52, #104, #106, #108–114 | PERF | #32 SIM; RNG for any simulation optimization |
| PR #33 (eight WeaponSlots) | SIM | PERF, RNG, INI, ZH; keep independent of #32 |
| #2, #4, #5, #131–134 / PR #138 | RNG | NET for network/replay integration, PERF for bounded logging, ZH for faction pool |
| #69 | UI (deferred) | NET validates host authority and slot commands; ZH validates faction selection |
| #6 | ZH (deferred) | RNG, NET, UI, INI; preserve stable identifiers, Challenge flag, map/script compatibility |

RNG assumes planning ownership of NET 10a–10c diagnostics (#131–134, parent #5); legacy stage names remain. NET remains responsible for network interfaces and participates in mismatch testing. Do not introduce a second logger, RNG audit, faction-selection implementation or presentation snapshot.

## Critical path and parallel lanes

- GFX: Owner priority revised 2026-11-30: #124 → #125 (GFX13, validated full DX11 transition) → #128 (GFX30–32, complete SIM/presentation separation and stable independently scheduled render path) → measured performance/stability acceptance → #127 (GFX14–29 visual improvements). #126 nonurgent DX8-only optimization remains deferred. Previously approved #128 early backend-independent same-thread work, including GFX30b.2 and its #144/#145 candidates, may proceed in parallel without displacing GFX13; broader threading remains gated by ownership/lifetime and SIM/RNG/NET contracts. GFX13f legacy backend removal remains a separate owner decision. Review #94 and #95 against main and merged batch #120; #118 is already integrated by ancestry according to the GFX audit, verify before disposing of the stale PR; do not reapply. No duplicate state abstraction.
- INI: #53 core → #54–56 stage boundaries/provenance → #57–64 rule families in dependency order → #65 modes, #68 integration; #66 runtime behavior separate; #67 cache optional after measurement and stable reference lifecycle. Use cumulative #78 as the delivery path and #77 as reference/fallback only, verify actual diff before integration; #129 → #137 is a separate policy/provenance stack.
- RNG: #131 Stack A (#138) schema/capture/comparator → Stack B engine integration and baseline → #132 Stack C bounded writer/recorder → #133 compression and #134 diagnostic CRC can proceed independently after prerequisites. #2 audit may run in parallel; any sequence-changing implementation requires an explicitly versioned deterministic baseline and owner approval. #4 may audit and design stable faction eligibility and IDs; #6 remains deferred. Do not implement dynamic factions or UI/Challenge changes without owner/MAIN coordination; no assumption of legacy compatibility.
- NET: #130 pacing review and #3 LAN discovery (#136 policy slice) are separate changes; share test matrix but not a combined semantic patch. Coordinate any timing changes with #128. Network protocol changes require explicit compatibility decision.
- PERF: prefer already prepared combined stacks (#106, #111, #112) after rebase, conflict audit, and review. #106 replaces the implementation path of #35/#36/#39/#40; #111 covers #42/#43; #112 covers #44/#45/#46/#48. Compare #108–110/#113/#114 with corresponding original PRs #41/#49/#38/#47/#50. Do not apply both versions; keep originals until owner approves disposition. OPT-D excluded from active work by owner; #37/#51/#52 remain outside active plan. #32 and #33 independent; test both merge orders and combined behavior on current main. #34 independent subject to current diff.
- SIM: #33 is an early probable feature, not a primary priority, critical-path task or release blocker. Inventory hardcoded slot counts, save/Xfer, CRC, replay, INI, AI and World Builder; integration requires explicit compatibility/version policy. No new weapon/armor mechanics until scope approved.
- UI: architect assignment and active #69 development deferred by owner; retain backlog. Future host actions must use NET-reviewed authoritative interfaces, not duplicate network paths.
- ZH: architect assignment and active #6 development deferred by owner; RNG #4 audit may continue, but not a substitute implementation of #6. Preserve Challenge/World Builder/map scripts and ZH-first contribution policy.

### Review and integration gates

Every work item states primary owner, related directions, existing issue/PR, dependency state, scope, non-goals, C/R (1–5), files/contracts changed, acceptance tests, actual test status and next local step. Review actual main/branch/diff before implementation. Shared files are not exclusive ownership: coordinate overlapping functions and data contracts with MAIN before changing them. One implementation path per goal; existing original PRs stay available for provenance until verified replacement and authorized closure.

Use low-risk compatible stacks to reduce build/test overhead when changes share a test matrix and do not hide regressions; keep separate commits and rollback boundaries. Do not bundle independent protocol, simulation, save-schema or renderer-lifetime changes just to reduce build count. Rebase or reconcile stacked branches before integration.

Common gates where applicable: stock ZH and Invasion Panel, shared Core consumers/base Generals, World Builder; INI/map overrides, saves and replays; golden replay per-tick CRC/RNG, multiplayer with differing render FPS and hardware, pause/reset/map reload; performance baselines with identical workload and instrumentation. Compatibility claims require evidence; intentional changes to deterministic behavior or schema need an explicit migration/version policy. No new builds/compiles/packages without explicit owner command; no automatic merge. Local agent supplies actual results, not assumed pass.

## Reporting / handoff

Each architect maintains its own roadmap and issues; MAIN maintains this cross-direction index, reconciles priorities with owner, and checks main/open PRs before updating. Handoff fields: direction, checked commit/branch, completed with links, active PR and dependencies, next actions, blocker/risk, local tests needed/results, decision requested. Keep current GitHub issue IDs, use existing labels where verified, and update only the responsible direction's records. New directions need owner approval and a distinct scope.

Initial audit: GitHub open search returned 32 issues and 46 PRs on 2026-11-28. Search metadata omitted labels/milestones/state fields; counts are returned results, not verified repository-wide totals. Title/body review is not exhaustive diff or runtime audit. Existing GFX roadmap in main lags merged PRs; refresh against current main and specialist docs rather than treating old status text as authoritative. No engine changes or tests in this planning step.

## MAIN roadmap review — 2026-11-28

Owner-directed architecture review of open documentation PRs, not code or merge approval. Six specialist architects are assigned (GFX, PERF, NET, INI, SIM, RNG); UI and ZH assignments are deferred. Existing permission gates remain unchanged.

| Roadmap | Decision | Review gate / next action |
| --- | --- | --- |
| INI #76 | Architecture approved | Cumulative #78 only; #129 → #137; effective reference provenance and integration gates; runtime fixes/cache separate. |
| PERF #104 | Architecture approved | Latest handoff supersedes older OPT-D text. OPT-D #37/#51/#52 inactive. #114 profiling only; further graphics-related changes require GFX/MAIN coordination. |
| RNG #139 | Architecture approved | Stack A/B/C in #131/#132, independent #133/#134 after prerequisites. No sequence, protocol, faction defaults or legacy version changes without agreement. #6/#69 deferred; audit #4 may continue. |
| SIM #140 | Architecture approved | #33 candidate, nonblocking; #32 independent, compatibility policy explicitly unresolved. Future mechanics are candidates only. |
| GFX #96 | Architecture approved at 0f3fb6e | All previous findings addressed; RNG milestone ownership corrected, OPT-D inactive, #128 early independent lane, matching MAIN coordination block in AGENTS.md. Integrate #135 first or together under owner control; GFX13f separate decision. |
| NET #141 | Architecture approved at 2d52b44 | Independent #130 pacing and #136 LAN lanes, #3 follow-ups conditional; RNG owns NET10 diagnostics. Candidate stages require fresh audit and scope/compatibility decision; no new implementation authorization. |
| MAIN #135 | Updated for owner review | This coordination document is the architecture decision record; no independent GitHub self-approval or merge claimed. |

The six specialist roadmap approvals cover documentation and planning only. No implementation PR, build, test, merge, protocol or save-format change is authorized by this review. All source-audit limitations and local verification gates remain. At review, open searches returned 52 PRs and 32 issues; no separate NET roadmap was found during the initial review; the follow-up review found and approved #141. The follow-up review checked GFX #96 head 0f3fb6e257432c25b182c6d35f0449d7fb709552 and NET #141 head 2d52b44ab4abee001ab95264c0a4d9eeee785743; #96 changes only AGENTS.md and docs/gfx-roadmap.md, #141 only docs/net-roadmap.md. The MAIN coordination block in AGENTS.md matches #135. Milestone mapping is a proposal, not actual provisioning. The review is not an exhaustive repository or runtime audit.

## GFX priority revision — owner decision 2026-11-30

After the validated full DX11 transition, prioritize the complete SIM/render separation (#128) over new graphics effects (#127). Existing stage numbers and ownership remain; do not renumber or duplicate tickets. GFX13e.3 compatibility/performance acceptance remains mandatory; GFX13f removal of DX8 is not implicitly authorized. The early independent presentation lane and the specific GFX30b.2 contract in #128 comment 7263696480 remain in force. Existing #144/#145 remain candidates subject to their review and acceptance gates. No additional early threading authorization.

Before starting optional visual upgrades, accept immutable presentation snapshot ownership/publication, interpolation, independent render cadence, actual render thread/backend submission separation and synchronization/lifetime/reset gates; assess worker parallelism where justified by measurements. Verify stock ZH/Invasion and shared consumers, per-tick CRC/RNG, multiplayer/replay, visibility, race/lifetime tests, bounded memory/queues and representative matched CPU/GPU frame-time measurements, including snapshot cost, low/high core counts and weak GPU conditions. A separate render thread does not guarantee higher FPS in GPU-bound scenarios. Re-profile before choosing effects and their quality budgets. Critical correctness, severe regressions, migration prerequisites and separation-enabling fixes remain eligible under existing rules; optional effects stay deferred. No automatic build, test execution, merge, or new feature authorization. GFX Architect owns the detailed GFX roadmap and implementation schedule; MAIN owns cross-direction coordination.
