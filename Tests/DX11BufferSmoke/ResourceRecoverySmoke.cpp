// SPDX-License-Identifier: GPL-3.0-or-later
#include "ResourceRecoverySmoke.h"

#include "WW3D2/Backend/DX11ImmutableBuffer.h"
#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <utility>

namespace
{
using Microsoft::WRL::ComPtr;

constexpr std::array<std::uint16_t, 3> IndexData = {0, 257, 2};
constexpr std::array<unsigned char, 16> TextureData = {1, 23, 47, 123, 2, 41, 91, 201, 4, 17, 97, 117, 5, 89, 79, 127};
constexpr RenderTargets::ColorDesc ColorDesc = {4, 4, WW3D_FORMAT_A8R8G8B8, 1};
constexpr RenderTargets::DepthDesc DepthDesc = {4, 4, WW3D_ZFORMAT_D24S8, 1};
constexpr RenderTargets::Viewport FullViewport = {0, 0, 4, 4, 0.0f, 1.0f};

struct Resources
{
    ComPtr<ID3D11Buffer> indices;
    ComPtr<ID3D11Texture2D> texture;
    DX11Targets::TargetSet targets;
};

HRESULT BuildResources(ID3D11Device &device, const RenderTargets::Viewport &viewport, Resources &output)
{
    using namespace RenderBuffers;
    const BufferDesc index = {Role::Index, Storage::Gpu, Update::Immutable, Recreation::RetainSource,
                              3, sizeof(std::uint16_t), IndexFormat::UInt16, {}};
    const RenderTextures::Texture2DDesc texture = {2, 2, 1, WW3D_FORMAT_A8R8G8B8};
    const DX11Textures::MipSource source = {TextureData.data(), 8, TextureData.size()};
    Resources next;
    HRESULT result = DX11Buffers::CreateImmutableBuffer(device, index, IndexData.data(), sizeof(IndexData), next.indices);
    if (FAILED(result))
        return result;
    result = DX11Textures::CreateImmutableTexture2D(device, texture, &source, 1, next.texture);
    if (FAILED(result))
        return result;
    result = DX11Targets::Create(device, ColorDesc, DepthDesc, viewport, next.targets);
    if (SUCCEEDED(result))
        output = std::move(next);
    return result;
}

bool Check(HRESULT result, const char *operation)
{
    if (SUCCEEDED(result))
        return true;
    std::fprintf(stderr, "%s failed: 0x%08lx\n", operation, static_cast<unsigned long>(result));
    return false;
}

bool VerifyResources(ID3D11Device &device, ID3D11DeviceContext &context, const Resources &resources)
{
    ComPtr<ID3D11Device> indexOwner;
    ComPtr<ID3D11Device> depthOwner;
    resources.indices->GetDevice(indexOwner.GetAddressOf());
    resources.targets.depth->GetDevice(depthOwner.GetAddressOf());
    if (indexOwner.Get() != &device || depthOwner.Get() != &device)
        return false;

    D3D11_BUFFER_DESC stagingDesc = {};
    stagingDesc.ByteWidth = sizeof(IndexData);
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Buffer> staging;
    if (!Check(device.CreateBuffer(&stagingDesc, nullptr, staging.GetAddressOf()), "Create recovery readback buffer"))
        return false;
    context.CopyResource(staging.Get(), resources.indices.Get());
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (!Check(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped), "Read recreated index buffer"))
        return false;
    const bool matches = mapped.pData && std::memcmp(mapped.pData, IndexData.data(), sizeof(IndexData)) == 0;
    context.Unmap(staging.Get(), 0);
    if (!matches)
        return false;

    DX11Textures::SurfacePixels pixels;
    if (!Check(DX11Textures::ReadSurfaceRegion(context, *resources.texture.Get(), 0, {0, 0, 2, 2}, pixels),
               "Read recreated texture") || pixels.bytes.size() != TextureData.size() ||
        std::memcmp(pixels.bytes.data(), TextureData.data(), TextureData.size()) != 0)
        return false;

    const float color[] = {1, 0, 0, 1};
    const unsigned char expected[] = {0, 0, 255, 255};
    context.ClearRenderTargetView(resources.targets.rtv.Get(), color);
    context.ClearDepthStencilView(resources.targets.dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0);
    return Check(DX11Textures::ReadSurfaceRegion(context, *resources.targets.color.Get(), 0, {1, 1, 1, 1}, pixels),
                 "Read recreated render target") && pixels.bytes.size() == sizeof(expected) &&
           std::memcmp(pixels.bytes.data(), expected, sizeof(expected)) == 0;
}
}

bool RunResourceRecoveryTests(ID3D11Device &device, ID3D11DeviceContext &context, bool warp)
{
    Resources active;
    if (!Check(BuildResources(device, FullViewport, active), "Build initial resources") ||
        !VerifyResources(device, context, active))
        return false;

    // Exercise replacement with a real second device, without causing a GPU reset.
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    ComPtr<ID3D11Device> replacement;
    ComPtr<ID3D11DeviceContext> replacementContext;
    if (!Check(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
                                nullptr, 0, &level, 1, D3D11_SDK_VERSION,
                                replacement.GetAddressOf(), nullptr, replacementContext.GetAddressOf()),
               "Create replacement device") || replacement.Get() == &device)
        return false;

    const auto *oldBuffer = active.indices.Get();
    const auto *oldTexture = active.texture.Get();
    const auto *oldView = active.targets.rtv.Get();
    const RenderTargets::Viewport invalidViewport = {1, 0, 4, 4, 0.0f, 1.0f};
    DX11Textures::SurfacePixels pixels;
    if (DX11Textures::ReadSurfaceRegion(*replacementContext.Get(), *active.texture.Get(), 0, {0, 0, 2, 2}, pixels) !=
            E_INVALIDARG ||
        BuildResources(*replacement.Get(), invalidViewport, active) != E_INVALIDARG ||
        active.indices.Get() != oldBuffer || active.texture.Get() != oldTexture || active.targets.rtv.Get() != oldView ||
        !VerifyResources(device, context, active))
    {
        std::fputs("Failed recreation changed the live resources or accepted a stale texture\n", stderr);
        return false;
    }
    if (!Check(BuildResources(*replacement.Get(), FullViewport, active), "Recreate resources on replacement device") ||
        !VerifyResources(*replacement.Get(), *replacementContext.Get(), active))
        return false;

    std::puts("Resource recreation, rollback and replacement device readback verified");
    return true;
}
