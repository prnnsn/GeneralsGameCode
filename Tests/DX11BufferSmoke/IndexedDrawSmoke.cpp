// SPDX-License-Identifier: GPL-3.0-or-later

#include "IndexedDrawSmoke.h"

#include "WW3D2/Backend/DX11FixedFunctionVertex.h"
#include "WW3D2/Backend/DX11ImmutableBuffer.h"
#include "WW3D2/Backend/DX11InputLayout.h"
#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"
#include "WW3D2/Backend/DX11StreamingBuffer.h"
#include "WW3D2/Backend/DX11Texture2D.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <d3dcompiler.h>
#include <initializer_list>

namespace
{
using Microsoft::WRL::ComPtr;
using namespace RenderBuffers;
using DX11FixedFunction::TransformConstants;

constexpr UINT TargetSize = 32;
constexpr std::array<unsigned char, 4> ClearPixel = {0, 0, 0, 255};
constexpr std::array<unsigned char, 4> TrianglePixel = {0x25, 0xa6, 0xeb, 0xb3};

struct Vertex
{
    std::uint32_t color;
    float position[3];
    std::uint32_t padding;
    float uv[2];
};
static_assert(sizeof(Vertex) == 28 && offsetof(Vertex, position) == 4 && offsetof(Vertex, uv) == 20);

constexpr float Identity[4][4] = {
    {1, 0, 0, 0},
    {0, 1, 0, 0},
    {0, 0, 1, 0},
    {0, 0, 0, 1}
};

TransformConstants IdentityTransforms()
{
    TransformConstants transforms;
    std::memcpy(transforms.world, Identity, sizeof(Identity));
    std::memcpy(transforms.view, Identity, sizeof(Identity));
    std::memcpy(transforms.projection, Identity, sizeof(Identity));
    return transforms;
}

struct Pipeline
{
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11PixelShader> pixelShader;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> transforms;
    ComPtr<ID3D11RasterizerState> rasterizer;
    ComPtr<ID3D11Texture2D> color;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11Texture2D> staging;
};

struct UploadedGeometry
{
    ID3D11Buffer *vertices;
    ID3D11Buffer *indices;
    std::uint32_t vertexCount;
    std::uint32_t indexCount;
};

struct ExpectedPixel
{
    UINT x;
    UINT y;
    std::array<unsigned char, 4> rgba;
};

bool Check(HRESULT result, const char *operation)
{
    if (SUCCEEDED(result))
        return true;
    std::fprintf(stderr, "%s failed: 0x%08lx\n", operation, static_cast<unsigned long>(result));
    return false;
}

bool CompileShader(const char *entry, const char *profile, ComPtr<ID3DBlob> &bytecode)
{
    ComPtr<ID3DBlob> errors;
    const auto &source = DX11FixedFunction::PositionDiffuseUVShader;
    const HRESULT result = D3DCompile(source, sizeof(source) - 1, "DX11FixedFunctionVertex", nullptr, nullptr,
                                      entry, profile, D3DCOMPILE_ENABLE_STRICTNESS, 0,
                                      bytecode.GetAddressOf(), errors.GetAddressOf());
    if (errors)
        std::fwrite(errors->GetBufferPointer(), 1, errors->GetBufferSize(), stderr);
    return Check(result, entry);
}

bool CreatePipeline(ID3D11Device &device, const VertexLayout &layout, Pipeline &pipeline)
{
    ComPtr<ID3DBlob> vertexBytecode;
    ComPtr<ID3DBlob> pixelBytecode;
    if (!CompileShader("TransformPositionDiffuseUV", "vs_5_0", vertexBytecode) ||
        !CompileShader("OutputDiffuse", "ps_5_0", pixelBytecode))
        return false;

    const auto identity = IdentityTransforms();
    D3D11_BUFFER_DESC constantsDesc = {};
    constantsDesc.ByteWidth = sizeof(identity);
    constantsDesc.Usage = D3D11_USAGE_DEFAULT;
    constantsDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    const D3D11_SUBRESOURCE_DATA constantsData = {&identity, 0, 0};
    if (!Check(device.CreateBuffer(&constantsDesc, &constantsData, pipeline.transforms.GetAddressOf()),
               "Create fixed-function vertex constants"))
        return false;

    const void *vertexCode = vertexBytecode->GetBufferPointer();
    const auto vertexCodeBytes = vertexBytecode->GetBufferSize();
    if (!Check(DX11Input::CreatePositionDiffuseUVLayout(device, layout, vertexCode, vertexCodeBytes, pipeline.layout),
               "Create POSITION/COLOR/TEXCOORD input layout") ||
        !Check(device.CreateVertexShader(vertexCode, vertexCodeBytes, nullptr, pipeline.vertexShader.GetAddressOf()),
               "Create vertex shader") ||
        !Check(device.CreatePixelShader(pixelBytecode->GetBufferPointer(), pixelBytecode->GetBufferSize(),
                                        nullptr, pipeline.pixelShader.GetAddressOf()), "Create pixel shader"))
        return false;

    const ComPtr<ID3D11InputLayout> original = pipeline.layout;
    auto unsupported = layout;
    unsupported.attributes[2].semantic_index = 1;
    if (DX11Input::CreatePositionDiffuseUVLayout(device, unsupported, vertexCode, vertexCodeBytes, pipeline.layout) !=
        E_INVALIDARG || pipeline.layout.Get() != original.Get())
    {
        std::fputs("Unsupported input layout replaced the valid layout\n", stderr);
        return false;
    }

    D3D11_RASTERIZER_DESC rasterizer = {};
    rasterizer.FillMode = D3D11_FILL_SOLID;
    rasterizer.CullMode = D3D11_CULL_NONE;
    rasterizer.DepthClipEnable = TRUE;
    if (!Check(device.CreateRasterizerState(&rasterizer, pipeline.rasterizer.GetAddressOf()), "Create rasterizer"))
        return false;

    D3D11_TEXTURE2D_DESC texture = {};
    texture.Width = TargetSize;
    texture.Height = TargetSize;
    texture.MipLevels = 1;
    texture.ArraySize = 1;
    texture.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    texture.SampleDesc.Count = 1;
    texture.Usage = D3D11_USAGE_DEFAULT;
    texture.BindFlags = D3D11_BIND_RENDER_TARGET;
    if (!Check(device.CreateTexture2D(&texture, nullptr, pipeline.color.GetAddressOf()), "Create offscreen target") ||
        !Check(device.CreateRenderTargetView(pipeline.color.Get(), nullptr, pipeline.target.GetAddressOf()),
               "Create offscreen target view"))
        return false;
    texture.Usage = D3D11_USAGE_STAGING;
    texture.BindFlags = 0;
    texture.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    return Check(device.CreateTexture2D(&texture, nullptr, pipeline.staging.GetAddressOf()), "Create readback texture");
}

bool Submit(ID3D11DeviceContext &context, const UploadedGeometry &geometry, const DrawOffsets &offsets)
{
    if (!ValidIndexedDraw(offsets, Topology::TriangleList, 1, geometry.indexCount, 0, 3, geometry.vertexCount))
        return false;
    const UINT stride = sizeof(Vertex);
    const UINT byteOffset = 0;
    context.IASetVertexBuffers(0, 1, &geometry.vertices, &stride, &byteOffset);
    context.IASetIndexBuffer(geometry.indices, DXGI_FORMAT_R16_UINT, 0);
    context.DrawIndexed(3, offsets.first_index, offsets.base_vertex);
    return true;
}

void BindClearedTarget(ID3D11DeviceContext &context, const Pipeline &pipeline)
{
    const float clear[] = {0, 0, 0, 1};
    context.ClearRenderTargetView(pipeline.target.Get(), clear);
    auto *target = pipeline.target.Get();
    context.OMSetRenderTargets(1, &target, nullptr);
}

bool VerifyTarget(ID3D11DeviceContext &context, ID3D11Texture2D &color, ID3D11Texture2D &staging,
                  std::initializer_list<ExpectedPixel> expected, const char *name)
{
    context.CopyResource(&staging, &color);
    D3D11_MAPPED_SUBRESOURCE data = {};
    if (!Check(context.Map(&staging, 0, D3D11_MAP_READ, 0, &data), "Map indexed draw readback"))
        return false;
    bool matches = data.pData && data.RowPitch >= TargetSize * 4;
    if (!matches)
        std::fprintf(stderr, "%s: invalid pixel readback layout\n", name);
    else
    {
        const auto *pixels = static_cast<const unsigned char *>(data.pData);
        for (const auto &pixel : expected)
        {
            const auto *actual = pixels + pixel.y * data.RowPitch + pixel.x * 4;
            if (std::memcmp(actual, pixel.rgba.data(), pixel.rgba.size()) == 0)
                continue;
            std::fprintf(stderr, "%s: unexpected RGBA %u,%u,%u,%u at (%u,%u)\n", name,
                         unsigned(actual[0]), unsigned(actual[1]), unsigned(actual[2]), unsigned(actual[3]),
                         pixel.x, pixel.y);
            matches = false;
        }
    }
    context.Unmap(&staging, 0);
    return matches;
}

bool VerifyPixels(ID3D11DeviceContext &context, const Pipeline &pipeline, const UploadedGeometry &geometry,
                  const DrawOffsets &offsets, const std::array<unsigned char, 4> &center, const char *name)
{
    BindClearedTarget(context, pipeline);
    const bool submitted = Submit(context, geometry, offsets);
    context.OMSetRenderTargets(0, nullptr, nullptr);
    if (!submitted)
    {
        std::fprintf(stderr, "%s: valid indexed draw was rejected\n", name);
        return false;
    }
    return VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                        {{TargetSize / 2, TargetSize / 2, center}, {0, 0, ClearPixel}}, name);
}

