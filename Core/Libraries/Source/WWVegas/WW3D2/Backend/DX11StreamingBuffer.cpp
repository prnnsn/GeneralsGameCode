// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11StreamingBuffer.h"

#include <cstring>
#include <utility>

namespace DX11Buffers
{
HRESULT StreamingBuffer::Create(ID3D11Device &device, const RenderBuffers::BufferDesc &desc)
{
    std::uint32_t bytes;
    if (desc.storage != RenderBuffers::Storage::Gpu || desc.update != RenderBuffers::Update::Streaming ||
        !RenderBuffers::TryBufferSize(desc, bytes))
        return E_INVALIDARG;

    D3D11_BUFFER_DESC native = {};
    native.ByteWidth = bytes;
    native.Usage = D3D11_USAGE_DYNAMIC;
    native.BindFlags = desc.role == RenderBuffers::Role::Vertex ? D3D11_BIND_VERTEX_BUFFER : D3D11_BIND_INDEX_BUFFER;
    native.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

    Microsoft::WRL::ComPtr<ID3D11Buffer> created;
    const HRESULT result = device.CreateBuffer(&native, nullptr, created.GetAddressOf());
    if (FAILED(result))
        return result;
    buffer = std::move(created);
    capacity = desc.element_count;
    stride = desc.stride_bytes;
    written = 0;
    return result;
}

HRESULT StreamingBuffer::Append(ID3D11DeviceContext &context, std::uint32_t count, const void *source,
                                std::size_t sourceBytes, std::uint32_t &first)
{
    const auto offset = written;
    const HRESULT result = Upload(context, offset, count, source, sourceBytes);
    if (SUCCEEDED(result))
        first = offset;
    return result;
}

HRESULT StreamingBuffer::Restart(ID3D11DeviceContext &context, std::uint32_t count, const void *source,
                                 std::size_t sourceBytes)
{
    return Upload(context, 0, count, source, sourceBytes);
}

HRESULT StreamingBuffer::Upload(ID3D11DeviceContext &context, std::uint32_t first, std::uint32_t count,
                                const void *source, std::size_t sourceBytes)
{
    RenderBuffers::ByteRange range;
    if (!buffer || !source || !RenderBuffers::TryByteRange(capacity, stride, first, count, range) ||
        sourceBytes != range.length)
        return E_INVALIDARG;

    const D3D11_MAP mode = first == 0 ? D3D11_MAP_WRITE_DISCARD : D3D11_MAP_WRITE_NO_OVERWRITE;
    D3D11_MAPPED_SUBRESOURCE mapped = {};
    const HRESULT result = context.Map(buffer.Get(), 0, mode, 0, &mapped);
    if (FAILED(result))
        return result;
    if (!mapped.pData)
    {
        context.Unmap(buffer.Get(), 0);
        // A successful discard may already have invalidated the previous data.
        buffer.Reset();
        written = 0;
        return E_FAIL;
    }

    std::memcpy(static_cast<unsigned char *>(mapped.pData) + range.offset, source, range.length);
    context.Unmap(buffer.Get(), 0);
    written = first + count;
    return result;
}
}
