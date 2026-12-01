// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RenderTargets.h"

#include <utility>

namespace DX11Targets
{
using Microsoft::WRL::ComPtr;

static HRESULT CreateTexture(ID3D11Device &device, UINT width, UINT height, DXGI_FORMAT format,
                             UINT bind, ComPtr<ID3D11Texture2D> &output)
{
    if (!width || !height || width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        return E_INVALIDARG;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.Format = format;
    desc.BindFlags = bind;
    ComPtr<ID3D11Texture2D> texture;
    const HRESULT result = device.CreateTexture2D(&desc, nullptr, texture.GetAddressOf());
    if (SUCCEEDED(result))
        output = std::move(texture);
    return result;
}

HRESULT CreateColor(ID3D11Device &device, const RenderTargets::ColorDesc &color, ComPtr<ID3D11Texture2D> &output)
{
    if (color.format != WW3D_FORMAT_A8R8G8B8 || color.samples != 1)
        return E_INVALIDARG;
    return CreateTexture(device, color.width, color.height, DXGI_FORMAT_B8G8R8A8_UNORM,
                         D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, output);
}

HRESULT CreateDepth(ID3D11Device &device, const RenderTargets::DepthDesc &depth, ComPtr<ID3D11Texture2D> &output)
{
    if (depth.format != WW3D_ZFORMAT_D24S8 || depth.samples != 1)
        return E_INVALIDARG;
    return CreateTexture(device, depth.width, depth.height, DXGI_FORMAT_D24_UNORM_S8_UINT, D3D11_BIND_DEPTH_STENCIL, output);
}

HRESULT Attach(ID3D11Device &device, ID3D11Texture2D &color, ID3D11Texture2D &depth, TargetSet &output)
{
    D3D11_TEXTURE2D_DESC colorDesc = {}, depthDesc = {};
    color.GetDesc(&colorDesc);
    depth.GetDesc(&depthDesc);
    ComPtr<ID3D11Device> colorDevice, depthDevice;
    color.GetDevice(colorDevice.GetAddressOf());
    depth.GetDevice(depthDevice.GetAddressOf());
    if (colorDevice.Get() != &device || depthDevice.Get() != &device ||
        (colorDesc.Format != DXGI_FORMAT_B8G8R8A8_UNORM && colorDesc.Format != DXGI_FORMAT_R8G8B8A8_UNORM) ||
        depthDesc.Format != DXGI_FORMAT_D24_UNORM_S8_UINT ||
        colorDesc.MipLevels != 1 || depthDesc.MipLevels != 1 || colorDesc.ArraySize != 1 || depthDesc.ArraySize != 1 ||
        colorDesc.SampleDesc.Count != 1 || depthDesc.SampleDesc.Count != 1 ||
        !(colorDesc.BindFlags & D3D11_BIND_RENDER_TARGET) || !(depthDesc.BindFlags & D3D11_BIND_DEPTH_STENCIL) ||
        colorDesc.Width != depthDesc.Width || colorDesc.Height != depthDesc.Height)
        return E_INVALIDARG;

    TargetSet next;
    HRESULT result = device.CreateRenderTargetView(&color, nullptr, next.rtv.GetAddressOf());
    if (SUCCEEDED(result))
        result = device.CreateDepthStencilView(&depth, nullptr, next.dsv.GetAddressOf());
    if (FAILED(result))
        return result;

    next.color = &color;
    next.depth = &depth;
    next.viewport = {0, 0, static_cast<float>(colorDesc.Width), static_cast<float>(colorDesc.Height), 0, 1};
    output = std::move(next);
    return S_OK;
}

HRESULT Create(ID3D11Device &device, const RenderTargets::ColorDesc &color,
               const RenderTargets::DepthDesc &depth, const RenderTargets::Viewport &viewport,
               TargetSet &output)
{
    if (color.width != depth.width || color.height != depth.height || !RenderTargets::ValidViewport(color, viewport))
        return E_INVALIDARG;
    ComPtr<ID3D11Texture2D> colorResource, depthResource;
    HRESULT result = CreateColor(device, color, colorResource);
    if (SUCCEEDED(result))
        result = CreateDepth(device, depth, depthResource);
    if (SUCCEEDED(result))
        result = Attach(device, *colorResource.Get(), *depthResource.Get(), output);
    if (SUCCEEDED(result))
        output.viewport = {static_cast<float>(viewport.x), static_cast<float>(viewport.y),
                           static_cast<float>(viewport.width), static_cast<float>(viewport.height),
                           viewport.min_depth, viewport.max_depth};
    return result;
}

HRESULT CreateBackBufferTargets(ID3D11Device &device, ID3D11Texture2D &back_buffer, TargetSet &output)
{
    D3D11_TEXTURE2D_DESC desc = {};
    back_buffer.GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM)
        return E_INVALIDARG;

    ComPtr<ID3D11Texture2D> depth;
    const HRESULT result = CreateDepth(device, {desc.Width, desc.Height, WW3D_ZFORMAT_D24S8, 1}, depth);
    return SUCCEEDED(result) ? Attach(device, back_buffer, *depth.Get(), output) : result;
}
}
