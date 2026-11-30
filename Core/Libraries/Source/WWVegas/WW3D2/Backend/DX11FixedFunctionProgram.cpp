// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11InputLayout.h"

#include <utility>

namespace DX11FixedFunction
{
using Microsoft::WRL::ComPtr;

static bool MatchesContext(ID3D11DeviceChild &resource, ID3D11DeviceContext &context)
{
    if (context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE)
        return false;
    ComPtr<ID3D11Device> owner;
    ComPtr<ID3D11Device> contextDevice;
    resource.GetDevice(owner.GetAddressOf());
    context.GetDevice(contextDevice.GetAddressOf());
    return owner.Get() == contextDevice.Get();
}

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

HRESULT ClipSpace2DProgram::Create(ID3D11Device &device, ComPtr<ID3DBlob> &diagnostics)
{
    ComPtr<ID3DBlob> code;
    HRESULT result = Compile("TransformClipSpace2D", "vs_5_0", code, diagnostics);
    if (FAILED(result))
        return result;
    const void *bytecode = code->GetBufferPointer();
    const auto bytes = code->GetBufferSize();

    ComPtr<ID3D11VertexShader> nextShader;
    result = device.CreateVertexShader(bytecode, bytes, nullptr, nextShader.GetAddressOf());
    if (FAILED(result))
        return result;
    ComPtr<ID3D11InputLayout> nextLayout;
    result = DX11Input::CreatePositionDiffuseUVLayout(device, ClipSpace2DLayout, bytecode, bytes, nextLayout);
    if (FAILED(result))
        return result;

    shader = std::move(nextShader);
    layout = std::move(nextLayout);
    return S_OK;
}

HRESULT ClipSpace2DProgram::Bind(ID3D11DeviceContext &context) const
{
    if (!shader || !layout)
        return E_UNEXPECTED;
    if (!MatchesContext(*shader.Get(), context))
        return E_INVALIDARG;
    context.IASetInputLayout(layout.Get());
    context.VSSetShader(shader.Get(), nullptr, 0);
    return S_OK;
}

HRESULT TextureStageProgram::Bind(ID3D11DeviceContext &context, const TextureStageConstants &stages) const
{
    if (!shader || !constants)
        return E_UNEXPECTED;
    if (!MatchesContext(*shader.Get(), context))
        return E_INVALIDARG;

    context.UpdateSubresource(constants.Get(), 0, nullptr, &stages, 0, 0);
    auto *buffer = constants.Get();
    context.PSSetConstantBuffers(1, 1, &buffer);
    context.PSSetShader(shader.Get(), nullptr, 0);
    return S_OK;
}
}
