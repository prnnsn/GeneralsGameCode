// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11StreamingBuffer.h"

#include <memory>

struct Render2DTriangles;

namespace DX11Draw
{
// Render-thread stream for W3D 2D batches. The caller binds the clip-space
// shader, texture and render state for the draw.
class Render2DStream
{
public:
    explicit Render2DStream(ID3D11Device &device) : device(&device) {}
    HRESULT Submit(ID3D11DeviceContext &context, const Render2DTriangles &batch);

private:
    HRESULT Reserve(unsigned vertexCount, unsigned indexCount);

    Microsoft::WRL::ComPtr<ID3D11Device> device;
    DX11Buffers::StreamingBuffer vertices;
    DX11Buffers::StreamingBuffer indices;
    std::unique_ptr<DX11FixedFunction::ClipSpace2DVertex[]> packedVertices;
};
}
