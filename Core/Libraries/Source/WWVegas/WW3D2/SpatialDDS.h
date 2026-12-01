// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <vector>

namespace RenderTextures
{
// BGRA8, face-major for cubes and mip-major with tightly packed slices for volumes.
struct SpatialTextureData
{
    bool cube = false;
    unsigned width = 0, height = 0, depth = 0, mipLevels = 0;
    std::vector<unsigned char> pixels;
};

// Zero requested mip levels keeps all the mips after the reduction. Failure
// preserves the caller's data.
bool DecodeSpatialDDS(const unsigned char *file, std::size_t bytes, bool cube,
                      unsigned reduction, unsigned requestedMipLevels, SpatialTextureData &output);
}

