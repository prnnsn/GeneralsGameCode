// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11IndexedDraw.h"

namespace DX11Draw
{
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
