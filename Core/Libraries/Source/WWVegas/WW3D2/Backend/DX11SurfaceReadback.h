// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>
#include "WW3D2/Backend/DX11Texture2D.h"

namespace DX11Textures
{
struct SurfacePixels
{
    std::uint32_t width = 0, height = 0, rowPitch = 0;
    std::vector<unsigned char> bytes;
};

// Synchronous readback on the owning immediate context. Pixels are tightly
// packed BGRA, top-down. On failure the caller's previous image is retained.
HRESULT ReadSurfaceRegion(ID3D11DeviceContext &context, ID3D11Texture2D &source, unsigned mip,
                           const TextureRegion &region, SurfacePixels &output);
}
