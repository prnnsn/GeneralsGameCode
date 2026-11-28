// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11InputLayout.h"

#include <utility>

namespace DX11Input
{
HRESULT CreatePositionDiffuseLayout(ID3D11Device &device, const RenderBuffers::VertexLayout &layout,
                                    const void *shader, std::size_t shaderBytes,
                                    Microsoft::WRL::ComPtr<ID3D11InputLayout> &output)
{
    if (!shader || !shaderBytes || layout.count != 2 || !RenderBuffers::ValidLayout(layout))
        return E_INVALIDARG;

    D3D11_INPUT_ELEMENT_DESC elements[2] = {};
    for (unsigned i = 0; i < layout.count; ++i)
    {
        const auto &attribute = layout.attributes[i];
        auto &element = elements[i];
        switch (attribute.semantic)
        {
        case RenderBuffers::Semantic::Position:
            element.SemanticName = "POSITION";
            element.Format = DXGI_FORMAT_R32G32B32_FLOAT;
            break;
        case RenderBuffers::Semantic::Diffuse:
            element.SemanticName = "COLOR";
            element.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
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
