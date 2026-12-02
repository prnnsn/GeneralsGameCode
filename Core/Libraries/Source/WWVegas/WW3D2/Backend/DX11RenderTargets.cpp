// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SwapChain.h"

#include <utility>

namespace DX11Targets
{
using Microsoft::WRL::ComPtr;
using DX11Presentation::BackBufferFormat;
constexpr DXGI_FORMAT DepthFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;

static HRESULT CreateTexture(ID3D11Device &device, UINT width, UINT height, DXGI_FORMAT format,
                             UINT bind, UINT samples, ComPtr<ID3D11Texture2D> &output)
{
    if (!width || !height || width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        return E_INVALIDARG;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = desc.ArraySize = 1;
    desc.SampleDesc.Count = samples;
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
                         D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 1, output);
}

HRESULT CreateDepth(ID3D11Device &device, const RenderTargets::DepthDesc &depth, ComPtr<ID3D11Texture2D> &output)
{
    if (depth.format != WW3D_ZFORMAT_D24S8 ||
        (depth.samples != 1 && depth.samples != 2 && depth.samples != 4 && depth.samples != 8))
        return E_INVALIDARG;
    return CreateTexture(device, depth.width, depth.height, DepthFormat, D3D11_BIND_DEPTH_STENCIL, depth.samples, output);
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
        depthDesc.Format != DepthFormat ||
        colorDesc.MipLevels != 1 || depthDesc.MipLevels != 1 || colorDesc.ArraySize != 1 || depthDesc.ArraySize != 1 ||
        colorDesc.SampleDesc.Count != depthDesc.SampleDesc.Count || colorDesc.SampleDesc.Quality != depthDesc.SampleDesc.Quality ||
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

unsigned SelectWindowSamples(ID3D11Device &device, unsigned requested)
{
    UINT support = 0;
    if (requested < 2 || FAILED(device.CheckFormatSupport(BackBufferFormat, &support)) ||
        !(support & D3D11_FORMAT_SUPPORT_MULTISAMPLE_RESOLVE))
        return 1;

    constexpr unsigned counts[] = {8, 4, 2};
    for (unsigned count : counts)
    {
        UINT colorQuality = 0, depthQuality = 0;
        if (count <= requested &&
            SUCCEEDED(device.CheckMultisampleQualityLevels(BackBufferFormat, count, &colorQuality)) && colorQuality &&
            SUCCEEDED(device.CheckMultisampleQualityLevels(DepthFormat, count, &depthQuality)) && depthQuality)
            return count;
    }
    return 1;
}

HRESULT CreateWindowTargets(ID3D11Device &device, UINT width, UINT height, unsigned samples, TargetSet &output)
{
    TargetSet next;
    HRESULT result = CreateDepth(device, {width, height, WW3D_ZFORMAT_D24S8, samples}, next.depth);
    if (SUCCEEDED(result) && samples > 1)
    {
        ComPtr<ID3D11Texture2D> color;
        result = CreateTexture(device, width, height, BackBufferFormat, D3D11_BIND_RENDER_TARGET, samples, color);
        if (SUCCEEDED(result))
            result = Attach(device, *color.Get(), *next.depth.Get(), next);
    }
    if (SUCCEEDED(result))
        output = std::move(next);
    return result;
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
    if (desc.Format != BackBufferFormat || desc.SampleDesc.Count != 1)
        return E_INVALIDARG;

    ComPtr<ID3D11Texture2D> depth;
    const HRESULT result = CreateDepth(device, {desc.Width, desc.Height, WW3D_ZFORMAT_D24S8, 1}, depth);
    return SUCCEEDED(result) ? Attach(device, back_buffer, *depth.Get(), output) : result;
}
}
