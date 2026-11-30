// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11FixedFunctionVertex.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace DX11FixedFunction
{
HRESULT Compile(const char *entry, const char *profile, Microsoft::WRL::ComPtr<ID3DBlob> &bytecode,
                Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics);

// Pixel program for the translated legacy texture stages. Vertex layout,
// sampler selection and resource binding are supplied by the draw pass.
class TextureStageProgram
{
public:
    HRESULT Create(ID3D11Device &device, Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics);
    HRESULT Bind(ID3D11DeviceContext &context, const TextureStageConstants &stages) const;

private:
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants;
};
}
