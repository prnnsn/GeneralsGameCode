// SPDX-License-Identifier: GPL-3.0-or-later
#include "DX11StartupCheck.h"
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Backend/DX11Render2D.h"
#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/Backend/DX11TextureFormat.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/ddsfile.h"
#include "WW3D2/render2d.h"
#include "WW3D2/texture.h"

#include <cstdio>
#include <cstring>

using Microsoft::WRL::ComPtr;

static int StartupFailure(const char *operation, HRESULT result)
{
    std::fprintf(stderr, "DX11 startup check: %s failed (0x%08lx)\n",
                 operation, static_cast<unsigned long>(result));
    return 1;
}

static HRESULT VerifyTexturedPixels(ID3D11Device &device, ID3D11DeviceContext &context)
{
    ComPtr<ID3D11RenderTargetView> target;
    context.OMGetRenderTargets(1, target.GetAddressOf(), nullptr);
    if (!target)
        return E_UNEXPECTED;

    ComPtr<ID3D11Resource> resource;
    target->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> backBuffer;
    HRESULT result = resource.As(&backBuffer);
    if (FAILED(result))
        return result;

    D3D11_TEXTURE2D_DESC desc = {};
    backBuffer->GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM || desc.Width < 4)
        return E_UNEXPECTED;

    const UINT sampleX[] = {desc.Width / 4, desc.Width - 1 - desc.Width / 4};
    const UINT sampleY = desc.Height / 2;
    desc.Width = desc.Height = 1;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = desc.MiscFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readback;
    result = device.CreateTexture2D(&desc, nullptr, readback.GetAddressOf());
    if (FAILED(result))
        return result;

    context.OMSetRenderTargets(0, nullptr, nullptr);
    constexpr unsigned char expected[][4] = {{241, 53, 17, 255}, {16, 197, 83, 255}};
    for (unsigned i = 0; i < 2; ++i)
    {
        const D3D11_BOX region = {sampleX[i], sampleY, 0, sampleX[i] + 1, sampleY + 1, 1};
        context.CopySubresourceRegion(readback.Get(), 0, 0, 0, 0, backBuffer.Get(), 0, &region);
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        result = context.Map(readback.Get(), 0, D3D11_MAP_READ, 0, &mapped);
        if (FAILED(result))
            return result;
        const bool matches = std::memcmp(mapped.pData, expected[i], sizeof(expected[i])) == 0;
        context.Unmap(readback.Get(), 0);
        if (!matches)
            return E_FAIL;
    }
    return S_OK;
}

static HRESULT DrawW3DTexture(ID3D11Device &device, ID3D11DeviceContext &context, const TextureClass &texture)
{
    using namespace DX11FixedFunction;
    ClipSpace2DProgram vertexProgram;
    TextureStageProgram pixelProgram;
    ComPtr<ID3DBlob> diagnostics;
    HRESULT result = vertexProgram.Create(device, diagnostics);
    if (SUCCEEDED(result))
        result = pixelProgram.Create(device, diagnostics);
    if (FAILED(result))
    {
        if (diagnostics)
            std::fwrite(diagnostics->GetBufferPointer(), 1, diagnostics->GetBufferSize(), stderr);
        return result;
    }

    DX11States::Cache states(device);
    ComPtr<ID3D11RasterizerState> rasterizer;
    ComPtr<ID3D11SamplerState> point;
    result = states.Get(Renderer::Cull::None, rasterizer);
    if (SUCCEEDED(result))
        result = states.Get(DX11States::Sampler{}, point);
    if (SUCCEEDED(result))
        result = vertexProgram.Bind(context);
    if (SUCCEEDED(result))
        result = pixelProgram.Bind(context, {PrimaryColor::Scale, DetailColor::Keep, DetailAlpha::Keep,
                                             AlphaTest::Disabled});
    if (SUCCEEDED(result))
        result = DX11Textures::BindW3DTexture2D(context, 0, texture);
    if (FAILED(result))
        return result;

    auto *sampler = point.Get();
    context.RSSetState(rasterizer.Get());
    context.PSSetSamplers(0, 1, &sampler);

    const RectClass range(0.0f, 0.0f, 2.0f, 1.0f);
    Render2DClass left, right;
    left.Set_Coordinate_Range(range);
    right.Set_Coordinate_Range(range);
    left.Set_Z_Value(0.5f);
    right.Set_Z_Value(0.5f);
    left.Add_Quad(RectClass(0.0f, 0.0f, 1.0f, 1.0f), RectClass(0.0f, 0.0f, 0.5f, 1.0f));
    right.Add_Quad(RectClass(1.0f, 0.0f, 2.0f, 1.0f), RectClass(0.5f, 0.0f, 1.0f, 1.0f), 0xff80ffffu);
    Render2DTriangles leftBatch, rightBatch;
    if (!left.Get_Triangle_Batch(leftBatch) || !right.Get_Triangle_Batch(rightBatch))
        return E_FAIL;

    DX11Draw::Render2DStream stream(device);
    auto warmup = leftBatch;
    warmup.z = 0.75f;
    // Exceed the initial stream space and give the final draws different offsets.
    for (unsigned i = 0; i < 16; ++i)
    {
        result = stream.Submit(context, warmup);
        if (FAILED(result))
            return result;
    }
    const unsigned short invalidIndices[] = {0, 1, 4};
    auto rejected = leftBatch;
    rejected.indices = invalidIndices;
    rejected.index_count = 3;
    if (stream.Submit(context, rejected) != E_INVALIDARG)
        return E_FAIL;

    result = stream.Submit(context, leftBatch);
    if (SUCCEEDED(result))
        result = stream.Submit(context, rightBatch);
    if (FAILED(result))
        return result;
    return VerifyTexturedPixels(device, context);
}

