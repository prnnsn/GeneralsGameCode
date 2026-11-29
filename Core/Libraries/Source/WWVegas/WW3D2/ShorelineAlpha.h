// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace ShorelineAlpha
{
constexpr int RampSize = 256;

constexpr std::uint32_t Texel(int index, int opacityCap)
{
    const auto alpha = static_cast<std::uint32_t>(index < opacityCap ? index : opacityCap);
    return (alpha << 24) | 0x00ffffffu;
}
}
