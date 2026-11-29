// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11TextureSubresources.h"

#include <array>
#include <utility>

namespace DX11Textures
{
using Microsoft::WRL::ComPtr;

HRESULT CreateImmutableCube(ID3D11Device &device, const RenderTextures::CubeDesc &desc,
                            const MipSource *sources, std::size_t count,
                            ComPtr<ID3D11ShaderResourceView> &output)
{
    if (desc.format != WW3D_FORMAT_A8R8G8B8 || desc.edge > D3D11_REQ_TEXTURECUBE_DIMENSION ||
        !desc.mip_levels || desc.mip_levels > D3D11_REQ_MIP_LEVELS || !sources || count != 6 * desc.mip_levels)
        return E_INVALIDARG;

    std::array<D3D11_SUBRESOURCE_DATA, 6 * D3D11_REQ_MIP_LEVELS> initial = {};
    for (unsigned face = 0; face < 6; ++face)
    {
        for (unsigned level = 0; level < desc.mip_levels; ++level)
        {
            unsigned index;
            RenderTextures::MipLayout layout;
            if (!RenderTextures::TryCubeSubresource(desc, static_cast<RenderTextures::CubeFace>(face),
                                                    level, index, layout))
                return E_INVALIDARG;
            const auto &src = sources[index];
            std::uint32_t span;
            if (!src.data || !RenderTextures::TryRowSpan(layout, src.rowPitch, src.byteCount, span))
                return E_INVALIDARG;
            initial[index] = {src.data, src.rowPitch, 0};
        }
    }
    D3D11_TEXTURE2D_DESC native = {};
    native.Width = native.Height = desc.edge;
    native.MipLevels = desc.mip_levels;
    native.ArraySize = 6;
    native.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    native.SampleDesc.Count = 1;
    native.Usage = D3D11_USAGE_IMMUTABLE;
    native.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    native.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;
    ComPtr<ID3D11Texture2D> texture;
    const HRESULT allocation = device.CreateTexture2D(&native, initial.data(), texture.GetAddressOf());
    if (FAILED(allocation))
        return allocation;

    D3D11_SHADER_RESOURCE_VIEW_DESC view = {};
    view.Format = native.Format;
    view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBE;
    view.TextureCube.MipLevels = desc.mip_levels;
    ComPtr<ID3D11ShaderResourceView> created;
    const HRESULT result = device.CreateShaderResourceView(texture.Get(), &view, created.GetAddressOf());
    if (SUCCEEDED(result))
        output = std::move(created);
    return result;
}

HRESULT CreateImmutableVolume(ID3D11Device &device, const RenderTextures::VolumeDesc &desc,
                              const VolumeMipSource *sources, std::size_t count,
                              ComPtr<ID3D11ShaderResourceView> &output)
{
    constexpr unsigned limit = D3D11_REQ_TEXTURE3D_U_V_OR_W_DIMENSION;
    if (desc.format != WW3D_FORMAT_A8R8G8B8 || desc.width > limit || desc.height > limit || desc.depth > limit ||
        !desc.mip_levels || desc.mip_levels > D3D11_REQ_MIP_LEVELS || !sources || count != desc.mip_levels)
        return E_INVALIDARG;

    std::array<D3D11_SUBRESOURCE_DATA, D3D11_REQ_MIP_LEVELS> initial = {};
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        RenderTextures::VolumeMipLayout layout;
        const auto &src = sources[level];
        std::uint32_t span;
        if (!src.rows.data || !RenderTextures::TryVolumeMip(desc, level, layout) ||
            !RenderTextures::TryVolumeSpan(layout, src.rows.rowPitch, src.slicePitch, src.rows.byteCount, span))
            return E_INVALIDARG;
        initial[level] = {src.rows.data, src.rows.rowPitch, src.slicePitch};
    }
    D3D11_TEXTURE3D_DESC native = {};
    native.Width = desc.width;
    native.Height = desc.height;
    native.Depth = desc.depth;
    native.MipLevels = desc.mip_levels;
    native.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    native.Usage = D3D11_USAGE_IMMUTABLE;
    native.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture3D> texture;
    const HRESULT allocation = device.CreateTexture3D(&native, initial.data(), texture.GetAddressOf());
    if (FAILED(allocation))
        return allocation;

    D3D11_SHADER_RESOURCE_VIEW_DESC view = {};
    view.Format = native.Format;
    view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE3D;
    view.Texture3D.MipLevels = desc.mip_levels;
    ComPtr<ID3D11ShaderResourceView> created;
    const HRESULT result = device.CreateShaderResourceView(texture.Get(), &view, created.GetAddressOf());
    if (SUCCEEDED(result))
        output = std::move(created);
    return result;
}
}
