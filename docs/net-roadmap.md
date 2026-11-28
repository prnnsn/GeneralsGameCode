# NET — Network development roadmap

Owner-directed internal fork planning, 2026-11-28.
Primary owner: NET Architect, reporting to MAIN; local NET agent reviews, adapts
and performs owner-authorized builds and tests. Baseline main:
`669bdff725182da2b279bc8f7787a55ddab2f837`. Coordination reference:
[MAIN PR #135](https://github.com/prnnsn/GeneralsGameCode/pull/135)
(currently Draft; reviewed coordination branch head `5120b833845a6777e3b62cb5706c0122061eed39`).
After integration, use main's AGENTS.md and docs/main-architect-coordination.md.
Follow CONTRIBUTING.md and AI_POLICY.md. This document is an internal planning
proposal for MAIN approval, not runtime validation or authorization to merge.

## Ownership and priorities

NET owns transport, packet handling, pacing, LAN discovery, session lifecycle,
host authority, and network compatibility. RNG owns deterministic behavior,
RNG/CRC and replay/mismatch diagnostics; SIM owns authoritative game mechanics.
GFX owns presentation cadence and rendering. UI owns lobby controls; ZH owns
Zero Hour-specific faction/Challenge behavior. UI and ZH assignments and active
development of #69/#6 are deferred per MAIN; do not substitute their implementation.

Priority: finish independent pacing and LAN review lanes; prepare only
compatible NET work. DX11-first remains the project strategy. No NET task here
is newly designated a release blocker or project critical path. P0–P2 are
directional priorities, not a change to MAIN priorities. C/R are provisional
complexity/risk estimates (1 low, 5 high). Candidate = audit/proposal only,
not an approved implementation queue. Preserve legacy stage IDs and issue history.

## Active roadmap and status

| Stage | Scope and tracking | C/R | Priority | State / gate |
| --- | --- | --- | --- | --- |
| NET 01 | [#1](https://github.com/prnnsn/GeneralsGameCode/issues/1), [PR #130](https://github.com/prnnsn/GeneralsGameCode/pull/130): network pacing, GeneralsX #445 | 2/2 | P1 | Draft code, local review and tests pending |
| NET 04a | [#3](https://github.com/prnnsn/GeneralsGameCode/issues/3), [PR #136](https://github.com/prnnsn/GeneralsGameCode/pull/136): selected-interface IPv4 policy and tests | 2/1 | P1/P2 | Draft code, local review and tests pending; no runtime integration |
| NET 04b | #3: adapter metadata snapshot and selected-interface discovery | 3/2 | P1/P2 | Planned; resolve Windows API/PCH/link compatibility, validate delivery; depends on 04a contract |
| NET 04c | #3: join/deny, host and slot identity, safe endpoint lifecycle | 3/3 | P1/P2 | Conditional on defects/evidence after 04b; no automatic widening of identity or fan-out |

As checked, #130 and #136 are open Drafts, not merged, GitHub reports mergeable
against the checked main. No target compilation, test pass, compatibility,
or performance claim is established here. #1 and #3 remain open. Detailed
LAN stage gates are in
[the NET 04 audit (PR #136 branch)](https://github.com/prnnsn/GeneralsGameCode/blob/net/04a-lan-interface-policy/docs/net-04-lan-interface-discovery.md);
use the main copy after authorized integration.

NET 01 preserves packet formats, scheduling rounding, slack and catch-up logic,
but caps negotiated pacing before run-ahead by the simulation rate. Review
lower render limits, zero/unlimited, constants and the intentionally retained
catch-up allowance. Upstream results are not target measurements.

NET 04 must preserve exact selected IP, explicit adapter choice and distinct
synthetic loopback addresses for multiple local game instances. The target
uses IPEnumeration hostname enumeration and binds UDP to the selected IP;
upstream multi-interface behavior cannot be transplanted mechanically. Do not
treat all host-local addresses as one player or reset transport inside receive.
Do not expand broadcasts to other adapters/VPNs by default. Multi-socket
architecture, source-aware routing or new protocol require MAIN/owner decision.
Existing conditional ZH CRC admission checks are a separate compatibility concern.

## Candidates / transferred stages

| Stage | Scope | C/R | Disposition |
| --- | --- | --- | --- |
| NET 02 | Synchronized player disconnect, [TSH #3631](https://github.com/TheSuperHackers/GeneralsGameCode/pull/3631) | 3/3 | Candidate: audit actual status, retail/nonretail paths, SIM/RNG invariants |
| NET 03 | ArmorStore map overrides between matches, [TSH #2060](https://github.com/TheSuperHackers/GeneralsGameCode/pull/2060) | 3/2 | SIM/INI ownership consultation through MAIN; NET regression only |
| NET 05 | NAT / STUN lifecycle, [TSH #3010](https://github.com/TheSuperHackers/GeneralsGameCode/pull/3010) | 4/3 | Candidate; verify backend, service availability, cancellation, privacy |
| NET 06 | Network freeze/crash fixes, [TSH #3390](https://github.com/TheSuperHackers/GeneralsGameCode/pull/3390) | 2/2 | Candidate; verify #1528 dependency, GFX/SIM boundaries, actual defects |
| NET 07 | Client compatibility / version admission, [TSH #1404](https://github.com/TheSuperHackers/GeneralsGameCode/pull/1404) | 3/2 | Candidate; explicit compatibility/version policy required |
| NET 08 | Deterministic math | 4/4 | RNG/SIM; verify existing integration, no NET implementation |
| NET 09 | Replay CRC coverage, [TSH #2649](https://github.com/TheSuperHackers/GeneralsGameCode/pull/2649) | 2/2 | RNG; NET reviews network/replay interface |
| NET 10 | #5, #131–134 async diagnostics | — | RNG; legacy IDs retained, no duplicate logger |
| NET 11 | Parallel authoritative simulation | 5/5 | SIM; deferred; NET only reviews network invariants |
| NET 12 | Reusable network test harness | 3/1 | Candidate; share fixtures, not a second RNG comparator |
| NET 13 | Steam Networking feasibility | 5/4 | Candidate research only; licensing/API availability and transport architecture decision before implementation |

Candidate estimates and upstream PR references are carried from the earlier
NET audit, not a fresh exhaustive upstream diff/status review. Recheck main
and upstream ancestry before any port. Previously identified fixes for socket
bind cleanup, detach handling, packet repeat decoding, packet layout, ACK
sorting, leave flush and disconnected-slot CRC (#3488, #3498, #3564, #2040,
#3052, #3612, #2796/#2857) have evidence of equivalent code in prior target
source audits (socket cleanup only partially verified); do not reapply blindly.
No new issue is created for a candidate until relevance and ownership are
confirmed.

## Shared dependencies and non-goals

| Direction / existing ticket | NET responsibility and boundary |
| --- | --- |
| MAIN #135 | Coordinate protocol/compatibility decisions and contested ownership; no automatic merge |
| GFX #128 | Review fixed simulation cadence and input-to-command timing; presentation snapshots remain GFX |
| RNG #2/#4/#5/#131–134, PR #138, roadmap #139 | Consume shared deterministic diagnostics and faction contract; network/replay acceptance only, no second implementation |
| SIM #33, roadmap #140 | Review packet/command timing, save/replay compatibility where affected; no weapon/armor feature ownership |
| PERF #104 | Share measured network/CPU workload where relevant; no duplicate profiling infrastructure |
| INI #68 | Coordinate data mismatch and admission contract; no validator or schema implementation |
| UI #69 (deferred) | Future host-authority and slot-command contract review; no independent lobby UI implementation |
| ZH #6 (deferred) | Future stable faction identifiers/pool and admission compatibility; no separate random faction mapping |

#130 and #136 do not require completion of RNG Stack A or DX11. Existing
baseline CRC/replay checks can be used independently. New RNG diagnostic
integration uses RNG #131 Stack A (#138), Stack B engine integration/baseline,
then #132 Stack C, #133/#134 as applicable; NET does not implement these.
The active NET roadmap does not authorize any expansion of packet formats,
save/replay schema, deterministic behavior, adapter broadcast scope, or
third-party online services.

## Reviewable delivery lanes / test overhead

- Lane A: #130 independently review, compile and test only after authorization.
  Do not combine pacing changes with discovery or renderer timing changes.
- Lane B: #136 → 04b metadata and delivery evidence → 04c only if needed.
  Reuse one #3 issue. Small compatible LAN follow-ups may form a cumulative
  stack only if the earlier diff is verified, commits remain separable, and
  failure attribution/rollback remain clear.
- Lane T: reuse the same multiplayer fixture matrix, capture tooling, baseline
  commands/seeds, hardware and network impairment setup across A/B and RNG
  acceptance. NET 12 remains a candidate; no parallel comparator or logger.
- A combined regression session after independent acceptance is useful; one
  combined semantic patch is not. Reconcile CMake/source overlaps before
  local builds. Existing labels network/documentation may be reused; do not
  create or assign a milestone until verified with MAIN. No invented deadline.

## Acceptance matrix / local-agent handoff

| Scope | Required evidence (not yet obtained) |
| --- | --- |
| Common | exact commit/build/config; stock ZH and Invasion Panel, shared Core/base Generals where applicable; identical builds/commands/seed; matching-frame CRC and replay, pause/restart/map reload |
| Pacing #130 | 3 real clients, FPS 60/59/60 and 144/60/30, 20/30, zero and below-minimum render limit; latency/jitter/loss/router migration; tick targets, run-ahead, command lead, stall durations, single-player regression |
| LAN #136 / #3 | GoogleTest policy fixtures (both game targets), one NIC, wired+Wi-Fi, explicit IP, VPN/virtual adapter, disconnected adapter, /24 /16 /30 /31 /32, distinct local loopback instances, Direct Connect; no duplicate/ghost players or unwanted broadcasts; join/deny/leave/start and host authorization |
| 04b/c | selected endpoint and captured packet source/destination, unchanged wire sizes, valid/invalid and stale join responses, slot bounds, safe transport lifecycle; no unapproved interface or CRC policy expansion |
| Future compatibility | negotiated version and explicit rejection of incompatible clients/data; old replay/save checks when applicable; owner-approved migration/version policy before change |

Local agent first reviews #130 and #136 against updated main and actual diffs.
Check constants/types, test registration, compiler/PCH/link assumptions and
CMake overlaps. Report failures and proposed changes before integration.
Once authorized, record actual commands, build/test logs, platform/NIC matrix,
baseline/patch results and remaining failures. No build, compile, package,
test execution or merge was performed for this roadmap.

## Progress reporting / next actions

- Review #130 and #136 in parallel; keep independent acceptance.
- NET Architect may remotely prepare 04b in its own review branch after
  checking current #136, main, Windows API/link policy and test dependencies.
  Local Windows packet-delivery evidence is a gate before enabling behavior.
- Audit NET 02/06 candidates and test reuse; relay cross-direction questions
  to MAIN. Do not start NET 03/08/09/10/11 implementation.
- Request MAIN architecture review of this roadmap. Report verified integrated
  tasks separately from prepared drafts, active work, dependencies/risks,
  local tests and owner decisions. Refresh this file against actual main and
  Issues/PRs after each meaningful change; preserve IDs and record blockers.
