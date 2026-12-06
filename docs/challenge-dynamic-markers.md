# Challenge — dynamic personas and map markers (owner-approved candidate)

Primary: UI / Challenge (ZH target). Relates to #6, but does not activate or close the broader faction/PlayerTemplate work. C/R: 3/3. Independent of GFX 30–32. Base: 690e2df650d7e5fe651d04d1b57c258c28f7c0d9. AI-assisted internal candidate; no human review, build, compilation, tests or runtime acceptance performed.

## Contracts

- `ChallengeGenerals` contains a dynamically sized collection keyed by case-insensitive stable persona ID. No fixed 12/15 limit. Existing `GeneralPersona0`, etc. remain valid; their full legacy token is the stable ID. A later definition with the same ID overwrites only supplied fields in place, preserving order.
- New format: `GeneralPersona <ID>` inside the existing `ChallengeGenerals` block. Existing persona fields unchanged. All image pointers and StartsEnabled have safe defaults. No change to faction pool, PlayerTemplate flags, campaign content, networking or simulation.
- `Data/INI/ChallengeMode/ChallengeMapLayout.ini` is loaded via the existing ChallengeMode directory loader. Its root block is `ChallengeMapLayout`. Each `Marker <PersonaID>` uses normalized center X/Y and square width relative to the map area's width. Width defaults to 0.06. Later entries for the same ID override fields. No marker is created for missing/disabled personas, invalid coordinates or missing template/medallions. Invalid campaign launch is blocked. Campaign existence prior to selection and logging in final builds remain local acceptance items.
- New `ChallengeMenu.wnd` needs a visible map area control named `ChallengeMapArea` under `ParentChallengeMenu`. It provides geometry only; no predefined marker buttons or hidden template. Keep background, biography controls, Play/Back, and existing transitions. Markers are created as children of ParentChallengeMenu using the existing checkbox factory. The controller binds by window pointer and stable persona ID, not vector addresses or array indices. Negative runtime window IDs are checked for collisions without allocating per-marker global NameKeys.
- Stock WND compatibility path, only when no layout INI block is present: discover legacy GeneralPositionN windows and bind GeneralPersonaN. Hide legacy controls when the dynamic layout is configured. This is a compatibility fallback, not a requirement for new WND.

Example (illustrative, not actual Invasion configuration):

```ini
ChallengeGenerals
    GeneralPersona ExampleUSA
        StartsEnabled = Yes
        PlayerTemplate = FactionUSA
        Campaign = ExampleCampaign
    End
End
```

```ini
ChallengeMapLayout
    Marker ExampleUSA
        X = 0.25
        Y = 0.40
        Width = 0.06
    End
End
```

## Marker art and original checkbox states

A marker can reference MappedImage names directly; it does not duplicate texture files or require changing PlayerTemplate. For example (illustrative names):

```ini
ChallengeMapLayout
    Marker ExampleUSA
        X = 0.25
        Y = 0.40
        Width = 0.06
        Image = ExampleMarkerNormal
        ImageHilite = ExampleMarkerHover
        ImageSelected = ExampleMarkerSelected
        ; Optional: ImageDisabled, ImageHiliteSelected, ImageDisabledSelected
    End
End
```

All six fields are optional for backwards compatibility. If Image is absent, use PlayerTemplate MedallionRegular, MedallionHilite and MedallionSelect as the defaults for normal, hover and selected respectively. If Image is supplied, omitted hover and selected variants reuse that image, without mixing in PlayerTemplate art. Disabled defaults to normal; hilite-selected and disabled-selected default to selected. A single Image therefore works for every state but does not visually distinguish hover/selection unless variants are provided. Explicit missing names are logged via DEBUG_LOG and the marker is skipped. Names are stored as strings and resolved against the mapped-image collection when opening the menu. No new texture copies are generated.

Source audit: `GadgetCheckBox.h` defines three draw-data groups (enabled, hilite, disabled), each containing background [0], unchecked [1] and checked [2]. `GadgetCheckBox.cpp` toggles WIN_STATE_SELECTED and sets/clears WIN_STATE_HILITED; the existing `W3DGadgetCheckBoxImageDraw` chooses the appropriate checked/unchecked image, ignoring background [0], with three pixels of vertical inset on each side. The WND parser `GameWindowManagerScript.cpp` parses ENABLEDDRAWDATA, DISABLEDDRAWDATA and HILITEDRAWDATA with IMAGE, COLOR and BORDERCOLOR for each entry. It resolves image names (or NoImage). `PlayerTemplate.cpp` parses MedallionRegular, MedallionHilite and MedallionSelect. Stock ChallengeMenu setEnabledButtons changes background images and only some unchecked slots; it does not explicitly configure all six checked/unchecked combinations. The exact stock WND slots, image names, reuse, draw callbacks and geometry remain unverified (no WND assets in repository). The dynamic path explicitly sets all six visible slots. No renderer or generic checkbox changes are needed.

## Local handoff / required before acceptance

1. Audit repository-wide references to removed NUM_GENERALS, old pointer-returning getChallengeGenerals(), and old menu callback symbols (remote GitHub code index is unavailable). Adapt any consumers; do not touch unrelated systems.
2. Extract original ChallengeMenu.wnd from the installed ZH 1.04 WindowZH.big and inspect the effective Invasion WND (including loose/BIG override order). For every GeneralPositionN, inventory STATUS, STYLE, input/system/draw callback, ENABLEDDRAWDATA/DISABLEDDRAWDATA/HILITEDRAWDATA [0..2], NoImage, image offsets and geometry. Cross-reference the effective PlayerTemplate medallion fields and MappedImage definitions, identifying reuse vs distinct image references and actual texture regions. Record the effective runtime state mapping, including any WND-defined checked slots not overridden by stock C++. Inspect transition definitions and custom draw callbacks. Create ChallengeMapArea, remove static GeneralPosition* from the new mod WND, and place 15 markers in the layout using the mod's real IDs, map coordinates and MappedImage references. Do not copy image data; reuse the existing names and add variants only where needed. Do not invent campaigns or factions. Preserve legacy asset compatibility.
3. Verify all six enabled/hilite/disabled × checked/unchecked image combinations, one-image fallback, separate variants, template fallback, and missing explicit image names. Compare normal/hover/selected medallion appearance and size at 4:3 and widescreen, layer order, input and clipping, window resize/recreation, keyboard navigation/tab list, and both immediate and animated shutdown/reopen. The generic checkbox image renderer uses checked/unchecked images and has built-in padding; compare against original art. Ensure no stale events or focus entries after destruction and no duplicate generated windows if layout init runs again.
4. Verify hover biography/teletype, leave restores chosen persona, click selects exactly one even on repeated click, sound behavior, Play uses correct PlayerTemplate and first map, malformed/unknown/duplicate inputs, zero/12/15/>15 personas, unordered and split INIs, old numbered INIs and original WND. Add targeted tests/fixtures where practical. Validate duplicate definitions vs intentional overrides, missing campaign references and resource diagnostics.
5. Check compatibility of existing campaign lookup semantics (duplicate Campaign / PlayerTemplate references), legacy order, and any shared name-key/CRC impact. Keep existing campaign selection/RNG behavior outside UI scope; no new net/save schema.
6. Builds and tests require separate owner authorization. Run stock ZH and Invasion menu acceptance, headless/replay regression and WB smoke only after approval. No integration/merge until local review, adaptation and acceptance. No claim that dynamic assets or the 15-marker layout are completed in this candidate.

## Status

Candidate engine sources only. Actual game assets not in repository; exact layout and 15 coordinates remain local. No build/test results. 
