// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11WorldDraw.h"
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11FixedFunctionStates.h"

#include <algorithm>
#include <cstdio>
#include <new>
#include <optional>
#include <utility>

namespace DX11Draw
{
static bool MatchesLayout(const RenderBuffers::VertexLayout &left, const RenderBuffers::VertexLayout &right)
{
    return left.stride_bytes == right.stride_bytes && left.count == right.count &&
        std::equal(left.attributes, left.attributes + left.count, right.attributes,
            [](const RenderBuffers::Attribute &a, const RenderBuffers::Attribute &b) {
                return a.semantic == b.semantic && a.semantic_index == b.semantic_index &&
                    a.type == b.type && a.byte_offset == b.byte_offset;
            });
}

class ScopedAlphaMask
{
public:
    ScopedAlphaMask(DX11States::Cache &state, ID3D11ShaderResourceView &mask)
        : cache(state), previousTexture(state.GetTexture(0)), previousSampler(state.RequestedSampler(0)),
          previousPipeline(state.RequestedPipeline())
    {
        cache.SetTexture(0, &mask);
        auto &sampler = cache.RequestedSampler(0);
        sampler = {};
        sampler.u = sampler.v = Renderer::TextureAddress::Clamp;
        sampler.min = sampler.mag = Renderer::TextureFilter::Linear;
        auto &pipeline = cache.RequestedPipeline();
        pipeline.depthStencil = {};
        pipeline.blend = {};
        pipeline.blend.colorWriteMask = Renderer::ColorWriteAlpha;
    }

    ~ScopedAlphaMask()
    {
        cache.SetTexture(0, previousTexture.Get());
        cache.RequestedSampler(0) = previousSampler;
        cache.RequestedPipeline() = previousPipeline;
    }

private:
    DX11States::Cache &cache;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> previousTexture;
    DX11States::Sampler previousSampler;
    DX11States::Pipeline previousPipeline;
};
}

HRESULT DX11Backend::Device::DrawWorld(RenderBuffers::Topology topology, unsigned startIndex, unsigned primitives,
                                      unsigned minVertex, unsigned vertexCount)
{
    using RenderBuffers::Semantic;
    using DX11FixedFunction::WorldLayout;
    if (!IsRenderThread())
        return E_UNEXPECTED;
    const HRESULT status = DeviceStatus();
    if (FAILED(status))
        return status;
    if (!world.vertices || !world.indices || !RenderBuffers::ValidLayout(world.layout))
        return E_INVALIDARG;

    bool diffuse = false, normal = false, transformed = false;
    unsigned uvCount = 0;
    for (unsigned i = 0; i < world.layout.count; ++i)
    {
        const auto semantic = world.layout.attributes[i].semantic;
        diffuse |= semantic == Semantic::Diffuse;
        normal |= semantic == Semantic::Normal;
        transformed |= semantic == Semantic::TransformedPosition;
        if (semantic == Semantic::TexCoord)
            ++uvCount;
    }
    const auto needsNormal = [](const DX11FixedFunction::TextureCoordinateTransform &mapping)
    {
        return mapping.mode != DX11FixedFunction::UVTransformMode::Disabled &&
            (mapping.source == DX11FixedFunction::UVSource::ViewNormal ||
             mapping.source == DX11FixedFunction::UVSource::ViewReflection);
    };
    const auto &coordinates = world.constants.coordinates;
    const bool usesNormals = world.lighting || needsNormal(coordinates.primary) || needsNormal(coordinates.detail);

    WorldLayout kind;
    if (transformed && diffuse && world.layout.count == 2)
        kind = WorldLayout::ScreenColor;
    else if (!transformed && world.layout.count == 1)
        kind = WorldLayout::Position;
    else if (diffuse && normal && uvCount == 1 && world.treeVertices)
        kind = WorldLayout::Tree;
    else if (diffuse && normal && uvCount == 2 && usesNormals)
        kind = WorldLayout::LitColorUV2;
    else if (!diffuse && normal && uvCount == 1)
        kind = WorldLayout::LitUV;
    else if (diffuse && uvCount == 2)
        kind = WorldLayout::ColorUV2;
    else if (diffuse && uvCount == 1)
        kind = WorldLayout::ColorUV;
    else if (diffuse && !uvCount)
        kind = WorldLayout::Color;
    else
        return E_NOTIMPL;

    RenderBuffers::DrawOffsets offsets;
    if (!RenderBuffers::TryDrawOffsets(world.vertexOffset, world.indexBase, world.indexOffset, startIndex, offsets))
        return E_INVALIDARG;
    const auto firstVertex = static_cast<unsigned>(offsets.base_vertex);
    if (!vertexCount && firstVertex < world.vertexCount && minVertex < world.vertexCount - firstVertex)
        vertexCount = world.vertexCount - firstVertex - minVertex;

    if (!worldPass)
    {
        worldPass.reset(new (std::nothrow) DX11Draw::WorldPass(*NativeDevice()));
        if (!worldPass)
            return E_OUTOFMEMORY;
    }
    const auto &active = ActiveTargets();
    std::optional<DX11Draw::ScopedAlphaMask> mask;
    if (world.alphaMask)
        mask.emplace(StateCache(), *world.alphaMask.Get());
    const HRESULT result = StateCache().Apply(*ImmediateContext(), active.color.Get());
    if (FAILED(result))
        return result;

    const DX11Draw::IndexedGeometry geometry = {world.vertices.Get(), world.indices.Get(), world.vertexCount,
                                               world.indexCount, world.layout.stride_bytes};
    auto stages = world.stages;
    if (!StateCache().HasTexture(0, active.color.Get()))
        stages.primary = DX11FixedFunction::PrimaryColor::Diffuse;
    if (stages.primary == DX11FixedFunction::PrimaryColor::BumpEnvironment)
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC bump{};
        StateCache().GetTexture(0)->GetDesc(&bump);
        if (bump.Format != DXGI_FORMAT_R8G8_SNORM)
            stages.primary = DX11FixedFunction::PrimaryColor::Diffuse;
    }
    if (!StateCache().HasTexture(1, active.color.Get()))
    {
        stages.detail = DX11FixedFunction::DetailColor::Keep;
        stages.alpha = DX11FixedFunction::DetailAlpha::Keep;
    }
    if (stages.water != DX11FixedFunction::WaterHighlights::Disabled &&
        (stages.primary == DX11FixedFunction::PrimaryColor::Diffuse ||
         !StateCache().HasTexture(2, active.color.Get()) || !StateCache().HasTexture(3, active.color.Get()) ||
         (stages.water == DX11FixedFunction::WaterHighlights::River && !StateCache().HasTexture(1, active.color.Get()))))
        stages.water = DX11FixedFunction::WaterHighlights::Disabled;
    if (!StateCache().HasTexture(DX11States::MeshShroudSlot, active.color.Get()))
        stages.shroud = DX11FixedFunction::MeshShroudMode::Disabled;
    stages.alphaTest = world.alphaEnabled ? world.alphaCompare : DX11FixedFunction::AlphaTest::Disabled;
    auto constants = world.constants;
    constants.lights.lightingEnabled = world.lighting;
    if (kind == WorldLayout::ScreenColor)
    {
        UINT count = 1;
        D3D11_VIEWPORT viewport{};
        ImmediateContext()->RSGetViewports(&count, &viewport);
        if (!count || viewport.Width <= 0 || viewport.Height <= 0 || viewport.MaxDepth <= viewport.MinDepth)
            return E_UNEXPECTED;
        constants.screen = {{viewport.TopLeftX, viewport.TopLeftY},
                            {1.0f / viewport.Width, 1.0f / viewport.Height},
                            viewport.MinDepth, 1.0f / (viewport.MaxDepth - viewport.MinDepth)};
    }
    constants.fog.mode = world.fogEnabled ? world.shaderFog : DX11FixedFunction::FogMode::Disabled;
    if (mask)
    {
        using namespace DX11FixedFunction;
        stages = {PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled};
        constants.fog.mode = FogMode::Disabled;
        constants.coordinates.primary = world.alphaMaskCoordinates;
    }
    const HRESULT submitted = worldPass->Submit(*ImmediateContext(), geometry, world.layout, kind, offsets, topology,
                                                primitives, minVertex, vertexCount, constants, stages);
    if (submitted == S_OK && stages.primary != DX11FixedFunction::PrimaryColor::Diffuse && IsRenderingToBackBuffer())
        drawnTextures.world = true;
    return submitted;
}

