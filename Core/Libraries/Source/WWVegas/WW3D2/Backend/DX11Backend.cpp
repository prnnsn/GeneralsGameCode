// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11Render2D.h"
#include "WW3D2/Backend/DX11WorldDraw.h"

#include <new>
#include <utility>

namespace DX11Backend
{
static DeviceInitResult CreateDefaultTargets(DX11Presentation::DeviceSwapChain &gpu, DX11Targets::TargetSet &targets)
{
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    HRESULT result = gpu.swap_chain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
    if (FAILED(result))
        return {result, "get swap-chain buffer"};

    result = DX11Targets::CreateBackBufferTargets(*gpu.device.Get(), *backBuffer.Get(), targets);
    return {result, FAILED(result) ? "create color and depth targets" : nullptr};
}

Device::Device() = default;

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

    Microsoft::WRL::ComPtr<IDXGIFactory> factory;
    result = nextGpu.swap_chain->GetParent(IID_PPV_ARGS(factory.GetAddressOf()));
    if (FAILED(result))
        return {result, "get swap-chain factory"};
    result = factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
    if (FAILED(result))
        return {result, "disable DXGI fullscreen hotkey"};

    DX11Targets::TargetSet nextTargets;
    const auto created = CreateDefaultTargets(nextGpu, nextTargets);
    if (FAILED(created.code))
        return created;

    std::unique_ptr<DX11States::Cache> nextCache(new (std::nothrow) DX11States::Cache(*nextGpu.device.Get()));
    if (!nextCache)
        return {E_OUTOFMEMORY, "create DX11 state cache"};

    gpu = std::move(nextGpu);
    targets = std::move(nextTargets);
    stateCache = std::move(nextCache);
    renderThread = GetCurrentThreadId();
    return {S_OK, nullptr};
}

DeviceInitResult Device::Resize(UINT width, UINT height)
{
    if (!gpu.device)
        return {E_UNEXPECTED, "resize a closed DX11 device"};
    if (!width || !height || width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        return {E_INVALIDARG, "validate DX11 back-buffer dimensions"};

    const HRESULT status = gpu.device->GetDeviceRemovedReason();
    if (FAILED(status))
        return {status, "resize a removed DX11 device"};
    if (Width() == width && Height() == height)
        return {S_OK, nullptr};
    if (offscreen.rtv)
        return {DXGI_ERROR_INVALID_CALL, "resize while rendering to a texture"};

    gpu.context->ClearState();
    targets = {};
    gpu.context->Flush();
    const HRESULT result = gpu.swap_chain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(result))
    {
        // DXGI still owns the original buffers if it rejected the resize.
        CreateDefaultTargets(gpu, targets);
        return {result, "resize swap-chain buffers"};
    }
    return CreateDefaultTargets(gpu, targets);
}

void Device::Shutdown()
{
    if (gpu.context)
        gpu.context->ClearState();
    pass2D.reset();
    drawnTextures = {};
    worldPass.reset();
    world = {};
    stateCache.reset();
    missingTexture.Reset();
    missingDesc = {};
    offscreen = {};
    implicitDepth.Reset();
    targets = {};
    gpu.swap_chain.Reset();
    if (gpu.context)
        gpu.context->Flush();
    gpu = {};
    renderThread = 0;
}

HRESULT Device::DeviceStatus() const
{
    if (!gpu.device)
        return E_UNEXPECTED;
    const HRESULT result = gpu.device->GetDeviceRemovedReason();
    if (FAILED(result))
        return result;
    return targets.rtv && targets.dsv ? S_OK : E_UNEXPECTED;
}

HRESULT Device::BeginFrame()
{
    if (!IsRenderThread())
        return E_UNEXPECTED;
    const HRESULT result = DeviceStatus();
    if (FAILED(result))
        return result;
    const auto &active = ActiveTargets();
    auto *color = active.rtv.Get();
    gpu.context->OMSetRenderTargets(1, &color, active.dsv.Get());
    gpu.context->RSSetViewports(1, &active.viewport);
    return S_OK;
}

