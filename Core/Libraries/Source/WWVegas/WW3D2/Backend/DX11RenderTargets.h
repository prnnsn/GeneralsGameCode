// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <d3d11.h>
#include <wrl/client.h>
#include "WW3D2/RenderTargetDesc.h"

namespace DX11Targets
{
struct TargetSet
{
    Microsoft::WRL::ComPtr<ID3D11Texture2D> color;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> depth;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> dsv;
    D3D11_VIEWPORT viewport = {};
};

// Initial DX11 profile: matching single-sample BGRA and D24S8 allocations.
HRESULT Create(ID3D11Device &device, const RenderTargets::ColorDesc &color,
               const RenderTargets::DepthDesc &depth, const RenderTargets::Viewport &viewport,
               TargetSet &output);

// Pairs a single-sample RGBA swap-chain buffer with matching D24S8 depth.
// Release the returned targets before resizing the swap chain.
HRESULT CreateBackBufferTargets(ID3D11Device &device, ID3D11Texture2D &back_buffer, TargetSet &output);
}