bool VerifyIndexedGeometry(ID3D11DeviceContext &context, const Pipeline &pipeline,
                            const UploadedGeometry &geometry, const char *name)
{
    DrawOffsets offsets = {};
    if (!TryDrawOffsets(1, 2, 2, 1, offsets))
        return false;

    const DrawOffsets unwrittenVertices = {offsets.base_vertex + 1, offsets.first_index};
    const DrawOffsets unwrittenIndices = {offsets.base_vertex, offsets.first_index + 1};
    if (Submit(context, geometry, unwrittenVertices) || Submit(context, geometry, unwrittenIndices))
    {
        std::fprintf(stderr, "%s: an indexed span outside the uploaded range was accepted\n", name);
        return false;
    }

    const DrawOffsets indexDecoy = {offsets.base_vertex, 0};
    const DrawOffsets vertexDecoy = {0, offsets.first_index};
    if (!VerifyPixels(context, pipeline, geometry, indexDecoy, ClearPixel, "Index offset decoy") ||
        !VerifyPixels(context, pipeline, geometry, vertexDecoy, ClearPixel, "Base vertex decoy") ||
        !VerifyPixels(context, pipeline, geometry, offsets, TrianglePixel, name))
        return false;
    std::printf("%s: pixels, nonzero offsets and invalid ranges verified\n", name);
    return true;
}

