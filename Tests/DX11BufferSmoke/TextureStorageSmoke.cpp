// SPDX-License-Identifier: GPL-3.0-or-later
#include "TextureStorageSmoke.h"
#include "WW3D2/Backend/DX11Texture2D.h"

#include <array>
#include <cstdio>
#include <cstring>

namespace
{
using Microsoft::WRL::ComPtr;

bool Check(HRESULT result, const char *operation)
{
    if (SUCCEEDED(result))
        return true;
    std::fprintf(stderr, "%s failed: 0x%08lx\n", operation, static_cast<unsigned long>(result));
    return false;
}

bool ReadRows(ID3D11DeviceContext &context, ID3D11Resource &staging, UINT subresource,
              const unsigned char *expected, UINT sourcePitch, UINT rowBytes, UINT rows)
{
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (!Check(context.Map(&staging, subresource, D3D11_MAP_READ, 0, &mapped), "Map texture storage"))
        return false;
    const auto *data = static_cast<const unsigned char *>(mapped.pData);
    bool valid = data && mapped.RowPitch >= rowBytes;
    for (UINT y = 0; y < rows && valid; ++y)
        valid = std::memcmp(data + std::size_t(y) * mapped.RowPitch,
                            expected + std::size_t(y) * sourcePitch, rowBytes) == 0;
    context.Unmap(&staging, subresource);
    if (!valid)
        std::fprintf(stderr, "Texture bytes differ in subresource %u\n", subresource);
    return valid;
}

bool CopyTexture(ID3D11Device &device, ID3D11DeviceContext &context, ID3D11Texture2D &texture,
                 DXGI_FORMAT format, UINT mips, ComPtr<ID3D11Texture2D> &staging)
{
    D3D11_TEXTURE2D_DESC desc = {};
    texture.GetDesc(&desc);
    if (desc.Format != format || desc.MipLevels != mips || desc.Usage != D3D11_USAGE_IMMUTABLE)
    {
        std::fputs("Unexpected native texture storage\n", stderr);
        return false;
    }
    ComPtr<ID3D11ShaderResourceView> view;
    if (!Check(device.CreateShaderResourceView(&texture, nullptr, view.GetAddressOf()), "Create storage shader view"))
        return false;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    if (!Check(device.CreateTexture2D(&desc, nullptr, staging.GetAddressOf()), "Create storage staging texture"))
        return false;
    context.CopyResource(staging.Get(), &texture);
    return true;
}
}

bool RunTextureStorageTests(ID3D11Device &device, ID3D11DeviceContext &context)
{
    const struct { WW3DFormat source; DXGI_FORMAT target; UINT blockBytes; } compressed[] = {
        {WW3D_FORMAT_DXT1, DXGI_FORMAT_BC1_UNORM, 8},
        {WW3D_FORMAT_DXT2, DXGI_FORMAT_BC2_UNORM, 16},
        {WW3D_FORMAT_DXT3, DXGI_FORMAT_BC2_UNORM, 16},
        {WW3D_FORMAT_DXT4, DXGI_FORMAT_BC3_UNORM, 16},
        {WW3D_FORMAT_DXT5, DXGI_FORMAT_BC3_UNORM, 16}
    };
    std::array<unsigned char, 113> payload = {};
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<unsigned char>(i * 29 + 17);

    for (const auto &format : compressed)
    {
        const RenderTextures::Texture2DDesc desc = {8, 8, 4, format.source};
        const UINT bytes = format.blockBytes;
        const UINT total = 7 * bytes;
        ComPtr<ID3D11Texture2D> texture;
        if (!Check(DX11Textures::CreatePackedDDSTexture2D(device, desc, payload.data(), total, texture), "Upload packed DDS"))
            return false;
        const ComPtr<ID3D11Texture2D> original = texture;
        if (DX11Textures::CreatePackedDDSTexture2D(device, desc, payload.data(), total - 1, texture) != E_INVALIDARG ||
            DX11Textures::CreatePackedDDSTexture2D(device, desc, payload.data(), total + 1, texture) != E_INVALIDARG ||
            texture.Get() != original.Get())
        {
            std::fputs("Malformed DDS payload replaced the live texture\n", stderr);
            return false;
        }
        ComPtr<ID3D11Texture2D> staging;
        if (!CopyTexture(device, context, *texture.Get(), format.target, 4, staging) ||
            !ReadRows(context, *staging.Get(), 0, payload.data(), 2 * bytes, 2 * bytes, 2))
            return false;
        for (UINT mip = 1; mip < 4; ++mip)
            if (!ReadRows(context, *staging.Get(), mip, payload.data() + (3 + mip) * bytes, bytes, bytes, 1))
                return false;
    }

    const struct { WW3DFormat source; DXGI_FORMAT target; UINT pixelBytes; } legacy[] = {
        {WW3D_FORMAT_X8R8G8B8, DXGI_FORMAT_B8G8R8X8_UNORM, 4},
        {WW3D_FORMAT_R5G6B5, DXGI_FORMAT_B5G6R5_UNORM, 2},
        {WW3D_FORMAT_A1R5G5B5, DXGI_FORMAT_B5G5R5A1_UNORM, 2},
        {WW3D_FORMAT_A4R4G4B4, DXGI_FORMAT_B4G4R4A4_UNORM, 2},
        {WW3D_FORMAT_A8, DXGI_FORMAT_A8_UNORM, 1}
    };
    for (const auto &format : legacy)
    {
        const RenderTextures::Texture2DDesc desc = {5, 3, 1, format.source};
        const UINT rowBytes = 5 * format.pixelBytes;
        const UINT pitch = rowBytes + 4;
        const DX11Textures::MipSource source = {payload.data(), pitch, pitch * 2 + rowBytes};
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11Texture2D> staging;
        if (!Check(DX11Textures::CreateImmutableTexture2D(device, desc, &source, 1, texture), "Upload legacy texture") ||
            !CopyTexture(device, context, *texture.Get(), format.target, 1, staging) ||
            !ReadRows(context, *staging.Get(), 0, payload.data(), pitch, rowBytes, 3))
            return false;
    }
    std::puts("DDS BC1/2/3 and five legacy formats verified");
    return true;
}
