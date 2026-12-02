// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11IndexedDraw.h"

#include <list>

namespace DX11Draw
{
class WorldPass
{
public:
    explicit WorldPass(ID3D11Device &device) : device(&device) {}
    HRESULT Submit(ID3D11DeviceContext &context, const IndexedGeometry &geometry,
                   const RenderBuffers::VertexLayout &layout, DX11FixedFunction::WorldLayout kind,
                   const RenderBuffers::DrawOffsets &offsets, RenderBuffers::Topology topology,
                   unsigned primitiveCount, unsigned minVertex, unsigned vertexCount,
                   const DX11FixedFunction::WorldConstants &world, const DX11FixedFunction::TextureStageConstants &stages);

private:
    struct VertexProgram
    {
        RenderBuffers::VertexLayout layout;
        DX11FixedFunction::WorldLayout kind;
        DX11FixedFunction::WorldProgram program;
    };
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    std::list<VertexProgram> vertexPrograms;
    DX11FixedFunction::TextureStageProgram pixelProgram;
    bool hasPixelProgram = false;
};
}
