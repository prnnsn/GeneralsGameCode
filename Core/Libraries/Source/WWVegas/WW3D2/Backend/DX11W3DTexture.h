// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <d3d11.h>
#include <wrl/client.h>

class TextureClass;
namespace DX11Textures { class StagedTexture2D; }

namespace DX11Textures
{
// Render-thread operations. Failed upload or bind preserves the previous state.
HRESULT PublishW3DTexture2D(ID3D11Device &device, StagedTexture2D &staged, TextureClass &texture);
HRESULT BindW3DTexture2D(ID3D11DeviceContext &context, UINT slot, const TextureClass &texture);
HRESULT GetW3DTexture2D(const TextureClass &texture, Microsoft::WRL::ComPtr<ID3D11Texture2D> &output);
}