bool VerifyFixedFunctionTransforms(ID3D11DeviceContext &context, const Pipeline &pipeline,
                                   const UploadedGeometry &geometry)
{
    // The camera fixture uses the same right-handed Direct3D depth projection
    // as CameraClass with near = 1 and far = 5.
    auto transforms = IdentityTransforms();
    transforms.world[0][3] = 0.75f;
    transforms.world[1][3] = 0.5f;
    transforms.view[0][0] = 2.0f;
    transforms.view[0][3] = -0.5f;
    transforms.view[1][1] = 0.5f;
    transforms.view[1][3] = -0.125f;
    transforms.projection[0][0] = 0.5f;
    transforms.projection[1][1] = 1.5f;
    transforms.projection[2][2] = -1.25f;
    transforms.projection[2][3] = -1.25f;
    transforms.projection[3][2] = -1.0f;
    transforms.projection[3][3] = 0.0f;

    const struct { float z; std::array<unsigned char, 4> rgba; const char *name; } cases[] = {
        {-2.0f, TrianglePixel, "World/view/projection order"},
        {-0.5f, ClearPixel, "Near-plane clipping"},
        {-6.0f, ClearPixel, "Far-plane clipping"}
    };
    const D3D11_VIEWPORT viewport = {0, 0, float(TargetSize), float(TargetSize), 0, 1};
    context.RSSetViewports(1, &viewport);
    for (const auto &test : cases)
    {
        transforms.world[2][3] = test.z;
        context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &transforms, 0, 0);
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        // The visible triangle projects to (14,19), (20,10), (26,19).
        // (24,18) would also be clear if the world/view order were reversed.
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{20, 15, test.rgba}, {24, 18, test.rgba}, {15, 14, ClearPixel}}, test.name))
            return false;
    }
    const auto identity = IdentityTransforms();
    context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &identity, 0, 0);
    std::puts("Fixed-function world/view/projection, clip depth and diffuse verified");
    return true;
}

