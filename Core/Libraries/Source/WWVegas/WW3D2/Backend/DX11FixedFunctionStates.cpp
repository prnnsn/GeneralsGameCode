// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11FixedFunctionStates.h"

#include <cstddef>

namespace DX11States
{
namespace
{
template <typename Enum, typename Native, std::size_t Size>
Native Convert(Enum value, const Native (&table)[Size])
{
    const auto index = static_cast<std::size_t>(value);
    return index < Size ? table[index] : Native{};
}

D3D11_COMPARISON_FUNC Compare(Renderer::Compare value)
{
    constexpr D3D11_COMPARISON_FUNC table[] = {
        D3D11_COMPARISON_NEVER, D3D11_COMPARISON_LESS, D3D11_COMPARISON_EQUAL, D3D11_COMPARISON_LESS_EQUAL,
        D3D11_COMPARISON_GREATER, D3D11_COMPARISON_NOT_EQUAL, D3D11_COMPARISON_GREATER_EQUAL, D3D11_COMPARISON_ALWAYS
    };
    return Convert(value, table);
}

D3D11_STENCIL_OP Stencil(Renderer::StencilOp value)
{
    constexpr D3D11_STENCIL_OP table[] = {
        D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_ZERO, D3D11_STENCIL_OP_REPLACE, D3D11_STENCIL_OP_INCR_SAT,
        D3D11_STENCIL_OP_DECR_SAT, D3D11_STENCIL_OP_INVERT, D3D11_STENCIL_OP_INCR, D3D11_STENCIL_OP_DECR
    };
    return Convert(value, table);
}

D3D11_TEXTURE_ADDRESS_MODE Address(Renderer::TextureAddress value)
{
    constexpr D3D11_TEXTURE_ADDRESS_MODE table[] = {
        D3D11_TEXTURE_ADDRESS_WRAP, D3D11_TEXTURE_ADDRESS_MIRROR, D3D11_TEXTURE_ADDRESS_CLAMP,
        D3D11_TEXTURE_ADDRESS_BORDER, D3D11_TEXTURE_ADDRESS_MIRROR_ONCE
    };
    return Convert(value, table);
}

struct BlendFactors
{
    D3D11_BLEND color;
    D3D11_BLEND alpha;
};

BlendFactors Factors(Renderer::BlendFactor value)
{
    constexpr BlendFactors table[] = {
        {D3D11_BLEND_ZERO, D3D11_BLEND_ZERO}, {D3D11_BLEND_ONE, D3D11_BLEND_ONE},
        {D3D11_BLEND_SRC_COLOR, D3D11_BLEND_SRC_ALPHA}, {D3D11_BLEND_INV_SRC_COLOR, D3D11_BLEND_INV_SRC_ALPHA},
        {D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_SRC_ALPHA}, {D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA},
        {D3D11_BLEND_DEST_ALPHA, D3D11_BLEND_DEST_ALPHA}, {D3D11_BLEND_INV_DEST_ALPHA, D3D11_BLEND_INV_DEST_ALPHA},
        {D3D11_BLEND_DEST_COLOR, D3D11_BLEND_DEST_ALPHA}, {D3D11_BLEND_INV_DEST_COLOR, D3D11_BLEND_INV_DEST_ALPHA},
        {D3D11_BLEND_SRC_ALPHA_SAT, D3D11_BLEND_ONE}
    };
    return Convert(value, table);
}

template <typename Key, typename State, typename Less, typename Create>
HRESULT FindOrCreate(std::map<Key, Microsoft::WRL::ComPtr<State>, Less> &cache, const Key &key,
                     Microsoft::WRL::ComPtr<State> &result, Create create)
{
    auto found = cache.find(key);
    if (found == cache.end())
    {
        Microsoft::WRL::ComPtr<State> state;
        const HRESULT hr = create(state.GetAddressOf());
        if (FAILED(hr))
            return hr;
        found = cache.emplace(key, state).first;
    }
    result = found->second;
    return S_OK;
}
}

HRESULT Cache::Get(const DepthStencil &state, Microsoft::WRL::ComPtr<ID3D11DepthStencilState> &result)
{
    return FindOrCreate(depthStencil_, state, result, [&](ID3D11DepthStencilState **out)
    {
        D3D11_DEPTH_STENCIL_DESC desc = {};
        desc.DepthEnable = state.depthTest;
        desc.DepthWriteMask = state.depthWrite ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
        desc.DepthFunc = Compare(state.depthCompare);
        desc.StencilEnable = state.stencilTest;
        desc.StencilReadMask = state.stencilReadMask;
        desc.StencilWriteMask = state.stencilWriteMask;
        desc.FrontFace = {Stencil(state.stencilFail), Stencil(state.stencilDepthFail), Stencil(state.stencilPass),
                          Compare(state.stencilCompare)};
        desc.BackFace = desc.FrontFace;
        if (!desc.DepthFunc || !desc.FrontFace.StencilFailOp || !desc.FrontFace.StencilDepthFailOp ||
            !desc.FrontFace.StencilPassOp || !desc.FrontFace.StencilFunc)
            return E_INVALIDARG;
        return device_->CreateDepthStencilState(&desc, out);
    });
}

HRESULT Cache::Get(Renderer::Cull cull, Microsoft::WRL::ComPtr<ID3D11RasterizerState> &result)
{
    return Get({cull, Renderer::FillMode::Solid}, result);
}

HRESULT Cache::Get(const Rasterizer &state, Microsoft::WRL::ComPtr<ID3D11RasterizerState> &result)
{
    return FindOrCreate(rasterizer_, state, result, [&](ID3D11RasterizerState **out)
    {
        constexpr D3D11_CULL_MODE table[] = {D3D11_CULL_NONE, D3D11_CULL_BACK, D3D11_CULL_BACK};
        D3D11_RASTERIZER_DESC desc = {};
        constexpr D3D11_FILL_MODE fillModes[] = {D3D11_FILL_SOLID, D3D11_FILL_WIREFRAME, {}};
        desc.FillMode = Convert(state.fill, fillModes);
        desc.CullMode = Convert(state.cull, table);
        if (!desc.CullMode || !desc.FillMode)
            return E_INVALIDARG;
        desc.FrontCounterClockwise = state.cull == Renderer::Cull::Clockwise;
        desc.DepthBias = state.depthBias;
        desc.DepthClipEnable = TRUE;
        return device_->CreateRasterizerState(&desc, out);
    });
}

HRESULT Cache::Get(const Blend &state, Microsoft::WRL::ComPtr<ID3D11BlendState> &result)
{
    return FindOrCreate(blend_, state, result, [&](ID3D11BlendState **out)
    {
        const auto source = Factors(state.source);
        const auto dest = Factors(state.destination);
        constexpr D3D11_BLEND_OP operations[] = {D3D11_BLEND_OP_ADD, D3D11_BLEND_OP_REV_SUBTRACT};
        const auto operation = Convert(state.operation, operations);
        if (!operation || !source.color || !dest.color || state.destination == Renderer::BlendFactor::SrcAlphaSat ||
            (state.colorWriteMask & ~D3D11_COLOR_WRITE_ENABLE_ALL))
            return E_INVALIDARG;
        D3D11_BLEND_DESC desc = {};
        desc.RenderTarget[0] = {state.enabled, source.color, dest.color, operation, source.alpha,
                                dest.alpha, operation, state.colorWriteMask};
        return device_->CreateBlendState(&desc, out);
    });
}

Sampler ResolveLegacySampler(Sampler state)
{
    using Filter = Renderer::TextureFilter;
    // D3D11 cannot express anisotropy for only min or mag, or with point mip selection.
    if (state.min != Filter::Anisotropic || state.mag != Filter::Anisotropic || state.mip == Filter::Point)
    {
        if (state.min == Filter::Anisotropic) state.min = Filter::Linear;
        if (state.mag == Filter::Anisotropic) state.mag = Filter::Linear;
        state.maxAnisotropy = 1;
    }
    if (state.min == Filter::None) state.min = Filter::Point;
    if (state.mag == Filter::None) state.mag = Filter::Point;
    return state;
}

HRESULT Cache::Get(const Sampler &state, Microsoft::WRL::ComPtr<ID3D11SamplerState> &result)
{
    using Filter = Renderer::TextureFilter;
    return FindOrCreate(sampler_, state, result, [&](ID3D11SamplerState **out)
    {
        D3D11_SAMPLER_DESC desc = {};
        desc.AddressU = Address(state.u);
        desc.AddressV = Address(state.v);
        desc.AddressW = Address(state.w);
        desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
        if (!desc.AddressU || !desc.AddressV || !desc.AddressW || state.maxAnisotropy < 1 ||
            state.maxAnisotropy > D3D11_MAX_MAXANISOTROPY ||
            (state.mip != Filter::None && state.mip != Filter::Point && state.mip != Filter::Linear))
            return E_INVALIDARG;

        if (state.min == Filter::Anisotropic && state.mag == Filter::Anisotropic && state.mip != Filter::Point)
        {
            desc.Filter = D3D11_FILTER_ANISOTROPIC;
            desc.MaxAnisotropy = state.maxAnisotropy;
        }
        else
        {
            if ((state.min != Filter::Point && state.min != Filter::Linear) ||
                (state.mag != Filter::Point && state.mag != Filter::Linear))
                return E_INVALIDARG;
            const auto filterType = [](Filter filter)
            {
                return filter == Filter::Linear ? D3D11_FILTER_TYPE_LINEAR : D3D11_FILTER_TYPE_POINT;
            };
            desc.Filter = D3D11_ENCODE_BASIC_FILTER(filterType(state.min), filterType(state.mag),
                                                   filterType(state.mip), D3D11_FILTER_REDUCTION_TYPE_STANDARD);
            desc.MaxAnisotropy = 1;
        }
        desc.MaxLOD = state.mip == Filter::None ? 0.0f : D3D11_FLOAT32_MAX;
        desc.BorderColor[0] = ((state.borderArgb >> 16) & 0xffu) / 255.0f;
        desc.BorderColor[1] = ((state.borderArgb >> 8) & 0xffu) / 255.0f;
        desc.BorderColor[2] = (state.borderArgb & 0xffu) / 255.0f;
        desc.BorderColor[3] = (state.borderArgb >> 24) / 255.0f;
        return device_->CreateSamplerState(&desc, out);
    });
}

HRESULT Cache::SetTexture(unsigned stage, ID3D11ShaderResourceView *view)
{
    if (stage >= ShaderTextureSlots)
        return E_INVALIDARG;
    // The slot owns the validated view and its resource. Repeated requests
    // need no GetDevice/GetResource; Apply still binds and checks hazards.
    if (textures_[stage].Get() == view)
        return S_OK;
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    if (view)
    {
        Microsoft::WRL::ComPtr<ID3D11Device> owner;
        view->GetDevice(owner.GetAddressOf());
        if (owner.Get() != device_.Get())
            return E_INVALIDARG;
        view->GetResource(resource.GetAddressOf());
    }
    textures_[stage] = view;
    sampledResources_[stage] = std::move(resource);
    return S_OK;
}

HRESULT Cache::Apply(ID3D11DeviceContext &context, const ID3D11Resource *output)
{
    Microsoft::WRL::ComPtr<ID3D11Device> owner;
    context.GetDevice(owner.GetAddressOf());
    if (owner.Get() != device_.Get() || context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE)
        return E_INVALIDARG;

    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depth;
    Microsoft::WRL::ComPtr<ID3D11BlendState> blend;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer;
    HRESULT result = Get(requestedPipeline_.depthStencil, depth);
    if (SUCCEEDED(result))
        result = Get(requestedPipeline_.blend, blend);
    if (SUCCEEDED(result))
        result = Get(requestedPipeline_.rasterizer, rasterizer);
    if (SUCCEEDED(result))
        result = ApplySamplers(context);
    if (FAILED(result))
        return result;

    context.OMSetDepthStencilState(depth.Get(), requestedPipeline_.stencilReference);
    context.OMSetBlendState(blend.Get(), nullptr, D3D11_DEFAULT_SAMPLE_MASK);
    context.RSSetState(rasterizer.Get());
    ID3D11ShaderResourceView *views[ShaderTextureSlots];
    for (unsigned stage = 0; stage < ShaderTextureSlots; ++stage)
        views[stage] = sampledResources_[stage].Get() == output ? nullptr : textures_[stage].Get();
    context.PSSetShaderResources(0, ShaderTextureSlots, views);
    return S_OK;
}

HRESULT Cache::ApplySamplers(ID3D11DeviceContext &context)
{
    ID3D11SamplerState *states[ShaderTextureSlots];
    for (unsigned stage = 0; stage < ShaderTextureSlots; ++stage)
    {
        const auto &requested = requestedSamplers_[stage];
        auto &resolved = resolvedSamplers_[stage];
        if (!resolved.native || SamplerKey(resolved.requested) != SamplerKey(requested))
        {
            const HRESULT result = Get(ResolveLegacySampler(requested), resolved.native);
            if (FAILED(result))
                return result;
            resolved.requested = requested;
        }
        states[stage] = resolved.native.Get();
    }
    // Other passes may change the context bindings even when the requests match.
    context.PSSetSamplers(0, ShaderTextureSlots, states);
    return S_OK;
}
}
