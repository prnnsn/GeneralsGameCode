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

#include <gtest/gtest.h>
#include "GameNetwork/LANInterfacePolicy.h"

using LANInterfacePolicy::Address;
using LANInterfacePolicy::selectedBroadcast;
using LANInterfacePolicy::subnetBroadcast;

TEST(LANInterfacePolicyTest, HostByteOrderAndSubnetMasks)
{
    Address address = {0xc0a8012au, 0xffffff00u, true, true, false, false};
    EXPECT_EQ(0xc0a801ffu, subnetBroadcast(address));
    address.ip = 0x0a010203u;
    address.mask = 0xffff0000u;
    EXPECT_EQ(0x0a01ffffu, subnetBroadcast(address));
    address.ip = 0xc0a80105u;
    address.mask = 0xfffffffcu;
    EXPECT_EQ(0xc0a80107u, subnetBroadcast(address));
}

TEST(LANInterfacePolicyTest, RejectsInvalidAndPointToPointSubnets)
{
    Address address = {0xc0a8012au, 0xffffff00u, true, true, false, false};
    const uint32_t masks[] = {0u, 0xfffffffeu, 0xffffffffu, 0xff00ff00u};
    for (size_t i = 0; i < sizeof(masks) / sizeof(masks[0]); ++i)
    {
        address.mask = masks[i];
        EXPECT_EQ(0u, subnetBroadcast(address));
    }
    address.mask = 0xffffff00u;
    const uint32_t invalidIPs[] = {0u, 0x00010203u, 0x7f000002u, 0xe0000001u,
        0xf0000001u, 0xffffffffu, 0xc0a80100u, 0xc0a801ffu};
    for (size_t i = 0; i < sizeof(invalidIPs) / sizeof(invalidIPs[0]); ++i)
    {
        address.ip = invalidIPs[i];
        EXPECT_EQ(0u, subnetBroadcast(address));
    }
    address.ip = 0xc0a8012au;
    address.up = false;
    EXPECT_EQ(0u, subnetBroadcast(address));
    address.up = true;
    address.broadcast = false;
    EXPECT_EQ(0u, subnetBroadcast(address));
    address.broadcast = true;
    address.loopback = true;
    EXPECT_EQ(0u, subnetBroadcast(address));
    address.loopback = false;
    address.pointToPoint = true;
    EXPECT_EQ(0u, subnetBroadcast(address));
}

TEST(LANInterfacePolicyTest, OnlyExplicitlySelectedInterface)
{
    const Address addresses[] = {
        {0x0a000002u, 0xffffff00u, true, true, false, false},
        {0xc0a8012au, 0xffffff00u, true, true, false, false},
        {0x7f000002u, 0xff000000u, true, true, true, false}
    };
    EXPECT_EQ(0xc0a801ffu, selectedBroadcast(0xc0a8012au, addresses, 3));
    EXPECT_EQ(0x0a0000ffu, selectedBroadcast(0x0a000002u, addresses, 3));
    EXPECT_EQ(0u, selectedBroadcast(0x7f000002u, addresses, 3));
    EXPECT_EQ(0u, selectedBroadcast(0x7f000003u, addresses, 3));
    EXPECT_EQ(0u, selectedBroadcast(0u, addresses, 3));
    EXPECT_EQ(0u, selectedBroadcast(0xc0a8012au, 0, 3));
    EXPECT_EQ(0u, selectedBroadcast(0xc0a8012au, addresses, 0));
}

TEST(LANInterfacePolicyTest, DeduplicatesAndRejectsConflictingAdapterRecords)
{
    Address addresses[] = {
        {0xc0a8012au, 0xffffff00u, true, true, false, false},
        {0xc0a8012au, 0xffffff00u, true, true, false, false}
    };
    EXPECT_EQ(0xc0a801ffu, selectedBroadcast(0xc0a8012au, addresses, 2));
    addresses[1].mask = 0xffff0000u;
    EXPECT_EQ(0u, selectedBroadcast(0xc0a8012au, addresses, 2));
    addresses[1].up = false;
    EXPECT_EQ(0xc0a801ffu, selectedBroadcast(0xc0a8012au, addresses, 2));
    addresses[1].up = true;
    addresses[1].broadcast = false;
    EXPECT_EQ(0u, selectedBroadcast(0xc0a8012au, addresses, 2));
}