bool VerifyTextureStage(ID3D11Device &device, ID3D11DeviceContext &context, const Pipeline &pipeline,
                        const UploadedGeometry &geometry)
{
    const unsigned char texels[] = {0, 21, 255, 95, 128, 255, 0, 96};
    const RenderTextures::Texture2DDesc desc = {2, 1, 1, WW3D_FORMAT_A8R8G8B8};
    const DX11Textures::MipSource source = {texels, sizeof(texels), sizeof(texels)};
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    if (!Check(DX11Textures::CreateImmutableTexture2D(device, desc, &source, 1, texture), "Create stage zero texture") ||
        !Check(device.CreateShaderResourceView(texture.Get(), nullptr, view.GetAddressOf()), "Create stage zero view"))
        return false;

    D3D11_SAMPLER_DESC descSampler = {};
    descSampler.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    descSampler.AddressU = descSampler.AddressV = descSampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    descSampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    descSampler.MaxAnisotropy = 1;
    descSampler.MaxLOD = D3D11_FLOAT32_MAX;
    ComPtr<ID3D11SamplerState> sampler;
    if (!Check(device.CreateSamplerState(&descSampler, sampler.GetAddressOf()), "Create point sampler"))
        return false;

    auto *srv = view.Get();
    auto *point = sampler.Get();
    context.PSSetShaderResources(0, 1, &srv);
    context.PSSetSamplers(0, 1, &point);
    const struct
    {
        const char *entry;
        std::array<unsigned char, 4> left;
        std::array<unsigned char, 4> right;
    } cases[] = {
        {"OutputDecal", {255, 21, 0, 95}, {0, 255, 128, 96}},
        {"OutputModulated", {37, 14, 0, 67}, {0, 166, 118, 67}},
        {"OutputDecalAlphaTest", ClearPixel, {0, 255, 128, 96}}
    };
    for (const auto &test : cases)
    {
        ComPtr<ID3DBlob> code;
        ComPtr<ID3D11PixelShader> shader;
        if (!CompileShader(test.entry, "ps_5_0", code) ||
            !Check(device.CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                            shader.GetAddressOf()), test.entry))
            return false;
        context.PSSetShader(shader.Get(), nullptr, 0);
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{12, 21, test.left}, {20, 21, test.right}, {0, 0, ClearPixel}}, test.entry))
            return false;
    }
    srv = nullptr;
    point = nullptr;
    context.PSSetShaderResources(0, 1, &srv);
    context.PSSetSamplers(0, 1, &point);
    context.PSSetShader(pipeline.pixelShader.Get(), nullptr, 0);
    std::puts("Fixed-function stage zero select, modulation and alpha cutoff verified");
    return true;
}

bool VerifyStreamingRestart(ID3D11DeviceContext &context, const Pipeline &pipeline,
                            DX11Buffers::StreamingBuffer &vertices, DX11Buffers::StreamingBuffer &indices,
                            const UploadedGeometry &before)
{
    DrawOffsets offsets = {};
    if (!TryDrawOffsets(1, 2, 2, 1, offsets))
        return false;

    constexpr float HalfWidth = float(TargetSize) / 2;
    D3D11_VIEWPORT viewport = {0, 0, HalfWidth, float(TargetSize), 0, 1};
    context.RSSetViewports(1, &viewport);
    BindClearedTarget(context, pipeline);
    const bool firstDraw = Submit(context, before, offsets);
    if (!firstDraw)
    {
        context.OMSetRenderTargets(0, nullptr, nullptr);
        std::fputs("Streaming draw before DISCARD was rejected\n", stderr);
        return false;
    }

    constexpr std::uint32_t newColor = 0x9dc84117u;
    const Vertex replacement[] = {
        {newColor, {-0.75f, -0.75f, 0}, 0, {}},
        {newColor, {0, 0.75f, 0}, 0, {}},
        {newColor, {0.75f, -0.75f, 0}, 0, {}}
    };
    const std::uint16_t newIndices[] = {0, 1, 2};
    // No readback or flush between the old draw and the two DISCARD writes.
    const bool restarted = Check(vertices.Restart(context, 3, replacement, sizeof(replacement)), "Restart drawn vertices") &&
                           Check(indices.Restart(context, 3, newIndices, sizeof(newIndices)), "Restart drawn indices");
    viewport.TopLeftX = HalfWidth;
    context.RSSetViewports(1, &viewport);
    const UploadedGeometry after = {vertices.Get(), indices.Get(), vertices.WrittenElements(), indices.WrittenElements()};
    const bool secondDraw = restarted && Submit(context, after, {0, 0});
    context.OMSetRenderTargets(0, nullptr, nullptr);
    if (!secondDraw)
    {
        std::fputs("Streaming draw after DISCARD was rejected\n", stderr);
        return false;
    }
    if (!VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                                        {{TargetSize / 4, TargetSize / 2, TrianglePixel},
                                         {3 * TargetSize / 4, TargetSize / 2, {0xc8, 0x41, 0x17, 0x9d}},
                                         {0, 0, ClearPixel}}, "Streaming restart"))
        return false;
    std::puts("Streaming restart: draws before and after DISCARD verified");
    return true;
}

