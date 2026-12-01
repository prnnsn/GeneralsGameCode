// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/Backend/DX11TextureFormat.h"

#include <array>
#include <cstring>
#include <new>
#include <utility>

namespace DX11Textures
{
namespace
{
bool SupportedTexture(const RenderTextures::Texture2DDesc &desc)
{
    return NativeTextureFormat(desc.format) != DXGI_FORMAT_UNKNOWN && desc.mip_levels &&
           desc.mip_levels <= D3D11_REQ_MIP_LEVELS &&
           desc.width <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION && desc.height <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
}

bool ValidSource(const RenderTextures::MipLayout &layout, const MipSource &source)
{
    std::uint32_t span;
    return source.data && RenderTextures::TryRowSpan(layout, source.rowPitch, source.byteCount, span);
}

HRESULT CreateNativeTexture(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                            DXGI_FORMAT format, D3D11_USAGE usage,
                            const D3D11_SUBRESOURCE_DATA *initialization,
                            Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    D3D11_TEXTURE2D_DESC native = {};
    native.Width = desc.width;
    native.Height = desc.height;
    native.MipLevels = desc.mip_levels;
    native.ArraySize = 1;
    native.Format = format;
    native.SampleDesc.Count = 1;
    native.Usage = usage;
    native.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    native.CPUAccessFlags = usage == D3D11_USAGE_DYNAMIC ? D3D11_CPU_ACCESS_WRITE : 0;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> created;
    const HRESULT result = device.CreateTexture2D(&native, initialization, created.GetAddressOf());
    if (SUCCEEDED(result))
        output = std::move(created);
    return result;
}

HRESULT CreateInitializedTexture(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 DXGI_FORMAT format, D3D11_USAGE usage,
                                 const MipSource *sources, std::size_t sourceCount,
                                 Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    RenderTextures::FormatLayout storage;
    if (!SupportedTexture(desc) || !sources || sourceCount != desc.mip_levels ||
        !RenderTextures::TryFormatLayout(desc.format, storage) ||
        desc.width % storage.block_width || desc.height % storage.block_height)
        return E_INVALIDARG;

    std::array<D3D11_SUBRESOURCE_DATA, D3D11_REQ_MIP_LEVELS> initialization = {};
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        const auto &source = sources[level];
        RenderTextures::MipLayout mip;
        if (!RenderTextures::TryMipLayout(desc, level, mip) || !ValidSource(mip, source))
            return E_INVALIDARG;

        initialization[level].pSysMem = source.data;
        initialization[level].SysMemPitch = source.rowPitch;
    }

    return CreateNativeTexture(device, desc, format, usage, initialization.data(), output);
}

HRESULT UploadPackedDDS(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc, DXGI_FORMAT format,
                        const unsigned char *payload, std::uint32_t payloadBytes,
                        Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    RenderTextures::PackedMipChain chain;
    if (!payload || !SupportedTexture(desc) || !RenderTextures::TryPackedDDSMips(desc, payloadBytes, chain))
        return E_INVALIDARG;

    std::array<MipSource, D3D11_REQ_MIP_LEVELS> sources = {};
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        const auto &mip = chain[level];
        sources[level] = {payload + mip.offset, mip.layout.row_bytes, mip.layout.row_bytes * mip.layout.row_count};
    }
    return CreateInitializedTexture(device, desc, format, D3D11_USAGE_IMMUTABLE,
                                    sources.data(), desc.mip_levels, output);
}

std::uint32_t ReadDDSWord(const unsigned char *bytes)
{
    return std::uint32_t(bytes[0]) | (std::uint32_t(bytes[1]) << 8) |
           (std::uint32_t(bytes[2]) << 16) | (std::uint32_t(bytes[3]) << 24);
}
}

HRESULT CreateImmutableTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 const MipSource *sources, std::size_t sourceCount,
                                 Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    return CreateInitializedTexture(device, desc, NativeTextureFormat(desc.format), D3D11_USAGE_IMMUTABLE,
                                    sources, sourceCount, output);
}

