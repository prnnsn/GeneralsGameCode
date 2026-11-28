/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include <stddef.h>
#include <stdint.h>

// IPv4 values are in engine/host byte order (192.168.1.2 == 0xc0a80102).
// This policy is deliberately independent of the socket and adapter enumeration APIs.
namespace LANInterfacePolicy
{
struct Address
{
    uint32_t ip;
    uint32_t mask;
    bool up;
    bool broadcast;
    bool loopback;
    bool pointToPoint;
};

// Return zero when directed broadcast is not appropriate for this address.
inline uint32_t subnetBroadcast(const Address& address)
{
    const uint32_t ip = address.ip;
    const uint32_t hostMask = ~address.mask;

    if (!address.up || !address.broadcast || address.loopback || address.pointToPoint)
        return 0;

    // Reject unspecified, loopback, multicast and reserved class E addresses.
    const uint32_t firstOctet = ip >> 24;
    if (firstOctet == 0 || firstOctet == 127 || firstOctet >= 224)
        return 0;

    // No /0, /31 or /32 directed broadcast; require a contiguous subnet mask.
    if (address.mask == 0 || hostMask < 3 || (hostMask & (hostMask + 1u)) != 0)
        return 0;

    // The selected IP must be a host address within this subnet.
    const uint32_t host = ip & hostMask;
    if (host == 0 || host == hostMask)
        return 0;

    return ip | hostMask;
}

// No fan-out or automatic interface selection. A conflicting snapshot for the
// selected IP is ambiguous; leave the caller's legacy fallback unchanged.
inline uint32_t selectedBroadcast(uint32_t selectedIP, const Address* addresses, size_t count)
{
    if (selectedIP == 0 || addresses == 0)
        return 0;

    uint32_t result = 0;
    for (size_t i = 0; i < count; ++i)
    {
        if (addresses[i].ip != selectedIP || !addresses[i].up)
            continue;

        const uint32_t candidate = subnetBroadcast(addresses[i]);
        if (candidate == 0 || (result != 0 && result != candidate))
            return 0;

        result = candidate;
    }
    return result;
}
}
