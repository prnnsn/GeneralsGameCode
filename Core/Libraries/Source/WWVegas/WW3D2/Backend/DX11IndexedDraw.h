// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "WW3D2/RenderBuffer.h"

#include <d3d11.h>

namespace DX11Draw
{
struct IndexedGeometry
{
    ID3D11Buffer *vertices;
    ID3D11Buffer *indices;
    std::uint32_t vertexCount;
    std::uint32_t indexCount;
    std::uint32_t vertexStride;
};

// Buffers must belong to the context's device. Counts describe the published
// portions of the buffers. The index buffer stores 16-bit index values.
// The declared vertex span is validated, without scanning the indices.
bool SubmitIndexed(ID3D11DeviceContext &context, const IndexedGeometry &geometry,
                   const RenderBuffers::DrawOffsets &offsets, RenderBuffers::Topology topology,
                   std::uint32_t primitiveCount, std::uint32_t minVertex, std::uint32_t vertexCount);
}
