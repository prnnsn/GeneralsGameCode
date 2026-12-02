// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <d3d11.h>
#include <wrl/client.h>

#include "WW3D2/RenderTexture.h"

namespace DX11Textures
{
struct MipSource
{
    const void *data;
    std::uint32_t rowPitch;
    std::uint32_t byteCount;
};

// Supply every declared mip in order, starting with level zero. The source is
// borrowed for this call, and the previous output is retained on failure.
HRESULT CreateImmutableTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 const MipSource *sources, std::size_t sourceCount,
                                 Microsoft::WRL::ComPtr<ID3D11Texture2D> &output);

// The SRV owns the sampled texture. Replacement is committed after upload and
// view creation both succeed. The getter borrows the view from this owner.
class SampledTexture2D
{
public:
    HRESULT Create(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                   const MipSource *sources, std::size_t sourceCount);
    ID3D11ShaderResourceView *View() const { return view.Get(); }

private:
    friend class StagedTexture2D;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
};

// Workers receive CPU pointers. After decoding completes, the render thread
// relinquishes those pointers with Unmap and publishes the texture.
class StagedTexture2D
{
public:
    StagedTexture2D() = default;
    StagedTexture2D(const StagedTexture2D &) = delete;
    StagedTexture2D &operator=(const StagedTexture2D &) = delete;

    HRESULT Allocate(unsigned width, unsigned height, WW3DFormat format, unsigned levels);
    unsigned Map(unsigned char **data, unsigned *pitch, unsigned capacity);
    bool Unmap(unsigned char **data, unsigned *pitch, unsigned count);
    HRESULT Publish(ID3D11Device &device, RenderTextures::ResidentTexture &output,
                    RenderTextures::Texture2DDesc *publishedDesc = nullptr);

private:
    RenderTextures::Texture2DDesc desc = {};
    RenderTextures::PackedMipChain mips = {};
    std::unique_ptr<unsigned char[]> pixels;
    enum class State { Empty, Allocated, Mapped, Ready };
    State state = State::Empty;
};

// Upload the packed mip payload from an already parsed legacy 2D DDS.
HRESULT CreatePackedDDSTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                                 const unsigned char *payload, std::uint32_t payloadBytes,
                                 Microsoft::WRL::ComPtr<ID3D11Texture2D> &output);

// DX10-header 2D DDS with one array item, BC1/2/3 sRGB and unspecified alpha mode.
HRESULT CreateSRGBDDSTexture2D(ID3D11Device &device, const unsigned char *file, std::uint32_t fileBytes,
                               Microsoft::WRL::ComPtr<ID3D11Texture2D> &output);

HRESULT CreateDefaultTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                               const MipSource *sources, std::size_t sourceCount,
                               Microsoft::WRL::ComPtr<ID3D11Texture2D> &output);
HRESULT CreateBlankTexture2D(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc,
                            Microsoft::WRL::ComPtr<ID3D11Texture2D> &output);

struct TextureRegion
{
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t width;
    std::uint32_t height;
};

// The source starts at the rectangle's first pixel. Use the owning device's
// immediate context. True means that the validated update was submitted.
bool UpdateTexture2DRegion(ID3D11DeviceContext &context, ID3D11Texture2D &texture, unsigned level,
                           const TextureRegion &region, const MipSource &source, WW3DFormat format = WW3D_FORMAT_A8R8G8B8);

// A single-level texture whose entire content is replaced on the render thread.
// Replace uses the creating device's immediate context.
class DynamicTexture2D
{
public:
    DynamicTexture2D() = default;
    DynamicTexture2D(const DynamicTexture2D &) = delete;
    DynamicTexture2D &operator=(const DynamicTexture2D &) = delete;

    HRESULT Create(ID3D11Device &device, const RenderTextures::Texture2DDesc &desc, const MipSource &source);
    HRESULT Replace(ID3D11DeviceContext &context, const MipSource &source);

    // Borrowed until replacement by Create, retirement, or destruction.
    ID3D11Texture2D *Get() const { return texture.Get(); }

private:
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    RenderTextures::MipLayout layout = {};
};
}
