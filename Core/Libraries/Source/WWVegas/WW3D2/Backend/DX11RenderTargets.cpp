// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RenderTargets.h"

#include <utility>

namespace DX11Targets
{
static HRESULT CreateViews(ID3D11Device &device, UINT width, UINT height, TargetSet &targets)
{
    HRESULT result = device.CreateRenderTargetView(targets.color.Get(), nullptr, targets.rtv.GetAddressOf());
    if (FAILED(result))
        return result;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    result = device.CreateTexture2D(&desc, nullptr, targets.depth.GetAddressOf());
    if (FAILED(result))
        return result;
    return device.CreateDepthStencilView(targets.depth.Get(), nullptr, targets.dsv.GetAddressOf());
}

HRESULT Create(ID3D11Device &device, const RenderTargets::ColorDesc &color,
               const RenderTargets::DepthDesc &depth, const RenderTargets::Viewport &viewport,
               TargetSet &output)
{
    if (color.format != WW3D_FORMAT_A8R8G8B8 || depth.format != WW3D_ZFORMAT_D24S8 ||
        color.width != depth.width || color.height != depth.height ||
        color.width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || color.height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        !RenderTargets::Compatible(color, depth, 8) || !RenderTargets::ValidViewport(color, viewport))
        return E_INVALIDARG;

    TargetSet next;
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = color.width;
    desc.Height = color.height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    HRESULT result = device.CreateTexture2D(&desc, nullptr, next.color.GetAddressOf());
    if (FAILED(result))
        return result;
    result = CreateViews(device, desc.Width, desc.Height, next);
    if (FAILED(result))
        return result;

    next.viewport = {static_cast<float>(viewport.x), static_cast<float>(viewport.y),
                     static_cast<float>(viewport.width), static_cast<float>(viewport.height),
                     viewport.min_depth, viewport.max_depth};
    output = std::move(next);
    return result;
}

HRESULT CreateBackBufferTargets(ID3D11Device &device, ID3D11Texture2D &back_buffer, TargetSet &output)
{
    D3D11_TEXTURE2D_DESC desc = {};
    back_buffer.GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM || desc.SampleDesc.Count != 1 ||
        desc.MipLevels != 1 || desc.ArraySize != 1 || !(desc.BindFlags & D3D11_BIND_RENDER_TARGET))
        return E_INVALIDARG;

    TargetSet next;
    next.color = &back_buffer;
    const HRESULT result = CreateViews(device, desc.Width, desc.Height, next);
    if (FAILED(result))
        return result;

    next.viewport.Width = static_cast<float>(desc.Width);
    next.viewport.Height = static_cast<float>(desc.Height);
    next.viewport.MaxDepth = 1.0f;
    output = std::move(next);
    return result;
}
}
