// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11Backend.h"

#include <utility>

namespace DX11Backend
{
Device::~Device()
{
    Shutdown();
}

DeviceInitResult Device::Initialize(HWND window, UINT width, UINT height, bool warp, bool debug)
{
    if (gpu.device)
        return {E_UNEXPECTED, "initialize an open device"};

    DX11Presentation::DeviceSwapChain nextGpu;
    HRESULT result = DX11Presentation::Create(window, width, height, warp, debug, nextGpu);
    if (FAILED(result))
        return {result, "create device and swap chain"};

    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    result = nextGpu.swap_chain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
    if (FAILED(result))
        return {result, "get swap-chain buffer"};

    DX11Targets::TargetSet nextTargets;
    result = DX11Targets::CreateBackBufferTargets(*nextGpu.device.Get(), *backBuffer.Get(), nextTargets);
    if (FAILED(result))
        return {result, "create color and depth targets"};

    gpu = std::move(nextGpu);
    targets = std::move(nextTargets);
    return {S_OK, nullptr};
}

void Device::Shutdown()
{
    if (gpu.context)
        gpu.context->ClearState();
    targets = {};
    gpu.swap_chain.Reset();
    if (gpu.context)
        gpu.context->Flush();
    gpu = {};
}

HRESULT Device::DeviceStatus() const
{
    return gpu.device ? gpu.device->GetDeviceRemovedReason() : E_UNEXPECTED;
}

HRESULT Device::BeginFrame()
{
    const HRESULT result = DeviceStatus();
    if (FAILED(result))
        return result;
    auto *color = targets.rtv.Get();
    gpu.context->OMSetRenderTargets(1, &color, targets.dsv.Get());
    gpu.context->RSSetViewports(1, &targets.viewport);
    return S_OK;
}

HRESULT Device::Clear(const float *color, UINT depthStencilFlags, float depth, UINT8 stencil)
{
    if (!gpu.context)
        return E_UNEXPECTED;
    if (color)
        gpu.context->ClearRenderTargetView(targets.rtv.Get(), color);
    if (depthStencilFlags)
        gpu.context->ClearDepthStencilView(targets.dsv.Get(), depthStencilFlags, depth, stencil);
    return S_OK;
}

HRESULT Device::Present(UINT syncInterval)
{
    if (!gpu.swap_chain)
        return E_UNEXPECTED;
    return gpu.swap_chain->Present(syncInterval, 0);
}
}
