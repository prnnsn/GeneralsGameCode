// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/textureloader.h"

namespace DX11Textures
{
// Render-thread side of the W3D 2D task. Mapped CPU data can be filled by the
// loader thread before returning the task for unmap and publication.
class LoadDevice final : public TextureLoad2DDevice
{
public:
    explicit LoadDevice(const DX11Backend::Device &device) : device(device) {}

    bool Supports_Format(WW3DFormat format) const;
    bool Supports_Block_Compression() const;
    bool Try_Describe_Mip(const TextureClass &texture, unsigned mip, RenderTextures::MipLayout &layout) const;

    bool Is_Render_Thread() const override;
    Renderer::TextureLimits Get_Limits() const override;
    WW3DFormat Choose_Format(WW3DFormat format, bool allow_compression) const override;
    RenderTexture2DHandle Create(unsigned width, unsigned height, WW3DFormat format, unsigned levels) const override;
    unsigned Map(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch, unsigned capacity) const override;
    bool Unmap(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch, unsigned count) const override;
    bool Publish(TextureBaseClass &target, RenderTexture2DHandle &texture, bool initialize) const override;
    void Release(RenderTexture2DHandle &texture) const override;
    void Apply_Missing(TextureBaseClass &target) const override;
    bool Is_Missing(const TextureBaseClass &target) const;
    bool Supports_Spatial() const override { return true; }
    bool Publish_Spatial(TextureBaseClass &target, const RenderTextures::SpatialTextureData &data) const override;

private:
    HRESULT Create_Missing_Texture() const;

    const DX11Backend::Device &device;
};
}
