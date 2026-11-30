// SPDX-License-Identifier: GPL-3.0-or-later
#include "DX11StartupCheck.h"
#include "WW3D2/Backend/DX11Backend.h"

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

    DX11Backend::Device device;
    const auto initialized = device.Initialize(window, width, height, warp);
    if (FAILED(initialized.code))
        return StartupFailure(initialized.failedOperation, initialized.code);

    HRESULT result = device.BeginFrame();
    if (FAILED(result))
        return StartupFailure("begin frame", result);

    const float clearColor[] = {0.08f, 0.20f, 0.32f, 1.0f};
    result = device.Clear(clearColor, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    if (FAILED(result))
        return StartupFailure("clear targets", result);

    result = injectFailure ? E_ABORT : device.Present(0);
    if (result != S_OK)
        return StartupFailure(injectFailure ? "injected failure before Present" : "Present", result);

    std::printf("DX11 startup check passed (feature level 0x%x, Present S_OK)\n",
                static_cast<unsigned int>(device.FeatureLevel()));
    return 0;
}