HRESULT SampledTexture2D::Create(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 const MipSource *sources, std::size_t sourceCount)
{
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    HRESULT result = CreateImmutableTexture2D(device, desc, sources, sourceCount, texture);
    if (FAILED(result))
        return result;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> next;
    result = device.CreateShaderResourceView(texture.Get(), nullptr, next.GetAddressOf());
    if (SUCCEEDED(result))
        view = std::move(next);
    return result;
}

HRESULT StagedTexture2D::Allocate(unsigned width, unsigned height, WW3DFormat format, unsigned levels)
{
    if (state != State::Empty)
        return E_UNEXPECTED;
    if (!levels)
    {
        levels = 1;
        for (auto extent = width > height ? width : height; extent > 1; extent >>= 1)
            ++levels;
    }

    const RenderTextures::Texture2DDesc requested = {width, height, levels, format};
    RenderTextures::FormatLayout storage;
    if (!SupportedTexture(requested) || !RenderTextures::TryFormatLayout(format, storage) ||
        width % storage.block_width || height % storage.block_height)
        return E_INVALIDARG;

    RenderTextures::PackedMipChain layout = {};
    std::uint64_t total = 0;
    for (unsigned level = 0; level < levels; ++level)
    {
        RenderTextures::MipLayout mip;
        if (!RenderTextures::TryMipLayout(requested, level, mip))
            return E_INVALIDARG;
        layout[level] = {mip, static_cast<std::uint32_t>(total)};
        total += std::uint64_t(mip.row_bytes) * mip.row_count;
        if (total > UINT32_MAX)
            return E_INVALIDARG;
    }

    std::unique_ptr<unsigned char[]> memory(new (std::nothrow) unsigned char[static_cast<std::size_t>(total)]());
    if (!memory)
        return E_OUTOFMEMORY;
    desc = requested;
    mips = layout;
    pixels = std::move(memory);
    state = State::Allocated;
    return S_OK;
}

unsigned StagedTexture2D::Map(unsigned char **data, unsigned *pitch, unsigned capacity)
{
    if (state != State::Allocated || !data || !pitch || capacity < desc.mip_levels)
        return 0;
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        data[level] = pixels.get() + mips[level].offset;
        pitch[level] = mips[level].layout.row_bytes;
    }
    state = State::Mapped;
    return desc.mip_levels;
}

bool StagedTexture2D::Unmap(unsigned char **data, unsigned *pitch, unsigned count)
{
    if (state != State::Mapped || !data || !pitch || count != desc.mip_levels)
        return false;
    for (unsigned level = 0; level < count; ++level)
    {
        if (data[level] != pixels.get() + mips[level].offset || pitch[level] != mips[level].layout.row_bytes)
            return false;
    }
    for (unsigned level = 0; level < count; ++level)
    {
        data[level] = nullptr;
        pitch[level] = 0;
    }
    state = State::Ready;
    return true;
}

static void ReleaseDX11TextureView(void *native)
{
    static_cast<ID3D11ShaderResourceView *>(native)->Release();
}

HRESULT StagedTexture2D::Publish(ID3D11Device &device, RenderTextures::ResidentTexture &output,
                                 RenderTextures::Texture2DDesc *publishedDesc)
{
    if (state != State::Ready)
        return E_UNEXPECTED;
    std::array<MipSource, D3D11_REQ_MIP_LEVELS> sources = {};
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        const auto &mip = mips[level];
        sources[level] = {pixels.get() + mip.offset, mip.layout.row_bytes,
                          mip.layout.row_bytes * mip.layout.row_count};
    }
    SampledTexture2D texture;
    const HRESULT result = texture.Create(device, desc, sources.data(), desc.mip_levels);
    if (SUCCEEDED(result))
    {
        output = RenderTextures::ResidentTexture(RenderTextures::TextureBackend::DX11, texture.view.Detach(),
                                                 ReleaseDX11TextureView);
        if (publishedDesc)
            *publishedDesc = desc;
        pixels.reset();
        state = State::Empty;
    }
    return result;
}

