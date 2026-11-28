# INI 02a — reference resolution and map repairability

Issue #54; informs #55, #56, #58–64 and #68. Audit baseline: main 669bdff725182da2b279bc8f7787a55ddab2f837. This is a first-pass source audit, not exhaustive coverage or proof of compatibility with actual mod archives. No loader hooks or runtime changes in this PR.

## Decision contract

For each specific field and consumer, record target type, token semantics (including None/empty), resolution timing, first use, stored representation, actual map override path, refresh/invalidation and lifetime. A parser name alone cannot establish field optionality or map repairability. Capture evidence before a cache clears the name; use the actual effective field and VFS/BIG provenance (#56). Do not call NAMEKEY/nameToKey to validate unknown names (allocates IDs).

For a confirmed defect at IIV:
- ERROR only if required before any map can repair it, or all relevant map repair paths are proven unavailable.
- DEFERRED if the selected map can validly repair the effective field before use (target addition with re-resolution, explicit source override/reparse, or removal of an optional invalid module).
- UNCLASSIFIED if repairability/timing is unproven: a coverage warning or pending work item, not an IIV ERROR and not a claim of validity. It must not silently become a confirmed MIV error just because a target name was absent at startup.
- An immediate parse failure belongs to the active loading stage; preserve existing exception behavior. Do not wait until the end of all loading when the next consumer could dereference an invalid dependency.

For MIV: after the applicable final override and before first use, evaluate the *effective* field and actual binding; a confirmed invalid effective reference is ERROR, regardless of startup repairability. A repaired, removed or shadowed problem produces no active error. Unknown/dynamic/unexamined evidence remains coverage uncertainty, not a false success or error. For a parse-time hard failure report MIV immediately rather than pretending a later override can recover from an exception.

Target addition is not equivalent to rebinding. A cached null can be repaired by a supported explicit reparse/override of the source field, if that reaches all actual consumers before first use. Adding only the target or overriding an unrelated field is insufficient unless the cache refresh path is proven. A field may have more than one consumer and earliest deadline wins. Do not infer valid map-only Upgrade support from parser acceptance: test cleanup and mask identity across map A→B→A first.

## Verified load boundaries (Zero Hour)

- GeneralsMD/Code/GameEngine/Source/Common/GameEngine.cpp:504–576: Science and PlayerTemplate, FXList/Weapon/OCL/Locomotor/SpecialPower/DamageFX/Armor, then Object (ThingFactory, 562), then UpgradeCenter (576), then GameClient (577); postProcessLoadAll at 640. ControlBar.cpp:1158–1162 loads CommandButton before CommandSet. An IIV diagnostic capture must begin during load, not only after postProcessLoadAll.
- GeneralsMD/Code/GameEngine/Source/GameLogic/System/GameLogic.cpp:1350–1353 calls loadMapINI before terrain load; 2455–2506 uses pristine save-map name then loads map.ini followed by solo.ini as INI_LOAD_CREATE_OVERRIDES. Optional absence is valid. Object override resolution already runs inside ThingFactory::parseObjectDefinition (433–435), so some checks need to happen before final map boundary; do not reorder loader.
- Core/GameEngine/Source/Common/Thing/ThingTemplate.cpp:1284–1348 explicitly warns about retained caches and cleared names on partial map overrides.

## Initial field matrix

Paths below use C = Core/GameEngine, Z = GeneralsMD/Code/GameEngine. "Conditional" means there is evidence of a candidate repair path, not proven support in all cases; until the consumer and lifetime gates are verified, use UNCLASSIFIED rather than assert ERROR or DEFERRED. "Hard" means the specific failing parse operation cannot be deferred; requiredness/optional conditions still need to be established. Scope is the identified reference occurrence, not all fields of the same parser.

| Entity / field | Resolution and representation | Candidate map behavior / classification | Evidence / next gate |
|---|---|---|---|
| Unknown top-level INI block, missing End | Parse-time structural failure | Hard; IIV base or MIV map | C/Source/Common/INI/INI.cpp load/initFromINIMulti; preserve throw |
| Unknown field | Parse-time debug diagnostic, not necessarily fatal in release | Structural diagnostic at active stage; check wildcard/legacy acceptance first | C/Source/Common/INI/INI.cpp initFromINIMulti; INI 05a |
| ObjectReskin base object | Lookup before reskin parsing; missing base throws | Hard at active parse boundary, even if base would be declared later | Z/Source/Common/Thing/ThingFactory.cpp:407–425 |
| Unknown module class | Compiled module factory lookup, missing returns null | Unknown module *type* cannot be registered by adding a module instance on map; trace caller to classify actual failure and preserve fallback | Z/Source/Common/Thing/ModuleFactory.cpp:609–625; INI 10b |
| Object optional Behavior missing | No reference inherently | No defect merely because absent; MIV if a proven required interface dependency is missing | INI 10b; require actual consumer/contract |
| CommandButton.Upgrade | parseUpgradeTemplate saves pointer, missing name can save null | Conditional: target-only addition does not repair cached null; explicit reparse of button possible, verify consumer pointer refresh and lifetime | C/Source/Common/INI/INI.cpp:1365–1381; C/Source/Common/INI/INICommandButton.cpp:48–82; C/Source/GameClient/GUI/ControlBar/ControlBarCommand.cpp:1096–1114 |
| CommandButton.SpecialPower | parseSpecialPowerTemplate saves pointer | Conditional: explicit reparse candidate, not target-only repair; check actual Command/Options semantics | C/Source/Common/INI/INI.cpp:1386–1405; C/Source/Common/INI/INICommandButton.cpp:84–110 |
| CommandSet numbered slot | CommandButton lookup immediately; missing throws | Hard at active parse; unfilled slot is not a missing reference | C/Source/GameClient/GUI/ControlBar/ControlBar.cpp:897–923 |
| GrantUpgradeCreate.UpgradeToGrant | String retained; lookup on object creation/build complete | Late lookup candidate; MIV check prior to creation if required; map addition lifetime gate for Upgrade | Z/Source/GameLogic/Object/Create/GrantUpgradeCreate.cpp:54,91,124 |
| UpgradeMuxData.TriggeredBy / ConflictsWith / RemovesUpgrades | String vectors; activation masks declared lazy; removal consumer separate | Conditional; trace first mask access, vector clearing/cache lifetime and removal path before enabling rule | Z/Include/GameLogic/Module/UpgradeModule.h:64–105; Z/Source/GameLogic/Object/Upgrade/UpgradeModule.cpp:124–214 |
| UpgradeMuxData.FXListUpgrade | parseFXList stores pointer | Conditional: target-only addition does not rebind; validate optional None and override | Z/Include/GameLogic/Module/UpgradeModule.h:92–99; C/Source/Common/INI/INI.cpp:1290–1305 |
| CommandSetUpgrade.TriggerAlt | String retained; findUpgrade at upgradeImplementation | Conditional late lookup, check when alternate is optional and map upgrade lifecycle | Z/Source/GameLogic/Object/Upgrade/CommandSetUpgrade.cpp:45–47,67–101 |
| CommandSetUpgrade.CommandSet / CommandSetAlt | Strings, selected at upgradeImplementation | Candidate MIV; verify actual ControlBar consumers, optional alternate | Same path; ControlBar.cpp findCommandSet |
| Object.Prerequisites.Object | String list → cached pointer, name cleared in resolveNames | Conditional: target-only later addition cannot repair cleared name; explicit replacement candidate; check flags/OR and override semantics | C/Source/Common/Thing/ThingTemplate.cpp:656–670,1284–1321; Z/Source/Common/RTS/ProductionPrerequisite.cpp:76–96,275 |
| Object.Prerequisites.Science | scanScience resolves immediately; invalid science throws | Hard at active parse; science must be valid at parse, not just after map load | C/Source/Common/Thing/ThingTemplate.cpp:672–680; Z/Source/Common/RTS/Science.cpp:349–367 |
| Object.CommandSet | Stored string; ControlBar performs lookup | Candidate MIV; audit first consumer, defaults and optional/no-control-bar objects | C/Source/Common/Thing/ThingTemplate.cpp:172; C/Source/GameClient/GUI/ControlBar/ControlBar.cpp:3777 |
| Object.SelectPortrait / ButtonImage | resolveNames caches image pointer and clears name if image collection exists | Conditional; optional/headless/asset fallback rules needed; target-only addition not sufficient for cleared name | C/Source/Common/Thing/ThingTemplate.cpp:1330–1348 |
| PlayerTemplate.StartingBuilding / StartingUnit0..9 | Stored strings | Unclassified until first use and map override policy verified (neutral/empty permitted where valid) | Z/Source/Common/RTS/PlayerTemplate.cpp:76–86; INI 08 |
| PlayerTemplate.PurchaseScienceCommandSetRank1/3/8, SpecialPowerShortcutCommandSet | Stored strings; ControlBar lookup | Conditional, verify startup/UI uses and override support | Z/Source/Common/RTS/PlayerTemplate.cpp:91–94; C/Source/GameClient/GUI/ControlBar/ControlBar.cpp:281–283,3439 |
| Typed parsers ThingTemplate, ArmorTemplate, WeaponTemplate, FXList, ParticleSystemTemplate, DamageFX, ObjectCreationList, SpecialPowerTemplate | Immediate pointer assignment (None behavior differs) | Conditional per field; no automatic rebind from declaring target; check requiredness, cache and explicit reparse | C/Source/Common/INI/INI.cpp:1219–1405; INI 07–11 |
| Science via parseScience | Immediate scanScience; invalid science throws | Hard at active parse | C/Source/Common/INI/INI.cpp:1410–1424; Z/Source/Common/RTS/Science.cpp:349–367 |
| Upgrade definition in map.ini | parseUpgradeDefinition finds or allocates normal template, newUpgrade assigns a new mask bit; reset shown caches images, not per-map cleanup | Unclassified support/lifetime; do not promise map-only upgrades are safe; verify effective source overrides, masks, removal, repeat and save/replay before relying on this path | Z/Source/Common/System/Upgrade.cpp:282–295,365–395,479–500 |

## Next implementation gates

- #56 / 04a records raw token, binding outcome, exact source/line/BIG, owner/module/field and repair classification before destructive resolution. 04b tracks actual effective field, source override and deletion. Unknown classification is explicit.
- #54 / 02b, #55 / 03a–b own lifecycle hooks and deadline checks. Do not invent a global rebind pass.
- #58/#59: first useful end-to-end fixtures: missing GrantUpgradeCreate.UpgradeToGrant, required CommandButton.Upgrade, map-only target vs explicit override, unchanged valid references, valid None vs required None. Distinguish source-field removal from target addition.
- #68: startup parse exception, map parse exception, confirmed missing vs unknown, repaired/shadowed vs invalid, map A→B→A with archive provenance and no validator-induced NameKey/CRC/RNG changes. Verify Upgrade mask/lifetime separately before claiming map support. Local agent to compile both targets and use actual mod/map archives.

The standalone policy helper does not look up or infer references. Callers must supply verified facts. No integration or complete field coverage is claimed.
