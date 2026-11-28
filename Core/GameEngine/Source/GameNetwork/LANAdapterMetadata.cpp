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

#include "PreRTS.h"

#include "GameNetwork/LANInterfacePolicy.h"
#include "GameNetwork/LANAdapterMetadata.h"

#ifdef _WIN32
#include <winsock.h>
#include <iphlpapi.h>
#include <stddef.h>
#endif

namespace LANInterfacePolicy
{
#ifdef _WIN32
namespace
{
    const DWORD MAX_TABLE_BYTES = 1024u * 1024u;
    const unsigned MAX_TABLE_ATTEMPTS = 3;

    bool isBroadcastInterface(DWORD index)
    {
        MIB_IFROW row = {};
        row.dwIndex = index;
        if (GetIfEntry(&row) != NO_ERROR || row.dwOperStatus != IF_OPER_STATUS_OPERATIONAL)
            return false;

        // Deliberately conservative. Do not assume every tunnel or virtual
        // interface supports broadcast; even Ethernet types are not proof
        // of permission to transmit (the candidate is diagnostic only).
        if (row.dwType == IF_TYPE_ETHERNET_CSMACD)
            return true;
#ifdef IF_TYPE_IEEE80211
        if (row.dwType == IF_TYPE_IEEE80211)
            return true;
#endif
        return false;
    }

    uint32_t evaluateTable(const MIB_IPADDRTABLE* table, DWORD bufferBytes, uint32_t selectedIP)
    {
        const size_t offset = offsetof(MIB_IPADDRTABLE, table);
        if (bufferBytes < offset ||
            table->dwNumEntries > (bufferBytes - offset) / sizeof(MIB_IPADDRROW))
            return 0;

        uint32_t result = 0;
        DWORD index = 0;
        for (DWORD i = 0; i < table->dwNumEntries; ++i)
        {
            const MIB_IPADDRROW& row = table->table[i];
            if (ntohl(row.dwAddr) != selectedIP)
                continue;

            // Reject ambiguous interface identities, even if the masks agree.
            if (result != 0 && index != row.dwIndex)
                return 0;
#ifdef MIB_IPADDR_DISCONNECTED
            if (row.wType & MIB_IPADDR_DISCONNECTED)
                return 0;
#endif
#ifdef MIB_IPADDR_DELETED
            if (row.wType & MIB_IPADDR_DELETED)
                return 0;
#endif
            if (row.dwBCastAddr != 1 || !isBroadcastInterface(row.dwIndex))
                return 0;

            const Address address = {selectedIP, ntohl(row.dwMask), true, true, false, false};
            const uint32_t candidate = selectedBroadcast(selectedIP, &address, 1);
            if (candidate == 0 || (result != 0 && result != candidate))
                return 0;

            result = candidate;
            index = row.dwIndex;
        }
        return result;
    }
}
#endif

uint32_t querySelectedBroadcast(uint32_t selectedIP)
{
#ifdef _WIN32
    // Never reinterpret a synthetic loopback endpoint as a physical adapter.
    if (selectedIP == 0 || (selectedIP >> 24) == 127)
        return 0;

    DWORD bytes = 0;
    if (GetIpAddrTable(nullptr, &bytes, FALSE) != ERROR_INSUFFICIENT_BUFFER)
        return 0;

    // The table can grow between the size query and retrieval (adapter churn).
    // Bounded retries, no exception or retained OS pointer, and fail closed.
    for (unsigned attempt = 0; attempt < MAX_TABLE_ATTEMPTS; ++attempt)
    {
        if (bytes < offsetof(MIB_IPADDRTABLE, table) || bytes > MAX_TABLE_BYTES)
            return 0;

        const DWORD capacity = bytes;
        MIB_IPADDRTABLE* table = static_cast<MIB_IPADDRTABLE*>(
            HeapAlloc(GetProcessHeap(), 0, capacity));
        if (table == nullptr)
            return 0;

        const DWORD status = GetIpAddrTable(table, &bytes, FALSE);
        uint32_t result = 0;
        if (status == NO_ERROR && bytes <= capacity)
            result = evaluateTable(table, bytes, selectedIP);

        HeapFree(GetProcessHeap(), 0, table);
        if (status == NO_ERROR)
            return result;
        if (status != ERROR_INSUFFICIENT_BUFFER || bytes <= capacity)
            return 0;
    }
#else
    (void)selectedIP;
#endif
    return 0;
}
}
