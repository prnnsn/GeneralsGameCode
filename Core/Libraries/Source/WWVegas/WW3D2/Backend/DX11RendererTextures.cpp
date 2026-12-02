// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11TextureLoadDevice.h"

using DX11Backend::RendererDevice;
using DX11Textures::LoadDevice;

Renderer::TextureLimits Renderer::Get_Texture_Limits()
{
    return LoadDevice(RendererDevice()).Get_Limits();
}

unsigned Renderer::Get_Max_Square_Texture_Size()
{
    return Get_Texture_Limits().width;
}

bool Renderer::Supports_Texture_2D_Format(WW3DFormat format)
{
    return LoadDevice(RendererDevice()).Supports_Format(format);
}

bool Renderer::Supports_Block_Compression()
{
    return LoadDevice(RendererDevice()).Supports_Block_Compression();
}

RenderTexture2DHandle Renderer::Create_Load_Texture_2D(unsigned width, unsigned height, WW3DFormat format,
                                                       unsigned mipLevels)
{
    return LoadDevice(RendererDevice()).Create(width, height, format, mipLevels);
}

void Renderer::Release_Texture_2D(RenderTexture2DHandle &texture)
{
    LoadDevice(RendererDevice()).Release(texture);
}

unsigned Renderer::Map_Texture_2D_Mips(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch,
                                      unsigned capacity)
{
    return LoadDevice(RendererDevice()).Map(texture, data, pitch, capacity);
}

bool Renderer::Unmap_Texture_2D_Mips(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch,
                                    unsigned mipCount)
{
    return LoadDevice(RendererDevice()).Unmap(texture, data, pitch, mipCount);
}

bool Renderer::Apply_Load_Texture_2D(TextureBaseClass &target, RenderTexture2DHandle &texture, bool initialize)
{
    return LoadDevice(RendererDevice()).Publish(target, texture, initialize);
}

void Renderer::Apply_Missing_Texture_2D(TextureBaseClass &target)
{
    LoadDevice(RendererDevice()).Apply_Missing(target);
}

bool Renderer::Apply_Spatial_Texture(TextureBaseClass &target, const RenderTextures::SpatialTextureData &data)
{
    return LoadDevice(RendererDevice()).Publish_Spatial(target, data);
}

bool Renderer::Is_Missing_Texture_2D(const TextureBaseClass &target)
{
    return LoadDevice(RendererDevice()).Is_Missing(target);
}

bool Renderer::Try_Describe_Texture_2D_Mip(const TextureClass &texture, unsigned mip, unsigned &width,
                                           unsigned &height, WW3DFormat &format)
{
    RenderTextures::MipLayout layout;
    if (!LoadDevice(RendererDevice()).Try_Describe_Mip(texture, mip, layout))
        return false;
    width = layout.width;
    height = layout.height;
    format = texture.Get_Texture_Format();
    return true;
}
