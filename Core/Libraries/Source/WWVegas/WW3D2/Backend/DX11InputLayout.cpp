// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11InputLayout.h"

#include <utility>

namespace DX11Input
{
namespace
{
HRESULT CreateLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout, unsigned uvCount,
                     bool withNormal, bool transformed,
                     const void *shader, std::size_t shaderBytes,
                     Microsoft::WRL::ComPtr<ID3D11InputLayout> &output, bool withDiffuse = true)
{
    if (!shader || !shaderBytes || layout.count != 1 + uvCount + unsigned(withNormal) + unsigned(withDiffuse) ||
        !RenderBuffers::ValidLayout(layout))
        return E_INVALIDARG;

    D3D11_INPUT_ELEMENT_DESC elements[5] = {};
    for (unsigned i = 0; i < layout.count; ++i)
    {
        const auto &attribute = layout.attributes[i];
        auto &element = elements[i];
        switch (attribute.semantic)
        {
        case RenderBuffers::Semantic::Position:
            if (transformed)
                return E_INVALIDARG;
            element.SemanticName = "POSITION";
            element.Format = DXGI_FORMAT_R32G32B32_FLOAT;
            break;
        case RenderBuffers::Semantic::TransformedPosition:
            if (!transformed)
                return E_INVALIDARG;
            element.SemanticName = "POSITION";
            element.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
            break;
        case RenderBuffers::Semantic::Diffuse:
            if (!withDiffuse)
                return E_INVALIDARG;
            element.SemanticName = "COLOR";
            element.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            break;
        case RenderBuffers::Semantic::Normal:
            if (!withNormal)
                return E_INVALIDARG;
            element.SemanticName = "NORMAL";
            element.Format = DXGI_FORMAT_R32G32B32_FLOAT;
            break;
        case RenderBuffers::Semantic::TexCoord:
            if (attribute.semantic_index >= uvCount || attribute.type != RenderBuffers::ElementType::Float2)
                return E_INVALIDARG;
            element.SemanticName = "TEXCOORD";
            element.Format = DXGI_FORMAT_R32G32_FLOAT;
            break;
        default:
            return E_INVALIDARG;
        }
        element.SemanticIndex = attribute.semantic_index;
        element.AlignedByteOffset = attribute.byte_offset;
        element.InputSlotClass = D3D11_INPUT_PER_VERTEX_DATA;
    }

    Microsoft::WRL::ComPtr<ID3D11InputLayout> result;
    const HRESULT status = device.CreateInputLayout(elements, layout.count, shader, shaderBytes, result.GetAddressOf());
    if (SUCCEEDED(status))
        output = std::move(result);
    return status;
}
}

HRESULT CreatePositionLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                             const void *shader, std::size_t shaderBytes,
                             Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 0, false, false, shader, shaderBytes, output, false);
}

HRESULT CreatePositionDiffuseLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                    const void *shader, std::size_t shaderBytes,
                                    Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 0, false, false, shader, shaderBytes, output);
}

HRESULT CreatePositionDiffuseUVLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                      const void *shader, std::size_t shaderBytes,
                                      Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 1, false, false, shader, shaderBytes, output);
}

HRESULT CreatePositionDiffuseUV2Layout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                       const void *shader, std::size_t shaderBytes,
                                       Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 2, false, false, shader, shaderBytes, output);
}

HRESULT CreateLitPositionDiffuseUV2Layout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                          const void *shader, std::size_t shaderBytes,
                                          Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 2, true, false, shader, shaderBytes, output);
}

HRESULT CreateTreePositionDiffuseUVLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                          const void *shader, std::size_t shaderBytes,
                                          Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 1, true, false, shader, shaderBytes, output);
}

HRESULT CreateLitPositionUVLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                 const void *shader, std::size_t shaderBytes,
                                 Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 1, true, false, shader, shaderBytes, output, false);
}

HRESULT CreateTransformedPositionDiffuseLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                               const void *shader, std::size_t shaderBytes,
                                               Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    return CreateLayout(device, layout, 0, false, true, shader, shaderBytes, output);
}
}
