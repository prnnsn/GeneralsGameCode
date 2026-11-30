// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "WW3D2/Renderer.h"

#include <d3d11.h>
#include <map>
#include <tuple>
#include <wrl/client.h>

namespace DX11States
{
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

    bool operator<(const Blend &other) const
    {
        return std::tie(enabled, source, destination, colorWriteMask) <
            std::tie(other.enabled, other.source, other.destination, other.colorWriteMask);
    }
};

struct Sampler
{
    Renderer::TextureAddress u = Renderer::TextureAddress::Wrap;
    Renderer::TextureAddress v = Renderer::TextureAddress::Wrap;
    Renderer::TextureFilter min = Renderer::TextureFilter::Point;
    Renderer::TextureFilter mag = Renderer::TextureFilter::Point;
    Renderer::TextureFilter mip = Renderer::TextureFilter::None;
    UINT maxAnisotropy = 1;
    UINT borderArgb = 0;

    auto Key() const { return std::tie(u, v, min, mag, mip, maxAnisotropy, borderArgb); }
    bool operator<(const Sampler &other) const { return Key() < other.Key(); }
};

// Owned and used by one rendering thread. Recreate with the device on device loss.
// Stencil reference and sampler slots are binding parameters, outside the keys.
class Cache
{
public:
    explicit Cache(ID3D11Device &device) : device_(&device) {}

    HRESULT Get(const DepthStencil &state, Microsoft::WRL::ComPtr<ID3D11DepthStencilState> &result);
    HRESULT Get(Renderer::Cull cull, Microsoft::WRL::ComPtr<ID3D11RasterizerState> &result);
    HRESULT Get(const Blend &state, Microsoft::WRL::ComPtr<ID3D11BlendState> &result);
    HRESULT Get(const Sampler &state, Microsoft::WRL::ComPtr<ID3D11SamplerState> &result);

private:
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    std::map<DepthStencil, Microsoft::WRL::ComPtr<ID3D11DepthStencilState>> depthStencil_;
    std::map<Renderer::Cull, Microsoft::WRL::ComPtr<ID3D11RasterizerState>> rasterizer_;
    std::map<Blend, Microsoft::WRL::ComPtr<ID3D11BlendState>> blend_;
    std::map<Sampler, Microsoft::WRL::ComPtr<ID3D11SamplerState>> sampler_;
};
}
