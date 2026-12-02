// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Backend/DX11StreamingBuffer.h"

#include <memory>

struct Render2DTriangles;
struct RenderViewportEffect;
class ShaderClass;
class TextureClass;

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

// Device-owned objects for a W3D 2D pass. The caller sets the viewport and
// targets before submission and reapplies its own state for subsequent passes.
class Render2DPass
{
public:
    Render2DPass(ID3D11Device &device, DX11States::Cache &cache) : device(&device), states(cache), stream(device) {}
    HRESULT Initialize(Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics);
    HRESULT Submit(ID3D11DeviceContext &context, const Render2DTriangles &batch, const ShaderClass &shader,
                   const TextureClass *texture, const DX11States::Sampler &sampler, Renderer::Cull cull,
                   bool grayscale, const RenderViewportEffect *effect = nullptr);

private:
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    DX11FixedFunction::ClipSpace2DProgram vertexProgram;
    DX11FixedFunction::TextureStageProgram pixelProgram;
    DX11States::Cache &states;
    Render2DStream stream;
};
}
