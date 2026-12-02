// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11InputLayout.h"

#include <cstdio>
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

static HRESULT CreateConstants(ID3D11Device &device, UINT byteWidth, ComPtr<ID3D11Buffer> &buffer)
{
    const D3D11_BUFFER_DESC desc = {byteWidth, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    return device.CreateBuffer(&desc, nullptr, buffer.GetAddressOf());
}

static HRESULT CompileShader(const char *entry, const char *profile, UINT extraFlags,
                             ComPtr<ID3DBlob> &bytecode, ComPtr<ID3DBlob> &diagnostics)
{
    ComPtr<ID3DBlob> compiled;
    ComPtr<ID3DBlob> messages;
    const HRESULT result = D3DCompile(PositionDiffuseUVShader, sizeof(PositionDiffuseUVShader) - 1,
        "DX11FixedFunctionVertex", nullptr, nullptr, entry, profile, D3DCOMPILE_ENABLE_STRICTNESS | extraFlags, 0,
        compiled.GetAddressOf(), messages.GetAddressOf());
    diagnostics = std::move(messages);
    if (SUCCEEDED(result))
        bytecode = std::move(compiled);
    return result;
}

HRESULT Compile(const char *entry, const char *profile, ComPtr<ID3DBlob> &bytecode,
                ComPtr<ID3DBlob> &diagnostics)
{
    return CompileShader(entry, profile, 0, bytecode, diagnostics);
}

static bool NeedsUnoptimizedTextureStages(ID3D11Device &device)
{
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC desc = {};
    if (FAILED(device.QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()))) ||
        FAILED(dxgiDevice->GetAdapter(adapter.GetAddressOf())) ||
        FAILED(adapter->GetDesc(&desc)))
        return false;

    // The optimized shader corrupts textured draws on the tested GeForce GTX 650.
    return desc.VendorId == 0x10de && desc.DeviceId == 0x0fc6;
}

HRESULT TextureStageProgram::Create(ID3D11Device &device, ComPtr<ID3DBlob> &diagnostics)
{
    const bool skipOptimization = NeedsUnoptimizedTextureStages(device);
    if (skipOptimization)
        std::fputs("DX11 Renderer: using unoptimized texture stages on GeForce GTX 650\n", stderr);

    ComPtr<ID3DBlob> code;
    const UINT extraFlags = skipOptimization ? D3DCOMPILE_SKIP_OPTIMIZATION : 0;
    HRESULT result = CompileShader("OutputTextureStages", "ps_5_0", extraFlags, code, diagnostics);
    if (FAILED(result))
        return result;

    ComPtr<ID3D11PixelShader> nextShader;
    result = device.CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                      nextShader.GetAddressOf());
    if (FAILED(result))
        return result;

    ComPtr<ID3D11Buffer> nextConstants;
    result = CreateConstants(device, sizeof(TextureStageConstants), nextConstants);
    if (FAILED(result))
        return result;

    shader = std::move(nextShader);
    constants = std::move(nextConstants);
    uploadedStages.Invalidate();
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

