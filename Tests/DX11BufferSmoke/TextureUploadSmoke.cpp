// SPDX-License-Identifier: GPL-3.0-or-later

#include "TextureUploadSmoke.h"

#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
using Microsoft::WRL::ComPtr;
using DX11Textures::MipSource;
using DX11Textures::TextureRegion;
using RenderTextures::Texture2DDesc;

struct Image
{
    UINT width;
    UINT height;
    UINT pitch;
    std::vector<unsigned char> pixels;

    MipSource Source() const
    {
        return {pixels.data(), pitch, static_cast<std::uint32_t>(pixels.size())};
    }
};

Image MakeImage(UINT width, UINT height, UINT pitch, unsigned seed)
{
    // Deliberately omit trailing padding after the final row.
    Image image = {width, height, pitch, std::vector<unsigned char>((height - 1) * pitch + width * 4, 0xcc)};
    for (UINT y = 0; y < height; ++y)
    {
        for (UINT x = 0; x < width; ++x)
        {
            auto *pixel = image.pixels.data() + y * pitch + x * 4;
            pixel[0] = static_cast<unsigned char>(seed + x * 3 + y * 7);
            pixel[1] = static_cast<unsigned char>(seed + x * 11 + y * 13 + 19);
            pixel[2] = static_cast<unsigned char>(seed + x * 17 + y * 23 + 37);
            pixel[3] = static_cast<unsigned char>(seed + x * 29 + y * 31 + 61);
        }
    }
    return image;
}

bool Check(HRESULT result, const char *operation)
{
    if (SUCCEEDED(result))
        return true;
    std::fprintf(stderr, "%s failed: 0x%08lx\n", operation, static_cast<unsigned long>(result));
    return false;
}

bool QueueReadback(ID3D11Device &device, ID3D11DeviceContext &context, ID3D11Texture2D &texture,
                   ComPtr<ID3D11Texture2D> &staging)
{
    D3D11_TEXTURE2D_DESC native = {};
    texture.GetDesc(&native);
    native.Usage = D3D11_USAGE_STAGING;
    native.BindFlags = 0;
    native.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (!Check(device.CreateTexture2D(&native, nullptr, staging.GetAddressOf()), "Create staging texture"))
        return false;
    context.CopyResource(staging.Get(), &texture);
    return true;
}

template <std::size_t N>
bool VerifyReadback(ID3D11DeviceContext &context, ID3D11Texture2D &staging,
                    const std::array<Image, N> &images, const char *name)
{
    for (UINT level = 0; level < N; ++level)
    {
        const auto &image = images[level];
        const UINT bytes = image.width * 4;
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        if (!Check(context.Map(&staging, level, D3D11_MAP_READ, 0, &mapped), "Map texture mip"))
            return false;
        const auto *pixels = static_cast<const unsigned char *>(mapped.pData);
        bool matches = pixels && mapped.RowPitch >= bytes;
        for (UINT y = 0; y < image.height && matches; ++y)
            matches = std::memcmp(pixels + y * mapped.RowPitch, image.pixels.data() + y * image.pitch, bytes) == 0;
        context.Unmap(&staging, level);
        if (!matches)
        {
            std::fprintf(stderr, "%s: mip %u readback did not match\n", name, level);
            return false;
        }
        std::printf("%s mip %u: verified %u bytes (source pitch %u, readback pitch %u)\n",
                    name, level, bytes * image.height, image.pitch, mapped.RowPitch);
    }
    return true;
}

