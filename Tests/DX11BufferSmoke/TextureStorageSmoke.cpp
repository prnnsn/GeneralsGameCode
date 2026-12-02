// SPDX-License-Identifier: GPL-3.0-or-later
#include "TextureStorageSmoke.h"
#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/Backend/DX11TextureSubresources.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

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
              const unsigned char *expected, UINT sourcePitch, UINT rowBytes, UINT rows,
              UINT slices = 1, UINT sourceSlicePitch = 0)
{
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (!Check(context.Map(&staging, subresource, D3D11_MAP_READ, 0, &mapped), "Map texture storage"))
        return false;
    const auto *data = static_cast<const unsigned char *>(mapped.pData);
    bool valid = data && mapped.RowPitch >= rowBytes &&
                 (slices == 1 || mapped.DepthPitch >= std::size_t(rows - 1) * mapped.RowPitch + rowBytes);
    for (UINT z = 0; z < slices && valid; ++z)
        for (UINT y = 0; y < rows && valid; ++y)
            valid = std::memcmp(data + std::size_t(z) * mapped.DepthPitch + std::size_t(y) * mapped.RowPitch,
                                expected + std::size_t(z) * sourceSlicePitch + std::size_t(y) * sourcePitch,
                                rowBytes) == 0;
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

bool VerifySpatialDDS(ID3D11Device &device, ID3D11DeviceContext &context)
{
    using namespace RenderTextures;
    constexpr unsigned headerSize = 128;
    const auto makeDDS = [headerSize](bool cube, unsigned blocks)
    {
        std::uint32_t header[32] = {};
        header[0] = 0x20534444;
        header[1] = 124;
        header[3] = header[4] = 4;
        header[6] = cube ? 0 : 2;
        header[7] = 2;
        header[19] = 32;
        header[20] = 4;
        header[21] = 0x31545844; // DXT1
        header[28] = cube ? 0xfe00 : 0x200000;
        std::vector<unsigned char> data(headerSize + blocks * 8, 0);
        std::memcpy(data.data(), header, sizeof(header));
        return data;
    };
    constexpr unsigned short rgb565[] = {0xf800, 0x07e0, 0x001f, 0xffff, 0xffe0, 0xf81f};
    const std::array<unsigned char, 4> expected[] = {
        {0, 0, 255, 255}, {0, 255, 0, 255}, {255, 0, 0, 255}, {255, 255, 255, 255},
        {0, 255, 255, 255}, {255, 0, 255, 255}
    };
    auto cube = makeDDS(true, 12);
    for (unsigned face = 0; face < 6; ++face)
        std::memcpy(cube.data() + headerSize + (face * 2 + 1) * 8, &rgb565[face], sizeof(rgb565[face]));

    SpatialTextureData decoded;
    ComPtr<ID3D11ShaderResourceView> view;
    if (!DecodeSpatialDDS(cube.data(), cube.size(), true, 1, 1, decoded) || decoded.width != 2 ||
        decoded.mipLevels != 1 || decoded.pixels.size() != 6 * 16 ||
        !Check(DX11Textures::CreateSpatialTexture(device, decoded, view), "Upload decoded cube"))
        return false;
    const auto original = view;
    if (DecodeSpatialDDS(cube.data(), cube.size() - 1, true, 1, 1, decoded) ||
        DecodeSpatialDDS(cube.data(), cube.size(), false, 1, 1, decoded))
        return false;
    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> texture, staging;
    if (!Check(resource.As(&texture), "Read DDS cube faces") ||
        !CopyTexture(device, context, *texture.Get(), DXGI_FORMAT_B8G8R8A8_UNORM, 1, staging))
        return false;
    for (unsigned face = 0; face < 6; ++face)
    {
        std::array<unsigned char, 16> pixels{};
        for (unsigned i = 0; i < 4; ++i)
            std::copy(expected[face].begin(), expected[face].end(), pixels.begin() + i * 4);
        if (!ReadRows(context, *staging.Get(), face, pixels.data(), 8, 8, 2))
            return false;
    }
    decoded.pixels.pop_back();
    if (DX11Textures::CreateSpatialTexture(device, decoded, view) != E_INVALIDARG || view.Get() != original.Get())
        return false;

    auto volume = makeDDS(false, 3);
    for (unsigned slice = 0; slice < 3; ++slice)
        std::memcpy(volume.data() + headerSize + slice * 8, &rgb565[slice], sizeof(rgb565[slice]));
    if (!DecodeSpatialDDS(volume.data(), volume.size(), false, 0, 0, decoded) || decoded.depth != 2 ||
        decoded.mipLevels != 2 || decoded.pixels.size() != 144 ||
        !Check(DX11Textures::CreateSpatialTexture(device, decoded, view), "Upload decoded volume"))
        return false;
    view->GetResource(resource.ReleaseAndGetAddressOf());
    ComPtr<ID3D11Texture3D> volumeTexture, volumeStaging;
    if (!Check(resource.As(&volumeTexture), "Read DDS volume slices"))
        return false;
    D3D11_TEXTURE3D_DESC desc{};
    volumeTexture->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (!Check(device.CreateTexture3D(&desc, nullptr, volumeStaging.GetAddressOf()), "Create DDS volume staging"))
        return false;
    context.CopyResource(volumeStaging.Get(), volumeTexture.Get());
    std::array<unsigned char, 144> pixels{};
    for (unsigned i = 0; i < 36; ++i)
    {
        const auto &color = expected[i / 16];
        std::copy(color.begin(), color.end(), pixels.begin() + i * 4);
    }
    return ReadRows(context, *volumeStaging.Get(), 0, pixels.data(), 16, 16, 4, 2, 64) &&
           ReadRows(context, *volumeStaging.Get(), 1, pixels.data() + 128, 8, 8, 2);
}

bool VerifyCube(ID3D11Device &device, ID3D11DeviceContext &context)
{
    const RenderTextures::CubeDesc desc = {4, 3, WW3D_FORMAT_A8R8G8B8};
    std::array<std::array<unsigned char, 76>, 18> data = {};
    std::array<DX11Textures::MipSource, 18> sources = {};
    constexpr UINT pitch[] = {20, 12, 8}, row[] = {16, 8, 4}, rows[] = {4, 2, 1};
    for (UINT i = 0; i < sources.size(); ++i)
    {
        const auto mip = i % 3;
        for (UINT n = 0; n < data[i].size(); ++n)
            data[i][n] = static_cast<unsigned char>(i * 37 + n * 13);
        sources[i] = {data[i].data(), pitch[mip], (rows[mip] - 1) * pitch[mip] + row[mip]};
    }

    ComPtr<ID3D11ShaderResourceView> view;
    if (!Check(DX11Textures::CreateImmutableCube(device, desc, sources.data(), sources.size(), view), "Create cube"))
        return false;
    const ComPtr<ID3D11ShaderResourceView> original = view;
    if (DX11Textures::CreateImmutableCube(device, desc, sources.data(), sources.size() - 1, view) != E_INVALIDARG ||
        view.Get() != original.Get())
        return false;
    D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
    view->GetDesc(&viewDesc);
    if (viewDesc.ViewDimension != D3D11_SRV_DIMENSION_TEXTURECUBE || viewDesc.TextureCube.MipLevels != 3)
        return false;

    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11Texture2D> staging;
    if (!Check(resource.As(&texture), "Get cube texture") ||
        !CopyTexture(device, context, *texture.Get(), DXGI_FORMAT_B8G8R8A8_UNORM, 3, staging))
        return false;
    for (UINT i = 0; i < sources.size(); ++i)
        if (!ReadRows(context, *staging.Get(), i, data[i].data(), pitch[i % 3], row[i % 3], rows[i % 3]))
            return false;
    return true;
}

bool VerifyVolume(ID3D11Device &device, ID3D11DeviceContext &context)
{
    const RenderTextures::VolumeDesc desc = {4, 3, 3, 2, WW3D_FORMAT_A8R8G8B8};
    std::array<unsigned char, 224> level0 = {};
    const std::array<unsigned char, 8> level1 = {23, 59, 61, 89, 97, 103, 113, 127};
    for (std::size_t i = 0; i < level0.size(); ++i)
        level0[i] = static_cast<unsigned char>(i * 19 + 7);
    const std::array<DX11Textures::VolumeMipSource, 2> sources = {{
        {{level0.data(), 24, level0.size()}, 80}, {{level1.data(), 12, level1.size()}, 12}
    }};
    ComPtr<ID3D11ShaderResourceView> view;
    if (!Check(DX11Textures::CreateImmutableVolume(device, desc, sources.data(), sources.size(), view), "Create volume"))
        return false;
    auto invalid = sources;
    invalid[0].slicePitch = 8;
    const ComPtr<ID3D11ShaderResourceView> original = view;
    if (DX11Textures::CreateImmutableVolume(device, desc, invalid.data(), invalid.size(), view) != E_INVALIDARG ||
        view.Get() != original.Get())
        return false;
    D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
    view->GetDesc(&viewDesc);
    if (viewDesc.ViewDimension != D3D11_SRV_DIMENSION_TEXTURE3D || viewDesc.Texture3D.MipLevels != 2)
        return false;

    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture3D> texture;
    if (!Check(resource.As(&texture), "Get volume texture"))
        return false;
    D3D11_TEXTURE3D_DESC native = {};
    texture->GetDesc(&native);
    if (native.Width != 4 || native.Height != 3 || native.Depth != 3 || native.MipLevels != 2 ||
        native.Format != DXGI_FORMAT_B8G8R8A8_UNORM)
        return false;
    native.Usage = D3D11_USAGE_STAGING;
    native.BindFlags = 0;
    native.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture3D> staging;
    if (!Check(device.CreateTexture3D(&native, nullptr, staging.GetAddressOf()), "Create volume readback"))
        return false;
    context.CopyResource(staging.Get(), texture.Get());
    return ReadRows(context, *staging.Get(), 0, level0.data(), 24, 16, 3, 3, 80) &&
           ReadRows(context, *staging.Get(), 1, level1.data(), 12, 8, 1);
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
    if (!VerifyCube(device, context) || !VerifyVolume(device, context) || !VerifySpatialDDS(device, context))
        return false;
    std::puts("Cube DDS face and mip order, volume DDS slice pitches, and malformed input verified");
    return true;
}

bool RunSRGBDDSFileTest(ID3D11Device &device, ID3D11DeviceContext &context, const char *path)
{
    constexpr std::uint32_t headerBytes = 148;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const std::streamoff length = file.tellg();
    if (length < headerBytes || static_cast<std::uint64_t>(length) > UINT32_MAX)
        return false;
    std::vector<unsigned char> data(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char *>(data.data()), length))
        return false;

    const auto bytes = static_cast<std::uint32_t>(length);
    ComPtr<ID3D11Texture2D> texture;
    if (!Check(DX11Textures::CreateSRGBDDSTexture2D(device, data.data(), bytes, texture), "Load sRGB DDS"))
        return false;
    const ComPtr<ID3D11Texture2D> original = texture;
    if (DX11Textures::CreateSRGBDDSTexture2D(device, data.data(), bytes - 1, texture) != E_INVALIDARG ||
        texture.Get() != original.Get())
        return false;
    const unsigned char arraySize = data[140];
    data[140] = 2;
    if (DX11Textures::CreateSRGBDDSTexture2D(device, data.data(), bytes, texture) != E_INVALIDARG ||
        texture.Get() != original.Get())
        return false;
    data[140] = arraySize;

    const auto word = [&](unsigned offset) {
        std::uint32_t value;
        std::memcpy(&value, data.data() + offset, sizeof(value));
        return value;
    };
    const auto format = static_cast<DXGI_FORMAT>(word(128));
    UINT levelCount = word(28);
    if (!levelCount) levelCount = 1;
    ComPtr<ID3D11Texture2D> staging;
    if (!CopyTexture(device, context, *texture.Get(), format, levelCount, staging))
        return false;

    const UINT blockBytes = format == DXGI_FORMAT_BC1_UNORM_SRGB ? 8 : 16;
    const UINT width = word(16), height = word(12);
    UINT offset = headerBytes;
    for (UINT level = 0; level < levelCount; ++level)
    {
        const UINT columns = (std::max(1u, width >> level) + 3) / 4;
        const UINT rows = (std::max(1u, height >> level) + 3) / 4;
        const UINT rowBytes = columns * blockBytes;
        const UINT span = rows * rowBytes;
        if (span > bytes - offset ||
            !ReadRows(context, *staging.Get(), level, data.data() + offset, rowBytes, rowBytes, rows))
            return false;
        offset += span;
    }
    if (offset != bytes)
        return false;
    std::printf("Real sRGB DDS verified: DXGI format %u, %u payload bytes\n",
                unsigned(format), bytes - headerBytes);
    return true;
}
