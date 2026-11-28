# INI Validation System — roadmap

Scope: Zero Hour (GeneralsMD) first; shared Core changes must build for both games. Integration order, not PR creation order. C = complexity, R = regression/determinism risk (1–5). All code changes in separate draft PRs for review; no automatic merges.

Baseline: main 1ca0688fb2ba8b04f45720f9fc37ad3e952c4061. Issues #53–68. Initial state: no INI validator implementation confirmed in main. Drafts: #76 (this roadmap); #78 is the cumulative 01a + 01b.1 delivery, #77 is reference/fallback only. Track actual merged commits, draft/closed PRs and test evidence, not merely issue closure.

## Contract

- IIV (EXE_STARTUP): only defects that cannot be repaired by the selected map, or required before map loading. Map-repairable dependencies are DEFERRED, not ERROR. A cached null that is never refreshed is not repairable merely because the target can be declared in map.ini.
- MIV (MATCH_LOADING): validate effective definitions for the selected map after map.ini/solo.ini and all relevant overrides, before first dependent use and simulation. If an early consumer runs during loading, validate its prerequisites before it runs. Validate map script references after deserialization, before execution.
- Every report entry explicitly identifies IIV/MIV; include source file/line, owner, module/tag/field/target, latest effective override if available, map context and session summary. Never invent source information.
- BIG provenance: report SourceType (BIG/LOOSE/UNKNOWN), BIGFile (actual archive name, including extension; relative archive path when available), and File (virtual INI path). Loose source: BIGFile=N/A; unavailable provenance: UNKNOWN. Capture the VFS source at the actual successful open, never infer it by a later lookup. Preserve separate source metadata for the effective erroneous field, its original definition and latest override where known. Missing targets have no invented archive; report the INI containing the reference. No change to VFS priority or mounting order. See #53, #56, #68.
- Diagnostics only until explicit runtime-fix stage. Do not mutate game state, RNG, name keys, IDs, masks, CRC, Xfer or network/replay formats. No per-frame checks. Preserve fatal parsing paths and existing accepted syntax. Do not run game objects/scripts to validate. Clear map metadata on unload/failure.
- Default compatibility behavior until Warn/Strict policy is reviewed. Strict cannot block an IIV DEFERRED reference. No late asymmetric match abort.

| ID | Scope | Issue | C | R | Depends on | Initial status |
|---|---|---|---|---|---|---|
| INI 01a | Diagnostic stage, severity, record formatting and unit tests | #53 | 1 | 1 | — | Included in combined draft #78; #77 reference |
| INI 01b.1 | Isolated session collector, counts, sorted records | #53 | 2 | 1 | 01a | Combined draft #78 |
| INI 01b.2 | Report writer, BIGFile and source metadata, session counters; provenance-aware deduplication | #53 | 2 | 1 | 01b.1,04a.2 | Planned |
| INI 02a | Classify resolution timing and map-repairability per field | #54 | 2 | 1 | — (standalone policy; integrate after 01a) | Draft #129 |
| INI 04a.1 | Owned source metadata and typed reference observations | #56 | 2 | 1 | 02a | Draft #137 (stacked on #129) |
| INI 04a.2 | Actual VFS open provenance, INI parser capture, binding registration | #56 | 3 | 2 | 04a.1,01a | Planned |
| INI 04b | Effective reference tracking, per-field archive provenance, override removal and lifetime | #56 | 3 | 2 | 04a.2 | Planned |
| INI 05a | Unknown fields and fatal parse diagnostic capture, no behavior change | #57 | 2 | 1 | 01b.2 | Planned |
| INI 05b | Numeric/duplicate rules with retail compatibility fixtures | #57 | 3 | 2 | 05a | Planned |
| INI 02b | Startup IIV entry/exit and deferred classification | #54 | 3 | 2 | 01b.2,02a,04a.2 | Planned |
| INI 03a | MIV map-load context and lifecycle (A→B→A) | #55 | 3 | 2 | 01b.2,04b | Planned |
| INI 03b | Effective validation boundary before use/simulation | #55 | 3 | 2 | 02b,03a | Planned |
| INI 06a | GrantUpgradeCreate and explicit Upgrade references | #58 | 2 | 1 | 02b,03b,04b | Planned |
| INI 06b | UpgradeMuxData, TriggerAlt, cameo and other upgrade fields | #58 | 3 | 1 | 06a | Planned |
| INI 07a | CommandButton typed targets and required fields | #59 | 3 | 1 | 06a | Planned |
| INI 07b | CommandSet targets and command semantics | #59 | 3 | 1 | 07a | Planned |
| INI 08 | Object, Prerequisites, PlayerTemplate and Science | #60 | 3 | 1 | 03b,04b | Planned |
| INI 09a | Weapon and WeaponSet (3/8 slots as supported) | #61 | 3 | 1 | 04b,03b | Planned |
| INI 09b | Armor, ArmorSet and DamageFX | #61 | 2 | 1 | 04b,03b | Planned |
| INI 10a | OCL, Locomotor, SpecialPower | #62 | 3 | 2 | 08,09a | Planned |
| INI 10b | Behavior interface dependencies and AIData | #62 | 4 | 2 | 10a | Planned |
| INI 11a | FX/particles/mapped images/audio definitions | #63 | 3 | 1 | 04b,03b | Planned |
| INI 11b | W3D/texture/animation/bone/audio file checks | #63 | 4 | 1 | 11a | Planned |
| INI 12 | Map script static reference validation | #64 | 4 | 2 | 03b,08 | Planned |
| INI 13a | Legacy/Warn and session configuration | #65 | 2 | 1 | 01b.2,02b,03b | Planned |
| INI 13b | Strict / Validate Only, exit codes | #65 | 3 | 2 | 13a,16a | Planned |
| INI 16a | Integration fixtures, BIG/loose priority and map override regression tests | #68 | 3 | 1 | 02b,03b | Planned |
| INI 16b | Retail CRC/RNG/replay/network/save/load comparison | #68 | 3 | 1 | 16a | Planned |
| INI 14 | Separate runtime fail-closed fixes for malformed configurations | #66 | 3 | 3 | 06a,07a,08,16b | Planned |
| INI 15 | Optional measured lookup caching | #67 | 4 | 3 | 04b,06b,16b | Planned |