HRESULT CreatePackedDDSTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 const unsigned char *payload, std::uint32_t payloadBytes,
                                 Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    return UploadPackedDDS(device, desc, NativeTextureFormat(desc.format), payload, payloadBytes, output);
}

HRESULT CreateSRGBDDSTexture2D(ID3D11Device &device, const unsigned char *file, std::uint32_t fileBytes,
                               Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    constexpr std::uint32_t headerBytes = 148;
    // Offsets include the four-byte DDS magic. The DX10 extension begins at 128.
    if (!file || fileBytes < headerBytes || std::memcmp(file, "DDS ", 4) != 0 ||
        ReadDDSWord(file + 4) != 124 || ReadDDSWord(file + 76) != 32 || !(ReadDDSWord(file + 80) & 4) ||
        std::memcmp(file + 84, "DX10", 4) != 0 || ReadDDSWord(file + 24) > 1 || ReadDDSWord(file + 112) != 0 ||
        ReadDDSWord(file + 132) != D3D11_RESOURCE_DIMENSION_TEXTURE2D || ReadDDSWord(file + 136) != 0 ||
        ReadDDSWord(file + 140) != 1 || ReadDDSWord(file + 144) != 0)
        return E_INVALIDARG;

    const auto native = static_cast<DXGI_FORMAT>(ReadDDSWord(file + 128));
    WW3DFormat storage;
    switch (native)
    {
    case DXGI_FORMAT_BC1_UNORM_SRGB: storage = WW3D_FORMAT_DXT1; break;
    case DXGI_FORMAT_BC2_UNORM_SRGB: storage = WW3D_FORMAT_DXT3; break;
    case DXGI_FORMAT_BC3_UNORM_SRGB: storage = WW3D_FORMAT_DXT5; break;
    default: return E_INVALIDARG;
    }
    const auto levels = ReadDDSWord(file + 28);
    const RenderTextures::Texture2DDesc desc = {ReadDDSWord(file + 16), ReadDDSWord(file + 12),
                                               levels ? levels : 1, storage};
    return UploadPackedDDS(device, desc, native, file + headerBytes, fileBytes - headerBytes, output);
}

HRESULT CreateDefaultTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                               const MipSource *sources, std::size_t sourceCount,
                               Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    if (desc.format != WW3D_FORMAT_A8R8G8B8)
        return E_INVALIDARG;
    return CreateInitializedTexture(device, desc, DXGI_FORMAT_B8G8R8A8_UNORM, D3D11_USAGE_DEFAULT,
                                    sources, sourceCount, output);
}

HRESULT CreateBlankTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                             Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    RenderTextures::MipLayout base;
    RenderTextures::FormatLayout storage;
    if (!SupportedTexture(desc) || !RenderTextures::TryMipLayout(desc, 0, base) ||
        !RenderTextures::TryFormatLayout(desc.format, storage) || storage.block_width != 1 || storage.block_height != 1)
        return E_INVALIDARG;

    const std::uint32_t baseBytes = base.row_bytes * base.row_count;
    std::unique_ptr<unsigned char[]> zeros(new (std::nothrow) unsigned char[baseBytes]());
    if (!zeros)
        return E_OUTOFMEMORY;
    std::array<MipSource, D3D11_REQ_MIP_LEVELS> sources = {};
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        RenderTextures::MipLayout mip;
        if (!RenderTextures::TryMipLayout(desc, level, mip))
            return E_INVALIDARG;
        sources[level] = {zeros.get(), mip.row_bytes, baseBytes};
    }
    return CreateInitializedTexture(device, desc, NativeTextureFormat(desc.format), D3D11_USAGE_DEFAULT,
                                    sources.data(), desc.mip_levels, output);
}

