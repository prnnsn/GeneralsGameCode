// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "WW3D2/RenderBuffer.h"

#include <cstddef>
#include <d3d11.h>
#include <wrl/client.h>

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

struct ImmutableBufferSource
{
    const RenderBuffers::BufferDesc &desc;
    const void *data;
    std::size_t byteCount;
};

// Publishes the indexed geometry as a pair. A failed allocation leaves the
// previous buffers and layout intact.
class ImmutableGeometry
{
public:
    HRESULT Create(ID3D11Device &device, const ImmutableBufferSource &vertices,
                   const ImmutableBufferSource &indices);
    IndexedGeometry Borrow() const;
    const RenderBuffers::VertexLayout &Layout() const { return layout; }

private:
    Microsoft::WRL::ComPtr<ID3D11Buffer> vertexBuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> indexBuffer;
    RenderBuffers::VertexLayout layout = {};
    std::uint32_t vertexCount = 0;
    std::uint32_t indexCount = 0;
};

// Buffers must belong to the context's device. Counts describe the published
// portions of the buffers. The index buffer stores 16-bit index values.
// The declared vertex span is validated, without scanning the indices.
bool ValidIndexedGeometry(const IndexedGeometry &geometry, const RenderBuffers::DrawOffsets &offsets,
                          RenderBuffers::Topology topology, std::uint32_t primitiveCount,
                          std::uint32_t minVertex, std::uint32_t vertexCount);

bool SubmitIndexed(ID3D11DeviceContext &context, const IndexedGeometry &geometry,
                   const RenderBuffers::DrawOffsets &offsets, RenderBuffers::Topology topology,
                   std::uint32_t primitiveCount, std::uint32_t minVertex, std::uint32_t vertexCount);
}
