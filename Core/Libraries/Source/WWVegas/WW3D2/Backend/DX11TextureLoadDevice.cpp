// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11TextureLoadDevice.h"
#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/Backend/DX11TextureFormat.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/missingtexture.h"
#include "WW3D2/Backend/DX11TextureSubresources.h"

#include <algorithm>
#include <new>

namespace DX11Textures
{
using RenderTextures::TextureBackend;

static StagedTexture2D *BorrowStaging(RenderTexture2DHandle handle)
{
    return static_cast<StagedTexture2D *>(handle.Borrow(TextureBackend::DX11));
}

static void ReleaseTextureView(void *native)
{
    static_cast<ID3D11ShaderResourceView *>(native)->Release();
}

static bool SupportsFormat(void *context, WW3DFormat format)
{
    auto *device = static_cast<ID3D11Device *>(context);
    const auto native = NativeTextureFormat(format);
    const UINT required = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_SHADER_SAMPLE;
    UINT support = 0;
    return device && native != DXGI_FORMAT_UNKNOWN && SUCCEEDED(device->CheckFormatSupport(native, &support)) &&
           (support & required) == required;
}

bool LoadDevice::Is_Render_Thread() const
{
    return device.IsRenderThread();
}

bool LoadDevice::Supports_Format(WW3DFormat format) const
{
    return SupportsFormat(device.NativeDevice(), format);
}

bool LoadDevice::Supports_Block_Compression() const
{
    return Supports_Format(WW3D_FORMAT_DXT1) || Supports_Format(WW3D_FORMAT_DXT2);
}

bool LoadDevice::Try_Describe_Mip(const TextureClass &texture, unsigned mip, RenderTextures::MipLayout &layout) const
{
    if (!Is_Render_Thread())
        return false;
    auto *view = static_cast<ID3D11ShaderResourceView *>(texture.Borrow_Resident_Texture(TextureBackend::DX11));
    if (!view)
        return false;
    Microsoft::WRL::ComPtr<ID3D11Device> owner;
    view->GetDevice(owner.GetAddressOf());
    if (owner.Get() != device.NativeDevice())
        return false;

    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture2D;
    if (FAILED(resource.As(&texture2D)))
        return false;
    D3D11_TEXTURE2D_DESC native = {};
    texture2D->GetDesc(&native);
    const auto format = texture.Get_Texture_Format();
    return native.Format == NativeTextureFormat(format) &&
        RenderTextures::TryMipLayout({native.Width, native.Height, native.MipLevels, format}, mip, layout);
}

Renderer::TextureLimits LoadDevice::Get_Limits() const
{
    return {D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION, D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION,
            D3D11_REQ_TEXTURE3D_U_V_OR_W_DIMENSION, 0};
}

WW3DFormat LoadDevice::Choose_Format(WW3DFormat format, bool allow_compression) const
{
    if (!device.NativeDevice())
        return WW3D_FORMAT_UNKNOWN;
    const TextureFormatSupport support = {Supports_Block_Compression(), 32, device.NativeDevice(), SupportsFormat};
    return Get_Valid_Texture_Format(format, allow_compression, support);
}

RenderTexture2DHandle LoadDevice::Create(unsigned width, unsigned height, WW3DFormat format, unsigned levels) const
{
    if (!Is_Render_Thread() || !Supports_Format(format))
        return {};
    std::unique_ptr<StagedTexture2D> staging(new (std::nothrow) StagedTexture2D);
    if (!staging || FAILED(staging->Allocate(width, height, format, levels)))
        return {};
    return {staging.release(), TextureBackend::DX11};
}

unsigned LoadDevice::Map(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch, unsigned capacity) const
{
    auto *staging = BorrowStaging(texture);
    return staging && Is_Render_Thread() ? staging->Map(data, pitch, capacity) : 0;
}

bool LoadDevice::Unmap(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch, unsigned count) const
{
    auto *staging = BorrowStaging(texture);
    return staging && Is_Render_Thread() && staging->Unmap(data, pitch, count);
}

bool LoadDevice::Publish(TextureBaseClass &target, RenderTexture2DHandle &texture, bool initialize) const
{
    auto *staging = BorrowStaging(texture);
    auto *regular = target.As_TextureClass();
    if (!staging || !regular || !initialize || !Is_Render_Thread() ||
        FAILED(PublishW3DTexture2D(*device.NativeDevice(), *staging, *regular)))
        return false;
    Release(texture);
    return true;
}

void LoadDevice::Release(RenderTexture2DHandle &texture) const
{
    if (auto *staging = BorrowStaging(texture))
    {
        delete staging;
        texture = {};
    }
}

HRESULT LoadDevice::Create_Missing_Texture() const
{
    StagedTexture2D staging;
    HRESULT result = staging.Allocate(MissingTexture::Width, MissingTexture::Height, WW3D_FORMAT_A8R8G8B8, 0);
    if (FAILED(result))
        return result;
    unsigned char *data[D3D11_REQ_MIP_LEVELS] = {};
    unsigned pitches[D3D11_REQ_MIP_LEVELS] = {};
    const unsigned levels = staging.Map(data, pitches, D3D11_REQ_MIP_LEVELS);
    if (!levels)
        return E_FAIL;
    for (unsigned level = 0; level < levels; ++level)
    {
        const unsigned width = std::max(MissingTexture::Width >> level, 1u);
        const unsigned height = std::max(MissingTexture::Height >> level, 1u);
        for (unsigned row = 0; row < height; ++row)
            std::fill_n(reinterpret_cast<unsigned *>(data[level] + row * pitches[level]), width, MissingTexture::Color);
    }
    if (!staging.Unmap(data, pitches, levels))
        return E_FAIL;
    return staging.Publish(*device.NativeDevice(), device.missingTexture, &device.missingDesc);
}

bool LoadDevice::Publish_Spatial(TextureBaseClass &target, const RenderTextures::SpatialTextureData &data) const
{
    const auto expected = data.cube ? TextureBaseClass::TEX_CUBEMAP : TextureBaseClass::TEX_VOLUME;
    auto *texture = target.As_TextureClass();
    if (!Is_Render_Thread() || !texture || target.Get_Asset_Type() != expected || FAILED(device.DeviceStatus()))
        return false;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
    if (FAILED(CreateSpatialTexture(*device.NativeDevice(), data, view)))
        return false;
    texture->Adopt_Loaded_Spatial(RenderTextures::ResidentTexture(TextureBackend::DX11, view.Detach(), ReleaseTextureView), data);
    return true;
}

bool LoadDevice::Is_Missing(const TextureBaseClass &target) const
{
    const auto *view = target.Borrow_Resident_Texture(TextureBackend::DX11);
    if (!view)
        return false;
    if (target.Get_Asset_Type() == TextureBaseClass::TEX_REGULAR)
        return view == device.missingTexture.Borrow(TextureBackend::DX11);
    const auto &missing = device.missingSpatial[target.Get_Asset_Type() == TextureBaseClass::TEX_CUBEMAP ? 0 : 1];
    return view == missing.Borrow(TextureBackend::DX11);
}

void LoadDevice::Apply_Missing(TextureBaseClass &target) const
{
    auto *regular = target.As_TextureClass();
    if (!Is_Render_Thread() || !regular || FAILED(device.DeviceStatus()))
        return;
    if (target.Get_Asset_Type() != TextureBaseClass::TEX_REGULAR)
    {
        const bool cube = target.Get_Asset_Type() == TextureBaseClass::TEX_CUBEMAP;
        auto &missing = device.missingSpatial[cube ? 0 : 1];
        RenderTextures::SpatialTextureData data{cube, 1, 1, 1, 1, {}};
        if (!missing)
        {
            for (unsigned face = 0; face < (cube ? 6u : 1u); ++face)
                data.pixels.insert(data.pixels.end(), {255, 0, 255, 255});
            Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
            if (FAILED(CreateSpatialTexture(*device.NativeDevice(), data, view)))
                return;
            missing = RenderTextures::ResidentTexture(TextureBackend::DX11, view.Detach(), ReleaseTextureView);
        }
        auto *view = static_cast<ID3D11ShaderResourceView *>(missing.Borrow(TextureBackend::DX11));
        view->AddRef();
        regular->Adopt_Loaded_Spatial(RenderTextures::ResidentTexture(TextureBackend::DX11, view, ReleaseTextureView), data);
        return;
    }
    if (!device.missingTexture && FAILED(Create_Missing_Texture()))
        return;

    auto *view = static_cast<ID3D11ShaderResourceView *>(device.missingTexture.Borrow(TextureBackend::DX11));
    view->AddRef();
    regular->Adopt_Loaded_2D(RenderTextures::ResidentTexture(TextureBackend::DX11, view, ReleaseTextureView), device.missingDesc);
}
}
