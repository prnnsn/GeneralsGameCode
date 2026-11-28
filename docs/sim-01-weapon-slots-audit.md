# SIM 01 — eight WeaponSlots: static review and local-agent handoff

2026-11-28, internal AI-assisted draft under owner direction; not an upstream contribution. [PR #33](https://github.com/prnnsn/GeneralsGameCode/pull/33), head feature/eight-weapon-slots, original merge base 42d4fe98f2e56513e26708981c54ea76c9cc3ef5, checked main 669bdff725182da2b279bc8f7787a55ddab2f837. Original PR was 98 commits behind, one ahead; reverse comparison main changed 104 paths, none of its 12 changed paths. Follow-up [0d8207f](https://github.com/prnnsn/GeneralsGameCode/commit/0d8207f85b135527489abe5f237bd2057c7560f4). Recheck after any concurrent changes. Owner says early candidate, NOT high priority. Do not build, package, or merge without permission.

## SIM 01a — source inventory and findings

Inspected actual #33 patch for all 12 changed files, retrieved selected full source files and matched slot-related references, and obtained an untruncated 4775-entry recursive Git tree (includes non-source entries). GitHub code searches for WEAPONSLOT_COUNT, TERTIARY_WEAPON, MODELCONDITION_FIRING_C, STEALTH_NOT_WHILE_FIRING_WEAPON returned zero even though known code contains these terms. Therefore NOT an exhaustive repository source audit. Full local source inventory is an explicit gate, not a claim of completion.

| Area | Evidence / static result | Remaining review gate |
|---|---|---|
| Core GameType.h | Appends D–H under !RTS_GENERALS; A–C stay 0–2 | Check all shared Core compilation paths, macro configurations, sizeof enum and fixed-width external encodings |
| ZH WeaponSet.h/cpp | Count-sized template, command source, preference and weapon arrays; lookup strings expanded; static array assertions; ascending/descending order retained | Audit all accesses, shifts, sparse slots, memory pool sizing, replacement/upgrade, empty current slot. Repeated current-weapon range checks deliberately left unchanged (2 iterations) |
| Object.cpp | Count-sized initialization, model-condition mapping, Object::crc loops ascending over non-null weapons; update weapon fire state/clip forwards slot | Check Object.h arrays, modules, attack range, set switching and old model-state cleanup; stale flags on removed slots need separate evidence |
| Weapon.cpp/h | Count loops for shared reload/fire paths; slot stored in Weapon::xfer and Weapon::crc, getter returns m_wslot | Check save slot identity, barrel lookup, special weapon and RNG sequencing |
| TurretAI.cpp, AIUpdate.cpp | Turret INI names use common list, bit mask and per-slot angle/speed, traversal count; AIUpdate maps slot to turret | Two physical turrets are not a slot limit; audit masks/header and behavior of D–H assigned to each; #108 is different optimization |
| StealthUpdate.h/cpp | New flags bits 9–13, legacy all-A–C fast path for no extended weapon, per-slot last-fire tests | Verify old aggregate masks and parser syntax, mixed A–C/D–H, firing across upgrade/frame boundary. Legacy fast path semantics retained; don't change without evidence |
| ModelState.h, BitFlags.cpp | 25 named states appended, no existing ID renumbering; name count assert | Audit every enum consumer, raw bitset copies, size-sensitive cache/CRC/bit truncation; GFX consultation |
| AIStates.cpp | Death clears non-dying weapon states A–H | Check death, transitions and resurrection/second life |
| W3DModelDraw.h/cpp | Recoil, barrel and projectile bone arrays count-sized; W3D Xfer versioned | Audit all W3D module variants and cache header invalidation, old cache with changed assets, render-side resource/lifetime contracts |
| Drawable.cpp/h | updateDrawableClipStatus forwards slot to draw interfaces; Drawable::xfer uses named condition-state BitFlags | Audit implementations of updateProjectileClipStatus, fire FX, recoil and muzzle flash; not all implementations inspected |
| CommandXlat.cpp, GUICommandTranslator.cpp, ControlBarCommandProcessing.cpp | Voice response adds D–H; command translators append integer slot | Audit actual command parser/dispatch, network/replay encoding and argument validation; no protocol compatibility assumed |
| LockWeaponCreate.cpp, FireOCLAfterWeaponCooldownUpdate.cpp | Both parse slot via shared lookup; use actual slot ID | Audit every weapon-driven module, special power, command button, scripts and upgrades |
| ThingTemplate.cpp | Weapon-template collection is independent of slot count; #106 uses hasAnyWeapons | Check map overrides, replacement/copy, #106 cache lifecycle |
| WorldBuilder DrawObject.cpp | Range colors expanded, count assertion; old colors kept | World Builder INI load, all overlays, scripts and save/reopen |
| Base Generals | Shared code conditionally retains three slots | Full local search and both title builds are still outstanding |

Targeted ScriptActions.cpp/ScriptConditions.cpp and INICommandButton.cpp keyword scan did not identify the selected slot symbols; this does not prove absence of indirect numeric encodings. No mod INIs or W3D assets were available.

### Remaining exhaustive static audit (no compilation required)

Use local full checkout of main and #33 (separate worktrees if desired, no auto-merge). Enumerate tracked sources and use git grep or rg:
```sh
git grep -n -E 'WEAPONSLOT_COUNT|WeaponSlotType|PRIMARY_WEAPON|SECONDARY_WEAPON|TERTIARY_WEAPON|WEAPON_(FOUR|FIVE|SIX|SEVEN|EIGHT)'
git grep -n -E 'm_weapons|m_filledWeaponSlotMask|m_lastWeaponCondition|[Ww]eapon[Ss]lot|[Tt]urret[Ss]lot|m_wslot'
git grep -n -E 'FIRING_[ABC]|PREATTACK_[ABC]|RELOADING_[ABC]|USING_WEAPON_[ABC]|BETWEEN_FIRING_SHOTS_[ABC]|STEALTH_NOT_WHILE_FIRING'
git grep -n -E 'WeaponSlot|SlotToLock|TurretControlledWeaponSlots|WeaponFireFXBone|WeaponRecoilBone|WeaponMuzzleFlash|WeaponLaunchBone'
```
Review literal bounds (3, 2, <= TERTIARY), array initializers, masks (0x7, 0b111), shifts, switches, enums, casts/bitfields, raw sizeof/memcpy/xferUser, protocol bit widths, allocator size, scripts, base Generals, World Builder, shared Core, tests and data. Do not mechanically replace 3: distinguish slot limits from physical turret counts, unrelated arrays, intentional primary-only mechanics and legacy serialized sizes. Record file/line, semantic role, status (safe / needs fix / intentional / dependency), reviewer and acceptance test for every relevant hit; attach machine-readable inventory to existing #33. No parallel feature branch.

## SIM 01b/c — Xfer, saves and CRC

| Contract | Previous/new version in #33 | Static finding |
|---|---|---|
| WeaponSet::xfer | ZH 1–3 -> 4 | Presence flag per slot; v1–3 read 3, v4 reads 8. Old extra slots cleared. Current slot and mask persisted separately. Retail-compatible save macro overridden for ZH by feature; requires explicit approval, not a compatibility claim |
| Object::xfer | ZH 9 -> 10 | Raw condition-history entries: old 3, new 8; extra history reset to WSF_NONE on load. Check drawable state after load |
| W3DModelDraw::xfer | 2 -> 3 | Old 3 recoil vectors; extra vectors cleared |
| W3DModelDrawModuleData::xfer | 1 -> 2 | Old barrel cache iterates 3, new 8; no proof outer cache is invalidated if state/vector topology changes. Need GFX review; prefer rebuild/reject old cache with changed topology, not guessed compatibility |
| Weapon::xfer | 3 unchanged | Existing serialized enum m_wslot; check identity against parent slot; new IDs fit Int where declared, actual ABI gate remains |
| Drawable::xfer / BitFlagsIO.h | existing versions | Model conditions are saved by name; load clears bits and rejects unknown names. CRC path instead uses raw representation (retail sizeof(this), otherwise sizeof(*this)); expanding bitset may change raw CRC wherever model flags are included; audit actual call graph |
| Object::crc / Weapon::crc | no format bump here | Object visits occupied slots ascending; Weapon CRC includes m_wslot. Empty D–H do not by themselves add calls; WeaponSet::crc is empty in inspected source. Do not add CRC fields independently; RNG owns coverage/version |
| Xfer::xferVersion | existing | Rejects version > currentVersion. Old engine reading new snapshots not supported by assumption |

### Follow-up code in existing PR #33

Found inherited load path: if saved presence is false, existing pointer was left untouched; occupancy mask loaded independently. This becomes especially important with sparse extended slots and PERF #32. New v4-only load path in commit 0d8207f removes stale absent-slot instances, refuses missing allocation templates rather than silently choosing slot A, checks Weapon snapshot slot equals parent index, and rejects out-of-range current-slot index or pointer/mask disagreement with XFER_READ_ERROR. Current slot may legally be empty (spell-only unit), so no non-null requirement. Existing legacy v1–3 path and save byte layout are unchanged by follow-up; this does not fix all historical load cases. Review allocation/deletion lifecycle, error cleanup and legacy mismatches with local saves before acceptance. No tests or compilation performed. No code changes to PERF branches.

### Compatibility decision required from MAIN/owner before implementation integration

Proposed, not approved: same engine/content for multiplayer/replay; expanded format writes new versions; support old saves with matching legacy INIs only after test; changed mod INIs/cache topology not implicitly supported; legacy engine writing/reading expanded saves and historical replays not promised. Either preserve retail-compatible save mode with a separately designed schema/feature gate, or explicitly drop that guarantee for this feature build. Verify global save/replay headers and multiplayer handshake enforce supported versions; no protocol edits in SIM. If this policy is not accepted, defer feature merge. Do not silently normalize corrupt snapshots or modify legacy simulation semantics. RNG/NET review required.

## SIM 01d — PERF coordination

Actual diffs checked for #32, #34, #36/#106, #41/#108, #111, #112, #113, #114. #32 shares WeaponSet.h, WeaponSet.cpp, Object.cpp; iterator consumes the existing 32-bit occupancy mask, WEAPONSLOT_COUNT and preserves scan direction. Existing original #32/#33 common-base patch reconstruction and mock mask tests are historical PR-reported evidence, not a new combined build. New #33 follow-up is in Xfer, #32 does not edit Xfer; independent code regions by inspection. Review legacy snapshot occupancy separately in PERF #32; v4 validation is not a fix for three-slot saves. #34 has no shared changed files; test armor upgrades, set selection and damage semantics. #106 caches weapon presence (H-only template must count); #108 tracks occupied physical turrets, not weapon slots; #111 includes command caching / AIUpdate; #112/#113 share Object.cpp but different module methods; #114 shares W3DModelDraw.cpp (profiling vs Xfer). Original #36/#41 are provenance, do not apply alongside replacements #106/#108. Verify current patches in both merge orders using temporary integration worktree, inspect combined diff and preserve independent commits. No actual merge, patch replay or combined test in this review. #121/#123 GFX own timing/snapshot; review SIM contract only. INI #61 schema and #66 error policy are INI-owned.

## Handoff — local agent acceptance matrix

Static work can proceed when assigned without build authorization: recheck main/PR heads; complete source inventory; review 0d8207f; inspect error teardown and cache headers; prepare isolated fixtures and test descriptions; report to SIM/MAIN with paths, findings, risk and decisions. Do not start candidate features or modify other owners' branches.

Only after owner authorizes compilation/testing:
1. Build ZH, base Generals and World Builder in supported configurations including RETAIL_COMPATIBLE_XFER_SAVE and CRC settings. Capture actual logs; no claim of clean build beforehand.
2. Fixtures: zero weapons, A only, A–C, D only, H only, A+H, D+F+H, all 8. Explicit lock and unlock, best-weapon tie order, autochoose masks, Attack Ground primary-only behavior, air/ground, turret assignments, shared reload, ammo/recoil/FX/bones, voice, stealth restrictions, death, upgrade, set switch removing/readding H. Preserve existing A–C results. Use actual Invasion Panel objects plus stock ZH; do not alter original mod files.
3. Save/load v1–3 fixtures from matching historical builds; current v4 sparse/dense and upgrade/lock/reload states; v4 false presence with preexisting instance, invalid current slot, mismatched nested slot, missing template, mismatched mask. Verify clean error handling and no leaks; old-cache rebuild/changed asset topology; old engine rejection according to approved policy. Repeat load/restart.
4. CRC/RNG per tick with identical legacy inputs, two-client MP with different render FPS/hardware, save/resume, replay on same build, sparse/dense extended slots. Record first divergence, do not silently adjust CRC to hide it. Test legacy/mixed versions only to document approved compatibility/rejection.
5. Compare baseline 3 slots, #32 only, #33 only, #32+#33 with identical workloads. Measure CPU and memory (per object/template, cache, large battles), frame/tick time, empty/occupied iteration; don't claim gain without data. Add #106/#108/#111/#112/#113/#114 integration tests only as relevant to approved stack.
6. World Builder range display, maps with old/new INI, script/command tests, both title behavior. INI validator must follow actual supported engine configuration; coordinate #61.

Report PASS/FAIL/NOT RUN, exact engine hash/config/content hash, fixtures, logs and reproduction, first divergent tick, severity and proposed fix. Distinguish static source reasoning from runtime evidence. Review order: local SIM -> SIM Architect -> relevant PERF/RNG/NET/INI/GFX/ZH reviewers -> MAIN/owner. No integration without permission. Candidate feature remains nonblocking.
