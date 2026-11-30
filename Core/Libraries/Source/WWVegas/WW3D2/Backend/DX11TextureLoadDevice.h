// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include "WW3D2/textureloader.h"

namespace DX11Textures
{
// Render-thread side of the W3D 2D task. Mapped CPU data can be filled by the
// loader thread before returning the task for unmap and publication.
class LoadDevice final : public TextureLoad2DDevice
{
public:
    explicit LoadDevice(ID3D11Device &device) : device(&device), renderThread(GetCurrentThreadId()) {}

    bool Is_Render_Thread() const override;
    Renderer::TextureLimits Get_Limits() const override;
    WW3DFormat Choose_Format(WW3DFormat format, bool allow_compression) const override;
    RenderTexture2DHandle Create(unsigned width, unsigned height, WW3DFormat format, unsigned levels) const override;
    unsigned Map(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch, unsigned capacity) const override;
    bool Unmap(RenderTexture2DHandle texture, unsigned char **data, unsigned *pitch, unsigned count) const override;
    bool Publish(TextureBaseClass &target, RenderTexture2DHandle &texture, bool initialize) const override;
    void Release(RenderTexture2DHandle &texture) const override;
    void Apply_Missing(TextureBaseClass &target) const override;

private:
    HRESULT Create_Missing_Texture() const;

    Microsoft::WRL::ComPtr<ID3D11Device> device;
    DWORD renderThread;
    mutable RenderTextures::ResidentTexture missingTexture;
    mutable RenderTextures::Texture2DDesc missingDesc = {};
};
}
