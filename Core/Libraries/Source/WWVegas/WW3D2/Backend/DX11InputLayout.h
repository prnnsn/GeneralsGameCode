// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <d3d11.h>
#include <wrl/client.h>

#include "WW3D2/RenderBuffer.h"

namespace DX11Input
{
// COLOR0 is normalized BGRA in register order. The shader swizzles it to RGBA.
HRESULT CreatePositionLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                             const void *shader, std::size_t shaderBytes,
                             Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);

HRESULT CreatePositionDiffuseLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                    const void *shader, std::size_t shaderBytes,
                                    Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);
HRESULT CreatePositionDiffuseUVLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                      const void *shader, std::size_t shaderBytes,
                                      Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);
HRESULT CreatePositionDiffuseUV2Layout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                       const void *shader, std::size_t shaderBytes,
                                       Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);
HRESULT CreateLitPositionDiffuseUV2Layout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                          const void *shader, std::size_t shaderBytes,
                                          Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);
HRESULT CreateTreePositionDiffuseUVLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                          const void *shader, std::size_t shaderBytes,
                                          Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);
HRESULT CreateLitPositionUVLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                 const void *shader, std::size_t shaderBytes,
                                 Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);
HRESULT CreateTransformedPositionDiffuseLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                               const void *shader, std::size_t shaderBytes,
                                               Microsoft::WRL::ComPtr<ID3D11InputLayout> &output);
}
