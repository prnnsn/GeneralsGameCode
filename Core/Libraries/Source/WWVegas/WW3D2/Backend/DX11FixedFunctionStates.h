// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "WW3D2/Renderer.h"

#include <d3d11.h>
#include <map>
#include <tuple>
#include <wrl/client.h>

namespace DX11States
{
constexpr unsigned MeshShroudSlot = Renderer::TextureStageCount;
constexpr unsigned ShaderTextureSlots = MeshShroudSlot + 1;

struct DepthStencil
{
    bool depthTest = true;
    bool depthWrite = true;
    Renderer::Compare depthCompare = Renderer::Compare::LessEqual;
    bool stencilTest = false;
    Renderer::Compare stencilCompare = Renderer::Compare::Always;
    UINT8 stencilReadMask = 0xff;
    UINT8 stencilWriteMask = 0xff;
    Renderer::StencilOp stencilFail = Renderer::StencilOp::Keep;
    Renderer::StencilOp stencilDepthFail = Renderer::StencilOp::Keep;
    Renderer::StencilOp stencilPass = Renderer::StencilOp::Keep;

    auto Key() const
    {
        return std::tie(depthTest, depthWrite, depthCompare, stencilTest, stencilCompare, stencilReadMask,
                        stencilWriteMask, stencilFail, stencilDepthFail, stencilPass);
    }

    bool operator<(const DepthStencil &other) const { return Key() < other.Key(); }
};

struct Blend
{
    bool enabled = false;
    Renderer::BlendFactor source = Renderer::BlendFactor::One;
    Renderer::BlendFactor destination = Renderer::BlendFactor::Zero;
    UINT8 colorWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    Renderer::BlendOperation operation = Renderer::BlendOperation::Add;

    bool operator<(const Blend &other) const
    {
        return std::tie(enabled, source, destination, colorWriteMask, operation) <
            std::tie(other.enabled, other.source, other.destination, other.colorWriteMask, other.operation);
    }
};

struct Rasterizer
{
    Renderer::Cull cull = Renderer::Cull::CounterClockwise;
    Renderer::FillMode fill = Renderer::FillMode::Solid;
    int depthBias = 0;

    bool operator<(const Rasterizer &other) const
    {
        return std::tie(cull, fill, depthBias) < std::tie(other.cull, other.fill, other.depthBias);
    }
};

struct Pipeline
{
    DepthStencil depthStencil;
    Blend blend;
    Rasterizer rasterizer;
    unsigned stencilReference = 0;
};

using Sampler = Renderer::TextureSampler;

// Translates legacy mixed filters into a sampler that D3D11 can create.
Sampler ResolveLegacySampler(Sampler state);

// Owned and used by one rendering thread. Recreate with the device on device loss.
// Stencil reference and sampler slots are binding parameters, outside the keys.
class Cache
{
public:
    explicit Cache(ID3D11Device &device) : device_(&device) {}

    HRESULT Get(const DepthStencil &state, Microsoft::WRL::ComPtr<ID3D11DepthStencilState> &result);
    HRESULT Get(Renderer::Cull cull, Microsoft::WRL::ComPtr<ID3D11RasterizerState> &result);
    HRESULT Get(const Rasterizer &state, Microsoft::WRL::ComPtr<ID3D11RasterizerState> &result);
    HRESULT Get(const Blend &state, Microsoft::WRL::ComPtr<ID3D11BlendState> &result);
    HRESULT Get(const Sampler &state, Microsoft::WRL::ComPtr<ID3D11SamplerState> &result);
    Sampler &RequestedSampler(unsigned stage) { return requestedSamplers_[stage]; }
    Pipeline &RequestedPipeline() { return requestedPipeline_; }
    ID3D11ShaderResourceView *GetTexture(unsigned stage) const { return textures_[stage].Get(); }
    HRESULT SetTexture(unsigned stage, ID3D11ShaderResourceView *view);
    bool HasTexture(unsigned stage, const ID3D11Resource *output) const
    {
        return textures_[stage] && sampledResources_[stage].Get() != output;
    }
    HRESULT Apply(ID3D11DeviceContext &context, const ID3D11Resource *output = nullptr);

private:
    HRESULT ApplySamplers(ID3D11DeviceContext &context);
    static auto SamplerKey(const Sampler &state)
    {
        return std::tie(state.u, state.v, state.w, state.min, state.mag, state.mip, state.maxAnisotropy, state.borderArgb);
    }

    struct SamplerLess
    {
        bool operator()(const Sampler &left, const Sampler &right) const { return SamplerKey(left) < SamplerKey(right); }
    };

    struct ResolvedSampler
    {
        Sampler requested;
        Microsoft::WRL::ComPtr<ID3D11SamplerState> native;
    };

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    std::map<DepthStencil, Microsoft::WRL::ComPtr<ID3D11DepthStencilState>> depthStencil_;
    std::map<Rasterizer, Microsoft::WRL::ComPtr<ID3D11RasterizerState>> rasterizer_;
    std::map<Blend, Microsoft::WRL::ComPtr<ID3D11BlendState>> blend_;
    std::map<Sampler, Microsoft::WRL::ComPtr<ID3D11SamplerState>, SamplerLess> sampler_;
    Sampler requestedSamplers_[ShaderTextureSlots];
    ResolvedSampler resolvedSamplers_[ShaderTextureSlots];
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> textures_[ShaderTextureSlots];
    Microsoft::WRL::ComPtr<ID3D11Resource> sampledResources_[ShaderTextureSlots];
    Pipeline requestedPipeline_;
};
}
