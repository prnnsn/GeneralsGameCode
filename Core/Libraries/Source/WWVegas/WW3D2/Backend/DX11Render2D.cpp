// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11Render2D.h"
#include "WW3D2/Backend/DX11IndexedDraw.h"
#include "WW3D2/Renderer.h"
#include "WWMath/vector2.h"

#include <algorithm>
#include <new>
#include <utility>

namespace DX11Draw
{
using namespace RenderBuffers;
using DX11FixedFunction::ClipSpace2DLayout;
using DX11FixedFunction::ClipSpace2DVertex;

static unsigned GrowCapacity(unsigned capacity, unsigned required)
{
    return std::max(required, std::min(MaxElements, std::max(64u, capacity * 2)));
}

HRESULT Render2DStream::Reserve(unsigned vertexCount, unsigned indexCount)
{
    if (!vertices.Get() || vertexCount > vertices.Capacity())
    {
        const unsigned capacity = GrowCapacity(vertices.Capacity(), vertexCount);
        std::unique_ptr<ClipSpace2DVertex[]> packed(new (std::nothrow) ClipSpace2DVertex[capacity]);
        if (!packed)
            return E_OUTOFMEMORY;
        const BufferDesc desc = {Role::Vertex, Storage::Gpu, Update::Streaming, Recreation::Regenerate,
                                 capacity, sizeof(ClipSpace2DVertex), IndexFormat::Absent, ClipSpace2DLayout};
        const HRESULT result = vertices.Create(*device.Get(), desc);
        if (FAILED(result))
            return result;
        packedVertices = std::move(packed);
    }

    if (!indices.Get() || indexCount > indices.Capacity())
    {
        const BufferDesc desc = {Role::Index, Storage::Gpu, Update::Streaming, Recreation::Regenerate,
                                 GrowCapacity(indices.Capacity(), indexCount), sizeof(unsigned short),
                                 IndexFormat::UInt16, {}};
        return indices.Create(*device.Get(), desc);
    }
    return S_OK;
}

static HRESULT UploadBatch(DX11Buffers::StreamingBuffer &stream, ID3D11DeviceContext &context,
                           unsigned count, const void *source, std::size_t bytes, unsigned &first)
{
    if (count <= stream.Capacity() - stream.WrittenElements())
        return stream.Append(context, count, source, bytes, first);

    first = 0;
    return stream.Restart(context, count, source, bytes);
}

HRESULT Render2DStream::Submit(ID3D11DeviceContext &context, const Render2DTriangles &batch)
{
    if (!batch.positions || !batch.uv || !batch.colors || !batch.indices ||
        !batch.vertex_count || batch.vertex_count > MaxElements || !batch.index_count ||
        batch.index_count > MaxElements || batch.index_count % 3 ||
        context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE)
        return E_INVALIDARG;

    const auto *indexEnd = batch.indices + batch.index_count;
    if (std::any_of(batch.indices, indexEnd, [&](unsigned short index) { return index >= batch.vertex_count; }))
        return E_INVALIDARG;

    Microsoft::WRL::ComPtr<ID3D11Device> contextDevice;
    context.GetDevice(contextDevice.GetAddressOf());
    if (contextDevice.Get() != device.Get())
        return E_INVALIDARG;

    HRESULT result = Reserve(batch.vertex_count, batch.index_count);
    if (FAILED(result))
        return result;

    for (unsigned i = 0; i < batch.vertex_count; ++i)
    {
        const auto &position = batch.positions[i];
        const auto &uv = batch.uv[i];
        packedVertices[i] = {{position.X, position.Y, batch.z}, static_cast<std::uint32_t>(batch.colors[i]),
                             {uv.X, uv.Y}};
    }

    unsigned firstVertex = 0, firstIndex = 0;
    result = UploadBatch(vertices, context, batch.vertex_count, packedVertices.get(),
                         batch.vertex_count * sizeof(ClipSpace2DVertex), firstVertex);
    if (FAILED(result))
        return result;
    result = UploadBatch(indices, context, batch.index_count, batch.indices,
                         batch.index_count * sizeof(unsigned short), firstIndex);
    if (FAILED(result))
        return result;

    const IndexedGeometry geometry = {vertices.Get(), indices.Get(), vertices.WrittenElements(),
                                      indices.WrittenElements(), sizeof(ClipSpace2DVertex)};
    const DrawOffsets offsets = {static_cast<std::int32_t>(firstVertex), firstIndex};
    return SubmitIndexed(context, geometry, offsets, Topology::TriangleList, batch.index_count / 3,
                         0, batch.vertex_count) ? S_OK : E_FAIL;
}
}