HRESULT Device::SetTarget(ID3D11Texture2D &color, ID3D11Texture2D *depth)
{
    if (!IsRenderThread())
        return E_UNEXPECTED;
    const HRESULT status = DeviceStatus();
    if (FAILED(status))
        return status;

    D3D11_TEXTURE2D_DESC desc = {};
    color.GetDesc(&desc);
    if (&color == targets.color.Get() || !(desc.BindFlags & D3D11_BIND_RENDER_TARGET))
        return E_INVALIDARG;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> nextDepth;
    if (!depth)
    {
        if (desc.Width == Width() && desc.Height == Height())
            depth = targets.depth.Get();
        else
        {
            D3D11_TEXTURE2D_DESC scratch = {};
            if (implicitDepth)
                implicitDepth->GetDesc(&scratch);
            if (desc.Width == scratch.Width && desc.Height == scratch.Height)
                depth = implicitDepth.Get();
            else
            {
                const HRESULT result = DX11Targets::CreateDepth(*NativeDevice(),
                    {desc.Width, desc.Height, WW3D_ZFORMAT_D24S8, 1}, nextDepth);
                if (FAILED(result))
                    return result;
                depth = nextDepth.Get();
            }
        }
    }

    if (offscreen.color.Get() != &color || offscreen.depth.Get() != depth)
    {
        DX11Targets::TargetSet next;
        const HRESULT result = DX11Targets::Attach(*NativeDevice(), color, *depth, next);
        if (FAILED(result))
            return result;
        if (nextDepth)
            implicitDepth = std::move(nextDepth);
        offscreen = std::move(next);
    }

    // Drop aliases before binding the color resource for writing. Other
    // shader resources remain bound and do not have to be reapplied.
    ID3D11ShaderResourceView *bound[Renderer::TextureStageCount] = {};
    gpu.context->PSGetShaderResources(0, Renderer::TextureStageCount, bound);
    for (unsigned slot = 0; slot < Renderer::TextureStageCount; ++slot)
    {
        if (!bound[slot])
            continue;
        Microsoft::WRL::ComPtr<ID3D11Resource> resource;
        bound[slot]->GetResource(resource.GetAddressOf());
        bound[slot]->Release();
        if (resource.Get() == &color)
        {
            ID3D11ShaderResourceView *empty = nullptr;
            gpu.context->PSSetShaderResources(slot, 1, &empty);
        }
    }
    return BeginFrame();
}

HRESULT Device::RestoreDefaultTarget()
{
    if (!IsRenderThread())
        return E_UNEXPECTED;
    const HRESULT status = DeviceStatus();
    if (FAILED(status))
        return status;
    offscreen = {};
    return BeginFrame();
}

HRESULT Device::Clear(const float *color, UINT depthStencilFlags, float depth, UINT8 stencil)
{
    const HRESULT status = DeviceStatus();
    if (FAILED(status))
        return status;
    const auto &active = ActiveTargets();
    if (color)
        gpu.context->ClearRenderTargetView(active.rtv.Get(), color);
    if (depthStencilFlags)
        gpu.context->ClearDepthStencilView(active.dsv.Get(), depthStencilFlags, depth, stencil);
    return S_OK;
}

HRESULT Device::SetViewport(const RenderViewport &viewport) const
{
    if (!IsRenderThread())
        return E_UNEXPECTED;
    constexpr unsigned bound = D3D11_VIEWPORT_BOUNDS_MAX;
    if (!viewport.width || !viewport.height || viewport.x > bound || viewport.y > bound ||
        viewport.width > bound - viewport.x || viewport.height > bound - viewport.y ||
        !(viewport.min_z >= 0.0f && viewport.min_z <= viewport.max_z && viewport.max_z <= 1.0f))
        return E_INVALIDARG;

    const D3D11_VIEWPORT native = {static_cast<float>(viewport.x), static_cast<float>(viewport.y),
                                  static_cast<float>(viewport.width), static_cast<float>(viewport.height),
                                  viewport.min_z, viewport.max_z};
    gpu.context->RSSetViewports(1, &native);
    return S_OK;
}

HRESULT Device::Present(UINT syncInterval)
{
    const HRESULT status = DeviceStatus();
    if (FAILED(status))
        return status;
    return gpu.swap_chain->Present(syncInterval, 0);
}
}
