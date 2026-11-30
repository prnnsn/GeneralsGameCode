// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SwapChain.h"

namespace DX11Backend
{
struct DeviceInitResult
{
    HRESULT code;
    const char *failedOperation;
};

// Window, device and default targets for one DX11 renderer. Context operations
// and destruction belong to the render thread.
class Device
{
public:
    Device() = default;
    ~Device();
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;

    DeviceInitResult Initialize(HWND window, UINT width, UINT height, bool warp = false, bool debug = false);
    DeviceInitResult Resize(UINT width, UINT height);
    void Shutdown();

    HRESULT DeviceStatus() const;
    HRESULT BeginFrame();
    HRESULT Clear(const float *color, UINT depthStencilFlags, float depth, UINT8 stencil);
    HRESULT Present(UINT syncInterval);

    D3D_FEATURE_LEVEL FeatureLevel() const { return gpu.feature_level; }
    bool DebugLayerUnavailable() const { return gpu.debug_layer_unavailable; }
    UINT Width() const { return static_cast<UINT>(targets.viewport.Width); }
    UINT Height() const { return static_cast<UINT>(targets.viewport.Height); }
    // Native access stays inside the DX11 implementation. Both pointers are
    // borrowed until Shutdown.
    ID3D11Device *NativeDevice() const { return gpu.device.Get(); }
    ID3D11DeviceContext *ImmediateContext() const { return gpu.context.Get(); }

private:
    DX11Presentation::DeviceSwapChain gpu;
    DX11Targets::TargetSet targets;
};
}
