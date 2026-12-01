// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RewritableBuffer.h"

#include <cstring>
#include <new>
#include <utility>

namespace DX11Buffers
{
HRESULT RewritableBuffer::Create(ID3D11Device &device, const RenderBuffers::BufferDesc &desc)
{
    using namespace RenderBuffers;
    if (pending.length)
        return E_UNEXPECTED;

    std::uint32_t bytes;
    if (!TryBufferSize(desc, bytes) || desc.storage != Storage::Gpu || desc.update != Update::Rewritable ||
        desc.recreation != Recreation::Regenerate)
        return E_INVALIDARG;

    std::unique_ptr<unsigned char[]> data(new (std::nothrow) unsigned char[bytes]());
    if (!data)
        return E_OUTOFMEMORY;
    const UINT bind = desc.role == Role::Vertex ? D3D11_BIND_VERTEX_BUFFER : D3D11_BIND_INDEX_BUFFER;
    const D3D11_BUFFER_DESC native = {bytes, D3D11_USAGE_DEFAULT, bind, 0, 0, 0};
    const D3D11_SUBRESOURCE_DATA initial = {data.get(), 0, 0};
    Microsoft::WRL::ComPtr<ID3D11Buffer> next;
    const HRESULT result = device.CreateBuffer(&native, &initial, next.GetAddressOf());
    if (FAILED(result))
        return result;

    buffer = std::move(next);
    contents = std::move(data);
    capacity = desc.element_count;
    stride = desc.stride_bytes;
    thread = GetCurrentThreadId();
    return S_OK;
}

void *RewritableBuffer::Begin(unsigned first, unsigned count)
{
    RenderBuffers::ByteRange range;
    if (thread != GetCurrentThreadId() || pending.length ||
        !RenderBuffers::TryByteRange(capacity, stride, first, count, range))
        return nullptr;
    std::unique_ptr<unsigned char[]> next(new (std::nothrow) unsigned char[range.length]);
    if (!next)
        return nullptr;
    std::memcpy(next.get(), contents.get() + range.offset, range.length);
    pending = range;
    mapped = std::move(next);
    return mapped.get();
}

bool RewritableBuffer::Finish(ID3D11DeviceContext &context)
{
    if (thread != GetCurrentThreadId() || !pending.length)
        return false;

    const auto range = pending;
    const auto write = std::move(mapped);
    pending = {};
    Microsoft::WRL::ComPtr<ID3D11Device> bufferDevice, contextDevice;
    buffer->GetDevice(bufferDevice.GetAddressOf());
    context.GetDevice(contextDevice.GetAddressOf());
    if (contextDevice.Get() != bufferDevice.Get() || context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE ||
        FAILED(bufferDevice->GetDeviceRemovedReason()))
        return false;

    const D3D11_BOX box = {range.offset, 0, 0, range.offset + range.length, 1, 1};
    context.UpdateSubresource(buffer.Get(), 0, &box, write.get(), 0, 0);
    if (FAILED(bufferDevice->GetDeviceRemovedReason()))
        return false;
    std::memcpy(contents.get() + range.offset, write.get(), range.length);
    return true;
}
}