template <std::size_t N>
bool VerifyTexture(ID3D11Device &device, ID3D11DeviceContext &context, ID3D11Texture2D &texture,
                   const std::array<Image, N> &images, const char *name, D3D11_USAGE usage = D3D11_USAGE_IMMUTABLE)
{
    D3D11_TEXTURE2D_DESC native = {};
    texture.GetDesc(&native);
    const UINT cpuAccess = usage == D3D11_USAGE_DYNAMIC ? D3D11_CPU_ACCESS_WRITE : 0;
    if (native.Width != images[0].width || native.Height != images[0].height || native.MipLevels != N ||
        native.ArraySize != 1 || native.Format != DXGI_FORMAT_B8G8R8A8_UNORM ||
        native.SampleDesc.Count != 1 || native.SampleDesc.Quality != 0 || native.Usage != usage ||
        native.BindFlags != D3D11_BIND_SHADER_RESOURCE || native.CPUAccessFlags != cpuAccess || native.MiscFlags != 0)
    {
        std::fprintf(stderr, "%s: unexpected texture description\n", name);
        return false;
    }

    ComPtr<ID3D11ShaderResourceView> view;
    if (!Check(device.CreateShaderResourceView(&texture, nullptr, view.GetAddressOf()), "Create texture view"))
        return false;
    D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc = {};
    view->GetDesc(&viewDesc);
    if (viewDesc.Format != native.Format || viewDesc.ViewDimension != D3D11_SRV_DIMENSION_TEXTURE2D ||
        viewDesc.Texture2D.MostDetailedMip != 0 || viewDesc.Texture2D.MipLevels != native.MipLevels)
    {
        std::fprintf(stderr, "%s: unexpected texture view format or mip range\n", name);
        return false;
    }

    ComPtr<ID3D11Texture2D> staging;
    return QueueReadback(device, context, texture, staging) &&
           VerifyReadback(context, *staging.Get(), images, name);
}

bool VerifyDynamicTexture(ID3D11Device &device, ID3D11DeviceContext &context)
{
    const Texture2DDesc desc = {9, 5, 1, WW3D_FORMAT_A8R8G8B8};
    const std::array<Image, 1> initial = {MakeImage(9, 5, 48, 31)};
    const std::array<Image, 1> firstWrite = {MakeImage(9, 5, 56, 91)};
    const std::array<Image, 1> secondWrite = {MakeImage(9, 5, 44, 191)};
    DX11Textures::DynamicTexture2D texture;
    if (texture.Replace(context, initial[0].Source()) != E_INVALIDARG || texture.Get() != nullptr)
    {
        std::fputs("Update of an unallocated dynamic texture was accepted\n", stderr);
        return false;
    }
    if (!Check(texture.Create(device, desc, initial[0].Source()), "Create dynamic texture") ||
        !VerifyTexture(device, context, *texture.Get(), initial, "Dynamic initial texture", D3D11_USAGE_DYNAMIC))
        return false;

    const ComPtr<ID3D11Texture2D> original(texture.Get());
    auto multiMip = desc;
    multiMip.mip_levels = 2;
    auto invalidPitch = firstWrite[0].Source();
    invalidPitch.rowPitch = 32;
    auto shortSource = firstWrite[0].Source();
    --shortSource.byteCount;
    auto missingData = firstWrite[0].Source();
    missingData.data = nullptr;
    if (texture.Create(device, multiMip, initial[0].Source()) != E_INVALIDARG ||
        texture.Replace(context, invalidPitch) != E_INVALIDARG ||
        texture.Replace(context, shortSource) != E_INVALIDARG ||
        texture.Replace(context, missingData) != E_INVALIDARG ||
        texture.Get() != original.Get())
    {
        std::fputs("Invalid dynamic texture operation changed the resource\n", stderr);
        return false;
    }
    if (!VerifyTexture(device, context, *texture.Get(), initial, "Dynamic after rejected updates", D3D11_USAGE_DYNAMIC))
        return false;

    ComPtr<ID3D11Texture2D> firstCopy;
    ComPtr<ID3D11Texture2D> secondCopy;
    if (!Check(texture.Replace(context, firstWrite[0].Source()), "First dynamic texture update") ||
        !QueueReadback(device, context, *texture.Get(), firstCopy) ||
        !Check(texture.Replace(context, secondWrite[0].Source()), "Second dynamic texture update") ||
        !QueueReadback(device, context, *texture.Get(), secondCopy))
        return false;
    if (texture.Get() != original.Get())
    {
        std::fputs("Dynamic texture update replaced the native texture\n", stderr);
        return false;
    }
    if (!VerifyReadback(context, *firstCopy.Get(), firstWrite, "Dynamic first queued copy") ||
        !VerifyReadback(context, *secondCopy.Get(), secondWrite, "Dynamic second queued copy"))
        return false;
    std::puts("Dynamic texture updates, queued copies and invalid inputs verified");
    return true;
}

