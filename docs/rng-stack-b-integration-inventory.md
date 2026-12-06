# Stack B integration inventory — #131 (review-only)

Checked main b3541b66e183c52e8fb082f993f02b1006db1865, 2026-11-28. Stack A #138 remains the only implementation path. No production files, CMake, network protocol, RNG semantics or game CRC changed. MAIN approval of #139 is planning only. Scope: RNG owns capture, NET reviews match identity and mismatch integration, SIM reviews lifecycle and sequencing, PERF reviews costs.

## Actual shared RNG entry points
Core/GameEngine/Source/Common/RandomValue.cpp (blob bc7444443c2ae2c2e33c3576b2c3c5c73e306f68): InitRandom overloads 97/115; logic int 267, real 294, Unchanged int 324, real 354. RandomValue.h passes file/line; adapters 471/476 forward unchanged. Keep original expressions, FP operations, return values and assertion order. Early return must log exactly once with consumed=false. Retail Unchanged delegates to normal function, so refactor only instrumentation boundary (explicit internal tag or one wrapper-owned event); no double logging or altered RNG call. Nonretail Unchanged draws from copied state, consumed=false even if copied seed changes. Observe authoritative six-word seed before/after with candidate seedHash helper; never call RNG for diagnostics. Instrument InitRandom after seed assignment with base seed and before/after presence; process bootstrap distinct from match start. OFF gate before any hashes, lookup or writes. Do not instrument client/audio into the authoritative comparison stream.

## Existing checkpoint locations
ZH GeneralsMD/Code/GameEngine/Source/GameLogic/System/GameLogic.cpp (blob 275119c54cf916df6e45eaa282fe338c33a1fd2a), base Generals equivalent (blob cb2b135449f2c57d3c268495b16f8d69f8668391):
| Checkpoint | ZH lines | Generals lines |
| --- | --- | --- |
| Start CRC | 4193 | 3661 |
| Objects | 4205 | 3673 |
| Existing seed CRC | 4210 | 3678 |
| Partition | 4221 | 3689 |
| Module factory (DEBUG_CRC conditional) | 4233 | 3701 |
| Player list | 4243 | 3711 |
| AI | 4251 | 3719 |
| Final after close | 4270 | 3738 |

All intermediate XferCRC values cumulative. Existing seed CRC is a separate checkpoint, not candidate seedHash. Only record normal in-update recalculations initially; cached CRC return, deep save/debug CRC and out-of-update calls excluded unless a separately comparable profile is defined. Do not force a new CRC calculation or snapshot. Confirm getCRC accessor side-effect free before adding reads; optional DEBUG_CRC coverage in build metadata. Keep existing logging and Xfer order.

## Lifecycle and identity gates
GameLogic reset ZH 406, Generals 402; resets and object destruction can happen before or after match, not safe as sole start/stop hook. ZH 1283–1314 restores original setup for restarted skirmish then random sides/colors/positions; capture must start before these draws and actual seed initialization. Base equivalent random selection at 1148. Core ReplaySimulation.cpp 51–120 runs multiple replay sessions per process; per-replay reset required, no concatenation. Need audit actual recorder/network seed initialization and start/end/reset ordering, including save load and headless. NET to agree shared match identity derived from already agreed inputs or explicit local pair metadata; no new packet, no local wall clock or filename as identity. Capture export outside hot tick; mark incomplete on reset/abort or unknown site, never auto-upload.

Manifest design: offline canonical repository-relative file:line:kind names and FNV ID, collision check before activation; resolve exact-build generated call-site mapping before first captured call (no per-event filename allocation or hashing). Unknown sites must disable/mark incomplete, not alias or silently drop. Do not assume __FILE__ path is repo relative. Local agent should verify compiler path conventions for both games, debug and release. Canonical build identity includes game, source revision, build/config compatibility flags and verified executable identity; compare same build only. Scope start/target IDs must refer to the same boundaries and mode/filters across traces.

## Required review before engine wiring
Review proposed hash/flags/scope changes in #138; validate fixtures when authorized. Add actual C++ compiler matrix, exhaustion/collision/CRC comparison fixtures. Confirm ownership of match lifecycle, call-site manifest, getCRC accessor, recorder seed/reset and NET handshake. Provide precise source locations and minimal patch for each title; no duplicate logger, no new snapshots, no engine build triggered by this review. After explicit permission and approved format, integrate on fresh main/approved stack; then establish OFF/BASIC/RNG golden replay and MP CRC equality before #132.
