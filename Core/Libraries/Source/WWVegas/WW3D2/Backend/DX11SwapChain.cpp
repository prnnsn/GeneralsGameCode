// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11SwapChain.h"

#include <utility>

namespace DX11Presentation
{
HRESULT Create(HWND window, UINT width, UINT height, bool warp, bool debug, DeviceSwapChain &output)
{
    if (!window || !width || !height || output.device || output.context || output.swap_chain)
        return E_INVALIDARG;

    DXGI_SWAP_CHAIN_DESC desc = {};
    desc.BufferDesc.Width = width;
    desc.BufferDesc.Height = height;
    desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 1;
    desc.OutputWindow = window;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    DeviceSwapChain next;
    const D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    const D3D_DRIVER_TYPE driver = warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE;
    const auto create = [&](UINT flags)
    {
        return D3D11CreateDeviceAndSwapChain(nullptr, driver, nullptr, flags, &level, 1,
            D3D11_SDK_VERSION, &desc, next.swap_chain.ReleaseAndGetAddressOf(),
            next.device.ReleaseAndGetAddressOf(), &next.feature_level, next.context.ReleaseAndGetAddressOf());
    };

    HRESULT result = create(debug ? D3D11_CREATE_DEVICE_DEBUG : 0);
    if (debug && result == DXGI_ERROR_SDK_COMPONENT_MISSING)
    {
        next = {};
        next.debug_layer_unavailable = true;
        result = create(0);
    }
    if (FAILED(result))
        return result;
    if (!next.device || !next.context || !next.swap_chain)
        return E_UNEXPECTED;

    output = std::move(next);
    return result;
}
}
