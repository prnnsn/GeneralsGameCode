// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11IndexedDraw.h"
#include "WW3D2/Backend/DX11ImmutableBuffer.h"

#include <utility>

namespace DX11Draw
{
HRESULT ImmutableGeometry::Create(ID3D11Device &device, const ImmutableBufferSource &vertices,
                                  const ImmutableBufferSource &indices)
{
    using namespace RenderBuffers;
    if (vertices.desc.role != Role::Vertex || indices.desc.role != Role::Index)
        return E_INVALIDARG;

    Microsoft::WRL::ComPtr<ID3D11Buffer> nextVertices;
    HRESULT result = DX11Buffers::CreateImmutableBuffer(device, vertices.desc, vertices.data,
                                                        vertices.byteCount, nextVertices);
    if (FAILED(result))
        return result;

    Microsoft::WRL::ComPtr<ID3D11Buffer> nextIndices;
    result = DX11Buffers::CreateImmutableBuffer(device, indices.desc, indices.data, indices.byteCount, nextIndices);
    if (FAILED(result))
        return result;

    vertexBuffer = std::move(nextVertices);
    indexBuffer = std::move(nextIndices);
    vertexCount = vertices.desc.element_count;
    indexCount = indices.desc.element_count;
    layout = vertices.desc.layout;
    return S_OK;
}

IndexedGeometry ImmutableGeometry::Borrow() const
{
    return {vertexBuffer.Get(), indexBuffer.Get(), vertexCount, indexCount, layout.stride_bytes};
}

bool SubmitIndexed(ID3D11DeviceContext &context, const IndexedGeometry &geometry,
                   const RenderBuffers::DrawOffsets &offsets, RenderBuffers::Topology topology,
                   std::uint32_t primitiveCount, std::uint32_t minVertex, std::uint32_t vertexCount)
{
    using namespace RenderBuffers;
    D3D11_PRIMITIVE_TOPOLOGY native;
    switch (topology)
    {
    case Topology::PointList: native = D3D11_PRIMITIVE_TOPOLOGY_POINTLIST; break;
    case Topology::LineList: native = D3D11_PRIMITIVE_TOPOLOGY_LINELIST; break;
    case Topology::LineStrip: native = D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP; break;
    case Topology::TriangleList: native = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST; break;
    case Topology::TriangleStrip: native = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP; break;
    default: return false;
    }

    if (!geometry.vertices || !geometry.indices || !geometry.vertexStride ||
        geometry.vertexStride > D3D11_REQ_MULTI_ELEMENT_STRUCTURE_SIZE_IN_BYTES ||
        !ValidIndexedDraw(offsets, topology, primitiveCount, geometry.indexCount, minVertex, vertexCount,
                          geometry.vertexCount))
        return false;
    std::uint32_t indexCount;
    if (!TryIndexCount(topology, primitiveCount, indexCount))
        return false;

    const UINT byteOffset = 0;
    context.IASetPrimitiveTopology(native);
    context.IASetVertexBuffers(0, 1, &geometry.vertices, &geometry.vertexStride, &byteOffset);
    context.IASetIndexBuffer(geometry.indices, DXGI_FORMAT_R16_UINT, 0);
    context.DrawIndexed(indexCount, offsets.first_index, offsets.base_vertex);
    return true;
}
}