bool UpdateTexture2DRegion(ID3D11DeviceContext &context, ID3D11Texture2D &texture, unsigned level,
                           const TextureRegion &region, const MipSource &source, WW3DFormat format)
{
    if (context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE)
        return false;

    D3D11_TEXTURE2D_DESC native = {};
    texture.GetDesc(&native);
    RenderTextures::FormatLayout storage;
    if (native.Usage != D3D11_USAGE_DEFAULT || native.ArraySize != 1 || native.SampleDesc.Count != 1 ||
        !RenderTextures::TryFormatLayout(format, storage) || storage.block_width != 1 || storage.block_height != 1 ||
        (native.Format != NativeTextureFormat(format) &&
         (format != WW3D_FORMAT_A8R8G8B8 || native.Format != DXGI_FORMAT_R8G8B8A8_UNORM)))
        return false;

    const RenderTextures::Texture2DDesc desc = {native.Width, native.Height, native.MipLevels, format};
    RenderTextures::MipLayout mip;
    if (!RenderTextures::TryMipLayout(desc, level, mip) || region.x >= mip.width || region.y >= mip.height ||
        region.width > mip.width - region.x || region.height > mip.height - region.y)
        return false;

    const RenderTextures::Texture2DDesc sourceDesc = {region.width, region.height, 1, desc.format};
    RenderTextures::MipLayout sourceLayout;
    if (!RenderTextures::TryMipLayout(sourceDesc, 0, sourceLayout) || !ValidSource(sourceLayout, source))
        return false;

    Microsoft::WRL::ComPtr<ID3D11Device> contextDevice, textureDevice;
    context.GetDevice(contextDevice.GetAddressOf());
    texture.GetDevice(textureDevice.GetAddressOf());
    if (contextDevice.Get() != textureDevice.Get() || FAILED(textureDevice->GetDeviceRemovedReason()))
        return false;

    const D3D11_BOX box = {region.x, region.y, 0, region.x + region.width, region.y + region.height, 1};
    context.UpdateSubresource(&texture, level, &box, source.data, source.rowPitch, 0);
    return true;
}

HRESULT DynamicTexture2D::Create(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc, const MipSource &source)
{
    RenderTextures::MipLayout mip;
    if (desc.format != WW3D_FORMAT_A8R8G8B8 || !SupportedTexture(desc) || desc.mip_levels != 1 ||
        !RenderTextures::TryMipLayout(desc, 0, mip) ||
        !ValidSource(mip, source))
        return E_INVALIDARG;

    const D3D11_SUBRESOURCE_DATA initialization = {source.data, source.rowPitch, 0};
    const HRESULT result = CreateNativeTexture(device, desc, DXGI_FORMAT_B8G8R8A8_UNORM,
                                               D3D11_USAGE_DYNAMIC, &initialization, texture);
    if (SUCCEEDED(result))
        layout = mip;
    return result;
}

HRESULT DynamicTexture2D::Replace(ID3D11DeviceContext &context, const MipSource &source)
{
    if (!texture || !ValidSource(layout, source))
        return E_INVALIDARG;

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    const HRESULT result = context.Map(texture.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
    if (FAILED(result))
        return result;

    std::uint32_t span;
    if (!mapped.pData || !RenderTextures::TryRowSpan(layout, mapped.RowPitch, UINT32_MAX, span))
    {
        context.Unmap(texture.Get(), 0);
        // A successful DISCARD can have invalidated the old texture contents.
        texture.Reset();
        layout = {};
        return E_FAIL;
    }

    const auto *input = static_cast<const unsigned char *>(source.data);
    auto *output = static_cast<unsigned char *>(mapped.pData);
    for (std::uint32_t row = 0; row < layout.row_count; ++row)
    {
        std::memcpy(output + std::size_t(row) * mapped.RowPitch,
                    input + std::size_t(row) * source.rowPitch, layout.row_bytes);
    }
    context.Unmap(texture.Get(), 0);
    return result;
}
}
