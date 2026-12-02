// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/texture.h"

#include <algorithm>
#include <bit>
#include <utility>

using DX11Backend::RendererDevice;
using DX11Backend::ReportRendererResult;
using Microsoft::WRL::ComPtr;

static void ReleaseSampledTarget(void *view)
{
    static_cast<ID3D11ShaderResourceView *>(view)->Release();
}

TextureClass *Renderer::Create_Render_Target_Texture(int width, int height, WW3DFormat format)
{
    if (width <= 0 || height <= 0)
    {
        ReportRendererResult(E_INVALIDARG, "validate DX11 target dimensions");
        return nullptr;
    }
    if (format == WW3D_FORMAT_UNKNOWN)
        format = Get_Back_Buffer_Format();

    auto *texture = new TextureClass(width, height, format, MIP_LEVELS_1, TextureClass::POOL_DEFAULT, true, false);
    if (!texture->Has_Resident_Texture())
    {
        texture->Release_Ref();
        return nullptr;
    }
    return texture;
}

bool Renderer::Copy_Current_Color_To_Texture(TextureClass *&texture)
{
    auto &device = RendererDevice();
    const auto &active = device.ActiveTargets();
    if (!device.IsRenderThread() || !active.color || !device.ImmediateContext() ||
        FAILED(device.DeviceStatus()))
        return false;

    D3D11_TEXTURE2D_DESC source{};
    active.color->GetDesc(&source);
    ComPtr<ID3D11Texture2D> copy;
    D3D11_TEXTURE2D_DESC saved{};
    if (texture && SUCCEEDED(DX11Textures::GetW3DTexture2D(*texture, copy)))
        copy->GetDesc(&saved);
    if (!copy || saved.Width != source.Width || saved.Height != source.Height || saved.Format != source.Format)
    {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = source.Width;
        desc.Height = source.Height;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = source.Format;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        ComPtr<ID3D11Texture2D> next;
        HRESULT result = device.NativeDevice()->CreateTexture2D(&desc, nullptr, next.GetAddressOf());
        ComPtr<ID3D11ShaderResourceView> sampled;
        if (SUCCEEDED(result))
            result = device.NativeDevice()->CreateShaderResourceView(next.Get(), nullptr, sampled.GetAddressOf());
        if (!ReportRendererResult(result, "allocate DX11 sampled color copy"))
            return false;

        auto *replacement = new TextureClass(desc.Width, desc.Height, MIP_LEVELS_1, TextureClass::POOL_DEFAULT);
        RenderTextures::ResidentTexture resident(RenderTextures::TextureBackend::DX11, sampled.Detach(), ReleaseSampledTarget);
        replacement->Adopt_Loaded_2D(std::move(resident), {desc.Width, desc.Height, 1, WW3D_FORMAT_A8R8G8B8});
        REF_PTR_RELEASE(texture);
        texture = replacement;
        copy = std::move(next);
    }
    else if (active.color.Get() == copy.Get())
        return false;

    auto &context = *device.ImmediateContext();
    if (source.SampleDesc.Count > 1)
        context.ResolveSubresource(copy.Get(), 0, active.color.Get(), 0, source.Format);
    else
        context.CopySubresourceRegion(copy.Get(), 0, 0, 0, 0, active.color.Get(), 0, nullptr);
    return ReportRendererResult(device.DeviceStatus(), "copy DX11 scene color for distortion");
}

void Renderer::Allocate_Procedural_Texture_2D(TextureClass &texture, bool renderTarget)
{
    auto &device = RendererDevice();
    HRESULT result = device.IsRenderThread() ? device.DeviceStatus() : E_UNEXPECTED;
    if (!ReportRendererResult(result, "allocate DX11 procedural texture on the render thread"))
        return;

    if (texture.Width <= 0 || texture.Height <= 0)
    {
        ReportRendererResult(E_INVALIDARG, "validate DX11 procedural texture dimensions");
        return;
    }
    const auto width = static_cast<unsigned>(texture.Width);
    const auto height = static_cast<unsigned>(texture.Height);
    const unsigned limit = std::bit_width(std::max(width, height));
    const unsigned requested = texture.Get_Mip_Level_Count();
    const unsigned levels = renderTarget ? 1 : (requested ? std::min(requested, limit) : limit);
    const RenderTextures::Texture2DDesc desc = {width, height, levels, texture.TextureFormat};
    ComPtr<ID3D11Texture2D> resource;
    if (renderTarget)
        result = DX11Targets::CreateColor(*device.NativeDevice(), {desc.width, desc.height, desc.format, 1}, resource);
    else
        result = DX11Textures::CreateBlankTexture2D(*device.NativeDevice(), desc, resource);
    if (!ReportRendererResult(result, "allocate DX11 procedural color texture"))
        return;

    ComPtr<ID3D11ShaderResourceView> sampled;
    result = device.NativeDevice()->CreateShaderResourceView(resource.Get(), nullptr, sampled.GetAddressOf());
    if (!ReportRendererResult(result, "create sampled view for DX11 procedural texture"))
        return;

    RenderTextures::ResidentTexture resident(RenderTextures::TextureBackend::DX11, sampled.Detach(), ReleaseSampledTarget);
    texture.Adopt_Loaded_2D(std::move(resident), desc);
}

bool Renderer::Is_Render_To_Texture()
{
    return RendererDevice().HasOffscreenTarget();
}

bool Renderer::Set_Render_Target_Texture(TextureClass *color, ZTextureClass *depth)
{
    if (!color || depth)
        return ReportRendererResult(depth ? E_NOTIMPL : E_INVALIDARG, "select DX11 render-target texture");

    ComPtr<ID3D11Texture2D> native;
    const HRESULT result = DX11Textures::GetW3DTexture2D(*color, native);
    if (!ReportRendererResult(result, "borrow DX11 render-target texture"))
        return false;
    return ReportRendererResult(RendererDevice().SetTarget(*native.Get()), "bind DX11 offscreen color and depth");
}

void Renderer::Restore_Default_Render_Target()
{
    ReportRendererResult(RendererDevice().RestoreDefaultTarget(), "restore DX11 back buffer");
}

void Renderer::Get_Render_Target_Resolution(int &width, int &height, int &bits, bool &windowed)
{
    const auto &target = RendererDevice().ActiveTargets();
    width = static_cast<int>(target.viewport.Width);
    height = static_cast<int>(target.viewport.Height);
    bits = 32;
    windowed = Is_Windowed();
}

WW3DFormat Renderer::Get_Back_Buffer_Format()
{
    return RendererDevice().BackBuffer() ? WW3D_FORMAT_A8R8G8B8 : WW3D_FORMAT_UNKNOWN;
}

bool Renderer::Has_Stencil()
{
    return Is_Device_Ready() && RendererDevice().ActiveTargets().dsv;
}

void Renderer::Set_Texture_Bitdepth(int bits)
{
    if (bits != 32)
        ReportRendererResult(E_NOTIMPL, "set non-32-bit DX11 texture preference");
}

int Renderer::Get_Texture_Bitdepth()
{
    return 32;
}