bool VerifyTargets(ID3D11Device &device, ID3D11DeviceContext &context, const UploadedGeometry &geometry)
{
    const RenderTargets::ColorDesc color = {TargetSize, TargetSize, WW3D_FORMAT_A8R8G8B8, 1};
    const RenderTargets::DepthDesc depth = {TargetSize, TargetSize, WW3D_ZFORMAT_D24S8, 1};
    const RenderTargets::Viewport viewport = {4, 3, 24, 26, 0.0f, 1.0f};
    DX11Targets::TargetSet targets;
    if (!Check(DX11Targets::Create(device, color, depth, viewport, targets), "Create render targets"))
        return false;

    auto mismatched = depth;
    ++mismatched.height;
    auto outside = viewport;
    outside.width = TargetSize;
    const ComPtr<ID3D11RenderTargetView> original = targets.rtv;
    if (DX11Targets::Create(device, color, mismatched, viewport, targets) != E_INVALIDARG ||
        DX11Targets::Create(device, color, depth, outside, targets) != E_INVALIDARG ||
        targets.rtv.Get() != original.Get())
        return false;

    D3D11_DEPTH_STENCIL_DESC state = {};
    state.DepthEnable = state.StencilEnable = TRUE;
    state.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    state.DepthFunc = D3D11_COMPARISON_LESS;
    state.StencilReadMask = state.StencilWriteMask = 0xff;
    state.FrontFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_COMPARISON_EQUAL};
    state.BackFace = state.FrontFace;
    ComPtr<ID3D11DepthStencilState> depthState;
    if (!Check(device.CreateDepthStencilState(&state, depthState.GetAddressOf()), "Create depth/stencil test state"))
        return false;

    D3D11_TEXTURE2D_DESC desc = {};
    targets.color->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = 0;
    ComPtr<ID3D11Texture2D> staging;
    if (!Check(device.CreateTexture2D(&desc, nullptr, staging.GetAddressOf()), "Create render-target readback"))
        return false;

    context.RSSetViewports(1, &targets.viewport);
    context.OMSetDepthStencilState(depthState.Get(), 7);
    const struct { float depth; UINT8 stencil; std::array<unsigned char, 4> center; } cases[] = {
        {0, 7, ClearPixel}, {1, 8, ClearPixel}, {1, 7, {0xeb, 0xa6, 0x25, 0xb3}}
    };
    for (const auto &test : cases)
    {
        const float clear[] = {0, 0, 0, 1};
        auto *rtv = targets.rtv.Get();
        context.ClearRenderTargetView(rtv, clear);
        context.ClearDepthStencilView(targets.dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
                                      test.depth, test.stencil);
        context.OMSetRenderTargets(1, &rtv, targets.dsv.Get());
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted || !VerifyTarget(context, *targets.color.Get(), *staging.Get(),
                                        {{16, 16, test.center}, {0, 0, ClearPixel}}, "Depth/stencil/viewport"))
            return false;
    }
    DX11Textures::SurfacePixels preview;
    const std::array<unsigned char, 4> center = {0xeb, 0xa6, 0x25, 0xb3};
    if (!Check(DX11Textures::ReadSurfaceRegion(context, *targets.color.Get(), 0, {14, 14, 4, 4}, preview),
               "Read rendered preview pixels") ||
        preview.width != 4 || preview.height != 4 || preview.rowPitch != 16 || preview.bytes.size() != 64 ||
        std::memcmp(preview.bytes.data() + 2 * preview.rowPitch + 8, center.data(), center.size()) != 0)
        return false;
    std::puts("Tightly packed render-target preview pixels verified");
    std::puts("Color target, depth, stencil and viewport verified");
    return true;
}
}

