// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11W3DSurface.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/texture.h"
#include "WWLib/ref_ptr.h"

#include <climits>

void Renderer::Allocate_Offscreen_Surface(SurfaceClass &surface, unsigned width, unsigned height, WW3DFormat format)
{
    DX11Backend::ReportRendererResult(surface.Allocate_CPU_Surface(width, height, format) ? S_OK : E_INVALIDARG,
                                      "allocate DX11 offscreen surface");
}

SurfaceClass *Renderer::Get_Back_Buffer_Surface()
{
    const auto &device = DX11Backend::RendererDevice();
    auto *back = device.BackBuffer();
    return back ? DX11Textures::MakeW3DMipSurface(device, *back, 0, WW3D_FORMAT_A8R8G8B8) : nullptr;
}

SurfaceClass *Renderer::Get_Texture_2D_Mip_Surface(const TextureClass &texture, unsigned mip)
{
    Microsoft::WRL::ComPtr<ID3D11Texture2D> native;
    if (FAILED(DX11Textures::GetW3DTexture2D(texture, native)))
        return nullptr;
    return DX11Textures::MakeW3DMipSurface(DX11Backend::RendererDevice(), *native.Get(), mip, texture.Get_Texture_Format());
}

void Renderer::Copy_Surface(SurfaceClass &source, SurfaceClass &destination)
{
    SurfaceClass::SurfaceDescription from, to;
    source.Get_Description(from);
    destination.Get_Description(to);
    const bool copied = from.Width <= to.Width && from.Height <= to.Height &&
        destination.Copy_Storage_Region(0, 0, 0, 0, from.Width, from.Height, source);
    DX11Backend::ReportRendererResult(copied ? S_OK : E_INVALIDARG, "copy DX11 surface pixels");
}

Renderer::TextureMipWrite::~TextureMipWrite()
{
    Finish();
}

bool Renderer::TextureMipWrite::Try_Begin(const TextureClass &texture, unsigned mip)
{
    if (native_surface)
        return false;
    auto surface = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(Get_Texture_2D_Mip_Surface(texture, mip));
    if (!surface.Peek())
        return false;

    SurfaceClass::SurfaceDescription desc;
    surface->Get_Description(desc);
    RenderTextures::MipLayout layout;
    RenderTextures::FormatLayout format;
    if (!RenderTextures::TryMipLayout({desc.Width, desc.Height, 1, desc.Format}, 0, layout) ||
        !RenderTextures::TryFormatLayout(desc.Format, format))
        return false;

    int pitch;
    auto *pixels = static_cast<unsigned char *>(surface->Lock(&pitch));
    if (!pixels)
        return false;
    std::uint32_t span = 0;
    if (pitch <= 0 || !RenderTextures::TryRowSpan(layout, static_cast<unsigned>(pitch), INT_MAX, span))
    {
        surface->Unlock();
        return false;
    }
    view = {pixels, layout, static_cast<unsigned>(pitch), span, format.bytes_per_block, desc.Format};
    native_surface = surface.Release();
    return true;
}

bool Renderer::TextureMipWrite::Finish()
{
    const auto surface = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(static_cast<SurfaceClass *>(native_surface));
    native_surface = nullptr;
    view = {};
    return !surface.Peek() || surface->Try_Unlock();
}

bool Renderer::Clear_Texture_2D_Mip(const TextureClass &texture, unsigned mip)
{
    TextureMipWrite write;
    if (!write.Try_Begin(texture, mip))
        return false;
    const auto &mapped = write.View();
    const bool cleared = RenderTextures::TryClearRows(mapped.layout, mapped.data, mapped.pitch, mapped.byte_count);
    return write.Finish() && cleared;
}
