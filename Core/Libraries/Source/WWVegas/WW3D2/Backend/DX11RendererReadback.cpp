// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/texture.h"

bool Renderer::Read_Back_Buffer(RenderReadback::Image &image)
{
    return DX11Backend::ReportRendererResult(DX11Backend::RendererDevice().ReadBackBuffer(image), "read DX11 back buffer");
}

bool Renderer::Read_Texture_2D(const TextureClass &texture, RenderReadback::Image &image)
{
    auto &device = DX11Backend::RendererDevice();
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()))
        return false;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
    if (FAILED(DX11Textures::GetW3DTexture2D(texture, source)) || !source)
        return false;

    D3D11_TEXTURE2D_DESC desc{};
    source->GetDesc(&desc);
    return DX11Backend::ReportRendererResult(
        DX11Textures::ReadSurfaceRegion(*device.ImmediateContext(), *source.Get(), 0, {0, 0, desc.Width, desc.Height},
                                        image, texture.Get_Texture_Format()),
        "read DX11 texture");
}