bool VerifyStagedTexture(ID3D11Device &device, ID3D11DeviceContext &context, const std::array<Image, 4> &images)
{
    DX11Textures::StagedTexture2D staging;
    RenderTextures::ResidentTexture texture;
    unsigned char *data[4] = {};
    unsigned pitch[4] = {};
    if (staging.Allocate(13, 9, WW3D_FORMAT_P8, 0) != E_INVALIDARG ||
        !Check(staging.Allocate(13, 9, WW3D_FORMAT_A8R8G8B8, 0), "Allocate CPU mips") ||
        staging.Map(data, pitch, 3) != 0 || data[0] || pitch[0] ||
        staging.Publish(device, texture) != E_UNEXPECTED)
        return false;
    if (staging.Map(data, pitch, 4) != 4 ||
        staging.Map(data, pitch, 4) != 0 ||
        staging.Publish(device, texture) != E_UNEXPECTED ||
        staging.Unmap(data, pitch, 3))
        return false;

    for (unsigned level = 0; level < images.size(); ++level)
    {
        const auto &image = images[level];
        if (!data[level] || pitch[level] != image.width * 4)
            return false;
        for (unsigned y = 0; y < image.height; ++y)
            std::memcpy(data[level] + y * pitch[level], image.pixels.data() + y * image.pitch, pitch[level]);
    }

    if (!staging.Unmap(data, pitch, 4))
        return false;
    for (unsigned level = 0; level < images.size(); ++level)
        if (data[level] || pitch[level])
            return false;
    if (!Check(staging.Publish(device, texture), "Publish staged mips"))
        return false;
    auto *view = static_cast<ID3D11ShaderResourceView *>(texture.Borrow(RenderTextures::TextureBackend::DX11));
    if (!view || texture.Borrow(RenderTextures::TextureBackend::DX8) ||
        staging.Publish(device, texture) != E_UNEXPECTED ||
        texture.Borrow(RenderTextures::TextureBackend::DX11) != view)
        return false;

    ComPtr<ID3D11Resource> resource;
    ComPtr<ID3D11Texture2D> nativeTexture;
    view->GetResource(resource.GetAddressOf());
    if (!resource || !Check(resource.As(&nativeTexture), "Get published texture") ||
        !VerifyTexture(device, context, *nativeTexture.Get(), images, "Published staged texture"))
        return false;
    std::puts("CPU mip staging and render-thread publication verified");
    return true;
}

void ApplyExpectedRegion(Image &target, const TextureRegion &region, const Image &source)
{
    for (UINT y = 0; y < source.height; ++y)
        std::memcpy(target.pixels.data() + (region.y + y) * target.pitch + region.x * 4,
                    source.pixels.data() + y * source.pitch, source.width * 4);
}

