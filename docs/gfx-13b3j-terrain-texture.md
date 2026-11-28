# GFX 13b.3j — checked terrain atlas update

Uses #105 single-mip mapping to write level zero of the terrain atlas. `TerrainTex.cpp` validates tile and border rectangles before writing. It retains bottom-up source orientation, A1R5G5B5 packing, wrap order, and the surface's actual row pitch.

`WorldHeightMap.cpp` generates the mip chain after level zero has been written and unlocked. If the DX8 box filter fails, the map rebuilds the atlas as a one-level texture. The base and blended terrain passes share that texture, so neither pass can sample an incomplete mip chain. If level zero cannot be uploaded, the map reports a rendering error before storing the atlas height or generating UVs.

## Verify and roll back

Build both games and both editors in Win32 Release and run the GoogleTest suites. The atlas cases cover source orientation, padded rows, wrapped edges, and rejection of invalid rectangles. In Zero Hour, load and restart a skirmish on a map with several adjacent terrain materials. Pan across material boundaries, vary zoom and texture quality, and check the terrain again after Alt+Tab. A filter-failure test should verify that the fallback texture has one level and the same atlas height.

Restore the previous executable to roll back a local test. After merging the PR, revert its merge commit and rebuild the game and editor targets.

## Host validation

The exact TerrainAtlasWrite.h blob (013a20024a311e693ca64563359b411d1848aeca) was compiled in an isolated GCC C++17 harness with -Wall -Wextra -Werror and undefined/bounds sanitizers. 80 combinations of tile sizes, pitches and origins matched an independent per-pixel wrapped atlas; invalid border, short destination and short source were rejected without mutation. This did not compile TerrainTex.cpp, execute DX8 or test actual mod assets.

## Acceptance audit before the caller fix

Primary owner GFX, umbrella #124, stage 13b.3j C/R 3/3. #120's validation report explicitly excludes this branch and requests safe atlas failure handling. The new update returns zero on mapping/format/bounds/write/unmap/filter failure. On current main, `WorldHeightMap.cpp:2237–2279` assigns this directly to `m_terrainTexHeight` at line 2248, constructs alpha/edge textures, and calls `getAlphaUVData` for all terrain cells. UV routines divide by the height at lines 1718, 1720, 1837, 1838, 1931 and 1933. `getAlphaTerrainTexture` and `getEdgeTerrainTexture` lazily call the same getter; `HeightMap.cpp:981–982` retains the returned terrain/alpha textures. This is a real source-level hazard introduced by exposing failure, not a demonstrated crash in the mod.

Local implementation/review gate:
- Reconcile shared Renderer.h / DX8Backend.cpp and RenderTextureTest.cpp with #120 and current main without dropping accepted states/draws/descriptors. Do not reapply #115–119.
- Stage the candidate atlas and positive validated height before publishing it; a failed upload must never publish zero height or a partially initialized texture as valid. Do not silently clamp height to 1, substitute requested size, or return nullptr to unchecked consumers. Trace initialization/load/reset/error paths of both games and editors before choosing the existing appropriate error propagation/retry behavior. Ensure alpha/edge publication and UV/flip-table generation occur only with valid prerequisites. Preserve existing success order/format/LOD/coordinates and unchanged simulation. Do not broaden the patch into general atlas lifetime redesign.
- Exercise allocation/map/invalid-format/bounds/unmap/mip-filter failure, retry or explicit error as supported by callers, valid atlas byte and mip comparisons, Alt+Tab and map reload. Check positive height before UV arithmetic, no stale/partial publication, no leaked map or texture references. Test both titles and World Builders, real mod terrain/texture reduction and replay CRC. Report actual result and rollback boundary.
- Do not mix this slice with #95 or #122. Source audit only in this update; no failure-policy code change or test/build executed. A local error-policy decision requires inspection of real loading/recovery paths. Keep #94 open until this blocker is resolved and validated.

## Local validation of the caller fix

- Source tested at `7b52a6dc27f98e13201aeaa561d741d4b40c31da`. The sync with `main` at `b3541b66e183c52e8fb082f993f02b1006db1865` leaves the game, editor, and test sources identical to the tested revision.
- Win32 Release built both games, both World Builders, and both GoogleTest targets. Each GoogleTest suite passed all 296 tests.
- A local harness exercised the real atlas setup logic with simulated upload and mip filter outcomes. It verified normal initialization and caching, the one-level fallback, and recovery after both initial and fallback upload failures. It checked that failed uploads leave the atlas unpublished and skip UV generation.
- The owner confirmed the in-game test in Contra Invasion 2023 Online RC. The supplied scenario covered material transitions across zoom levels, Alt+Tab, and skirmish restart with a different texture quality on `[RANK] Final Crossroad ZH v1`.
- Native DX8 fault injection, byte-for-byte atlas and mip comparison, editor runtime, original game runtime, and replay CRC are still open verification items.