## Current draft review order

Review #76 as documentation; review 01a and 01b.1 commits within cumulative #78 (now targeting main). #77 remains a component-level reference/fallback, not a separate delivery. #78 includes four original commits and three files; main has advanced 86 commits at audit 669bdff. A repeated GitHub check after retargeting reports mergeable=true; INITest.cpp on main has the same blob SHA as the original merge base. Refresh against current main and inspect the integration before building; no engine hooks are active and no test result is claimed. No automatic merge. INI 02a is independently prepared in draft #129 against main 669bdff: first-pass field matrix and standalone policy/test cases, not integrated. Review in parallel with #78; 04a.1 is prepared in draft #137, stacked on #129 to reuse policy types; review the incremental diff and retarget after #129 integration. Actual VFS capture 04a.2 and effective-field tracking 04b remain separate.

## INI 02a audit gate

See the matrix in draft #129 (docs/ini-reference-resolution-matrix.md). Distinguish actual target-only refresh, explicit source-field reparse/removal, early parse failure and unverified repairability. Unknown coverage is not ERROR or VALID. Upgrade map-definition lifetime/mask cleanup and cached consumer refresh are unresolved; do not assume adding a target repairs a cached null. The standalone policy takes verified facts, never performs lookup or mutates engine state. Four policy tests registered, not executed.

## INI 04a.1 handoff — 2026-11-28

Primary INI, local agent reviews and tests only after owner authorization. Draft #137 adds SourceFile/SourceLocation (BIG/LOOSE/UNKNOWN, actual supplied archive name/path, virtual file, source line and load layer) and caller-owned ReferenceRegistry (raw observations, field/token/binding/timing/requirement/repairability, list index). It deliberately does not resolve names, infer archive origin, deduplicate observations, or compute effective fields. Six new GoogleTest cases registered, not executed. 04a.2 must capture the actual selected VFS file at successful open without changing priority or performing a second lookup; 04b owns inherited/overridden/removed field resolution. 01b.2 consumes the same source metadata in diagnostics, not a second provenance model. Review #129 → #137; #78 remains the separate cumulative diagnostic/session draft. No engine integration or build claim.

## Review gates

1. Compile shared changes for Generals and Zero Hour, including legacy compatible configuration; run unit tests.
2. Verify wrong fields, missing required targets, explicit None, forward references, map-added target, map-replaced/removed module, repeated map, failed load, save/replay. Verify identical virtual paths across BIG archives, loose/BIG precedence, effective field override provenance, unknown origin and map unmount. No invented full coverage.
3. Compare correct data with diagnostics on/off: IDs, CRC, RNG sequence, replay results, network simulation; measure startup/load time and RAM.
4. Record test outcomes and link each PR. Do not claim merged or verified until evidence exists.

## Delivery batching (owner decision 2026-11-28)

Keep step IDs and Issues as acceptance criteria, not compulsory separate PRs. One thematic draft, individual commits, unit/fixture coverage per slice and a single combined full build/test cycle where feasible. Planned groups, contingent on dependency acceptance and small diffs:

| Group | Steps | Gate |
|---|---|---|
| INI-A | 01a + 01b.1 (#78) | Diagnostic records/session only; refresh main first. |
| INI-B | 06a + 06b (#58) | Upgrade references, common fixtures; no runtime fixes. |
| INI-C | 07a + 07b (#59) | CommandButton/CommandSet diagnostics only, after 06a. |
| INI-D | 09a + 09b (#61) | Weapon/Armor diagnostic rules only; preserve 3/8 slot support and no SIM changes. |

01b.2 report writer remains dependent on 04a provenance; 04a/b, IIV/MIV lifecycle and actual integration boundaries remain separately reviewable due to VFS/override/session risks. Keep syntax acceptance changes, script checks, asset checks, Strict/Validate Only, runtime fixes and optional lookup cache isolated where their test requirements differ. INI 16 fixtures grow alongside each group; final compatibility gate remains distinct. Split any group if diff, risk, ownership or diagnostics become harder to isolate.

## Cross-Issue delivery audit — 2026-11-28

All 16 open INI issues #53–68 remain individually tracked. INI-B (#58, 06a+b) and INI-C (#59, 07a+b) may be delivered in one combined PR after core/typed-reference/lifecycle gates if diagnostic-only changes are small and independently reversible; implement Upgrade references before CommandButton references, separate commits and acceptance checklists. Otherwise deliver B and C separately. INI-D (#61, 09a+b) is one Weapon/Armor diagnostics candidate independent of #32/#33/#34. INI-A #78 already contains #77. #54/#55 remain separate integration boundaries and #56 retains independently reviewable actual-source and effective-override stages. #57, #60, #62–65 remain separate work packages; #66 runtime enforcement and #67 optional measured caching must not be bundled with diagnostics. #68 supplies common fixtures throughout, plus one final complete compatibility gate on the exact cumulative head. No duplicate full build for component references; retain all individual acceptance tests. Issue descriptions #53/#54/#55/#56/#58/#59/#61/#68 record this delivery policy. No issue closed, no engine change or test claim.