bool VerifyRegionUpdates(ID3D11Device &device, ID3D11DeviceContext &context, ID3D11Texture2D &immutable)
{
    const Texture2DDesc desc = {11, 9, 4, WW3D_FORMAT_A8R8G8B8};
    const std::array<Image, 4> initial = {
        MakeImage(11, 9, 56, 17), MakeImage(5, 4, 32, 49), MakeImage(2, 2, 16, 83), MakeImage(1, 1, 4, 107)
    };
    const std::array<MipSource, 4> sources = {initial[0].Source(), initial[1].Source(),
                                            initial[2].Source(), initial[3].Source()};
    ComPtr<ID3D11Texture2D> texture;
    if (!Check(DX11Textures::CreateDefaultTexture2D(device, desc, sources.data(), sources.size(), texture),
               "Create region-updatable texture"))
        return false;

    const TextureRegion topRegion = {2, 1, 3, 4};
    const TextureRegion lowerRegion = {3, 2, 2, 2};
    const Image topPatch = MakeImage(3, 4, 24, 143);
    const Image lowerPatch = MakeImage(2, 2, 16, 175);
    const auto topSource = topPatch.Source();
    auto invalidPitch = topSource;
    invalidPitch.rowPitch = 8;
    auto shortSource = topSource;
    --shortSource.byteCount;
    auto missingSource = topSource;
    missingSource.data = nullptr;
    ComPtr<ID3D11DeviceContext> deferred;
    if (!Check(device.CreateDeferredContext(0, deferred.GetAddressOf()), "Create deferred context for rejection check"))
        return false;

    using DX11Textures::UpdateTexture2DRegion;
    if (UpdateTexture2DRegion(*deferred.Get(), *texture.Get(), 0, topRegion, topSource) ||
        UpdateTexture2DRegion(context, immutable, 0, topRegion, topSource) ||
        UpdateTexture2DRegion(context, *texture.Get(), 4, topRegion, topSource) ||
        UpdateTexture2DRegion(context, *texture.Get(), 0, {2, 1, 0, 4}, topSource) ||
        UpdateTexture2DRegion(context, *texture.Get(), 0, {UINT32_MAX, 1, 3, 4}, topSource) ||
        UpdateTexture2DRegion(context, *texture.Get(), 0, {10, 1, 3, 4}, topSource) ||
        UpdateTexture2DRegion(context, *texture.Get(), 0, {2, 8, 3, 4}, topSource) ||
        UpdateTexture2DRegion(context, *texture.Get(), 0, topRegion, invalidPitch) ||
        UpdateTexture2DRegion(context, *texture.Get(), 0, topRegion, shortSource) ||
        UpdateTexture2DRegion(context, *texture.Get(), 0, topRegion, missingSource))
    {
        std::fputs("Invalid texture region update was accepted\n", stderr);
        return false;
    }
    if (!VerifyTexture(device, context, *texture.Get(), initial, "Texture after rejected regions", D3D11_USAGE_DEFAULT))
        return false;

    if (!UpdateTexture2DRegion(context, *texture.Get(), 0, topRegion, topSource) ||
        !UpdateTexture2DRegion(context, *texture.Get(), 1, lowerRegion, lowerPatch.Source()))
    {
        std::fputs("Valid texture region update was rejected\n", stderr);
        return false;
    }

    auto expected = initial;
    ApplyExpectedRegion(expected[0], topRegion, topPatch);
    ApplyExpectedRegion(expected[1], lowerRegion, lowerPatch);
    if (!VerifyTexture(device, context, *texture.Get(), expected, "Texture after region updates", D3D11_USAGE_DEFAULT))
        return false;
    DX11Textures::ReadableMipSurface surface;
    if (!Check(surface.Attach(*texture.Get(), 1), "Retain mip surface") ||
        surface.Attach(*texture.Get(), desc.mip_levels) != E_INVALIDARG)
        return false;
    texture.Reset();

    DX11Textures::SurfacePixels crop;
    if (!Check(surface.Read(context, {2, 1, 3, 3}, crop), "Read cropped mip") ||
        crop.width != 3 || crop.height != 3 || crop.rowPitch != 12 || crop.bytes.size() != 36)
        return false;
    for (UINT y = 0; y < crop.height; ++y)
        if (std::memcmp(crop.bytes.data() + y * crop.rowPitch,
                        expected[1].pixels.data() + (y + 1) * expected[1].pitch + 8, crop.rowPitch) != 0)
            return false;
    const auto original = crop.bytes;
    if (surface.Read(context, {2, 1, 4, 3}, crop) != E_INVALIDARG ||
        crop.width != 3 || crop.height != 3 || crop.rowPitch != 12 || crop.bytes != original)
        return false;
    std::puts("Checked surface crop and invalid readback preservation verified");
    std::puts("Texture region updates and unchanged surrounding pixels and mips verified");
    return true;
}
}

