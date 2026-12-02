// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11W3DSurface.h"
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"
#include "WW3D2/Backend/DX11TextureFormat.h"
#include "WW3D2/surfaceclass.h"
#include "WWMath/vector2i.h"

#include <algorithm>
#include <utility>

namespace DX11Textures
{
namespace
{
class MipStorage final : public SurfaceClass::Storage
{
public:
    MipStorage(ID3D11DeviceContext &context, ID3D11Texture2D &texture, unsigned mip, WW3DFormat format,
               const D3D11_TEXTURE2D_DESC &native, const RenderTextures::MipLayout &layout)
        : context(&context), texture(&texture), native(native), layout(layout), mip(mip), format(format),
          thread(GetCurrentThreadId()) {}

    void *Lock(int &pitch, const Vector2i *min, const Vector2i *max, bool readOnly) override
    {
        pitch = 0;
        if (mapped || thread != GetCurrentThreadId() ||
            (!readOnly && native.Usage != D3D11_USAGE_DEFAULT))
            return nullptr;

        TextureRegion rect = {0, 0, layout.width, layout.height};
        if (min && max)
        {
            if (min->I < 0 || min->J < 0 || max->I <= min->I || max->J <= min->J)
                return nullptr;
            rect = {static_cast<unsigned>(min->I), static_cast<unsigned>(min->J),
                    static_cast<unsigned>(max->I - min->I), static_cast<unsigned>(max->J - min->J)};
        }

        const HRESULT result = ReadSurfaceRegion(*context.Get(), *texture.Get(), mip, rect, pixels, format);
        if (FAILED(result))
            return nullptr;
        region = rect;
        writable = !readOnly;
        mapped = true;
        pitch = static_cast<int>(pixels.rowPitch);
        return pixels.bytes.data();
    }

    bool Unlock() override
    {
        if (!mapped || thread != GetCurrentThreadId())
            return false;
        mapped = false;
        if (!writable)
            return true;
        // The lock exposes legacy BGRA pixels even for an RGBA swap chain.
        if (native.Format == DXGI_FORMAT_R8G8B8A8_UNORM)
        {
            for (std::size_t offset = 0; offset < pixels.bytes.size(); offset += 4)
                std::swap(pixels.bytes[offset], pixels.bytes[offset + 2]);
        }
        const MipSource source = {pixels.bytes.data(), pixels.rowPitch, static_cast<std::uint32_t>(pixels.bytes.size())};
        return UpdateTexture2DRegion(*context.Get(), *texture.Get(), mip, region, source, format);
    }

private:
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    D3D11_TEXTURE2D_DESC native;
    RenderTextures::MipLayout layout;
    unsigned mip;
    WW3DFormat format;
    DWORD thread;
    SurfacePixels pixels;
    TextureRegion region = {};
    bool mapped = false;
    bool writable = false;
};
}

SurfaceClass *MakeW3DMipSurface(const DX11Backend::Device &device, ID3D11Texture2D &texture,
                               unsigned mip, WW3DFormat format)
{
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()))
        return nullptr;

    D3D11_TEXTURE2D_DESC desc = {};
    texture.GetDesc(&desc);
    RenderTextures::MipLayout mipLayout;
    RenderTextures::FormatLayout storage;
    if (desc.ArraySize != 1 || desc.SampleDesc.Count != 1 ||
        (desc.Format != NativeTextureFormat(format) &&
         (format != WW3D_FORMAT_A8R8G8B8 || desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM)) ||
        !RenderTextures::TryFormatLayout(format, storage) || storage.block_width != 1 || storage.block_height != 1 ||
        !RenderTextures::TryMipLayout({desc.Width, desc.Height, desc.MipLevels, format}, mip, mipLayout))
        return nullptr;

    Microsoft::WRL::ComPtr<ID3D11Device> owner;
    texture.GetDevice(owner.GetAddressOf());
    if (owner.Get() != device.NativeDevice())
        return nullptr;

    auto storageOwner = std::make_unique<MipStorage>(*device.ImmediateContext(), texture, mip, format, desc, mipLayout);
    return new SurfaceClass({format, mipLayout.width, mipLayout.height}, std::move(storageOwner));
}
}
