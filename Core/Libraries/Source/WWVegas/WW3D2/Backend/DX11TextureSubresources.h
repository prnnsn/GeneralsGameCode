// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/RenderTextureSubresources.h"
#include "WW3D2/SpatialDDS.h"

namespace DX11Textures
{
struct VolumeMipSource
{
    MipSource rows;
    std::uint32_t slicePitch;
};

// The shader-resource view owns its texture. Output changes only on success.
HRESULT CreateImmutableCube(ID3D11Device &device, const RenderTextures::CubeDesc &desc,
                            const MipSource *sources, std::size_t count,
                            Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> &output);
HRESULT CreateImmutableVolume(ID3D11Device &device, const RenderTextures::VolumeDesc &desc,
                              const VolumeMipSource *sources, std::size_t count,
                              Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> &output);
// Empty pixels allocate a procedural resource. Loaded DDS supplies every subresource.
HRESULT CreateSpatialTexture(ID3D11Device &device, const RenderTextures::SpatialTextureData &data,
                             Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> &output);
}
