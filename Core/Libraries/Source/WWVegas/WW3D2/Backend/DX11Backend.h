// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SwapChain.h"
#include "WW3D2/RenderTexture.h"

namespace DX11Textures { class LoadDevice; }
namespace DX11Draw { class Render2DPass; }
namespace DX11States { class Cache; }
namespace RenderReadback { struct Image; }
struct RenderViewport;
struct Render2DTriangles;
class ShaderClass;
class TextureClass;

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
    Device();
    ~Device();
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;

    DeviceInitResult Initialize(HWND window, UINT width, UINT height, bool warp = false, bool debug = false);
    DeviceInitResult Resize(UINT width, UINT height);
    void Shutdown();

    HRESULT DeviceStatus() const;
    HRESULT BeginFrame();
    HRESULT SetTarget(ID3D11Texture2D &color, ID3D11Texture2D *depth = nullptr);
    HRESULT RestoreDefaultTarget();
    HRESULT SetViewport(const RenderViewport &viewport) const;
    HRESULT Draw2D(const Render2DTriangles &batch, const RenderViewport &viewport,
                   const ShaderClass &shader, TextureClass *texture, bool grayscale) const;
    HRESULT Clear(const float *color, UINT depthStencilFlags, float depth, UINT8 stencil);
    HRESULT Present(UINT syncInterval);
    HRESULT ReadBackBuffer(RenderReadback::Image &image) const;

    D3D_FEATURE_LEVEL FeatureLevel() const { return gpu.feature_level; }
    bool DebugLayerUnavailable() const { return gpu.debug_layer_unavailable; }
    bool IsRenderThread() const { return renderThread == GetCurrentThreadId(); }
    UINT Width() const { return static_cast<UINT>(targets.viewport.Width); }
    UINT Height() const { return static_cast<UINT>(targets.viewport.Height); }
    const DX11Targets::TargetSet &ActiveTargets() const { return offscreen.rtv ? offscreen : targets; }
    ID3D11Texture2D *BackBuffer() const { return targets.color.Get(); }
    // Native access stays inside the DX11 implementation. Both pointers are
    // borrowed until Shutdown.
    ID3D11Device *NativeDevice() const { return gpu.device.Get(); }
    ID3D11DeviceContext *ImmediateContext() const { return gpu.context.Get(); }
    DX11States::Cache &StateCache() const { return *stateCache; }

private:
    friend class DX11Textures::LoadDevice;

    DX11Presentation::DeviceSwapChain gpu;
    DX11Targets::TargetSet targets;
    DX11Targets::TargetSet offscreen;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> implicitDepth;
    DWORD renderThread = 0;
    mutable RenderTextures::ResidentTexture missingTexture;
    mutable RenderTextures::Texture2DDesc missingDesc = {};
    std::unique_ptr<DX11States::Cache> stateCache;
    mutable std::unique_ptr<DX11Draw::Render2DPass> pass2D;
};
}
