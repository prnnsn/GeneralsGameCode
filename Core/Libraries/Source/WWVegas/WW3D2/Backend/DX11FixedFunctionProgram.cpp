// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11FixedFunctionProgram.h"

#include <utility>

namespace DX11FixedFunction
{
using Microsoft::WRL::ComPtr;

HRESULT Compile(const char *entry, const char *profile, ComPtr<ID3DBlob> &bytecode,
                ComPtr<ID3DBlob> &diagnostics)
{
    ComPtr<ID3DBlob> compiled;
    ComPtr<ID3DBlob> messages;
    const HRESULT result = D3DCompile(PositionDiffuseUVShader, sizeof(PositionDiffuseUVShader) - 1,
        "DX11FixedFunctionVertex", nullptr, nullptr, entry, profile, D3DCOMPILE_ENABLE_STRICTNESS, 0,
        compiled.GetAddressOf(), messages.GetAddressOf());
    diagnostics = std::move(messages);
    if (SUCCEEDED(result))
        bytecode = std::move(compiled);
    return result;
}

HRESULT TextureStageProgram::Create(ID3D11Device &device, ComPtr<ID3DBlob> &diagnostics)
{
    ComPtr<ID3DBlob> code;
    HRESULT result = Compile("OutputTextureStages", "ps_5_0", code, diagnostics);
    if (FAILED(result))
        return result;

    ComPtr<ID3D11PixelShader> nextShader;
    result = device.CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                      nextShader.GetAddressOf());
    if (FAILED(result))
        return result;

    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = sizeof(TextureStageConstants);
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ComPtr<ID3D11Buffer> nextConstants;
    result = device.CreateBuffer(&desc, nullptr, nextConstants.GetAddressOf());
    if (FAILED(result))
        return result;

    shader = std::move(nextShader);
    constants = std::move(nextConstants);
    return S_OK;
}

HRESULT TextureStageProgram::Bind(ID3D11DeviceContext &context, const TextureStageConstants &stages) const
{
    if (!shader || !constants)
        return E_UNEXPECTED;
    if (context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE)
        return E_INVALIDARG;

    ComPtr<ID3D11Device> owner;
    ComPtr<ID3D11Device> contextDevice;
    shader->GetDevice(owner.GetAddressOf());
    context.GetDevice(contextDevice.GetAddressOf());
    if (owner.Get() != contextDevice.Get())
        return E_INVALIDARG;

    context.UpdateSubresource(constants.Get(), 0, nullptr, &stages, 0, 0);
    auto *buffer = constants.Get();
    context.PSSetConstantBuffers(1, 1, &buffer);
    context.PSSetShader(shader.Get(), nullptr, 0);
    return S_OK;
}
}
