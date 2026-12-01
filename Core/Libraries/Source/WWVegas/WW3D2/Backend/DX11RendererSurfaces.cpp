// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11W3DSurface.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/bitmaphandler.h"
#include "WW3D2/texture.h"
#include "WWLib/ref_ptr.h"

#include <algorithm>
#include <climits>
#include <cstring>

void Renderer::Allocate_Offscreen_Surface(SurfaceClass &surface, unsigned width, unsigned height, WW3DFormat format)
{
    DX11Backend::ReportRendererResult(surface.Allocate_CPU_Surface(width, height, format) ? S_OK : E_INVALIDARG,
                                      "allocate DX11 offscreen surface");
}

void Renderer::Allocate_Texture_2D_From_Surface(TextureClass &texture, SurfaceClass &surface)
{
    SurfaceClass::SurfaceDescription desc;
    surface.Get_Description(desc);
    const unsigned pixelBytes = surface.Get_Bytes_Per_Pixel();
    if (!pixelBytes || !desc.Width || !desc.Height)
        return;
    auto staged = Create_Load_Texture_2D(desc.Width, desc.Height, desc.Format, texture.Get_Mip_Level_Count());
    unsigned char *data[D3D11_REQ_MIP_LEVELS] = {};
    unsigned pitches[D3D11_REQ_MIP_LEVELS] = {};
    const unsigned count = Map_Texture_2D_Mips(staged, data, pitches, std::size(data));
    int sourcePitch;
    const auto *source = count ? static_cast<const unsigned char *>(surface.Lock_Read_Only(&sourcePitch)) : nullptr;
    if (source)
    {
        for (unsigned y = 0; y < desc.Height; ++y)
            std::memcpy(data[0] + y * pitches[0], source + y * sourcePitch, desc.Width * pixelBytes);
        surface.Unlock();

        for (unsigned level = 1; level < count; ++level)
        {
            const unsigned sourceWidth = std::max(desc.Width >> (level - 1), 1u);
            const unsigned sourceHeight = std::max(desc.Height >> (level - 1), 1u);
            for (unsigned y = 0; y < std::max(sourceHeight / 2, 1u); ++y)
            {
                const auto *top = data[level - 1] + y * 2 * pitches[level - 1];
                const auto *bottom = sourceHeight > 1 ? top + pitches[level - 1] : top;
                for (unsigned x = 0; x < std::max(sourceWidth / 2, 1u); ++x)
                {
                    const unsigned left = x * 2 * pixelBytes;
                    const unsigned right = sourceWidth > 1 ? left + pixelBytes : left;
                    unsigned a, b, c, d;
                    BitmapHandlerClass::Read_B8G8R8A8(a, top + left, desc.Format, nullptr, 0);
                    BitmapHandlerClass::Read_B8G8R8A8(b, top + right, desc.Format, nullptr, 0);
                    BitmapHandlerClass::Read_B8G8R8A8(c, bottom + left, desc.Format, nullptr, 0);
                    BitmapHandlerClass::Read_B8G8R8A8(d, bottom + right, desc.Format, nullptr, 0);
                    BitmapHandlerClass::Write_B8G8R8A8(data[level] + y * pitches[level] + x * pixelBytes, desc.Format,
                        BitmapHandlerClass::Combine_A8R8G8B8(a, b, c, d));
                }
            }
        }
    }
    const bool ready = count && Unmap_Texture_2D_Mips(staged, data, pitches, count);
    if (!source || !ready || !Apply_Load_Texture_2D(texture, staged, true))
    {
        Release_Texture_2D(staged);
        Apply_Missing_Texture_2D(texture);
        DX11Backend::ReportRendererResult(E_FAIL, "upload DX11 texture from W3D surface");
    }
}

SurfaceClass *Renderer::Get_Back_Buffer_Surface()
{
    const auto &device = DX11Backend::RendererDevice();
    if (!DX11Backend::ReportRendererResult(device.ResolveBackBuffer(), "resolve DX11 back buffer for readback"))
        return nullptr;
    return DX11Textures::MakeW3DMipSurface(device, *device.BackBuffer(), 0, WW3D_FORMAT_A8R8G8B8);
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
