// SPDX-License-Identifier: GPL-3.0-or-later
#include "DX11StartupCheck.h"
#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SwapChain.h"

#include <cstdio>

static int StartupFailure(const char *operation, HRESULT result)
{
    std::fprintf(stderr, "DX11 startup check: %s failed (0x%08lx)\n",
                 operation, static_cast<unsigned long>(result));
    return 1;
}

int RunDX11StartupCheck(HWND window, bool warp, bool injectFailure)
{
    RECT client = {};
    if (!GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0)
        return StartupFailure("get window size", E_FAIL);

    const auto width = static_cast<UINT>(client.right);
    const auto height = static_cast<UINT>(client.bottom);
    const char *driver = warp ? "WARP" : "hardware";
    std::printf("Zero Hour DX11 startup check (%s, %ux%u)\n", driver, width, height);

    DX11Presentation::DeviceSwapChain gpu;
    HRESULT result = DX11Presentation::Create(window, width, height, warp, false, gpu);
    if (FAILED(result))
        return StartupFailure("create device and swap chain", result);

    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    result = gpu.swap_chain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
    if (FAILED(result))
        return StartupFailure("get swap-chain buffer", result);

    DX11Targets::TargetSet targets;
    result = DX11Targets::CreateBackBufferTargets(*gpu.device.Get(), *backBuffer.Get(), targets);
    if (FAILED(result))
        return StartupFailure("create color and depth targets", result);

    ID3D11RenderTargetView *color = targets.rtv.Get();
    gpu.context->OMSetRenderTargets(1, &color, targets.dsv.Get());
    gpu.context->RSSetViewports(1, &targets.viewport);
    const float clearColor[] = {0.08f, 0.20f, 0.32f, 1.0f};
    gpu.context->ClearRenderTargetView(color, clearColor);
    gpu.context->ClearDepthStencilView(targets.dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

    result = injectFailure ? E_ABORT : gpu.swap_chain->Present(0, 0);
    gpu.context->ClearState();
    gpu.context->Flush();
    if (result != S_OK)
        return StartupFailure(injectFailure ? "injected failure before Present" : "Present", result);

    std::printf("DX11 startup check passed (feature level 0x%x, Present S_OK)\n",
                static_cast<unsigned int>(gpu.feature_level));
    return 0;
}
