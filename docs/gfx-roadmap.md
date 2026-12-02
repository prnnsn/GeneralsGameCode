# GFX roadmap — DX11, SIM/render separation, then visual upgrades

Owner decision: 2026-11-27. Follow [AGENTS.md](../AGENTS.md) and the existing contribution policies.
This is a planning snapshot, not a claim that untested features work. Refresh main, PRs and profiles before choosing work.
Baseline main for original snapshot: `f01d1eb38654cdcef3eefbf750f7f1d7ed911d80`; delivery audit: `669bdff725182da2b279bc8f7787a55ddab2f837`.
C/R = relative engineering complexity / regression risk (1–5), not measurements.
Current integration baseline: `d28c36b2bec4c86b8e8b8c08fc18cf40e03dd0ab` (#148, 2026-11-30). Active stage: 13e.2f/g; main remains DX8 default. The separate experimental Zero Hour DX11 game is playable in the working branch. #124/#125 are the live acceptance registers.

Owner priority revision 2026-11-30, coordinated by MAIN #146: #124 → #125 (validated full DX11 transition, including 13e.3) → #128 (complete SIM/render separation and measured performance/stability acceptance) → #127 (optional visual upgrades). The previously approved early backend-independent same-thread presentation lane remains permitted without displacing GFX13. GFX13f remains a separate owner/MAIN decision. No optional visual effect may start solely because DX11 is available.

## Completed and ongoing work

| GFX | Scope | State / PR |
| --- | --- | --- |
| 01–02 | Particle texture lookup and vertex colour packing | Merged #9, #11 |
| 03 | Decal streaming | Merged #10 |
| 03b–d | Terrain decal bias and overview depth precision | Merged #23, #24, #29; isolated bias A/B remains open |
| 04–06 | Radix sort, bounded sorting geometry, reusable CPU pages | Merged #12–14 |
| 07–08 | Quad sorting and compatible draw runs | Integrated by #25; count fix #26 |
| 09 | Stencil shadow upload safety | Merged #17; optimization itself incomplete |
| 09b.1 | Shadow-pass counters | Open #75; paused until critical need; retain baseline |
| 10a | Debris profiling | Open #71; paused until critical need; retain diagnostic work |
| 11–11c | Quad-depth workers, settings and profiling | Merged #18, #27, #30; benefit not established |
| 12a–b | Shared static strip prep and shadow rebuild profiling | Merged #28, #70; still serial |
| 13a.1–4 | Material/draw abstraction, roads/scorch, texture addressing, buffer binding | Merged #31, #72–74 |
| 13a.5, 13a.6a, 13a.7 | Filters, scoped terrain bias, road/scorch bindings | Merged #83–85 |
| 13b.1a–b | Resource contract and reproducible corrected inventory | Merged #86, #87, #91 |
| 13b.2a–c | Buffer descriptors, first non-streaming and streaming consumers | Merged #88–90; remaining consumers pending |
| 13b.3a–b | Checked 2D layout and eligible packed DDS path | Merged #92 |
| 13b.3c | CPU-owned packed DDS staging; render-thread completion (soft 16 MiB pending threshold) | Merged #97 |
| 13b.3d | Ordinary 2D all-mip map/unmap through Renderer/DX8, with rollback | Merged #99; task still owns borrowed native resource |
| 13b.2 documentation | Complete buffer adapter implementation notes | Merged #98 |
| 13b.3e–f | Regular 2D allocation/handoff and mip surface acquisition/description | Merged #101–102 |
| 13b.3g–i | Radar mip clear, shroud mapping and object overlay in a single mapping | Merged #103, #105, #107; 288 tests reported per game |
| 13c.1 / 13c.2a–k | Standalone DX11 device, resources and sRGB | Integrated #148; hardware/WARP functional validation reported |
| 13d.1 / 13d.2 | Implemented standalone shader/state contracts and reference adapters | Integrated #148; game parity pending |
| 13e.1 | First game/editor consumer migration package | Integrated #148; residual native dependencies remain |

The reports in #30 and #70 do not justify lowering the default quad worker threshold or parallelizing static shadow strips. #75 identifies small dynamic buffer requests as a candidate for optimization after DX11, not a migration prerequisite.

## Phase A — renderer abstraction (highest priority)

Keep the existing DX8 behavior, state-cache semantics and resource lifetime during each slice. Do not optimize just because a caller is being migrated.

| ID | Scope and acceptance | C/R | Dependencies / status |
| --- | --- | --- | --- |
| 13a.5 | Typed min/mag/mip filters, anisotropy, capability queries; preserve all legacy fallbacks | 3/2 | #73; merged #83 |
| 13a.6a | Scoped terrain depth bias backend operation; preserve capability, cache checks and restoration | 2/2 | #23/#29; merged #85 |
| 13a.7 | Migrate remaining road/scorch buffer binding through existing interface | 2/1 | #72/#74; merged #84 |
| 13a.6b | Typed depth comparison/write/test and blend states; migrate shader consumer; preserve cached vs immediate semantics | 3/3 | #117 merged |
| 13a.6c | Stencil, cull and alpha semantics; both shadow paths; remaining color-mask/global cull follow-ups | 4/3 | Merged #117; partial consumer migration |
| 13a.8 | Fixed-function shader texture combine and arguments, including untracked stage 2; remaining coordinate transforms and other consumers | 4/3 | #118 head already contained in main (compare: 0 ahead); open PR is stale, no duplicate implementation |
| 13a.9 | Indexed draw route/strip API and first consumer batch; remaining raw-device and immediate primitives pending | 3/3 | Merged #119; coordinate remaining Renderer changes |
| 13a.10 | Inventory remaining DX8 dependencies across both titles/editors; ensure an eventual native backend has no hidden direct device access | 3/2 | Continuous; required before full backend selection |

The merged Phase A slices do not complete all draw/state abstractions; retain only residual consumers and the 13a.10 inventory, not already integrated slices.

## Phase B — resource abstraction

| ID | Scope and acceptance | C/R |
| --- | --- | --- |
| 13b.1 | Inventory resource ownership, refcounts, formats, usage flags, pools, lock/unlock, reset and native-handle escape paths; design neutral resource descriptors and lifetime contract. Contract #86 and corrected inventory #91 merged; continue tracking unresolved native dependencies. | 3/2 |
| 13b.2 | Vertex/index resource creation and update API; DX8 reference adapter; retain CPU sorting pages and 16-bit indexing | 4/3 |
| 13b.3 | Texture/surface creation, mip levels, upload, DDS formats and readback; retain legacy fallback behavior | 4/3 |
| 13b.4 | Render targets, depth/stencil, viewport, copies, screenshots and device-reset/resource recreation | 4/4 |
| 13b.5 | Migrate remaining resource consumers in both titles and editors; compile/reference tests for ownership and recovery | 4/3 |

Implement resource interfaces only after lifetime and format semantics are reviewed. Existing W3D resources are still DX8-backed; forwarding methods alone are not enough.

### 13b.3 — canonical completed numbering and next code slices

| ID | Scope | C/R | Dependency / state |
| --- | --- | --- | --- |
| 13b.3a–b | Checked 2D layout and eligible packed DDS | 3/3 | Merged #92 |
| 13b.3c | CPU-owned packed DDS staging; render-thread completion | 3/3 | Merged #97 |
| 13b.3d | Ordinary all-mip map/unmap and failure rollback | 3/3 | Merged #99 |
| 13b.3e | Regular 2D texture task allocation and handoff | 4/3 | Merged #101 |
| 13b.3f | Retained mip surface query and descriptions | 3/2 | Merged #102 |
| 13b.3g | Radar mip clear | 3/2 | Merged #103 |
| 13b.3h | Single-mip checked map; radar shroud writes | 3/3 | Merged #105 |
| 13b.3i | Single-mapping radar object overlay | 3/3 | Merged #107 |
| 13b.3j | Checked pitch-aware terrain atlas | 3/3 | #94 code draft, depends on #105 |
| 13b.3k | Checked cube face and volume slice CPU layout | 3/2 | Merged #115 |
| 13b.3l | Remaining 2D CPU staging/ownership and SurfaceClass lock/access paths | 4/3 | Planned; inspect residuals, do not duplicate #101–105 |
| 13b.3m | Cube/volume actual loaders and native ownership, subresource/face/slice staging | 4/4 | Planned, after #115 |
| 13b.3n | Remaining 2D/surface consumers, partial rects, format and native escape audit | 4/3 | Planned; coordinate 13b.4/5 |
| 13b.4a | Logical color/depth/viewport descriptors and checked single-sample footprint | 3/2 | Merged #116 |

Previous documentation briefs #93 (retained surface access) and #100 (ordinary 2D creation/ownership) overlap the merged #101/#102/#105. Do not implement them as originally written; keep only residual requirements in 13b.3l/n. #94 now contains implementation 13b.3j. Preserve canonical numbering of merged PRs. New drafts are AI-assisted internal fork candidates awaiting local review and Win32 validation.

### Execution lanes and review gates

- Device: #95 standalone code was transferred in #148; reported hardware/WARP functional and injected-failure checks passed. Do not replay #95. Debug-layer/live-object and actual device failure coverage remain open. The 13c.2 resource foundations are integrated; connect them to game ownership in 13e.2.
- Resources: #94 uses #105; #115/#116 descriptor-only code is integrated. Continue actual resource migrations after local review. Preserve DX8 baseline, W3D identity and all unconverted paths. Split 13b.4 into targets/depth, copy/readback/editor previews, reset/recreation/cursor; then 13b.5 remaining VB/IB, textures and escape audit.
- States: #117/#119 merged; #118 head is already contained in main. Reconcile only remaining Renderer header/backend consumers. Preserve original call order and cache invalidation. No new visual effects.
- Host checks: #94 passed 80 isolated atlas combinations; #115 passed 6,285 volume and 198 cube cases; #116 seven depth formats and boundary cases. These are hash-verified host harnesses, descriptor harness uses minimal format stubs. Not game builds or native GPU tests. #117–119 original static validation superseded by the combined #120 integration evidence (four Win32 Release builds, 294 tests per game, reported mod gameplay checks); #95/#148 standalone functional validation reported; debug-layer and real failure gates remain open. Main #107 reported four successful builds, 288 tests per game and game checks, not integrated-candidate results or CRC.
- Refresh current main before applying; merge nothing automatically. #71/#75 remain deferred.

## Phase C — actual DX11 backend

| ID | Scope and acceptance | C/R |
| --- | --- | --- |
| 13c.1 | Isolated Windows DX11 device/context/swap-chain smoke; hardware/WARP, depth, readback, resize/minimize/restore | 3/3 |
| 13c.2 | Implement neutral resource descriptors in DX11, buffer Map/Unmap and texture/surface lifetime; validate uploads and reset paths | 4/4 |
| 13d.1 | Translate fixed-function vertex formats, transforms, lights, fog, material and alpha/texture-stage semantics into shaders | 5/4 |
| 13d.2 | DX11 depth/stencil, rasterizer, blend and sampler states; cache by full descriptors, preserve legacy pass order | 4/4 |
| 13e.1 | Bring up terrain, meshes, particles, decals, shadows, water, UI, fonts/minimap and editor features incrementally | 5/5 |
| 13e.2 | Explicit backend selection/build integration, fallback or clear startup error, resize/fullscreen, device removal, legacy asset tests | 4/4 |
| 13e.3a–c | Matched profiling, measured migration-regression fixes, and final compatibility/performance acceptance | 4/4 |

#148 integrated the implemented 13c.1, 13c.2a–k + sRGB, 13d shader/state slices, and first 13e.1 consumer package. A standalone device test is not a playable backend. Keep all residual resource, shader/state and game/editor acceptance gates open. Avoid promising DX11 FPS improvements or feature parity before 13e.3. Do not ship a partially migrated backend as the default. DX11 work may use Reforged as a reference, but its D3D9-era semantics and resource paths need explicit adaptation to our DX8 baseline. Check source/license and attribute any borrowed code.

### 13e.2 — implementation status and final packets (#125)

| ID | Scope |
| --- | --- |
| 13e.2a | Refresh native escape inventory with #124: first frame / full parity / DX8 removal |
| 13e.2b | Backend selection and neutral resource ownership, explicit experimental opt-in |
| 13e.2c | Game device/context/swap-chain init, clear/present, shutdown and explicit startup error or agreed fallback |
| 13e.2d | Integrate buffer/texture/surface/target operations with game resource lifetime |
| 13e.2e | First experimental native DX11 game frame — functional milestone reached |
| 13e.2f | Remaining game/editor render passes and shader/state parity; excluded mesh decals only after validation |
| 13e.2g | Window/fullscreen/resize/minimize, reset, real device removal/recovery, debug layer/live objects |

**Checkpoint 2026-12-02.** Published working branch `graphics/gfx-13e2-game-dx11` at [337e71222574](https://github.com/prnnsn/GeneralsGameCode/commit/337e7122257458f6e5a0a387e8ce02aee3be825d), 132 commits/153 files, 0 behind main #148. A–C first actual GameMain/W3D frame and stock ZH gameplay reported PASS; 588 CTest and three strict DX8 replays at last code checkpoint, not final DX11 acceptance. Terrain, HUD/fonts/minimap, basic models, shroud, flat/river water, terrain marks/roads/bridges/vegetation, ground and projected terrain shadows implemented in tested scope; MSAA/borderless and synthetic device-loss shutdown reported. Residual passes and lifetime remain open. [Detailed current evidence](https://github.com/prnnsn/GeneralsGameCode/blob/337e7122257458f6e5a0a387e8ce02aee3be825d/docs/gfx-13e2-game-dx11-plan.md); [residual DX8 source audit](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7320417581).

Owner decision [finish all existing graphics passes before next integration](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7315862455): D shadows/occlusion/mesh receivers; E water/reflection/shader/postprocess; F sorting/particles/trails/remaining resource and editor consumers. Reuse common resources/state implementation and connect Generals and both World Builders; close required DX8 native calls/SDK link/import dependencies in DX11 targets. Preserve DX8 reference outside DX11 targets. Related lifecycle 13e.2g in parallel. No premature first-frame merge, no mixed native handles, no implicit default switch. Group compatible slices and shared acceptance, preserve logical commits. No duplicate Issues.

SIM/D3DX8: [local opt-in SimVec4 evidence](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7326291756) reports 8,688 matching diagnostic CRC/RNG ticks, 205 mixed LAN checkpoints and four strict LAN replay runs. Both clients DX11; not a DX8/DX11 comparison. SIM owns contract, default and integration; reported local SIM/GFX commits unavailable for independent source review. Generals strict fixture and full SIM SDK closure pending.

### 13e.3 — final acceptance (owner-approved 2026-12-02)

| ID | Scope / gate |
| --- | --- |
| 13e.3a | Matched DX8/DX11 profiles: same PC, data, camera, ticks, resolution, LOD, MSAA, frame cap and replay speed; light and battle segments including ~11-minute Whiteout LAN replay, repeated alternating runs. CPU/GPU time, P50/P95/P99, pacing, draw/state/constant updates, Map/Unmap, streamed bytes, allocations and RAM/VRAM. |
| 13e.3b | Resolve measured material migration-induced overhead/regressions, particularly mesh residency/repeated geometry uploads and temporary allocations if confirmed. Preserve visual/state/animation and deterministic contracts. Correctness and GTX650 buffer allocation failures remain immediate migration work; no speculative broad rewrite or optional new effects. |
| 13e.3c | Combined final acceptance: both games and both WB, real mod data, visual pass matrix/extended zoom, resource/lifecycle/debug/live objects, strict replay/save/CRC/RNG and mixed-FPS LAN, repeat matched performance measurements. Report PASS/FAIL/BLOCKED/NOT TESTED; no quantified gain yet. |

[Owner-approved performance completion plan](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7326814022). Next integration after all required passes and combined candidate acceptance, separately authorized; 13e.3c before choosing DX11 default and broader #128 work. 13f remains separate. No builds/tests or merge authorized by the roadmap. 

### 13e.3a–b — DX11 backend regression work packet (owner-directed, 2026-12-02)

This is the preparation lane for the already approved 13e.3a–c plan, not a new umbrella issue. Prepare independent candidates remotely for local review; do not activate them in the game or count a speedup before comparison. Preserve the final D–F/13e.2g correctness gates, SIM/RNG/NET, original draw order, asset behavior, and the DX8 reference. Optimize only measured migration overhead; no instancing, GPU particles, new effects, threading or generic refactoring here.

**Static findings at published game candidate [337e71222574](https://github.com/prnnsn/GeneralsGameCode/commit/337e7122257458f6e5a0a387e8ce02aee3be825d):**

- `Backend/DX11RendererMesh.cpp:146–185`: every mesh submission creates CPU staging vectors, repacks vertices per material pass, copies index ranges, and streams both to GPU. This includes rigid geometry; CPU skin deformation and per-pass colors/UVs/shadow masks are distinct cases. Repeated uploads are confirmed by source, not their measured frame cost.
- `Backend/DX11FixedFunctionProgram.cpp:157–202`: every Bind updates the world/fog/coordinate and optional lighting/tree buffers, and every pixel Bind updates texture-stage constants. Native shader and buffer binding remains necessary after intervening passes.
- `Backend/DX11FixedFunctionStates.cpp:201–216`: repeated texture-view requests resolve the same owning device/resource even though the cache owns both references.
- `Backend/DX11RendererBuffers.cpp:69–91,197–224`: one vertex stream is replaced on stride mismatch or insufficient capacity; a stream whose native resource was invalidated must also be recreated. The actual frequency of stride switching, growth, discard and failures is not yet measured. This is not a diagnosis of the GTX650 error.

| Slice | Work / independent gate | Status |
| --- | --- | --- |
| 13e.3a.1 | Capture unoptimized, functionally comparable DX8/DX11 profiles before applying candidates. Count actual CreateBuffer attempts/success/failure by role, stride, capacity and HRESULT; bytes packed/uploaded, Map DISCARD/NO_OVERWRITE, draw counts, constant update requests/actual uploads, texture-view requests, CPU and GPU timings. Use existing Tracy/instrumentation, avoid per-draw logging or synchronous GPU readback in timed runs. Separate diagnostic and release timing builds; identical workload and complete evidence. | Local profiling pending |
| 13e.3b.1 | Avoid byte-identical constant uploads (private per-buffer copy, first upload and replacement must upload; still bind every shader/slot). Reuse identical requested texture views without suppressing actual context state or output hazard checks. | Separate code commits [b5897e92](https://github.com/prnnsn/GeneralsGameCode/commit/b5897e92c842ecaddde49603b3bf8fe060ce094b), [9f8e4712](https://github.com/prnnsn/GeneralsGameCode/commit/9f8e4712a21e785bbe01c8457fe97418350a4527); uncompiled |
| 13e.3b.2 | Retain at most one spare vertex stream to avoid recreation when two strides alternate; keep append/discard ordering, upload success gating and device ownership. Recreate invalidated native buffers, clear failed pending access. Measure additional retained capacity/VRAM; do not assume GTX650 fix. | Separate code commit [8ebeefe5](https://github.com/prnnsn/GeneralsGameCode/commit/8ebeefe5a326624feb0bc602b3af600a6f644c12); uncompiled |
| 13e.3b.3 | If the profile confirms mesh upload overhead: classify rigid immutable geometry vs CPU-skinned, per-instance mutated and shadow variants. Use existing DX11 immutable/rewritable buffer ownership, model/pass/layout revision and device generation; invalidate on material/color/UV/geometry edits, destruction, reload and device loss. Prefer resident index buffers and proven invariant vertex data, then consider bounded reusable staging. Preserve sorted/translucent ordering, polygon order and per-instance lighting/transform/material semantics. No raw pointer-only cache, blanket model freezing or new SIM/Renderer contracts. | Design and local code audit; implementation gated by measured cost and latest local mesh path |
| 13e.3b.4 | Remaining measured migration regressions only: buffer growth/Map churn, 2D and world bindings/constant updates, resource pressure. Context-binding elision requires explicit invalidation for every 2D/offscreen/native pass, ClearState, resize and device lifecycle; do not assume state cache is exclusive. Fix correctness and allocation errors during 13e.2g. | Evidence-gated |

**Review candidate:** [graphics/gfx-13e3-backend-optimization](https://github.com/prnnsn/GeneralsGameCode/tree/graphics/gfx-13e3-backend-optimization), base `337e7122257458f6e5a0a387e8ce02aee3be825d`, head `8ebeefe5a326624feb0bc602b3af600a6f644c12`, three focused commits. AI-assisted internal fork code, not independently compiled or tested. The published base is older than the owner's local D–F/SimVec4/GTX650 work. Local agent must review the exact current local tree, adapt only nonduplicated changes, keep the current local baseline and cherry-pick individual commits rather than merge this stale integration base.

**Acceptance after separate build/test authorization:** run the added constant cache smoke (initial zero, repeated values, signed zero, change, resource recreation, GPU readback), existing DX11 buffer/state/texture tests on hardware and WARP, native debug layer/live objects if available. Check world and 2D pass interleaving, identical constants after ClearState, shader recreation, cross-device rejection, offscreen/shroud/hazard cases, same texture repeated and replaced, A/B/A/B/C/A stride alternation, nonzero offsets, DISCARD/NO_OVERWRITE, capacity growth, failed upload and recreation, shutdown/map reload/resize. No change in expected pixels, draw order or strict SIM/replay/CRC/RNG behavior. Compare baseline and each retained slice on Whiteout and light scenes, same PC/settings/data/ticks; capture P50/P95/P99 CPU/GPU frame time, resource counters, RAM/VRAM and errors (including GTX650). Keep only demonstrated beneficial changes with no material regressions. Use one combined acceptance session after individual static reviews; preserve separate commits for rollback. No build, test, merge, CI or automatic issue closure authorized by this preparation.

## Deferred optimization backlog — measured prerequisites and reassessment

| ID | Task |
| --- | --- |
| 09b.2 | Batch dynamic shadow geometry uploads |
| 09b.3 | Reuse geometry across stencil passes |
| 09b.4 | Reduce resource binding requests |
| 09b.5 | Group compatible shadow draws |
| 09b.6 | Comparative shadow optimization measurements |
| 10b–c | Avoid redundant debris transforms, batching (client only) |
| 11d | Reduce quad-worker overhead |
| 12c | Static shadow parallel preparation |

Reassess each against matched DX8/DX11 traces and the post-separation architecture. Do not reactivate the entire backlog after DX11. Advance only demonstrated migration or separation prerequisites, critical defects, severe regressions, or specifically owner-approved work; reassess remaining candidates after the separation gate. Preserve #71/#75 diagnostics and keep both PRs open, but resume work only for a critical defect, severe regression, demonstrated migration dependency, or explicit owner reprioritization. Do not open DX8 optimization PRs solely from these profiles.

## After accepted SIM/render separation — visual features (GFX 14–29, #127)

Deferred until #128 acceptance, not merely DX11 compatibility. Shader cache, GPU particles and instancing are not automatically activated; evaluate exceptions as measured prerequisites under the existing owner/MAIN rules.

| ID | Task | C/R |
| --- | --- | --- |
| 14 | Shader precompile/cache | 3/2 |
| 15 | GPU particles | 4/4 |
| 16 | Instancing | 4/3 |
| 17 | Soft shadows | 4/3 |
| 18 | MSAA/vegetation antialiasing | 3/2 |
| 19 | Dynamic lighting | 4/3 |
| 20 | Bloom | 3/2 |
| 21 | HDR/tone mapping | 3/2 |
| 22 | Ambient occlusion | 4/3 |
| 23 | Improved water | 4/3 |
| 24 | Water foam/trails | 4/3 |
| 25 | Volumetric smoke/toxins | 4/4 |
| 26 | Atmospheric haze | 3/2 |
| 27 | Weather | 4/3 |
| 28 | Visual building destruction | 4/4 |
| 29 | Battle marks | 3/2 |

These are planning candidates, not guarantees of donor feature availability or implementation compatibility. After #128 acceptance, re-profile representative workloads and establish CPU/GPU/VRAM and frame-time budgets; revalidate scope, benefit and risk before starting.

## GFX 30–32 (#128) — next primary priority after validated DX11

Early presentation-only, backend-independent same-thread slices may proceed before compatible DX11 without blocking #124/#125. Once 13e.3 is accepted, focus GFX development on complete SIM/render separation. Existing drafts retain independent acceptance gates. The owner-approved 30b.2 contract in #128 comment 7263696480 governs #144 (read-only API, mandatory SIM review) and #145 (consumer primitives, stacked on #144); neither enables interpolation yet.

| ID | Scope | C/R | Status / dependency |
| --- | --- | --- | --- |
| 30a / 32a | Audit existing interpolation and SIM/presentation boundaries | 2/1 | #123 documentation draft |
| 31a | SIM/GFX timing baseline, no pacing change | 1/1 | #121 code draft; capture baseline before #122 |
| 30b.1 | Same-thread radar value capture | 2/2 | #122 code draft; no interpolation or threading yet |
| 30b.2a | Read-only radar shroud eligibility, both titles | 3/3 | #144 draft; SIM API review, safe phase and fixture gates |
| 30b.2b | Full read-only radar predicate and position history primitives | 2/3 | #145 draft stacked on #144; no active consumer |
| 30b.2–3 remaining | Connect radar history/interpolation; evaluate optional visual resolution | 3/2 | #121 baseline, #122 acceptance, #123 audit, SIM API review, safe phase/lifetime/visibility gates; no DX8-only path |
| 30c–f / 31b–c | Presentation transform/timer audit and safe visual-only interpolation | 4/4 | Only after relevant ownership and timing review; no SIM/NET semantics changes |
| 32b–c | Immutable snapshot contract and same-thread consumers | 4/3 | Design first; coordinate state ownership, visibility and lifetime through MAIN |

### Later work — gated independent cadence and threading

| ID | Scope | C/R | Gate |
| --- | --- | --- | --- |
| 31 remaining | Independent render cadence where not already supported | 5/4 | Stable compatible DX11 for broader changes, approved SIM/RNG/NET contracts, verified pause/stall/tick semantics |
| 32d | Actual render thread and backend submission separation | 5/5 | Stable compatible DX11; ownership, lifetime, synchronization, reset, bounded queues and cross-direction review |

### Separation acceptance gate before GFX 14–29

Require immutable snapshot ownership/publication, verified interpolation and independent render cadence, actual separate render thread/backend submission, no live SIM access by the render thread, bounded queues/memory, synchronization, resource lifetime and reset/recovery. Assess independent render jobs and worker scaling where measurements justify them; no arbitrary thread count or promise of FPS gain. Compare against the accepted DX11 baseline with matched scenes and CPU/GPU frame times, snapshot capture/consume costs, frame pacing and memory, including weak GPUs and low/high core counts. Verify visibility, pause/save/load/reset, race/lifetime tests, both games/shared consumers, stock ZH/Invasion, replay/MP and per-tick CRC/RNG. Only measured stability/performance acceptance permits optional effects.

Never change authoritative SIM tick behavior, RNG/CRC, network or replay formats incidentally to GFX. Verify per-tick replay CRC/RNG and multiplayer with differing render rates and hardware before accepting cross-direction changes.

### Proposed GFX 13f — separate owner/MAIN decision

Complete removal of DX8 is not approved or scheduled as implementation. After compatible DX11, evaluate remaining native SDK/resource dependencies, both editors, fallback and recovery requirements and compatibility evidence; obtain an explicit owner/MAIN decision before removing the legacy backend.

## Review workflow

Use focused PRs with explicit dependencies and real validation status. Start from current main, keep unrelated SIM/INI/network work out, and do not auto-merge. In the initial DX11 compatibility milestone preserve existing rendering, assets, gameplay and editor behavior; add optional new effects only after the full separation and measured acceptance gate.

## Delivery batching — 2026-11-28

- #115, #116, #117, #119 confirmed merged; #118 is still open against the old #117 branch, but its head is already an ancestor of main (0 commits ahead). Do not rebuild or reapply #118; reconcile its metadata with reviewer separately. #96 is the roadmap review, #93/#100 superseded briefs are references only.
- Phase A residuals: combine inventory/doc-only changes without game compilation; batch small, semantically equivalent state/consumer migrations into one draft per existing renderer interface when all preserve the same call order/cache semantics and share the same trace/visual tests. Keep separate commits per consumer. Do not combine state semantics with resource ownership, reset or backend migration.
- Phase B: group descriptor-only CPU validation with its focused unit tests where no native lifetime changes occur; group proven equivalent ordinary 2D call-site conversions only once mapping/ownership contract is accepted. Keep terrain atlas #94, cube/volume native loader ownership, targets/reset/recreation and native escape changes isolated because failure modes differ. Never rerun completed descriptor PRs as new work.
- DX11 device smoke #95 was integrated through #148; do not reapply it. Keep standalone tests separate from native game resource lifetime and reset validation. Do not mix game backend switch with new effects.
- GFX 30–32: #123 is documentary audit; #121 is independent profiling baseline; #122 is same-thread radar value capture. Keep #121 and #122 separate code reviews; reuse a baseline and one integrated comparison session only after capturing the pre-change measurements and passing individual gates. Do not combine snapshot lifetime, interpolation or worker/thread changes into one PR.
- #71/#75 remain paused; no extra work. No new merge into main or test claim. Preserve draft review gates and explicit dependencies; only one full build per safe thematic integration candidate where feasible, tests per slice still mandatory. Split when risk, test isolation or rollback worsens.

## GFX umbrella issues — owner decision 2026-11-28

Track requirements and acceptance separately from delivery PRs. [#124](https://github.com/prnnsn/GeneralsGameCode/issues/124) covers 13a–13b Renderer abstraction; [#125](https://github.com/prnnsn/GeneralsGameCode/issues/125) covers 13c–13e DX11 backend; [#126](https://github.com/prnnsn/GeneralsGameCode/issues/126) covers 01–12 performance (remaining nonurgent work deferred); [#127](https://github.com/prnnsn/GeneralsGameCode/issues/127) covers 14–29 visual/graphics improvements (after accepted SIM/render separation); [#128](https://github.com/prnnsn/GeneralsGameCode/issues/128) covers 30–32 SIM/presentation separation. #120 integrated #115–119, including #118, and reports four successful Win32 Release builds, 294 CTest cases per game, and a mod gameplay check; #94 remains separate; #95 implementation is integrated through #148, with residual acceptance gates. Link future implementation PRs to the appropriate issue without automatic closing keywords. Keep checkbox completion distinct from runtime acceptance; no duplicate implementation or artificial milestones/deadlines.

## GFX Architect handoff — 2026-11-28

Owner → MAIN → GFX Architect → GFX local agent. Follow #135 and its coordination document after integration; do not edit MAIN's cross-direction policy here. GFX owns renderer/resource lifetime, graphics performance and presentation-only snapshots/interpolation. SIM owns authoritative state and ticks; RNG owns deterministic streams, CRC and diagnostic recorder (#2/#4/#5, #131–134); NET owns pacing, command admission and transport (#1/#130, #3); PERF owns non-graphics optimization (coordinate #108/#114 for shared turret/model consumers); UI is the future owner of user-facing controls and HUD behavior (#69); INI owns resource validation (#63); ZH is the future owner of ZH-specific behavior (#6). UI and ZH architects are not assigned; both directions and active development of #69/#6 remain deferred. Route relevant contract questions through MAIN, not an unassigned architect. Coordinate actual contract changes through MAIN before implementing. Do not assume another agent has accepted a handoff. Preserve earlier DX11-first and deferred-optimization decisions.

### Current work allocation and dependency gates

| Work / issue | Remote GFX Architect preparation | Local agent / acceptance | Gate / C/R |
| --- | --- | --- | --- |
| #94, #124 / 13b.3j | Inspect branch against #148; investigate zero-height failure reaching terrain UV calculations; propose narrowly scoped fix and failure tests once local work ownership is checked | Reconcile backend edits; compare real mod atlas and failure recovery | Independent from #95; 3/3 |
| #95, #125 / 13c.1 | Retain integrated smoke and audit residual failure/cleanup contracts | Debug layer/live objects and real device failure tests, when authorized | Standalone functional tests reported PASS; 3/3 |
| #124 / 13a.10 and residual states | Refresh source inventory against accepted #148; prepare typed state/draw call conversions in small equivalent batches | Trace equivalence, both games/editors, visual/CRC review | No #118 replay; 3/2 to 4/3 |
| #124 / 13b.2, 13b.3l–n | Source-based buffer/texture ownership audit, checked CPU helpers and unit tests; narrow consumer conversions where semantics are established | Native lifetime, actual asset formats, pitch and reset tests | Existing #88–107/#115 contracts; 4/3 to 4/4 |
| #124 / 13b.4b+ | Target/depth/viewport, copy/readback and editor contract slices; prepare descriptors and safe wrappers after source audit | Native target lifetime, preview/screenshots, failure and reset | #116 descriptors only; isolate reset, 4/4 |
| #125 / 13c.2 and 13d | Reuse integrated DX11 resource and shader/state contracts; audit unsupported variants and lifetime | Native game/editor GPU/debug tests, shader comparison and bring-up in 13e.2 | Standalone validated in reported scope; game parity open, 4/4 to 5/4 |
| #128 / #121 | Keep profiling-only baseline and coordinate common measurements with PERF/SIM | Authorized captures before #122, CRC/tick comparison | 1/1; no scheduler changes |
| #128 / #122, #123 | Value-only radar scratch and audit; plan stable visible history/interpolation tests, avoid stale hidden data | Pixel and visibility comparison, map/observer/reset, snapshot cost | 2/2; #122 accepted before interpolation |
| #128 / broader 30–32 | Presentation boundary design only until SIM/RNG/NET/PERF agree on state ownership, ordering, visibility and lifetime | Cross-direction validation, multiplayer/replay, race and load tests | Do not split threads or alter pacing yet; 5/5 |
| #126 / #127 | Preserve backlog; measured prerequisites only for #126; optional #127 after #128 acceptance | Matched measurements and compatibility tests when authorized | Deferred; no new DX8-only optimization or optional effects |

#148 is the latest integrated GFX batch: main `d28c36b2bec4c86b8e8b8c08fc18cf40e03dd0ab`, candidate `9234950374e2d5843a2306ace198c3b20a5c0d16`, 84 preserved logical commits, 105 files. #120 and #118 were already integrated; #93/#100 remain reference-only. #94 and mesh decals are excluded; #128 is independent. Reconcile #94 against the new main, preserving its separate failure/mip/editor/CRC gates. MAIN coordination remains authoritative; do not duplicate or modify other directions.

## First integration checkpoint — completed 2026-11-30

#148 integrated B–D (device/resources, states/shaders, first game/editor consumer conversions), not the excluded A/#94. See [source review](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7275255144), [local acceptance](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7278010665), and [merge verification](https://github.com/prnnsn/GeneralsGameCode/issues/125#issuecomment-7281938388). Reported 4/4 clean Win32 Release targets, 294/294 tests per game, functional hardware/WARP standalone probes, 9,957 matching diagnostic replay ticks, 153 common LAN CRC checkpoints, mixed LAN and editor overlays. Older replay failures on both revisions, incomplete visual/replay/live RNG/GPU coverage, existing archive enumeration/WB exit defects, unavailable debug layer and native gameplay DX11 remain explicit limitations. No FPS gain established.

The owner authorized a one-time accelerated merge despite GenCI failure; see #148 and #149. Do not label failed/cancelled/skipped CI jobs PASS. #149 continues independently. DX8 is still the main default; next focus is remaining 13e.2f/g and 13e.3a–c, not reimplementation of accepted foundations. #124/#125 stay open through their respective acceptance gates. Preserve all working branches and existing independent reviews. No builds, CI, packaging, merges or branch deletions without separate owner permission.

Early #128 work is an explicitly permitted parallel lane, not a prerequisite for #124/#125; it becomes the next primary priority after validated DX11. The full removal of DX8 (proposed GFX 13f) is a decision gate after compatible DX11, including dependency audit, both editors, failure/recovery and compatibility tests; do not schedule removal as an approved implementation before owner/MAIN agreement. No builds, compilation, packaging or automatic merges without explicit owner permission. Remote implementation remains candidate code, with independent review and local validation; no upstream automated submissions. Record branch, scope, files, risks, actual tests and next local step before each handoff.
