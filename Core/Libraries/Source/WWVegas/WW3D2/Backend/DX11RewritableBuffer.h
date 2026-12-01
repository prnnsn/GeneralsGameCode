// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/RenderBuffer.h"

#include <d3d11.h>
#include <memory>
#include <wrl/client.h>

namespace DX11Buffers
{
// Render-thread rewrite of one element range. CPU storage retains the contents
// between locks and writes are submitted to a default-usage GPU buffer.
class RewritableBuffer
{
public:
    HRESULT Create(ID3D11Device &device, const RenderBuffers::BufferDesc &desc);
    void *Begin(unsigned first, unsigned count);
    bool Finish(ID3D11DeviceContext &context);
    ID3D11Buffer *Get() const { return buffer.Get(); }

private:
    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
    std::unique_ptr<unsigned char[]> contents;
    std::unique_ptr<unsigned char[]> mapped;
    RenderBuffers::ByteRange pending = {};
    unsigned capacity = 0;
    unsigned stride = 0;
    DWORD thread = 0;
};
}
