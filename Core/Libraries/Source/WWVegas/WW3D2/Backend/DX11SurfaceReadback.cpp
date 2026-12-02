// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11SurfaceReadback.h"
#include "WW3D2/Backend/DX11TextureFormat.h"

#include <cstring>
#include <new>
#include <utility>

namespace DX11Textures
{
// Readable mip views and direct readback have the same native storage contract.
static bool SupportsReadback(const D3D11_TEXTURE2D_DESC &desc, WW3DFormat format = WW3D_FORMAT_A8R8G8B8)
{
    RenderTextures::FormatLayout layout;
    return desc.ArraySize == 1 && desc.SampleDesc.Count == 1 &&
        RenderTextures::TryFormatLayout(format, layout) && layout.block_width == 1 && layout.block_height == 1 &&
        (desc.Format == NativeTextureFormat(format) ||
         (format == WW3D_FORMAT_A8R8G8B8 && desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM));
}

HRESULT ReadSurfaceRegion(ID3D11DeviceContext &context, ID3D11Texture2D &source, unsigned mip,
                           const TextureRegion &region, SurfacePixels &output, WW3DFormat format)
{
    D3D11_TEXTURE2D_DESC native = {};
    source.GetDesc(&native);
    if (context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE || !SupportsReadback(native, format))
        return E_INVALIDARG;

    const RenderTextures::Texture2DDesc desc = {native.Width, native.Height, native.MipLevels, format};
    RenderTextures::MipLayout sourceLayout;
    RenderTextures::MipLayout crop;
    if (!RenderTextures::TryMipLayout(desc, mip, sourceLayout) ||
        region.x >= sourceLayout.width || region.y >= sourceLayout.height ||
        region.width > sourceLayout.width - region.x || region.height > sourceLayout.height - region.y ||
        !RenderTextures::TryMipLayout({region.width, region.height, 1, desc.format}, 0, crop))
        return E_INVALIDARG;

    using Microsoft::WRL::ComPtr;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11Device> owner;
    context.GetDevice(device.GetAddressOf());
    source.GetDevice(owner.GetAddressOf());
    if (device.Get() != owner.Get())
        return E_INVALIDARG;

    SurfacePixels next;
    next.width = crop.width;
    next.height = crop.height;
    next.rowPitch = crop.row_bytes;
    next.format = format;
    try
    {
        next.bytes.resize(std::size_t(crop.row_bytes) * crop.row_count);
    }
    catch (const std::bad_alloc &)
    {
        return E_OUTOFMEMORY;
    }

    D3D11_TEXTURE2D_DESC descStaging = {};
    descStaging.Width = next.width;
    descStaging.Height = next.height;
    descStaging.MipLevels = descStaging.ArraySize = 1;
    descStaging.Format = native.Format;
    descStaging.SampleDesc.Count = 1;
    descStaging.Usage = D3D11_USAGE_STAGING;
    descStaging.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    HRESULT result = device->CreateTexture2D(&descStaging, nullptr, staging.GetAddressOf());
    if (FAILED(result))
        return result;

    const D3D11_BOX box = {region.x, region.y, 0, region.x + region.width, region.y + region.height, 1};
    context.CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, &source, mip, &box);
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    result = context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(result))
        return result;

    std::uint32_t span;
    const bool valid = mapped.pData && RenderTextures::TryRowSpan(crop, mapped.RowPitch, UINT32_MAX, span);
    if (valid)
    {
        const auto *data = static_cast<const unsigned char *>(mapped.pData);
        for (std::uint32_t y = 0; y < crop.row_count; ++y)
        {
            auto *dest = next.bytes.data() + std::size_t(y) * next.rowPitch;
            const auto *row = data + std::size_t(y) * mapped.RowPitch;
            if (native.Format != DXGI_FORMAT_R8G8B8A8_UNORM)
                std::memcpy(dest, row, next.rowPitch);
            else
            {
                for (std::uint32_t x = 0; x < crop.width; ++x, dest += 4, row += 4)
                {
                    dest[0] = row[2];
                    dest[1] = row[1];
                    dest[2] = row[0];
                    dest[3] = row[3];
                }
            }
        }
    }
    context.Unmap(staging.Get(), 0);
    if (!valid)
        return E_FAIL;
    output = std::move(next);
    return result;
}

HRESULT ReadableMipSurface::Attach(ID3D11Texture2D &source, unsigned level)
{
    D3D11_TEXTURE2D_DESC desc = {};
    source.GetDesc(&desc);
    if (!SupportsReadback(desc) || level >= desc.MipLevels)
        return E_INVALIDARG;
    texture = &source;
    mip = level;
    return S_OK;
}

HRESULT ReadableMipSurface::Read(ID3D11DeviceContext &context, const TextureRegion &region, SurfacePixels &output) const
{
    if (!texture)
        return E_UNEXPECTED;
    return ReadSurfaceRegion(context, *texture.Get(), mip, region, output);
}
}
