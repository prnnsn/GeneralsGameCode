// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11Render2D.h"
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11IndexedDraw.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/RenderShaderOutput.h"
#include "WW3D2/texture.h"
#include "WW3D2/ww3d.h"
#include "WWMath/vector2.h"

#include <algorithm>
#include <cstdio>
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

HRESULT Render2DPass::Initialize(Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics)
{
    DX11FixedFunction::ClipSpace2DProgram vertices;
    DX11FixedFunction::TextureStageProgram pixels;
    HRESULT result = vertices.Create(*device.Get(), diagnostics);
    if (SUCCEEDED(result))
        result = pixels.Create(*device.Get(), diagnostics);
    if (FAILED(result))
        return result;

    vertexProgram = std::move(vertices);
    pixelProgram = std::move(pixels);
    return S_OK;
}

HRESULT Render2DPass::Submit(ID3D11DeviceContext &context, const Render2DTriangles &batch, const ShaderClass &shader,
                             const TextureClass *texture, const DX11States::Sampler &sampler, Renderer::Cull cull,
                             bool grayscale, const RenderViewportEffect *effect)
{
    using namespace DX11FixedFunction;
    const ShaderClass &effective = grayscale ? ShaderClass::_PresetOpaqueShader : shader;
    const bool textured = texture && effective.Uses_Texture();
    if (effective.Uses_Fog() || effective.Uses_Secondary_Gradient() || effective.Uses_Post_Detail_Texture() ||
        effective.Get_NPatch_Enable() || (grayscale && !textured))
        return E_NOTIMPL;

    PrimaryColor primary = PrimaryColor::Diffuse;
    if (textured)
    {
        switch (effective.Get_Primary_Gradient())
        {
        case ShaderClass::GRADIENT_DISABLE: primary = PrimaryColor::Select; break;
        case ShaderClass::GRADIENT_MODULATE: primary = PrimaryColor::Scale; break;
        case ShaderClass::GRADIENT_ADD: primary = PrimaryColor::Add; break;
        case ShaderClass::GRADIENT_MODULATE2X: primary = PrimaryColor::Scale2X; break;
        default: return E_NOTIMPL;
        }
        if (grayscale)
            primary = PrimaryColor::Grayscale;
    }

    const auto output = Get_Render_Shader_Output(effective);
    TextureStageConstants stages = {primary, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled};
    if (effect)
    {
        stages.viewportEffect = static_cast<unsigned>(effect->mode);
        std::copy(std::begin(effect->parameters), std::end(effect->parameters), stages.viewportEffectParameters);
    }
    if (output.alphaTest)
    {
        stages.alphaTest = output.alphaCompare == Renderer::Compare::LessEqual ? AlphaTest::LessEqual : AlphaTest::GreaterEqual;
        stages.alphaReference = output.alphaReference;
    }

    DX11States::DepthStencil depth;
    depth.depthWrite = effective.Get_Depth_Mask() == ShaderClass::DEPTH_WRITE_ENABLE;
    depth.depthCompare = static_cast<Renderer::Compare>(effective.Get_Depth_Compare());
    DX11States::Blend blend = {output.blendEnabled, output.source, output.destination};
    if (effect)
        blend.colorWriteMask = Renderer::ColorWriteRGB;

    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depthState;
    Microsoft::WRL::ComPtr<ID3D11BlendState> blendState;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> samplerState;
    HRESULT result = states.Get(depth, depthState);
    if (SUCCEEDED(result))
        result = states.Get(blend, blendState);
    if (SUCCEEDED(result))
        result = states.Get(effective.Get_Cull_Mode() ? cull : Renderer::Cull::None, rasterizer);
    if (SUCCEEDED(result) && textured)
        result = states.Get(DX11States::ResolveLegacySampler(sampler), samplerState);
    if (SUCCEEDED(result))
        result = vertexProgram.Bind(context);
    if (SUCCEEDED(result))
        result = pixelProgram.Bind(context, stages);
    if (SUCCEEDED(result) && textured)
        result = DX11Textures::BindW3DTexture2D(context, 0, *texture);
    if (FAILED(result))
        return result;

    if (effect && effect->mask)
    {
        result = DX11Textures::BindW3DTexture2D(context, 1, *effect->mask);
        if (FAILED(result))
            return result;
        auto *maskSampler = samplerState.Get();
        context.PSSetSamplers(1, 1, &maskSampler);
    }

    if (!textured)
    {
        ID3D11ShaderResourceView *empty = nullptr;
        context.PSSetShaderResources(0, 1, &empty);
    }
    auto *boundSampler = samplerState.Get();
    context.PSSetSamplers(0, 1, &boundSampler);
    context.RSSetState(rasterizer.Get());
    context.OMSetDepthStencilState(depthState.Get(), 0);
    context.OMSetBlendState(blendState.Get(), nullptr, 0xffffffffu);
    result = stream.Submit(context, batch);
    if (effect)
    {
        ID3D11ShaderResourceView *empty[2] = {};
        context.PSSetShaderResources(0, 2, empty);
    }
    return result;
}
}

HRESULT DX11Backend::Device::Draw2D(const Render2DTriangles &batch, const RenderViewport &viewport,
                                   const ShaderClass &shader, TextureClass *texture, bool grayscale,
                                   const RenderViewportEffect *effect) const
{
    if (!IsRenderThread())
        return E_UNEXPECTED;

    const HRESULT viewportResult = SetViewport(viewport);
    if (FAILED(viewportResult))
        return viewportResult;

    if (!pass2D)
    {
        std::unique_ptr<DX11Draw::Render2DPass> pass(new (std::nothrow) DX11Draw::Render2DPass(*NativeDevice(), StateCache()));
        if (!pass)
            return E_OUTOFMEMORY;
        Microsoft::WRL::ComPtr<ID3DBlob> diagnostics;
        const HRESULT result = pass->Initialize(diagnostics);
        if (FAILED(result))
        {
            if (diagnostics)
                std::fwrite(diagnostics->GetBufferPointer(), 1, diagnostics->GetBufferSize(), stderr);
            return result;
        }
        pass2D = std::move(pass);
    }

    if (!effect && !WW3D::Is_Texturing_Enabled())
        texture = nullptr;
    DX11States::Sampler sampler;
    if (texture && (shader.Uses_Texture() || grayscale))
    {
        if (!texture->Is_Initialized())
            texture->Init();
        sampler = texture->Get_Filter().Get_Resolved_Sampler(0);
        sampler.maxAnisotropy = std::clamp<int>(WW3D::Get_Anisotropy_Level(), 1, D3D11_MAX_MAXANISOTROPY);
    }

    if (effect)
    {
        sampler.u = sampler.v = Renderer::TextureAddress::Clamp;
        sampler.min = sampler.mag = Renderer::TextureFilter::Linear;
        if (effect->mask && !effect->mask->Is_Initialized())
            effect->mask->Init();
    }

    const auto cull = ShaderClass::Is_Backface_Culling_Inverted() ? Renderer::Cull::CounterClockwise : Renderer::Cull::Clockwise;
    const HRESULT result = pass2D->Submit(*ImmediateContext(), batch, shader, texture, sampler, cull, grayscale && texture, effect);
    if (result == S_OK && texture && (shader.Uses_Texture() || grayscale) &&
        texture->Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11) &&
        IsRenderingToBackBuffer())
        drawnTextures.ui = true;
    return result;
}
