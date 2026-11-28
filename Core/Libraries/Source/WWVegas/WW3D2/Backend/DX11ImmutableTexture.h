// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <d3d11.h>
#include <wrl/client.h>

#include "WW3D2/RenderTexture.h"

namespace DX11Textures
{
struct MipSource
{
    const void *data;
    std::uint32_t rowPitch;
    std::uint32_t byteCount;
};

// Supply every declared mip in order, starting with level zero. The source is
// borrowed for this call, and the previous output is retained on failure.
HRESULT CreateImmutableTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 const MipSource *sources, std::size_t sourceCount,
                                 Microsoft::WRL::ComPtr<ID3D11Texture2D> &output);
}