bool RunIndexedDrawTests(ID3D11Device &device, ID3D11DeviceContext &context)
{
    const std::array<Vertex, 6> vertices = {{
        {0xffff0000u, {0, 0, 0}, 0, {}},
        {0xffff0000u, {0, 0, 0}, 0, {}},
        {0xffff0000u, {0, 0, 0}, 0, {}},
        {0xb325a6ebu, {-0.75f, -0.75f, 0}, 0, {0, 0.5f}},
        {0xb325a6ebu, {0, 0.75f, 0}, 0, {0.5f, 0.5f}},
        {0xb325a6ebu, {0.75f, -0.75f, 0}, 0, {1, 0.5f}}
    }};
    const std::array<std::uint16_t, 6> indices = {0, 0, 0, 0, 1, 2};
    const VertexLayout layout = {sizeof(Vertex), 3, {
        {Semantic::Diffuse, 0, ElementType::PackedArgb8, offsetof(Vertex, color)},
        {Semantic::Position, 0, ElementType::Float3, offsetof(Vertex, position)},
        {Semantic::TexCoord, 0, ElementType::Float2, offsetof(Vertex, uv)}
    }};
    const BufferDesc vertexDesc = {Role::Vertex, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                   6, sizeof(Vertex), IndexFormat::Absent, layout};
    const BufferDesc indexDesc = {Role::Index, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                  6, sizeof(indices[0]), IndexFormat::UInt16, {}};
    Pipeline pipeline;
    if (!CreatePipeline(device, layout, pipeline))
        return false;

    ComPtr<ID3D11Buffer> vertexBuffer;
    ComPtr<ID3D11Buffer> indexBuffer;
    if (!Check(DX11Buffers::CreateImmutableBuffer(device, vertexDesc, vertices.data(), sizeof(Vertex) * vertices.size(),
                                                 vertexBuffer), "Create indexed immutable vertex buffer") ||
        !Check(DX11Buffers::CreateImmutableBuffer(device, indexDesc, indices.data(), sizeof(indices[0]) * indices.size(),
                                                 indexBuffer), "Create indexed immutable index buffer"))
        return false;

    const auto uploadStreaming = [&](DX11Buffers::StreamingBuffer &buffer, BufferDesc desc, const void *source)
    {
        desc.update = Update::Streaming;
        desc.element_count += 2;
        const std::size_t bytes = 3 * desc.stride_bytes;
        std::uint32_t first = 0;
        return Check(buffer.Create(device, desc), "Create indexed streaming buffer") &&
               Check(buffer.Append(context, 3, source, bytes, first), "Upload indexed decoy range") && first == 0 &&
               Check(buffer.Append(context, 3, static_cast<const unsigned char *>(source) + bytes, bytes, first),
                     "Upload indexed visible range") && first == 3;
    };

    DX11Buffers::StreamingBuffer streamingVertices;
    DX11Buffers::StreamingBuffer streamingIndices;
    if (!uploadStreaming(streamingVertices, vertexDesc, vertices.data()) ||
        !uploadStreaming(streamingIndices, indexDesc, indices.data()))
        return false;

    const D3D11_VIEWPORT viewport = {0, 0, float(TargetSize), float(TargetSize), 0, 1};
    context.RSSetViewports(1, &viewport);
    context.RSSetState(pipeline.rasterizer.Get());
    context.VSSetShader(pipeline.vertexShader.Get(), nullptr, 0);
    auto *constants = pipeline.transforms.Get();
    context.VSSetConstantBuffers(0, 1, &constants);
    context.PSSetShader(pipeline.pixelShader.Get(), nullptr, 0);
    context.IASetInputLayout(pipeline.layout.Get());
    context.IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    const UploadedGeometry immutable = {vertexBuffer.Get(), indexBuffer.Get(), vertexDesc.element_count,
                                        indexDesc.element_count};
    const UploadedGeometry streaming = {streamingVertices.Get(), streamingIndices.Get(),
                                        streamingVertices.WrittenElements(), streamingIndices.WrittenElements()};
    const bool passed = VerifyIndexedGeometry(context, pipeline, immutable, "Immutable indexed draw") &&
                        VerifyIndexedGeometry(context, pipeline, streaming, "Streaming indexed draw") &&
                        VerifyFixedFunctionTransforms(context, pipeline, immutable) &&
                        VerifyTextureStage(device, context, pipeline, immutable) &&
                        VerifyStreamingRestart(context, pipeline, streamingVertices, streamingIndices, streaming) &&
                        VerifyTargets(device, context, immutable);
    context.ClearState();
    return passed;
}
