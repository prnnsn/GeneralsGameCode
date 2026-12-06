# NET 04 — selected-interface LAN discovery

Owner: NET. Issue #3. Consult UI for adapter selection and host commands (#69);
RNG for matching-frame CRC acceptance; MAIN for protocol and cross-direction
changes. Baseline main 669bdff725182da2b279bc8f7787a55ddab2f837. Reference: GeneralsX #346
(https://github.com/fbraz3/GeneralsX/pull/346), not a direct cherry-pick.

## Findings

- IPEnumeration.cpp enumerates hostname IPv4 addresses and sorts them by numeric
  address. It also adds per-instance synthetic 127.x.x.x addresses. Do not treat
  all loopback or all machine-local addresses as belonging to the current
  process; that would break same-machine multiplayer instances.
- LANAPI::SetLocalIP resets and binds Transport to the selected IP;
  UDP::Bind uses htonl(IP). LANAPI::sendMessage uses global broadcast unless
  a unicast destination or direct-connect game is present. GeneralsX uses a
  different transport/adapter model. Merely adding subnet fan-out cannot make
  other interfaces receive packets while the socket remains bound to one IP.
- The existing IPEnumeration result has no subnet/adapter state. It uses legacy
  winsock.h via udp.h; do not mix Winsock2 headers into this translation unit
  without checking the actual supported toolchains/PCH and link settings.
- LANAPI::handleJoinAccept/Deny use pending action and local destination IP;
  an expanded identity rule requires pending host/game/slot validation.
  OnGameStart passes m_localIP to the in-game network transport. Directly
  assigning a new IP during receive without rebinding leaves the transport and
  advertised identity inconsistent; rebinding in receive resets its buffers.
- CRC checks in LANAPIhandlers.cpp are conditional (#if !RTS_ZEROHOUR);
  this is a pre-existing compatibility concern, not changed here. Coordinate
  NET/RNG/INI before changing those checks.

## Stages

04a (C2/R1): pure IPv4 directed-broadcast policy and GoogleTest fixtures.
No runtime call sites, new OS APIs, new dependency, packet, binding or policy
change. Zero return is a sentinel (not a destination); preserve legacy
behavior. Host order, selected adapter only, no /0,/31,/32, loopback or P2P,
no ambiguous mask. This is groundwork, not a LAN fix by itself.

04b (C3/R2): implement read-only active adapter metadata snapshot at a safe
lobby boundary, using supported Windows APIs. Consider IP Helper or Winsock2
SIO_GET_INTERFACE_LIST; explicitly resolve legacy header/PCH/link compatibility.
Preserve user-selected IP, multi-instance and default selection semantics.
Do not enumerate per packet. Feed 04a; compare actual local adapter metadata,
host/network byte order and no-adapter/failure paths. Retain existing behavior
if enumeration fails. Decide whether to send directed or legacy global
discovery after local Windows delivery tests; do not duplicate all control
packets. Do not expand broadcast scope to other interfaces or VPNs by default.

04c (C3/R3): audit host/slot identity and join/deny correlation and rebind at
a safe boundary, only if a demonstrated defect remains after 04b. Keep
protocol and CRC checks unchanged. Never match a peer by "any local address".
Require selected endpoint/session identity; reject unrelated or stale
replies, invalid slot indices; no reset inside receive. Coordinate #69 UI and
#4 faction selection. If multiple simultaneous interfaces need independent
sockets or source-aware routing, propose architecture and compatibility gate
to MAIN before implementation. Not part of 04a.

## Local acceptance

- Run new policy tests in z_googletest/g_googletest; build only with owner
  authorization. Review header integration and CMake list overlap before merge.
- Existing baseline stock ZH and Invasion Panel: one NIC; Ethernet + Wi-Fi,
  explicit selection; VPN and virtual adapters, multiple subnets; disconnected
  adapter; /24, /16, /30, /31, /32; same-machine multi-instance distinct
  loopback IPs; Direct Connect; game discovery/accept/leave/start, duplicate
  lobby entries, no unrelated interface broadcast, no bind/CRC regressions.
- For 04b/c capture actual source/destination IPs and selected endpoint,
  verify packet sizes unchanged and compare matching-frame CRC with identical
  builds; share hardware/latency matrix with NET 01 (#130) but isolate patches.
- No compilation, runtime or network tests performed by remote architect.
  Keep PRs independent and do not merge automatically.
