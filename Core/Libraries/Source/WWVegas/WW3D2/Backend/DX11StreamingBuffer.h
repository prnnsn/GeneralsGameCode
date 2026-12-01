// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <d3d11.h>
#include <wrl/client.h>

#include "WW3D2/RenderBuffer.h"

namespace DX11Buffers
{
// Write through the creating device's immediate context on the render thread.
class StreamingBuffer
{
public:
    StreamingBuffer() = default;
    StreamingBuffer(const StreamingBuffer &) = delete;
    StreamingBuffer &operator=(const StreamingBuffer &) = delete;

    HRESULT Create(ID3D11Device &device, const RenderBuffers::BufferDesc &desc);
    // Returns the first element written. An exhausted buffer requires Restart.
    HRESULT Append(ID3D11DeviceContext &context, std::uint32_t count, const void *source,
                   std::size_t sourceBytes, std::uint32_t &first);
    // Invalidates previous ranges. Submit draws referencing them before restarting.
    HRESULT Restart(ID3D11DeviceContext &context, std::uint32_t count, const void *source,
                    std::size_t sourceBytes);

    // Borrowed until replacement, retirement, or destruction.
    ID3D11Buffer *Get() const { return buffer.Get(); }
    std::uint32_t Capacity() const { return capacity; }
    std::uint32_t Stride() const { return stride; }
    std::uint32_t WrittenElements() const { return written; }

private:
    HRESULT Upload(ID3D11DeviceContext &context, std::uint32_t first, std::uint32_t count,
                   const void *source, std::size_t sourceBytes);

    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
    std::uint32_t capacity = 0;
    std::uint32_t stride = 0;
    std::uint32_t written = 0;
};
}