bool RunTextureUploadTests(ID3D11Device &device, ID3D11DeviceContext &context)
{
    const Texture2DDesc singleDesc = {7, 3, 1, WW3D_FORMAT_A8R8G8B8};
    const std::array<Image, 1> single = {MakeImage(7, 3, 40, 5)};
    const auto singleSource = single[0].Source();
    ComPtr<ID3D11Texture2D> texture;
    if (!Check(DX11Textures::CreateImmutableTexture2D(device, singleDesc, &singleSource, 1, texture),
               "Upload single-mip texture") || !VerifyTexture(device, context, *texture.Get(), single, "Single texture"))
        return false;

    const Texture2DDesc chainDesc = {13, 9, 4, WW3D_FORMAT_A8R8G8B8};
    const std::array<Image, 4> chain = {
        MakeImage(13, 9, 68, 13), MakeImage(6, 4, 36, 53), MakeImage(3, 2, 20, 101), MakeImage(1, 1, 8, 151)
    };
    const std::array<MipSource, 4> chainSources = {chain[0].Source(), chain[1].Source(), chain[2].Source(), chain[3].Source()};
    const ComPtr<ID3D11Texture2D> original = texture;
    const auto rejects = [&](const char *name, const Texture2DDesc &desc, const MipSource *sources, std::size_t count)
    {
        if (DX11Textures::CreateImmutableTexture2D(device, desc, sources, count, texture) == E_INVALIDARG &&
            texture.Get() == original.Get())
            return true;
        std::fprintf(stderr, "%s: expected rejection while retaining the texture\n", name);
        return false;
    };

    auto empty = chainDesc;
    empty.mip_levels = 0;
    auto excessive = chainDesc;
    excessive.mip_levels = 5;
    const std::array<MipSource, 5> extraMip = {
        chainSources[0], chainSources[1], chainSources[2], chainSources[3], chainSources[3]
    };
    auto unsupported = singleDesc;
    unsupported.format = WW3D_FORMAT_P8;
    auto zeroWidth = singleDesc;
    zeroWidth.width = 0;
    auto invalidPitch = chainSources;
    invalidPitch[2].rowPitch = 8;
    auto missingMip = chainSources;
    missingMip[3].data = nullptr;
    auto shortMip = chainSources;
    --shortMip[3].byteCount;
    if (!rejects("No source array", chainDesc, nullptr, chainSources.size()) ||
        !rejects("Missing mip", chainDesc, chainSources.data(), chainSources.size() - 1) ||
        !rejects("Zero mip count", empty, chainSources.data(), 0) ||
        !rejects("Mip count beyond full chain", excessive, extraMip.data(), extraMip.size()) ||
        !rejects("Unsupported format", unsupported, &singleSource, 1) ||
        !rejects("Zero width", zeroWidth, &singleSource, 1) ||
        !rejects("Short row pitch", chainDesc, invalidPitch.data(), invalidPitch.size()) ||
        !rejects("Null source bytes", chainDesc, missingMip.data(), missingMip.size()) ||
        !rejects("Missing final byte", chainDesc, shortMip.data(), shortMip.size()))
        return false;
    std::puts("Invalid texture uploads rejected and existing texture preserved");

    return Check(DX11Textures::CreateImmutableTexture2D(device, chainDesc, chainSources.data(), chainSources.size(),
                                                       texture), "Upload NPOT mip chain") &&
           VerifyTexture(device, context, *texture.Get(), chain, "Mip chain") &&
           VerifyStagedTexture(device, context, chain) &&
           VerifyDynamicTexture(device, context) && VerifyRegionUpdates(device, context, *texture.Get());
}
