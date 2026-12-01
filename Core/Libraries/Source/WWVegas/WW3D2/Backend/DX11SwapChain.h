// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <d3d11.h>
#include <wrl/client.h>

namespace DX11Presentation
{
inline constexpr DXGI_FORMAT BackBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;

struct DeviceSwapChain
{
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<IDXGISwapChain> swap_chain;
    D3D_FEATURE_LEVEL feature_level = {};
    bool debug_layer_unavailable = false;
};

// Creates a windowed, single-sample DX11.0 device and swap chain. Output is
// published only on success and must have no device, context or swap chain.
HRESULT Create(HWND window, UINT width, UINT height, bool warp, bool debug, DeviceSwapChain &output);
}