HRESULT WorldProgram::Create(ID3D11Device &device, WorldLayout kind, const RenderBuffers::VertexLayout &vertices,
                             ComPtr<ID3DBlob> &diagnostics)
{
    struct Sources
    {
        const char *entry;
        decltype(&DX11Input::CreatePositionDiffuseLayout) createLayout;
        bool readNormal;
    };
    constexpr Sources sources[] = {
        {"TransformPositionDiffuse", DX11Input::CreatePositionDiffuseLayout, false},
        {"TransformPositionDiffuseSingleUV", DX11Input::CreatePositionDiffuseUVLayout, false},
        {"TransformPositionDiffuseUV", DX11Input::CreatePositionDiffuseUV2Layout, false},
        {"TransformLitPositionUV", DX11Input::CreateLitPositionUVLayout, true},
        {"TransformLitPositionDiffuseUV", DX11Input::CreateLitPositionDiffuseUV2Layout, true},
        {"TransformTree", DX11Input::CreateTreePositionDiffuseUVLayout, true},
        {"TransformPosition", DX11Input::CreatePositionLayout, false},
        {"TransformScreenDiffuse", DX11Input::CreateTransformedPositionDiffuseLayout, false}
    };
    const auto index = static_cast<unsigned>(kind);
    if (index >= sizeof(sources) / sizeof(sources[0]))
        return E_INVALIDARG;
    const auto &source = sources[index];
    ComPtr<ID3DBlob> code;
    HRESULT result = Compile(source.entry, "vs_5_0", code, diagnostics);
    if (FAILED(result))
        return result;

    WorldProgram next;
    result = device.CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                       next.shader.GetAddressOf());
    if (SUCCEEDED(result))
    {
        auto inputs = vertices;
        if (!source.readNormal)
        {
            // Staged particle and trail vertices share the skinned mesh stride.
            // Their unlit shader does not read the normal in that stream.
            inputs.count = 0;
            for (unsigned i = 0; i < vertices.count; ++i)
                if (vertices.attributes[i].semantic != RenderBuffers::Semantic::Normal)
                    inputs.attributes[inputs.count++] = vertices.attributes[i];
        }
        result = source.createLayout(device, inputs, code->GetBufferPointer(), code->GetBufferSize(), next.layout);
    }
    if (SUCCEEDED(result))
        result = CreateConstants(device, sizeof(TransformConstants), next.transforms);
    if (SUCCEEDED(result))
        result = CreateConstants(device, sizeof(FogConstants), next.fog);
    if (SUCCEEDED(result))
        result = CreateConstants(device, sizeof(TextureCoordinateConstants), next.coordinates);
    if (SUCCEEDED(result) && (kind == WorldLayout::LitUV || kind == WorldLayout::LitColorUV2))
        result = CreateConstants(device, sizeof(LightingConstants), next.lights);
    if (SUCCEEDED(result) && kind == WorldLayout::Tree)
        result = CreateConstants(device, sizeof(TreeConstants), next.trees);
    if (SUCCEEDED(result) && kind == WorldLayout::ScreenColor)
        result = CreateConstants(device, sizeof(ScreenSpaceConstants), next.screen);
    if (SUCCEEDED(result))
        *this = std::move(next);
    return result;
}

HRESULT WorldProgram::Bind(ID3D11DeviceContext &context, const WorldConstants &values) const
{
    if (!shader || !layout)
        return E_UNEXPECTED;
    if (!MatchesContext(*shader.Get(), context))
        return E_INVALIDARG;

    uploadedTransforms.UploadIfChanged(context, *transforms.Get(), values.transforms);
    uploadedFog.UploadIfChanged(context, *fog.Get(), values.fog);
    uploadedCoordinates.UploadIfChanged(context, *coordinates.Get(), values.coordinates);
    if (lights)
        uploadedLights.UploadIfChanged(context, *lights.Get(), values.lights);

    if (screen)
    {
        uploadedScreen.UploadIfChanged(context, *screen.Get(), values.screen);
        auto *screenBuffer = screen.Get();
        context.VSSetConstantBuffers(4, 1, &screenBuffer);
    }

    if (trees)
    {
        uploadedTrees.UploadIfChanged(context, *trees.Get(), values.trees);
        auto *treeBuffer = trees.Get();
        context.VSSetConstantBuffers(7, 1, &treeBuffer);
    }

    auto *transformBuffer = transforms.Get();
    auto *fogBuffer = fog.Get();
    auto *uvBuffer = coordinates.Get();
    auto *lightBuffer = lights.Get();
    context.VSSetConstantBuffers(0, 1, &transformBuffer);
    context.VSSetConstantBuffers(2, 1, &fogBuffer);
    context.VSSetConstantBuffers(3, 1, &lightBuffer);
    context.VSSetConstantBuffers(5, 1, &uvBuffer);
    context.PSSetConstantBuffers(2, 1, &fogBuffer);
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

    uploadedStages.UploadIfChanged(context, *constants.Get(), stages);
    auto *buffer = constants.Get();
    context.PSSetConstantBuffers(1, 1, &buffer);
    context.PSSetShader(shader.Get(), nullptr, 0);
    return S_OK;
}
}
