// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/RenderReadback.h"

namespace DX11Textures
{
using SurfacePixels = RenderReadback::Image;

// Synchronous readback on the owning immediate context. Pixels are tightly
// packed BGRA, top-down, including when the native source is RGBA.
// On failure the caller's previous image is retained.
HRESULT ReadSurfaceRegion(ID3D11DeviceContext &context, ID3D11Texture2D &source, unsigned mip,
                           const TextureRegion &region, SurfacePixels &output, WW3DFormat format = WW3D_FORMAT_A8R8G8B8);

// Retains the source resource independently of the caller's texture lifetime.
// Supports single-sample, non-array BGRA and RGBA textures.
class ReadableMipSurface
{
public:
    HRESULT Attach(ID3D11Texture2D &source, unsigned level);
    HRESULT Read(ID3D11DeviceContext &context, const TextureRegion &region, SurfacePixels &output) const;

private:
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    unsigned mip = 0;
};
}