namespace DX11Draw
{
HRESULT WorldPass::Submit(ID3D11DeviceContext &context, const IndexedGeometry &geometry,
                          const RenderBuffers::VertexLayout &layout, DX11FixedFunction::WorldLayout kind,
                          const RenderBuffers::DrawOffsets &offsets, RenderBuffers::Topology topology,
                          unsigned primitiveCount, unsigned minVertex, unsigned vertexCount,
                          const DX11FixedFunction::WorldConstants &world, const DX11FixedFunction::TextureStageConstants &stages)
{
    if (!RenderBuffers::ValidLayout(layout) || layout.stride_bytes != geometry.vertexStride ||
        !RenderBuffers::ValidIndexedDraw(offsets, topology, primitiveCount, geometry.indexCount, minVertex,
                                        vertexCount, geometry.vertexCount))
        return E_INVALIDARG;

    Microsoft::WRL::ComPtr<ID3DBlob> diagnostics;
    if (!hasPixelProgram)
    {
        const HRESULT result = pixelProgram.Create(*device.Get(), diagnostics);
        if (FAILED(result))
        {
            if (diagnostics)
                std::fwrite(diagnostics->GetBufferPointer(), 1, diagnostics->GetBufferSize(), stderr);
            return result;
        }
        hasPixelProgram = true;
    }

    auto vertex = std::find_if(vertexPrograms.begin(), vertexPrograms.end(), [&](const VertexProgram &entry) {
        return entry.kind == kind && MatchesLayout(entry.layout, layout);
    });
    if (vertex == vertexPrograms.end())
    {
        VertexProgram next = {layout, kind, {}};
        const HRESULT result = next.program.Create(*device.Get(), kind, layout, diagnostics);
        if (FAILED(result))
        {
            if (diagnostics)
                std::fwrite(diagnostics->GetBufferPointer(), 1, diagnostics->GetBufferSize(), stderr);
            return result;
        }
        vertexPrograms.push_front(std::move(next));
        vertex = vertexPrograms.begin();
    }

    HRESULT result = vertex->program.Bind(context, world);
    if (SUCCEEDED(result))
        result = pixelProgram.Bind(context, stages);
    if (FAILED(result))
        return result;
    return SubmitIndexed(context, geometry, offsets, topology, primitiveCount, minVertex, vertexCount) ? S_OK : E_INVALIDARG;
}
}
