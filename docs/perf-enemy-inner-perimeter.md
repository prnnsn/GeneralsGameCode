# EnemyInnerPerimeter search performance

In Whiteout, the Invasion recon scripts pass the large `Base Buildings` list to `TEAM_MOVE_TOWARDS_NEAREST_OBJECT_TYPE`. At three repeatable peaks, 160–162 of the 168 resolved templates per action had no target. Each failed search expanded to the partition radius limit.

## Implementation

[ScriptActions.cpp](../GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/ScriptActions.cpp) resolves `[Skirmish]EnemyInnerPerimeter` using the current enemy. For lists with multiple entries, it collects unique templates from registered objects that pass the existing polygon and map-status filters. The collection lives for one action. A list entry can skip the spatial search only if no collected template passes the same `ThingTemplate::isEquivalentTo` comparison used by `PartitionFilterThing`.

The remaining entries use the original `getClosestObject` call and list order. This preserves the legacy ring traversal and tie handling. The change is confined to the Zero Hour script action and requires no data migration.

## Whiteout validation

The profiled MSVC Win32 Release build uses the same Whiteout runtime, Tracy instrumentation and camera route as the three retained `main` captures from `a11a83a1c`. The updated build contains the code from `aebba55ed`. The test uses Invasion's Whiteout Intel LAN recording with the DX11 backend, High at 1920×1080 windowed, a cap of 60 render FPS and a target of 30 simulation ticks per second. The camera stays at the player start for one minute, visits the five AI spawns in 10-second holds, then returns to the player start for 30 seconds before repeating the cycle.

| Simulation tick | Baseline median | Optimized |
| ---: | ---: | ---: |
| 10338 | 179.31 ms | 7.16 ms |
| 11122 | 194.96 ms | 16.04 ms |
| 13015 | 125.51 ms | 11.78 ms |

Seventeen additional ticks were at least 30 ms faster than the fastest baseline sample for each tick. Excluding the three ticks above, each baseline run had 18 ticks over 50 ms and the optimized run had four. The optimized run's P95 of 12.31 ms was within the baseline range of 11.77–13.10 ms when excluding the same three ticks.

The optimized replay reached clean EOF at byte 8148. It matched the retained baseline's cached simulation CRC and RNG state CRC for all 19,806 completed ticks and matched 406 replay commands and 48 camera transitions. The camera transforms at the first rendered frame of each transition also matched. This is one optimized replay run. The available traces do not record selected target object IDs.

To reproduce the comparison, run the optimized profiled executable against the Whiteout Intel replay under the same runtime and route. Compare the `sim` rows by completed tick and require matching CRC values, command order and camera transitions before comparing tick durations. The replay SHA-256 is `79a94d94988311749b7ebdf3254ef55487131cea54255dcef210598da90f1786` and the route SHA-256 is `fbd2233484adad8f35a136c3af4dcaa1bfa5db5ee5f17cf95b825ecb2c5eca50`.

Revert the integration commit to restore the previous search behavior.
