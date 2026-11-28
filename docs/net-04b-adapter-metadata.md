# NET 04b — adapter metadata diagnostic slice

Refs #3; stacked on NET 04a PR #136, not an independent duplicate of 04a.
Checked current main b3541b66e183c52e8fb082f993f02b1006db1865; since
04a's base 669bdff, the main comparison contained documentation only.
Keep the original PR head intact; review this incremental diff against 04a.
After authorized integration of 04a, reconcile against then-current main.

## Implementation boundary

- Windows IP Helper GetIpAddrTable + GetIfEntry, in an isolated translation
  unit with existing PreRTS and legacy winsock.h, not a Winsock2 migration.
  CMake adds the Windows system import library iphlpapi, no third-party
  dependency. Verify MSVC and MinGW headers, older SDK availability and
  transitive link in actual supported targets; no compilation performed.
- Match the exact selected IPv4 address, convert the API address and mask
  with ntohl (MIB_IPADDRROW fields are network-byte-order values).
  Reject unsupported, disconnected, ambiguous or invalid records.
  Conservative broadcast-capable type candidate: operational Ethernet or
  IEEE 802.11; this does not establish a physical adapter or trusted network.
  /0,/31,/32, loopback and invalid masks remain rejected by 04a.
- Bounded table allocation (1 MiB) and retry (3), no per-packet query.
  An adapter may change after a snapshot; never use this result as durable
  proof of identity. Errors return zero, with no binding/state mutation.
- DEBUG_LOGGING: query once after successful LANAPI::SetLocalIP, emit
  local selected IP and candidate (host-order hex). Release behavior,
  sendMessage, broadcast address, packet structure, selected IP and
  transport binding are unchanged. The diagnostic does not send a packet.
- No default adapter selection changes, no fan-out, no automatic external
  telemetry, no changes to CRC/RNG/SIM/UI. Multi-instance synthetic
  127.x.x.x addresses yield no candidate. A zero result does not change
  the existing fallback path.

## Local gate before enabling directed discovery

1. Review OS API/PCH/link and 04a unit tests; owner authorization required
   before any compile or test. Verify z_gameengine/g_gameengine, relevant
   test targets and supported MSVC/MinGW; no test results yet.
2. Capture the diagnostic for explicitly chosen Ethernet, Wi-Fi, both,
   VPN/virtual, disconnected, multiple IPv4 addresses, loopback instances,
   no address and /24 /16 /30 /31 /32. Compare selected IP and candidate
   against Windows adapter metadata; test churn and failure/no-match.
3. With an authorized test build, verify actual packet delivery on
   selected-bound UDP socket for legacy global vs candidate directed
   broadcast using a separate local diagnostic/test harness. Do not
   enable directed runtime traffic until evidence establishes delivery
   and fallback behavior. No broader adapter broadcast scope.
4. Reassess whether 04c is necessary using reproduced join/slot defects.
   Do not widen self/host identity to any local address or reset transport
   within receive. MAIN/owner decision needed for multi-socket routing or
   protocol changes. Coordinate CRC acceptance with RNG; UI/ZH deferred.

References: Microsoft Learn GetIpAddrTable, GetIfEntry, MIB_IPADDRROW_XP:
https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getipaddrtable
https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getifentry
https://learn.microsoft.com/en-us/windows/win32/api/ipmib/ns-ipmib-mib_ipaddrrow_xp