static HRESULT CheckW3DTexture(ID3D11Device &device, ID3D11DeviceContext &context)
{
    TextureClass texture(1, 1, MIP_LEVELS_1);
    DX11Textures::StagedTexture2D staged;
    constexpr unsigned char texels[] = {17, 53, 241, 255, 83, 197, 31, 255};
    HRESULT result = staged.Allocate(2, 1, WW3D_FORMAT_A8R8G8B8, 1);
    if (FAILED(result))
        return result;
    unsigned char *data = nullptr;
    unsigned pitch = 0;
    if (staged.Map(&data, &pitch, 1) != 1 || pitch < sizeof(texels))
        return E_FAIL;
    std::memcpy(data, texels, sizeof(texels));
    if (!staged.Unmap(&data, &pitch, 1))
        return E_FAIL;

    result = DX11Textures::PublishW3DTexture2D(device, staged, texture);
    if (FAILED(result))
        return result;
    if (DX11Textures::PublishW3DTexture2D(device, staged, texture) != E_UNEXPECTED ||
        texture.Peek_D3D_Base_Texture() || !texture.Is_Initialized() || texture.Get_Width() != 2 ||
        texture.Get_Height() != 1 || texture.Get_Texture_Format() != WW3D_FORMAT_A8R8G8B8)
        return E_FAIL;

    result = DrawW3DTexture(device, context, texture);
    ID3D11ShaderResourceView *empty = nullptr;
    context.PSSetShaderResources(0, 1, &empty);
    texture.Invalidate();
    if (texture.Is_Initialized() || DX11Textures::BindW3DTexture2D(context, 0, texture) != E_INVALIDARG)
        return E_FAIL;
    return result;
}

static HRESULT VerifyPackedMips(ID3D11Device &device, ID3D11DeviceContext &context,
                                const TextureClass &texture, const RenderTextures::PackedDDSData &packed,
                                const RenderTextures::Texture2DDesc &desc)
{
    auto *view = static_cast<ID3D11ShaderResourceView *>(
        texture.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
    if (!view)
        return E_UNEXPECTED;

    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> texture2D;
    HRESULT result = resource.As(&texture2D);
    if (FAILED(result))
        return result;

    D3D11_TEXTURE2D_DESC native = {};
    texture2D->GetDesc(&native);
    if (native.Width != desc.width || native.Height != desc.height || native.MipLevels != desc.mip_levels ||
        native.Format != DX11Textures::NativeTextureFormat(desc.format))
        return E_FAIL;

    native.Usage = D3D11_USAGE_STAGING;
    native.BindFlags = native.MiscFlags = 0;
    native.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readback;
    result = device.CreateTexture2D(&native, nullptr, readback.GetAddressOf());
    if (FAILED(result))
        return result;

    context.CopyResource(readback.Get(), texture2D.Get());
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        result = context.Map(readback.Get(), level, D3D11_MAP_READ, 0, &mapped);
        if (FAILED(result))
            return result;

        const auto &mip = packed.mips[level];
        const auto *actual = static_cast<const unsigned char *>(mapped.pData);
        const auto *expected = packed.bytes.get() + mip.offset;
        bool matches = mapped.RowPitch >= mip.layout.row_bytes;
        for (unsigned row = 0; matches && row < mip.layout.row_count; ++row)
            matches = std::memcmp(actual + row * mapped.RowPitch, expected + row * mip.layout.row_bytes,
                                  mip.layout.row_bytes) == 0;
        context.Unmap(readback.Get(), level);
        if (!matches)
            return E_FAIL;
    }
    return S_OK;
}

