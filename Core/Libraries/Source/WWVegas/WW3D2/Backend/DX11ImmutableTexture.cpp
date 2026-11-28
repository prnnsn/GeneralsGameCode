// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11ImmutableTexture.h"

#include <array>
#include <utility>

namespace DX11Textures
{
HRESULT CreateImmutableTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 const MipSource *sources, std::size_t sourceCount,
                                 Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    if (desc.format != WW3D_FORMAT_A8R8G8B8 || !sources || !desc.mip_levels ||
        sourceCount != desc.mip_levels || desc.mip_levels > D3D11_REQ_MIP_LEVELS ||
        desc.width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || desc.height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        return E_INVALIDARG;

    std::array<D3D11_SUBRESOURCE_DATA, D3D11_REQ_MIP_LEVELS> initialization = {};
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        const auto &source = sources[level];
        RenderTextures::MipLayout mip;
        std::uint32_t span;
        if (!source.data || !RenderTextures::TryMipLayout(desc, level, mip) ||
            !RenderTextures::TryRowSpan(mip, source.rowPitch, source.byteCount, span))
            return E_INVALIDARG;

        initialization[level].pSysMem = source.data;
        initialization[level].SysMemPitch = source.rowPitch;
    }

    D3D11_TEXTURE2D_DESC native = {};
    native.Width = desc.width;
    native.Height = desc.height;
    native.MipLevels = desc.mip_levels;
    native.ArraySize = 1;
    native.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    native.SampleDesc.Count = 1;
    native.Usage = D3D11_USAGE_IMMUTABLE;
    native.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    const HRESULT result = device.CreateTexture2D(&native, initialization.data(), texture.GetAddressOf());
    if (SUCCEEDED(result))
        output = std::move(texture);
    return result;
}
}
