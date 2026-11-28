// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11ImmutableBuffer.h"

#include <utility>

namespace DX11Buffers
{
HRESULT CreateImmutableBuffer(ID3D11Device &device, const RenderBuffers::BufferDesc &desc,
                              const void *source, std::size_t sourceBytes,
                              Microsoft::WRL::ComPtr<ID3D11Buffer> &output)
{
    std::uint32_t bytes;
    if (desc.storage != RenderBuffers::Storage::Gpu || desc.update != RenderBuffers::Update::Immutable ||
        !source || !RenderBuffers::TryBufferSize(desc, bytes) || sourceBytes != bytes)
        return E_INVALIDARG;

    D3D11_BUFFER_DESC native = {};
    native.ByteWidth = bytes;
    native.Usage = D3D11_USAGE_IMMUTABLE;
    native.BindFlags = desc.role == RenderBuffers::Role::Vertex ? D3D11_BIND_VERTEX_BUFFER : D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA initial = {};
    initial.pSysMem = source;
    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
    const HRESULT result = device.CreateBuffer(&native, &initial, buffer.GetAddressOf());
    if (SUCCEEDED(result))
        output = std::move(buffer);
    return result;
}
}