static HRESULT CheckStockDDS(ID3D11Device &device, ID3D11DeviceContext &context, const char *path)
{
    const DDSFileClass file(path, 0);
    if (!file.Is_Available())
        return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

    const RenderTextures::Texture2DDesc desc = {
        file.Get_Width(0), file.Get_Height(0), file.Get_Mip_Level_Count(), file.Get_Format()
    };
    RenderTextures::PackedDDSData packed;
    if (file.Try_Read_Packed_2D(desc.format, desc.width, desc.height, desc.mip_levels, packed) !=
        DDSFileClass::PackedLoadResult::Loaded)
        return E_INVALIDARG;

    DX11Textures::StagedTexture2D staged;
    HRESULT result = staged.Allocate(desc.width, desc.height, desc.format, desc.mip_levels);
    if (FAILED(result))
        return result;

    unsigned char *data[D3D11_REQ_MIP_LEVELS] = {};
    unsigned pitches[D3D11_REQ_MIP_LEVELS] = {};
    if (staged.Map(data, pitches, D3D11_REQ_MIP_LEVELS) != desc.mip_levels || !packed.CanCopyTo(data, pitches))
        return E_FAIL;
    packed.CopyTo(data, pitches);
    if (!staged.Unmap(data, pitches, desc.mip_levels))
        return E_FAIL;

    TextureClass texture(1, 1, MIP_LEVELS_ALL);
    result = DX11Textures::PublishW3DTexture2D(device, staged, texture);
    if (SUCCEEDED(result))
        result = VerifyPackedMips(device, context, texture, packed, desc);
    if (SUCCEEDED(result))
        std::printf("Stock W3D DDS %s (%ux%u, %u mips) matched GPU readback byte for byte\n",
                    path, desc.width, desc.height, desc.mip_levels);
    return result;
}

int RunDX11StartupCheck(HWND window, bool warp, bool injectFailure, const char *legacyDDS)
{
    RECT client = {};
    if (!GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0)
        return StartupFailure("get window size", E_FAIL);

    const auto width = static_cast<UINT>(client.right);
    const auto height = static_cast<UINT>(client.bottom);
    const char *driver = warp ? "WARP" : "hardware";
    std::printf("Zero Hour DX11 startup check (%s, %ux%u)\n", driver, width, height);

    DX11Backend::Device device;
    const auto initialized = device.Initialize(window, width, height, warp);
    if (FAILED(initialized.code))
        return StartupFailure(initialized.failedOperation, initialized.code);

    HRESULT result = device.BeginFrame();
    if (FAILED(result))
        return StartupFailure("begin frame", result);

    const float clearColor[] = {0.08f, 0.20f, 0.32f, 1.0f};
    result = device.Clear(clearColor, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    if (FAILED(result))
        return StartupFailure("clear targets", result);

    result = CheckW3DTexture(*device.NativeDevice(), *device.ImmediateContext());
    if (FAILED(result))
        return StartupFailure("publish, bind and verify a W3D 2D texture", result);
    std::puts("W3D texture publication, rejected replacement, two back-buffer pixels and invalidation passed");
    std::puts("W3D Render2D batches, streaming offsets, discard, rejected indices and vertex color passed");

    if (legacyDDS)
    {
        result = CheckStockDDS(*device.NativeDevice(), *device.ImmediateContext(), legacyDDS);
        if (FAILED(result))
            return StartupFailure("read, publish and verify stock W3D DDS", result);
    }

    result = injectFailure ? E_ABORT : device.Present(0);
    if (result != S_OK)
        return StartupFailure(injectFailure ? "injected failure before Present" : "Present", result);

    std::printf("DX11 startup check passed (feature level 0x%x, Present S_OK)\n",
                static_cast<unsigned int>(device.FeatureLevel()));
    return 0;
}
