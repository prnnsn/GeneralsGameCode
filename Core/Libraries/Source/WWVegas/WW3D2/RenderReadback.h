// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/SurfaceFormat.h"

#include <cstddef>
#include <vector>

namespace RenderReadback
{
// CPU-owned image. Rows run from top to bottom and may include padding.
struct Image
{
    unsigned width = 0;
    unsigned height = 0;
    unsigned rowPitch = 0;
    std::vector<unsigned char> bytes;
    WW3DFormat format = WW3D_FORMAT_UNKNOWN;
};

inline bool SupportsCapture(WW3DFormat format)
{
    return format == WW3D_FORMAT_A8R8G8B8 || format == WW3D_FORMAT_X8R8G8B8 || format == WW3D_FORMAT_R5G6B5;
}

// Copy into RGB (or BGR for AVI). Zero destination pitch means tightly packed.
// The optional table applies the same gamma correction to each color channel.
bool ConvertTo24Bit(const Image &source, unsigned char *destination, std::size_t capacity,
                    bool bottomUp = false, bool bgr = false, const unsigned char *gamma = nullptr,
                    std::size_t destinationPitch = 0);
}
