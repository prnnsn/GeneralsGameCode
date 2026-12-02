// SPDX-License-Identifier: GPL-3.0-or-later

#include "IndexedDrawSmoke.h"

#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11ImmutableBuffer.h"
#include "WW3D2/Backend/DX11IndexedDraw.h"
#include "WW3D2/Backend/DX11InputLayout.h"
#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"
#include "WW3D2/Backend/DX11StreamingBuffer.h"
#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/ShorelineAlpha.h"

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
    float detailUV[2];
    float normal[3];
};
static_assert(sizeof(Vertex) == 48 && offsetof(Vertex, position) == 4 &&
              offsetof(Vertex, uv) == 20 && offsetof(Vertex, detailUV) == 28 && offsetof(Vertex, normal) == 36);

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
    ComPtr<ID3D11Buffer> fog;
    ComPtr<ID3D11Buffer> textureCoordinates;
    ComPtr<ID3D11RasterizerState> rasterizer;
    ComPtr<ID3D11Texture2D> color;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11Texture2D> staging;
};

using UploadedGeometry = DX11Draw::IndexedGeometry;

struct ExpectedPixel
{
    UINT x;
    UINT y;
    std::array<unsigned char, 4> rgba;
    int tolerance = 0;
    bool exactAlpha = false;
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
    const HRESULT result = DX11FixedFunction::Compile(entry, profile, bytecode, errors);
    if (errors)
        std::fwrite(errors->GetBufferPointer(), 1, errors->GetBufferSize(), stderr);
    return Check(result, entry);
}

bool CreatePipeline(ID3D11Device &device, DX11States::Cache &states, const VertexLayout &layout, Pipeline &pipeline)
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

    const DX11FixedFunction::FogConstants noFog = {};
    const D3D11_SUBRESOURCE_DATA fogData = {&noFog, 0, 0};
    constantsDesc.ByteWidth = sizeof(noFog);
    if (!Check(device.CreateBuffer(&constantsDesc, &fogData, pipeline.fog.GetAddressOf()), "Create fog constants"))
        return false;

    const DX11FixedFunction::TextureCoordinateConstants noTextureTransform = {};
    const D3D11_SUBRESOURCE_DATA coordinateData = {&noTextureTransform, 0, 0};
    constantsDesc.ByteWidth = sizeof(noTextureTransform);
    if (!Check(device.CreateBuffer(&constantsDesc, &coordinateData, pipeline.textureCoordinates.GetAddressOf()),
               "Create texture coordinate constants"))
        return false;

    const void *vertexCode = vertexBytecode->GetBufferPointer();
    const auto vertexCodeBytes = vertexBytecode->GetBufferSize();
    if (!Check(DX11Input::CreatePositionDiffuseUV2Layout(device, layout, vertexCode, vertexCodeBytes, pipeline.layout),
               "Create POSITION/COLOR/TEXCOORD input layout") ||
        !Check(device.CreateVertexShader(vertexCode, vertexCodeBytes, nullptr, pipeline.vertexShader.GetAddressOf()),
               "Create vertex shader") ||
        !Check(device.CreatePixelShader(pixelBytecode->GetBufferPointer(), pixelBytecode->GetBufferSize(),
                                        nullptr, pipeline.pixelShader.GetAddressOf()), "Create pixel shader"))
        return false;

    const ComPtr<ID3D11InputLayout> original = pipeline.layout;
    auto unsupported = layout;
    unsupported.attributes[3].semantic_index = 2;
    if (DX11Input::CreatePositionDiffuseUV2Layout(device, unsupported, vertexCode, vertexCodeBytes, pipeline.layout) !=
        E_INVALIDARG || pipeline.layout.Get() != original.Get())
    {
        std::fputs("Unsupported input layout replaced the valid layout\n", stderr);
        return false;
    }

    if (!Check(states.Get(Renderer::Cull::None, pipeline.rasterizer), "Create rasterizer"))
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
    return DX11Draw::SubmitIndexed(context, geometry, offsets, Topology::TriangleList, 1, 0, 3);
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
            bool same = true;
            for (unsigned channel = 0; channel < pixel.rgba.size(); ++channel)
            {
                const int delta = int(actual[channel]) - int(pixel.rgba[channel]);
                const int tolerance = channel == 3 && pixel.exactAlpha ? 0 : pixel.tolerance;
                same &= delta >= -tolerance && delta <= tolerance;
            }
            if (same)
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
                  const DrawOffsets &offsets, const std::array<unsigned char, 4> &center, const char *name,
                  int tolerance = 0)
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
                        {{TargetSize / 2, TargetSize / 2, center, tolerance}, {0, 0, ClearPixel}}, name);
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

bool VerifyFog(ID3D11DeviceContext &context, const Pipeline &pipeline, const UploadedGeometry &geometry)
{
    using namespace DX11FixedFunction;
    const struct
    {
        FogConstants fog;
        float depth;
        std::array<unsigned char, 4> color;
        const char *name;
    } cases[] = {
        {{{101 / 255.0f, 38 / 255.0f, 35 / 255.0f, 0}, 0.25f, 0.75f, FogMode::Color, FogDistance::ViewDepth},
         -0.125f, TrianglePixel, "Fog near clamp"},
        {{{101 / 255.0f, 38 / 255.0f, 35 / 255.0f, 0}, 0.25f, 0.75f, FogMode::Color, FogDistance::ViewDepth},
         -0.5f, {69, 102, 135, 179}, "Fog depth midpoint"},
        {{{101 / 255.0f, 38 / 255.0f, 35 / 255.0f, 0}, 0.25f, 0.75f, FogMode::Color, FogDistance::ViewDepth},
         -0.875f, {101, 38, 35, 179}, "Fog far clamp"},
        {{{101 / 255.0f, 38 / 255.0f, 35 / 255.0f, 0}, 0.60f, 0.85f, FogMode::Color, FogDistance::ViewDepth},
         -0.5f, TrianglePixel, "Depth-based fog ignores lateral distance"},
        {{{101 / 255.0f, 38 / 255.0f, 35 / 255.0f, 0}, 0.60f, 0.85f, FogMode::Color, FogDistance::Range},
         -0.5f, {101, 38, 35, 179}, "Range-based vertex fog uses radial distance"},
        {{{1, 0, 1, 0}, 0.25f, 0.75f, FogMode::Black, FogDistance::ViewDepth},
         -0.5f, {19, 83, 118, 179}, "Fog scale fragment"},
        {{{1, 0, 1, 0}, 0.25f, 0.75f, FogMode::White, FogDistance::ViewDepth},
         -0.5f, {146, 211, 245, 179}, "White fog"}
    };
    auto transforms = IdentityTransforms();
    transforms.projection[2][2] = -1.0f;
    for (const auto &test : cases)
    {
        transforms.view[2][3] = test.depth;
        context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &transforms, 0, 0);
        context.UpdateSubresource(pipeline.fog.Get(), 0, nullptr, &test.fog, 0, 0);
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{16, 16, test.color, 1}, {0, 0, ClearPixel}}, test.name))
            return false;
    }
    const auto identity = IdentityTransforms();
    const FogConstants noFog = {};
    context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &identity, 0, 0);
    context.UpdateSubresource(pipeline.fog.Get(), 0, nullptr, &noFog, 0, 0);
    std::puts("Fixed-function vertex fog distance, color and alpha verified");
    return true;
}

struct LitPipeline
{
    ComPtr<ID3D11InputLayout> input;
    ComPtr<ID3D11VertexShader> shader;
    ComPtr<ID3D11Buffer> constants;
};

bool CreateLitPipeline(ID3D11Device &device, const VertexLayout &baseLayout, LitPipeline &lit)
{
    auto layout = baseLayout;
    layout.attributes[layout.count++] = {Semantic::Normal, 0, ElementType::Float3, offsetof(Vertex, normal)};
    ComPtr<ID3DBlob> code;
    if (!CompileShader("TransformLitPositionDiffuseUV", "vs_5_0", code) ||
        !Check(DX11Input::CreateLitPositionDiffuseUV2Layout(device, layout, code->GetBufferPointer(),
                                                            code->GetBufferSize(), lit.input), "Create NORMAL layout") ||
        !Check(device.CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                          lit.shader.GetAddressOf()), "Create lit vertex shader"))
        return false;
    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = sizeof(DX11FixedFunction::LightingConstants);
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    return Check(device.CreateBuffer(&desc, nullptr, lit.constants.GetAddressOf()), "Create lighting constants");
}

bool VerifyLighting(ID3D11DeviceContext &context, const Pipeline &pipeline, const LitPipeline &lit,
                    const UploadedGeometry &geometry)
{
    DX11FixedFunction::LightingConstants light = {
        {{0, 0, 1, 0}, {0, 1, 0, 0}, {-1, 0, 0, 0}},
        {0.5f, 0.5f, 0.5f, 0.75f}, {0.5f, 0.5f, 0.5f, 0},
        {0.25f, 0.25f, 0.25f, 0}, {0.0625f, 0, 0.125f, 0},
        {{{1, 0, 0, 0}, {0.5f, 0.25f, 0.125f, 0}},
         {{1, 0, 0, 0}, {0.125f, 0.125f, 0.25f, 0}},
         {{-1, 0, 0, 0}, {0.25f, 0, 0.25f, 0}}},
        1, 0
    };
    auto *buffer = lit.constants.Get();
    context.VSSetConstantBuffers(3, 1, &buffer);
    context.VSSetShader(lit.shader.Get(), nullptr, 0);
    context.IASetInputLayout(lit.input.Get());
    const struct
    {
        float normalDirection;
        unsigned normalize, useVertex;
        std::array<unsigned char, 4> color;
        const char *name;
    } cases[] = {
        {1, 1, 0, {128, 80, 112, 191}, "Normalized material lighting"},
        {1, 0, 0, {207, 128, 159, 191}, "Non-normalized material lighting"},
        {-1, 1, 0, {80, 32, 96, 191}, "Opposing light directions"},
        {1, 1, 1, {71, 94, 152, 179}, "Vertex diffuse and alpha"}
    };
    for (const auto &test : cases)
    {
        light.normalToView[0][2] = test.normalDirection;
        light.normalizeNormals = test.normalize;
        light.useVertexDiffuse = test.useVertex;
        context.UpdateSubresource(lit.constants.Get(), 0, nullptr, &light, 0, 0);
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{16, 16, test.color, 1}, {0, 0, ClearPixel}}, test.name))
            return false;
    }
    context.IASetInputLayout(pipeline.layout.Get());
    context.VSSetShader(pipeline.vertexShader.Get(), nullptr, 0);
    buffer = nullptr;
    context.VSSetConstantBuffers(3, 1, &buffer);
    std::puts("Fixed-function directional lighting, normals and material sources verified");
    return true;
}

bool VerifyEnvironmentCoordinates(ID3D11DeviceContext &context, const Pipeline &pipeline, const LitPipeline &lit,
                                  const UploadedGeometry &geometry)
{
    using namespace DX11FixedFunction;
    auto transforms = IdentityTransforms();
    transforms.view[2][3] = 0.5f;
    context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &transforms, 0, 0);
    auto *buffer = lit.constants.Get();
    context.VSSetConstantBuffers(3, 1, &buffer);
    context.VSSetShader(lit.shader.Get(), nullptr, 0);
    context.IASetInputLayout(lit.input.Get());

    LightingConstants light = {};
    light.normalizeNormals = 1;
    TextureCoordinateConstants coordinates = {
        {{0.5f, 0, 0, 0.5f}, {0, 0.5f, 0, 0.5f}, UVSource::ViewNormal, UVTransformMode::Affine}, {}
    };
    constexpr std::array<unsigned char, 4> first = {255, 21, 0, 95};
    constexpr std::array<unsigned char, 4> second = {0, 255, 128, 96};
    const struct
    {
        UVSource source;
        unsigned localViewer, lighting;
        float normalX;
        float normalZ;
        std::array<unsigned char, 4> left;
    } cases[] = {
        {UVSource::ViewNormal, 1, 1, 0.6f, -0.8f, second},
        {UVSource::ViewNormal, 1, 0, 0.6f, -0.8f, second},
        {UVSource::ViewReflection, 1, 1, 0.0f, -1.0f, first},
        {UVSource::ViewReflection, 1, 0, 0.0f, -1.0f, first},
        {UVSource::ViewReflection, 0, 1, 0.6f, -0.8f, second}
    };
    for (const auto &test : cases)
    {
        light.localViewer = test.localViewer;
        light.lightingEnabled = test.lighting;
        light.normalToView[0][2] = test.normalX;
        light.normalToView[2][2] = test.normalZ;
        coordinates.primary.source = test.source;
        context.UpdateSubresource(lit.constants.Get(), 0, nullptr, &light, 0, 0);
        context.UpdateSubresource(pipeline.textureCoordinates.Get(), 0, nullptr, &coordinates, 0, 0);
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{10, 23, test.left}, {20, 23, second}, {0, 0, ClearPixel}}, "Environment coordinates"))
            return false;
    }
    const auto identity = IdentityTransforms();
    context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &identity, 0, 0);
    context.IASetInputLayout(pipeline.layout.Get());
    context.VSSetShader(pipeline.vertexShader.Get(), nullptr, 0);
    buffer = nullptr;
    context.VSSetConstantBuffers(3, 1, &buffer);
    std::puts("DX8 reference camera normal and local/distant reflection pixels verified with and without lighting");
    return true;
}

bool VerifyLitSingleUV(ID3D11Device &device, ID3D11DeviceContext &context, const Pipeline &pipeline,
                       const LitPipeline &lit)
{
    using namespace DX11FixedFunction;
    struct MeshVertex
    {
        float position[3];
        float normal[3];
        float uv[2];
    };
    const MeshVertex vertices[] = {
        {{-0.75f, -0.75f, 0}, {0, 0, 1}, {0, 0.5f}},
        {{0, 0.75f, 0}, {0, 0, 1}, {0.5f, 0.5f}},
        {{0.75f, -0.75f, 0}, {0, 0, 1}, {1, 0.5f}}
    };
    const std::uint16_t indices[] = {0, 1, 2};
    const VertexLayout layout = {sizeof(MeshVertex), 3, {
        {Semantic::Position, 0, ElementType::Float3, offsetof(MeshVertex, position)},
        {Semantic::Normal, 0, ElementType::Float3, offsetof(MeshVertex, normal)},
        {Semantic::TexCoord, 0, ElementType::Float2, offsetof(MeshVertex, uv)}
    }};
    const BufferDesc vd = {Role::Vertex, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                           3, sizeof(MeshVertex), IndexFormat::Absent, layout};
    const BufferDesc id = {Role::Index, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                           3, sizeof(indices[0]), IndexFormat::UInt16, {}};
    ComPtr<ID3D11Buffer> vb;
    ComPtr<ID3D11Buffer> ib;
    ComPtr<ID3DBlob> code;
    ComPtr<ID3D11InputLayout> input;
    ComPtr<ID3D11VertexShader> shader;
    if (!Check(DX11Buffers::CreateImmutableBuffer(device, vd, vertices, sizeof(vertices), vb), "Upload XYZ/NORMAL/UV") ||
        !Check(DX11Buffers::CreateImmutableBuffer(device, id, indices, sizeof(indices), ib), "Upload mesh indices") ||
        !CompileShader("TransformLitPositionUV", "vs_5_0", code) ||
        !Check(DX11Input::CreateLitPositionUVLayout(device, layout, code->GetBufferPointer(), code->GetBufferSize(), input),
               "Create XYZ/NORMAL/UV layout") ||
        !Check(device.CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, shader.GetAddressOf()),
               "Create XYZ/NORMAL/UV vertex shader"))
        return false;

    auto wrong = layout;
    wrong.attributes[1] = {Semantic::Diffuse, 0, ElementType::PackedArgb8, offsetof(MeshVertex, normal)};
    const auto valid = input;
    if (DX11Input::CreateLitPositionUVLayout(device, wrong, code->GetBufferPointer(), code->GetBufferSize(), input)
        != E_INVALIDARG || input.Get() != valid.Get())
        return false;

    LightingConstants light = {};
    light.normalToView[0][0] = light.normalToView[1][1] = light.normalToView[2][2] = 1.0f;
    light.materialDiffuse[0] = 1.0f;
    light.materialDiffuse[1] = 0.5f;
    light.materialDiffuse[2] = 0.25f;
    light.materialDiffuse[3] = 0.75f;
    light.lights[0] = {{0, 0, 1, 0}, {1, 1, 1, 0}};
    light.useVertexDiffuse = 1; // With no COLOR0, fall back to material diffuse.
    context.UpdateSubresource(lit.constants.Get(), 0, nullptr, &light, 0, 0);
    auto *lighting = lit.constants.Get();
    context.VSSetConstantBuffers(3, 1, &lighting);
    context.VSSetShader(shader.Get(), nullptr, 0);
    context.IASetInputLayout(input.Get());

    const UploadedGeometry geometry = {vb.Get(), ib.Get(), 3, 3, sizeof(MeshVertex)};
    BindClearedTarget(context, pipeline);
    const bool submitted = Submit(context, geometry, {});
    context.OMSetRenderTargets(0, nullptr, nullptr);
    const bool matched = submitted &&
        VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                     {{10, 23, {255, 11, 0, 71}, 1}, {20, 23, {0, 128, 32, 72}, 1}, {0, 0, ClearPixel}},
                     "Lit single-UV geometry");
    context.IASetInputLayout(pipeline.layout.Get());
    context.VSSetShader(pipeline.vertexShader.Get(), nullptr, 0);
    lighting = nullptr;
    context.VSSetConstantBuffers(3, 1, &lighting);
    if (matched)
        std::puts("Packed lit XYZ/NORMAL/UV mesh and material diffuse fallback verified");
    return matched;
}

bool VerifyTextureStages(ID3D11Device &device, ID3D11DeviceContext &context, DX11States::Cache &states,
                        const Pipeline &pipeline, const LitPipeline &lit, const UploadedGeometry &geometry)
{
    using namespace DX11FixedFunction;
    const unsigned char texels[] = {0, 21, 255, 95, 128, 255, 0, 96};
    const unsigned char detailTexels[] = {0, 97, 255, 159, 255, 64, 100, 160};
    const RenderTextures::Texture2DDesc desc = {2, 1, 1, WW3D_FORMAT_A8R8G8B8};
    const DX11Textures::MipSource source = {texels, sizeof(texels), sizeof(texels)};
    DX11Textures::SampledTexture2D texture;
    DX11Textures::SampledTexture2D detail;
    const DX11Textures::MipSource detailSource = {detailTexels, sizeof(detailTexels), sizeof(detailTexels)};
    if (!Check(texture.Create(device, desc, &source, 1), "Create sampled stage zero texture") ||
        !Check(detail.Create(device, desc, &detailSource, 1), "Create sampled detail texture"))
        return false;
    const auto *stageZeroView = texture.View();
    if (texture.Create(device, desc, &source, 0) != E_INVALIDARG || texture.View() != stageZeroView)
        return false;

    DX11States::Sampler descSampler;
    descSampler.u = descSampler.v = Renderer::TextureAddress::Clamp;
    ComPtr<ID3D11SamplerState> sampler;
    if (!Check(states.Get(descSampler, sampler), "Create point sampler"))
        return false;

    ID3D11ShaderResourceView *views[] = {texture.View(), detail.View()};
    ID3D11SamplerState *samplers[] = {sampler.Get(), sampler.Get()};
    context.PSSetShaderResources(0, 2, views);
    context.PSSetSamplers(0, 2, samplers);
    TextureStageProgram program;
    ComPtr<ID3DBlob> diagnostics;
    const HRESULT created = program.Create(device, diagnostics);
    if (diagnostics)
        std::fwrite(diagnostics->GetBufferPointer(), 1, diagnostics->GetBufferSize(), stderr);
    if (!Check(created, "Create texture stage program"))
        return false;
    const struct
    {
        TextureStageConstants constants;
        std::array<unsigned char, 4> left;
        std::array<unsigned char, 4> right;
    } cases[] = {
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled},
         {255, 21, 0, 95}, {0, 255, 128, 96}},
        {{PrimaryColor::Scale, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled},
         {37, 14, 0, 67}, {0, 166, 118, 67}},
        {{PrimaryColor::Add, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled},
         {255, 187, 235, 67}, {37, 255, 255, 67}},
        {{PrimaryColor::Scale2X, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled},
         {74, 27, 0, 67}, {0, 255, 236, 67}},
        {{PrimaryColor::Scale, DetailColor::Select, DetailAlpha::Keep, AlphaTest::Disabled},
         {100, 64, 255, 67}, {255, 97, 0, 67}},
        {{PrimaryColor::Select, DetailColor::Scale, DetailAlpha::Scale, AlphaTest::Disabled},
         {100, 5, 0, 60}, {0, 97, 0, 60}},
        {{PrimaryColor::Select, DetailColor::AddSmooth, DetailAlpha::AddSmooth, AlphaTest::Disabled},
         {255, 80, 255, 195}, {255, 255, 128, 195}},
        {{PrimaryColor::Select, DetailColor::Add, DetailAlpha::Keep, AlphaTest::Disabled},
         {255, 85, 255, 95}, {255, 255, 128, 96}},
        {{PrimaryColor::Select, DetailColor::Subtract, DetailAlpha::Keep, AlphaTest::Disabled},
         {0, 43, 255, 95}, {255, 0, 0, 96}},
        {{PrimaryColor::Select, DetailColor::ReverseSubtract, DetailAlpha::Keep, AlphaTest::Disabled},
         {155, 0, 0, 95}, {0, 158, 128, 96}},
        {{PrimaryColor::Select, DetailColor::BlendTextureAlpha, DetailAlpha::Keep, AlphaTest::Disabled},
         {158, 48, 160, 95}, {159, 156, 48, 96}},
        {{PrimaryColor::Select, DetailColor::BlendCurrentAlpha, DetailAlpha::Keep, AlphaTest::Disabled},
         {197, 37, 95, 95}, {96, 196, 80, 96}},
        {{PrimaryColor::Select, DetailColor::AddSigned, DetailAlpha::Keep, AlphaTest::Disabled},
         {228, 0, 128, 95}, {128, 225, 1, 96}},
        {{PrimaryColor::Select, DetailColor::AddSigned2X, DetailAlpha::Keep, AlphaTest::Disabled},
         {255, 0, 255, 95}, {255, 255, 1, 96}},
        {{PrimaryColor::Select, DetailColor::Scale2X, DetailAlpha::Keep, AlphaTest::Disabled},
         {200, 11, 0, 95}, {0, 194, 0, 96}},
        {{PrimaryColor::Select, DetailColor::ModulateAlphaAddColor, DetailAlpha::Keep, AlphaTest::Disabled},
         {255, 45, 95, 95}, {96, 255, 128, 96}},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Select, AlphaTest::LessEqual, 0x9f},
         ClearPixel, {0, 255, 128, 159}},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::GreaterEqual, 0x60},
         ClearPixel, {0, 255, 128, 96}},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Scale, AlphaTest::GreaterEqual, 0x60},
         ClearPixel, ClearPixel},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::GreaterEqual, 95},
         {255, 21, 0, 95}, {0, 255, 128, 96}},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::LessEqual, 95},
         {255, 21, 0, 95}, ClearPixel},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::GreaterEqual, 255},
         ClearPixel, ClearPixel},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled, 255},
         {255, 21, 0, 95}, {0, 255, 128, 96}},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::GreaterEqual,
          0x60, MeshShroudMode::Disabled, 0.45f},
         ClearPixel, {0, 255, 128, 43}},
        {{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled,
          0, MeshShroudMode::Disabled, 0.45f, 0.45f},
         {115, 9, 0, 43}, {0, 115, 58, 43}},
    };
    for (unsigned i = 0; i < std::size(cases); ++i)
    {
        const auto &test = cases[i];
        if (!Check(program.Bind(context, test.constants), "Bind texture stage program"))
            return false;
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        // Allow one UNORM step for arithmetic. Selection and the threshold
        // fixtures remain exact, including every channel of rejected pixels.
        const bool arithmetic = test.constants.primary != PrimaryColor::Select ||
            (test.constants.detail != DetailColor::Keep && test.constants.detail != DetailColor::Select) ||
            test.constants.alpha == DetailAlpha::Scale || test.constants.alpha == DetailAlpha::AddSmooth ||
            test.constants.outputAlphaScale != 1.0f || test.constants.outputColorScale != 1.0f;
        const int leftTolerance = arithmetic && test.left != ClearPixel ? 1 : 0;
        const int rightTolerance = arithmetic && test.right != ClearPixel ? 1 : 0;
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{12, 21, test.left, leftTolerance}, {20, 21, test.right, rightTolerance}, {0, 0, ClearPixel}},
                          "Texture stage"))
        {
            std::fprintf(stderr, "Texture stage case %u failed\n", i);
            return false;
        }
    }

    const TextureStageConstants detailColor = {PrimaryColor::Select, DetailColor::Select, DetailAlpha::Keep,
                                               AlphaTest::Disabled};
    const TextureCoordinateConstants remapped = {
        {{}, {}, UVSource::UV1}, {{}, {}, UVSource::UV0}
    };
    const TextureCoordinateConstants transformed = {
        {{0.5f, 0, 0.5f, 0}, {0, 1, 0, 0}, UVSource::UV0, UVTransformMode::Affine},
        {{-1, 0, 1, 0}, {0, 1, 0, 0}, UVSource::UV1, UVTransformMode::Affine}
    };
    const struct
    {
        TextureCoordinateConstants coordinates;
        std::array<unsigned char, 4> left;
        std::array<unsigned char, 4> right;
    } coordinateCases[] = {
        {remapped, {255, 97, 0, 96}, {100, 64, 255, 95}},
        {transformed, {255, 97, 0, 96}, {100, 64, 255, 96}}
    };
    if (!Check(program.Bind(context, detailColor), "Bind remapped texture stages"))
        return false;
    for (const auto &test : coordinateCases)
    {
        context.UpdateSubresource(pipeline.textureCoordinates.Get(), 0, nullptr, &test.coordinates, 0, 0);
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{12, 21, test.left}, {20, 21, test.right}, {0, 0, ClearPixel}}, "Texture coordinates"))
            return false;
    }
    const TextureStageConstants primaryTexture = {PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep,
                                                   AlphaTest::Disabled};
    TextureCoordinateConstants projected = {};
    projected.primary = {{0, 0, 0, 0.45f}, {0, 0, 0, 0.5f}, UVSource::ViewPosition,
                         UVTransformMode::Projected, {}, {2, 0, 0, 2}};
    context.UpdateSubresource(pipeline.textureCoordinates.Get(), 0, nullptr, &projected, 0, 0);
    if (!Check(program.Bind(context, primaryTexture), "Bind projected primary texture"))
        return false;
    BindClearedTarget(context, pipeline);
    const bool projectedDraw = Submit(context, geometry, {3, 3});
    context.OMSetRenderTargets(0, nullptr, nullptr);
    // Reference pixels sampled on DX8. At (10,23), dividing at the vertices
    // would yield the second texel instead of the first.
    if (!projectedDraw ||
        !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                      {{6, 25, {0, 255, 128, 96}}, {10, 23, {255, 21, 0, 95}},
                       {20, 23, {255, 21, 0, 95}}, {0, 0, ClearPixel}}, "Projected primary texture"))
        return false;

    projected.detail = projected.primary;
    projected.primary = {};
    context.UpdateSubresource(pipeline.textureCoordinates.Get(), 0, nullptr, &projected, 0, 0);
    if (!Check(program.Bind(context, detailColor), "Bind projected detail texture"))
        return false;
    BindClearedTarget(context, pipeline);
    const bool detailDraw = Submit(context, geometry, {3, 3});
    context.OMSetRenderTargets(0, nullptr, nullptr);
    if (!detailDraw ||
        !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                      {{6, 25, {100, 64, 255, 95}}, {10, 23, {255, 97, 0, 95}},
                       {20, 23, {255, 97, 0, 96}}, {0, 0, ClearPixel}}, "Projected detail texture"))
        return false;

    const TextureCoordinateConstants reflectedScreen = {{}, {{}, {}, UVSource::ScreenPosition}};
    context.UpdateSubresource(pipeline.textureCoordinates.Get(), 0, nullptr, &reflectedScreen, 0, 0);
    if (!Check(program.Bind(context, detailColor), "Bind screen-projected reflection"))
        return false;
    BindClearedTarget(context, pipeline);
    const bool reflectedDraw = Submit(context, geometry, {3, 3});
    context.OMSetRenderTargets(0, nullptr, nullptr);
    if (!reflectedDraw || !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
        {{12, 21, {255, 97, 0, 95}}, {20, 21, {100, 64, 255, 96}}, {0, 0, ClearPixel}},
        "Legacy wave screen-space reflection coordinates"))
        return false;
    std::puts("Legacy wave screen-space reflection coordinates verified");

    const TextureCoordinateConstants cameraAffine = {
        {{0.5f, 0, 0, 0.5f}, {0, 0, 0, 0.5f}, UVSource::ViewPosition, UVTransformMode::Affine}, {}
    };
    context.UpdateSubresource(pipeline.textureCoordinates.Get(), 0, nullptr, &cameraAffine, 0, 0);
    if (!Check(program.Bind(context, primaryTexture), "Bind camera-space texture stage"))
        return false;
    const auto identity = IdentityTransforms();
    for (const float shift : {0.0f, 0.5f})
    {
        // Move the view-space point while keeping the triangle in the same
        // screen pixels. The sample can only change through the UV source.
        auto transforms = identity;
        transforms.view[0][3] = shift;
        transforms.projection[0][3] = -shift;
        context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &transforms, 0, 0);
        BindClearedTarget(context, pipeline);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        const std::array<unsigned char, 4> left =
            shift == 0.0f ? std::array<unsigned char, 4>{255, 21, 0, 95} : std::array<unsigned char, 4>{0, 255, 128, 96};
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{10, 23, left}, {20, 23, {0, 255, 128, 96}}, {0, 0, ClearPixel}}, "Camera-space affine texture"))
            return false;
    }
    context.UpdateSubresource(pipeline.transforms.Get(), 0, nullptr, &identity, 0, 0);
    if (!VerifyEnvironmentCoordinates(context, pipeline, lit, geometry))
        return false;

    const TextureCoordinateConstants defaults = {};
    context.UpdateSubresource(pipeline.textureCoordinates.Get(), 0, nullptr, &defaults, 0, 0);
    if (!Check(program.Bind(context, cases[1].constants), "Bind modulated texture stage"))
        return false;
    if (!VerifyLitSingleUV(device, context, pipeline, lit))
        return false;

    ComPtr<ID3D11SamplerState> linear;
    auto linearSampler = descSampler;
    linearSampler.min = linearSampler.mag = Renderer::TextureFilter::Linear;
    if (!Check(states.Get(linearSampler, linear), "Create linear sampler") || linear.Get() == sampler.Get())
        return false;
    auto *linearState = linear.Get();
    context.PSSetSamplers(0, 1, &linearState);
    if (!Check(program.Bind(context, cases[0].constants), "Bind texture select stage") ||
        !VerifyPixels(context, pipeline, geometry, {3, 3}, {117, 148, 69, 96}, "Linear sampler", 1))
        return false;

    // Overlapping projectors darken only the shaded mesh color. Alpha remains
    // available for the source-over blend and the projection has finite bounds.
    const unsigned char maskPixel[] = {128, 128, 128, 255};
    const RenderTextures::Texture2DDesc maskDesc = {1, 1, 1, WW3D_FORMAT_A8R8G8B8};
    const DX11Textures::MipSource maskSource = {maskPixel, sizeof(maskPixel), sizeof(maskPixel)};
    DX11Textures::SampledTexture2D mask;
    if (!Check(mask.Create(device, maskDesc, &maskSource, 1), "Create projected shadow mask"))
        return false;
    ID3D11ShaderResourceView *maskViews[] = {mask.View(), mask.View()};
    context.PSSetShaderResources(9, 2, maskViews);
    context.PSSetSamplers(9, 1, &linearState);
    context.PSSetSamplers(0, 1, samplers);
    auto shadowStages = cases[0].constants;
    shadowStages.projectedShadowCount = 2;
    for (unsigned i = 0; i < shadowStages.projectedShadowCount; ++i)
    {
        shadowStages.projectedShadows[i][0][0] = 1.0f;
        shadowStages.projectedShadows[i][0][3] = 1.0f;
        shadowStages.projectedShadows[i][1][3] = 0.5f;
        shadowStages.projectedShadows[i][2][3] = 1.0f;
    }
    if (!Check(program.Bind(context, shadowStages), "Bind two projected mesh shadows"))
        return false;
    BindClearedTarget(context, pipeline);
    const bool submitted = Submit(context, geometry, {3, 3});
    context.OMSetRenderTargets(0, nullptr, nullptr);
    ID3D11ShaderResourceView *emptyMaskViews[2] = {};
    context.PSSetShaderResources(9, 2, emptyMaskViews);
    if (!submitted || !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
        {{10, 23, {64, 5, 0, 95}, 1, true}, {20, 23, {0, 255, 128, 96}}, {0, 0, ClearPixel}},
        "Overlapping projected mesh shadows preserve alpha"))
        return false;
    std::puts("Overlapping projected mesh shadows preserve alpha and pixels outside the projection");

    // Two half-intensity maps contribute a quarter-intensity highlight.
    context.PSSetShaderResources(2, 2, maskViews);
    context.PSSetSamplers(2, 2, samplers);
    auto waterStages = cases[1].constants;
    waterStages.detail = DetailColor::Scale;
    for (const auto mode : {WaterHighlights::Flat, WaterHighlights::River})
    {
        waterStages.water = mode;
        if (!Check(program.Bind(context, waterStages), "Bind water highlights"))
            return false;
        BindClearedTarget(context, pipeline);
        const bool drawn = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        const std::array<unsigned char, 4> expected = mode == WaterHighlights::Flat
            ? std::array<unsigned char, 4>{40, 20, 64, 67} : std::array<unsigned char, 4>{152, 104, 224, 60};
        if (!drawn || !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
            {{12, 21, expected, 1}, {0, 0, ClearPixel}}, "Water highlights, shroud and river edge"))
            return false;
    }
    context.PSSetShaderResources(2, 2, emptyMaskViews);
    std::puts("Flat-water shroud and river edge combined with native highlights");

    // The signed V channel shifts U through the off-diagonal matrix term.
    const unsigned char bumpPixel[] = {0, 0x81};
    const RenderTextures::Texture2DDesc bumpDesc = {1, 1, 1, WW3D_FORMAT_U8V8};
    const DX11Textures::MipSource bumpSource = {bumpPixel, sizeof(bumpPixel), sizeof(bumpPixel)};
    DX11Textures::SampledTexture2D bump;
    if (!Check(bump.Create(device, bumpDesc, &bumpSource, 1), "Create signed UV bump map"))
        return false;
    auto *bumpView = bump.View();
    context.PSSetShaderResources(0, 1, &bumpView);
    TextureStageConstants bumpStages{PrimaryColor::BumpEnvironment, DetailColor::Select,
                                    DetailAlpha::Keep, AlphaTest::Disabled};
    for (float rotationTerm : {0.0f, -0.5f})
    {
        bumpStages.bumpMatrix[1] = rotationTerm;
        if (!Check(program.Bind(context, bumpStages), "Bind signed UV bump stage"))
            return false;
        BindClearedTarget(context, pipeline);
        const bool drawn = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        const std::array<unsigned char, 4> reflected = rotationTerm == 0.0f ?
            std::array<unsigned char, 4>{255, 97, 0, 179} : std::array<unsigned char, 4>{100, 64, 255, 179};
        if (!drawn || !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
            {{20, 23, reflected}, {0, 0, ClearPixel}}, "Signed bump displaces the detail texture"))
            return false;
    }
    context.PSSetShaderResources(0, 1, views);
    std::puts("Signed U8V8 bump environment displacement verified");

    auto unsupported = linearSampler;
    unsupported.min = Renderer::TextureFilter::Anisotropic;
    if (states.Get(unsupported, linear) != E_INVALIDARG || linear.Get() != linearState ||
        !Check(states.Get(descSampler, linear), "Retrieve point sampler") || linear.Get() != sampler.Get())
        return false;

    ID3D11ShaderResourceView *nullViews[2] = {};
    ID3D11SamplerState *nullSamplers[2] = {};
    context.PSSetShaderResources(0, 2, nullViews);
    context.PSSetSamplers(0, 2, nullSamplers);
    ID3D11Buffer *nullConstants = nullptr;
    context.PSSetConstantBuffers(1, 1, &nullConstants);
    context.PSSetShader(pipeline.pixelShader.Get(), nullptr, 0);
    std::puts("Fixed-function stage zero and detail color/alpha operations verified");
    std::puts("Per-draw alpha reference, inclusive comparisons and disabled alpha test verified");
    std::puts("Texture UV source selection and independent affine transforms verified");
    std::puts("DX8 reference projected texture pixels and independent detail projection verified");
    std::puts("Camera-space affine texture source verified with unchanged screen coverage");
    std::puts("Point and linear samplers, cache reuse and invalid descriptor verified");
    return true;
}

bool VerifyClipSpaceTextured2D(ID3D11Device &device, ID3D11DeviceContext &context, DX11States::Cache &states,
                               const Pipeline &pipeline)
{
    using namespace DX11FixedFunction;
    constexpr ClipSpace2DVertex vertices[] = {
        {{-1.0f, -1.0f, 0.5f}, 0x80ffffffu, {0.25f, 0.5f}},
        {{-1.0f,  1.0f, 0.5f}, 0x80ffffffu, {0.25f, 0.5f}},
        {{ 1.0f, -1.0f, 0.5f}, 0x80ffffffu, {0.25f, 0.5f}}
    };
    constexpr std::uint16_t indices[] = {0, 1, 2};
    const BufferDesc vertexDesc = {Role::Vertex, Storage::Gpu, Update::Streaming, Recreation::Regenerate,
                                   3, sizeof(vertices[0]), IndexFormat::Absent, ClipSpace2DLayout};
    const BufferDesc indexDesc = {Role::Index, Storage::Gpu, Update::Streaming, Recreation::Regenerate,
                                  3, sizeof(indices[0]), IndexFormat::UInt16, {}};
    DX11Buffers::StreamingBuffer vb;
    DX11Buffers::StreamingBuffer ib;
    if (!Check(vb.Create(device, vertexDesc), "Create clip-space vertex stream") ||
        !Check(ib.Create(device, indexDesc), "Create clip-space index stream") ||
        !Check(vb.Restart(context, 3, vertices, sizeof(vertices)), "Upload clip-space vertices") ||
        !Check(ib.Restart(context, 3, indices, sizeof(indices)), "Upload clip-space indices"))
        return false;

    constexpr unsigned char texels[] = {0, 21, 255, 95, 128, 255, 0, 96};
    const DX11Textures::MipSource source = {texels, sizeof(texels), sizeof(texels)};
    DX11Textures::SampledTexture2D texture;
    ClipSpace2DProgram vertexProgram;
    TextureStageProgram textureProgram;
    ComPtr<ID3DBlob> diagnostics;
    const auto reportShader = [&](HRESULT result, const char *operation) {
        if (diagnostics)
            std::fwrite(diagnostics->GetBufferPointer(), 1, diagnostics->GetBufferSize(), stderr);
        return Check(result, operation);
    };
    if (!Check(texture.Create(device, {2, 1, 1, WW3D_FORMAT_A8R8G8B8}, &source, 1), "Create 2D fixture texture") ||
        !reportShader(vertexProgram.Create(device, diagnostics), "Create clip-space 2D program") ||
        !reportShader(textureProgram.Create(device, diagnostics), "Create 2D texture stage program"))
        return false;

    ComPtr<ID3D11RasterizerState> rasterizer;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11SamplerState> point;
    if (!Check(states.Get(Renderer::Cull::None, rasterizer), "Create clip-space rasterizer") ||
        !Check(states.Get(DX11States::Blend{}, blend), "Create clip-space blend state") ||
        !Check(states.Get(DX11States::Sampler{}, point), "Create clip-space point sampler") ||
        !Check(vertexProgram.Bind(context), "Bind clip-space vertex program") ||
        !Check(textureProgram.Bind(context, {PrimaryColor::Scale, DetailColor::Keep, DetailAlpha::Keep,
                                            AlphaTest::Disabled}), "Bind clip-space texture stages"))
        return false;

    auto *view = texture.View();
    auto *sampler = point.Get();
    context.RSSetState(rasterizer.Get());
    context.OMSetBlendState(blend.Get(), nullptr, 0xffffffffu);
    context.PSSetShaderResources(0, 1, &view);
    context.PSSetSamplers(0, 1, &sampler);
    BindClearedTarget(context, pipeline);
    const UploadedGeometry geometry = {vb.Get(), ib.Get(), vb.WrittenElements(), ib.WrittenElements(),
                                        sizeof(vertices[0])};
    const bool submitted = Submit(context, geometry, {0, 0});
    context.OMSetRenderTargets(0, nullptr, nullptr);
    if (!submitted || !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                                    {{10, 22, {255, 21, 0, 48}, 1}, {25, 7, ClearPixel}},
                                    "W3D 2D clip-space texture"))
        return false;

    context.PSSetShaderResources(1, 1, &view);
    context.PSSetSamplers(1, 1, &sampler);
    const std::array<unsigned char, 4> expected[] = {
        {255, 21, 0, 128}, {172, 11, 0, 255}, {255, 21, 0, 95}, {0, 21, 0, 36}
    };
    for (unsigned mode = 1; mode <= std::size(expected); ++mode)
    {
        TextureStageConstants effect{PrimaryColor::Select, DetailColor::Keep, DetailAlpha::Keep, AlphaTest::Disabled};
        effect.viewportEffect = mode;
        effect.viewportEffectParameters[0] = 1.0f;
        effect.viewportEffectParameters[1] = mode == 2 ? 0.0f : 1.0f;
        effect.viewportEffectParameters[2] = mode == 4 ? 0.5f : 0.0f;
        effect.viewportEffectParameters[3] = mode == 2 ? 0.5f : 0.0f;
        if (!Check(textureProgram.Bind(context, effect), "Bind viewport effect"))
            return false;
        BindClearedTarget(context, pipeline);
        const bool drawn = Submit(context, geometry, {0, 0});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!drawn || !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
            {{10, 22, expected[mode - 1], 1}, {25, 7, ClearPixel}}, "Viewport filter"))
            return false;
    }
    view = nullptr;
    context.PSSetShaderResources(1, 1, &view);
    std::puts("Viewport copy, monochrome tint, framebuffer and circle masks verified");
    sampler = nullptr;
    context.PSSetShaderResources(0, 1, &view);
    context.PSSetSamplers(0, 1, &sampler);
    ID3D11Buffer *constants = nullptr;
    context.PSSetConstantBuffers(1, 1, &constants);
    context.IASetInputLayout(pipeline.layout.Get());
    context.VSSetShader(pipeline.vertexShader.Get(), nullptr, 0);
    context.PSSetShader(pipeline.pixelShader.Get(), nullptr, 0);
    context.RSSetState(pipeline.rasterizer.Get());
    context.OMSetBlendState(nullptr, nullptr, 0xffffffffu);

    std::puts("W3D 2D clip-space texture, streaming buffers and vertex alpha verified");
    return true;
}

bool VerifyTerrainShaders(ID3D11Device &device, ID3D11DeviceContext &context, DX11States::Cache &states,
                          const Pipeline &pipeline, VertexLayout layout, const UploadedGeometry &geometry)
{
    using Factor = Renderer::BlendFactor;
    const DX11States::Blend writeRgb = {false, Factor::One, Factor::Zero,
        D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN | D3D11_COLOR_WRITE_ENABLE_BLUE};
    DX11States::Sampler point;
    point.u = point.v = Renderer::TextureAddress::Clamp;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11BlendState> blend;
    if (!Check(states.Get(point, sampler), "Terrain point sampler") ||
        !Check(states.Get(writeRgb, blend), "Terrain RGB write mask"))
        return false;

    constexpr std::uint32_t texels[][2] = {
        {0xff78f0c8, 0xfff0a078}, {0xffff8080, 0xff80ff40},
        {0xff80c0ff, 0xffff80c0}, {0xffe0ff80, 0xff80e0ff}
    };
    const RenderTextures::Texture2DDesc textureDesc = {2, 1, 1, WW3D_FORMAT_A8R8G8B8};
    ComPtr<ID3D11ShaderResourceView> textureViews[4];
    ID3D11ShaderResourceView *views[4] = {};
    for (unsigned stage = 0; stage < std::size(views); ++stage)
    {
        ComPtr<ID3D11Texture2D> texture;
        const DX11Textures::MipSource source = {texels[stage], sizeof(texels[stage]), sizeof(texels[stage])};
        if (!Check(DX11Textures::CreateImmutableTexture2D(device, textureDesc, &source, 1, texture), "Terrain texture") ||
            !Check(device.CreateShaderResourceView(texture.Get(), nullptr, textureViews[stage].GetAddressOf()),
                   "Terrain texture view"))
            return false;
        views[stage] = textureViews[stage].Get();
    }

    const DX11FixedFunction::TerrainTextureCoordinates coordinates = {
        {{-0.5f, 0, 0, 0.5f}, {0, 0, 0, 0.5f}},
        {{0.5f, 0, 0, 0.5f}, {0, 0, 0, 0.5f}},
        {{-0.5f, 0, 0, 0.5f}, {0, 0, 0, 0.5f}}
    };
    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = sizeof(coordinates);
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    const D3D11_SUBRESOURCE_DATA data = {&coordinates, 0, 0};
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3DBlob> code;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11InputLayout> input;
    --layout.count; // This variant reads one mesh UV. The other coordinates are generated.
    if (!Check(device.CreateBuffer(&desc, &data, constants.GetAddressOf()), "Terrain coordinates buffer") ||
        !CompileShader("TransformTerrainVertex", "vs_5_0", code) ||
        !Check(DX11Input::CreatePositionDiffuseUVLayout(device, layout, code->GetBufferPointer(),
                                                        code->GetBufferSize(), input), "Terrain input layout") ||
        !Check(device.CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                         vertexShader.GetAddressOf()), "Terrain vertex shader"))
        return false;

    auto *constantBuffer = constants.Get();
    context.VSSetConstantBuffers(6, 1, &constantBuffer);
    context.VSSetShader(vertexShader.Get(), nullptr, 0);
    context.IASetInputLayout(input.Get());
    ID3D11SamplerState *samplers[] = {sampler.Get(), sampler.Get(), sampler.Get(), sampler.Get()};
    context.PSSetShaderResources(0, 4, views);
    context.PSSetSamplers(0, 4, samplers);
    context.OMSetBlendState(blend.Get(), nullptr, 0xffffffffu);

    const struct { const char *entry; std::array<unsigned char, 4> left; std::array<unsigned char, 4> right; } cases[] = {
        {"OutputTerrainSingle", {37, 83, 118, 77}, {19, 166, 59, 77}},
        {"OutputTerrainBase", {35, 52, 55, 77}, {9, 156, 46, 77}},
        {"OutputTerrainOneMap", {17, 39, 55, 77}, {9, 78, 35, 77}},
        {"OutputTerrainTwoMaps", {9, 35, 55, 77}, {8, 78, 17, 77}}
    };
    const float clear[] = {0, 0, 0, 77.0f / 255};
    for (const auto &test : cases)
    {
        ComPtr<ID3DBlob> pixelCode;
        ComPtr<ID3D11PixelShader> pixelShader;
        if (!CompileShader(test.entry, "ps_5_0", pixelCode) ||
            !Check(device.CreatePixelShader(pixelCode->GetBufferPointer(), pixelCode->GetBufferSize(),
                                            nullptr, pixelShader.GetAddressOf()), "Terrain pixel shader"))
            return false;
        context.PSSetShader(pixelShader.Get(), nullptr, 0);
        auto *target = pipeline.target.Get();
        context.ClearRenderTargetView(target, clear);
        context.OMSetRenderTargets(1, &target, nullptr);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                          {{10, 23, test.left, 1, true}, {20, 23, test.right, 1, true}, {0, 0, {0, 0, 0, 77}}},
                          test.entry))
            return false;
    }

    ID3D11ShaderResourceView *emptyViews[4] = {};
    ID3D11SamplerState *emptySamplers[4] = {};
    context.PSSetShaderResources(0, 4, emptyViews);
    context.PSSetSamplers(0, 4, emptySamplers);
    constantBuffer = nullptr;
    context.VSSetConstantBuffers(6, 1, &constantBuffer);
    context.VSSetShader(pipeline.vertexShader.Get(), nullptr, 0);
    context.IASetInputLayout(pipeline.layout.Get());
    context.PSSetShader(pipeline.pixelShader.Get(), nullptr, 0);
    context.OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    std::puts("Four retail terrain shader formulas and destination alpha verified");
    return true;
}

bool VerifyShorelineBlend(ID3D11Device &device, ID3D11DeviceContext &context, DX11States::Cache &states,
                          const Pipeline &pipeline, const UploadedGeometry &geometry)
{
    using Factor = Renderer::BlendFactor;
    constexpr unsigned rgbMask = D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                 D3D11_COLOR_WRITE_ENABLE_BLUE;
    const DX11States::Blend writeAlpha = {false, Factor::One, Factor::Zero, D3D11_COLOR_WRITE_ENABLE_ALPHA};
    const DX11States::Blend blendWater = {true, Factor::DestAlpha, Factor::InvDestAlpha, rgbMask};
    const DX11States::Blend addWater = {true, Factor::DestAlpha, Factor::One, rgbMask};
    ComPtr<ID3D11BlendState> alphaOnly;
    ComPtr<ID3D11BlendState> water;
    ComPtr<ID3D11BlendState> additive;
    if (!Check(states.Get(writeAlpha, alphaOnly), "Shoreline alpha mask") ||
        !Check(states.Get(blendWater, water), "Water destination-alpha blend") ||
        !Check(states.Get(addWater, additive), "Water additive destination-alpha blend"))
        return false;

    constexpr int opacityCap = 160;
    std::array<std::uint32_t, ShorelineAlpha::RampSize> texels = {};
    for (int index = 0; index < ShorelineAlpha::RampSize; ++index)
        texels[index] = ShorelineAlpha::Texel(index, opacityCap);
    const DX11Textures::MipSource source = {texels.data(), sizeof(texels), sizeof(texels)};
    const RenderTextures::Texture2DDesc desc = {ShorelineAlpha::RampSize, 1, 1, WW3D_FORMAT_A8R8G8B8};
    DX11States::Sampler point;
    point.u = point.v = Renderer::TextureAddress::Clamp;
    ComPtr<ID3D11SamplerState> sampler;
    ComPtr<ID3D11Texture2D> ramp;
    ComPtr<ID3D11ShaderResourceView> view;
    ComPtr<ID3DBlob> code;
    ComPtr<ID3D11PixelShader> maskShader;
    if (!Check(states.Get(point, sampler), "Shoreline ramp sampler") ||
        !Check(DX11Textures::CreateImmutableTexture2D(device, desc, &source, 1, ramp), "Upload shoreline alpha ramp") ||
        !Check(device.CreateShaderResourceView(ramp.Get(), nullptr, view.GetAddressOf()), "Shoreline ramp view") ||
        !CompileShader("OutputDecal", "ps_5_0", code) ||
        !Check(device.CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                        maskShader.GetAddressOf()), "Shoreline alpha shader"))
        return false;

    const float clear[] = {32.0f / 255, 64.0f / 255, 96.0f / 255, 128.0f / 255};
    constexpr std::array<unsigned char, 4> ground = {32, 64, 96, 128};
    const struct
    {
        ID3D11BlendState *blend;
        std::array<unsigned char, 4> left;
        std::array<unsigned char, 4> right;
    } cases[] = {
        {water.Get(), {33, 92, 134, 69}, {35, 128, 183, 160}},
        {additive.Get(), {42, 109, 160, 69}, {55, 168, 243, 160}}
    };
    auto *target = pipeline.target.Get();
    auto *textureView = view.Get();
    auto *rampSampler = sampler.Get();
    for (const auto &test : cases)
    {
        context.ClearRenderTargetView(target, clear);
        context.OMSetRenderTargets(1, &target, nullptr);
        context.OMSetBlendState(alphaOnly.Get(), nullptr, 0xffffffffu);
        context.PSSetShader(maskShader.Get(), nullptr, 0);
        context.PSSetShaderResources(0, 1, &textureView);
        context.PSSetSamplers(0, 1, &rampSampler);
        const bool maskDrawn = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!maskDrawn ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                         {{10, 23, {32, 64, 96, 69}}, {20, 23, {32, 64, 96, 160}}, {0, 0, ground}},
                         "Shoreline alpha prepass"))
            return false;

        context.OMSetRenderTargets(1, &target, nullptr);
        context.OMSetBlendState(test.blend, nullptr, 0xffffffffu);
        context.PSSetShader(pipeline.pixelShader.Get(), nullptr, 0);
        const bool waterDrawn = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!waterDrawn ||
            !VerifyTarget(context, *pipeline.color.Get(), *pipeline.staging.Get(),
                         {{10, 23, test.left, 1, true}, {20, 23, test.right, 1, true}, {0, 0, ground}},
                         "Water composition"))
            return false;
    }
    textureView = nullptr;
    rampSampler = nullptr;
    context.PSSetShaderResources(0, 1, &textureView);
    context.PSSetSamplers(0, 1, &rampSampler);
    context.OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    std::puts("Shoreline alpha ramp, RGB preservation and both water blends verified");
    return true;
}

bool VerifyRasterizerAndBlend(ID3D11DeviceContext &context, DX11States::Cache &states, const Pipeline &pipeline,
                              const UploadedGeometry &geometry)
{
    using Cull = Renderer::Cull;
    ComPtr<ID3D11RasterizerState> cull;
    if (!Check(states.Get(Cull::Clockwise, cull), "Create clockwise cull state"))
        return false;
    context.RSSetState(cull.Get());
    if (!VerifyPixels(context, pipeline, geometry, {3, 3}, ClearPixel, "Cull clockwise triangle") ||
        !Check(states.Get(Cull::CounterClockwise, cull), "Create counterclockwise cull state"))
        return false;
    context.RSSetState(cull.Get());
    if (!VerifyPixels(context, pipeline, geometry, {3, 3}, TrianglePixel, "Keep clockwise triangle"))
        return false;
    context.RSSetState(pipeline.rasterizer.Get());

    using Factor = Renderer::BlendFactor;
    const DX11States::Blend blend = {true, Factor::SrcColor, Factor::InvSrcColor};
    ComPtr<ID3D11BlendState> state;
    if (!Check(states.Get(blend, state), "Create color-factor blend state"))
        return false;
    context.OMSetBlendState(state.Get(), nullptr, 0xffffffffu);
    if (!VerifyPixels(context, pipeline, geometry, {3, 3}, {5, 108, 217, 202}, "Blend color and alpha", 1))
        return false;

    auto disabled = blend;
    disabled.enabled = false;
    if (!Check(states.Get(disabled, state), "Create disabled blend state"))
        return false;
    context.OMSetBlendState(state.Get(), nullptr, 0xffffffffu);
    if (!VerifyPixels(context, pipeline, geometry, {3, 3}, TrianglePixel, "Blend disabled"))
        return false;
    context.OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    std::puts("Clockwise/counterclockwise culling and RGBA color-factor blending verified");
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
        {newColor, {-0.75f, -0.75f, 0}, 0, {}, {}, {}},
        {newColor, {0, 0.75f, 0}, 0, {}, {}, {}},
        {newColor, {0.75f, -0.75f, 0}, 0, {}, {}, {}}
    };
    const std::uint16_t newIndices[] = {0, 1, 2};
    // No readback or flush between the old draw and the two DISCARD writes.
    const bool restarted = Check(vertices.Restart(context, 3, replacement, sizeof(replacement)), "Restart drawn vertices") &&
                           Check(indices.Restart(context, 3, newIndices, sizeof(newIndices)), "Restart drawn indices");
    viewport.TopLeftX = HalfWidth;
    context.RSSetViewports(1, &viewport);
    const UploadedGeometry after = {vertices.Get(), indices.Get(), vertices.WrittenElements(),
                                    indices.WrittenElements(), sizeof(Vertex)};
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

bool VerifyStencilComposite(ID3D11DeviceContext &context, DX11States::Cache &states,
                            const DX11Targets::TargetSet &targets, ID3D11Texture2D &staging,
                            const UploadedGeometry &geometry)
{
    using Compare = Renderer::Compare;
    using Factor = Renderer::BlendFactor;
    using StencilOp = Renderer::StencilOp;

    // Match the single high-bit occlusion mode in W3DVolumetricShadow.
    DX11States::DepthStencil volume;
    volume.depthWrite = false;
    volume.stencilTest = true;
    volume.stencilCompare = Compare::NotEqual;
    volume.stencilReadMask = 0x80;
    volume.stencilPass = StencilOp::IncrementWrap;
    ComPtr<ID3D11DepthStencilState> increment;
    if (!Check(states.Get(volume, increment), "Create shadow increment state"))
        return false;

    volume.stencilPass = StencilOp::DecrementSaturate;
    ComPtr<ID3D11DepthStencilState> decrement;
    if (!Check(states.Get(volume, decrement), "Create shadow decrement state"))
        return false;

    auto composite = volume;
    composite.depthCompare = Compare::Always;
    composite.stencilCompare = Compare::LessEqual;
    composite.stencilReadMask = 0x7f;
    composite.stencilPass = StencilOp::Keep;
    ComPtr<ID3D11DepthStencilState> readCount;
    ComPtr<ID3D11BlendState> colorOff;
    ComPtr<ID3D11BlendState> darken;
    if (!Check(states.Get(composite, readCount), "Create shadow composite stencil state") ||
        !Check(states.Get(DX11States::Blend{false, Factor::One, Factor::Zero, 0}, colorOff), "Disable color writes") ||
        !Check(states.Get(DX11States::Blend{true, Factor::DestColor, Factor::Zero}, darken), "Create shadow blend state"))
        return false;

    constexpr std::array<unsigned char, 4> background = {192, 128, 64, 255};
    constexpr std::array<unsigned char, 4> shadow = {177, 83, 9, 179};
    const float clear[] = {64.0f / 255, 128.0f / 255, 192.0f / 255, 1};
    auto *rtv = targets.rtv.Get();
    const struct { UINT8 initial; bool reverse; std::array<unsigned char, 4> expected; } cases[] = {
        {0, false, background}, {1, false, shadow}, {0x80, false, background}, {0, true, shadow}
    };
    for (const auto &test : cases)
    {
        context.ClearRenderTargetView(rtv, clear);
        context.ClearDepthStencilView(targets.dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, test.initial);
        context.OMSetRenderTargets(1, &rtv, targets.dsv.Get());
        context.OMSetBlendState(colorOff.Get(), nullptr, 0xffffffffu);

        // The triangle represents a pixel covered by both faces. At count zero,
        // exchanging increment and saturating decrement leaves a false shadow.
        context.OMSetDepthStencilState(test.reverse ? decrement.Get() : increment.Get(), 0x80);
        if (!Submit(context, geometry, {3, 3}))
            return false;
        context.OMSetDepthStencilState(test.reverse ? increment.Get() : decrement.Get(), 0x80);
        if (!Submit(context, geometry, {3, 3}))
            return false;

        context.OMSetBlendState(darken.Get(), nullptr, 0xffffffffu);
        context.OMSetDepthStencilState(readCount.Get(), 1);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        if (!submitted || !VerifyTarget(context, *targets.color.Get(), staging,
                                        {{16, 16, test.expected, 1}, {0, 0, background}}, "Stencil shadow order"))
            return false;
    }
    std::puts("Stencil volume order, occlusion bit and multiplicative shadow composite verified");
    return true;
}

bool VerifyScreenSpace(ID3D11Device &device, ID3D11DeviceContext &context, DX11States::Cache &states,
                       const DX11Targets::TargetSet &targets, ID3D11Texture2D &staging)
{
    struct ScreenVertex
    {
        float xyzrhw[4];
        std::uint32_t color;
    };
    constexpr std::uint32_t color = 0xb325a6ebu;
    const ScreenVertex vertices[] = {
        {{9.25f, 7.25f, 0.625f, 1.0f}, color}, {{15.25f, 7.25f, 0.625f, 0.5f}, color},
        {{9.25f, 13.25f, 0.625f, 0.5f}, color}, {{15.25f, 13.25f, 0.625f, 2.0f}, color}
    };
    const std::uint16_t indices[] = {0, 1, 2, 3};
    const VertexLayout layout = {sizeof(ScreenVertex), 2, {
        {Semantic::TransformedPosition, 0, ElementType::Float4, offsetof(ScreenVertex, xyzrhw)},
        {Semantic::Diffuse, 0, ElementType::PackedArgb8, offsetof(ScreenVertex, color)}
    }};
    const BufferDesc vertexDesc = {Role::Vertex, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                   4, sizeof(ScreenVertex), IndexFormat::Absent, layout};
    const BufferDesc indexDesc = {Role::Index, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                  4, sizeof(indices[0]), IndexFormat::UInt16, {}};
    ComPtr<ID3D11Buffer> vb;
    ComPtr<ID3D11Buffer> ib;
    if (!Check(DX11Buffers::CreateImmutableBuffer(device, vertexDesc, vertices, sizeof(vertices), vb), "Create XYZRHW buffer") ||
        !Check(DX11Buffers::CreateImmutableBuffer(device, indexDesc, indices, sizeof(indices), ib), "Create XYZRHW indices"))
        return false;

    ComPtr<ID3DBlob> code;
    ComPtr<ID3D11VertexShader> shader;
    ComPtr<ID3D11InputLayout> input;
    if (!CompileShader("TransformScreenDiffuse", "vs_5_0", code) ||
        !Check(DX11Input::CreateTransformedPositionDiffuseLayout(device, layout, code->GetBufferPointer(),
               code->GetBufferSize(), input), "Create XYZRHW input layout") ||
        !Check(device.CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr,
                                         shader.GetAddressOf()), "Create XYZRHW vertex shader"))
        return false;
    const auto checked = input;
    auto xyz = layout;
    xyz.attributes[0].semantic = Semantic::Position;
    xyz.attributes[0].type = ElementType::Float3;
    if (DX11Input::CreateTransformedPositionDiffuseLayout(device, xyz, code->GetBufferPointer(),
        code->GetBufferSize(), input) != E_INVALIDARG || input.Get() != checked.Get())
        return false;

    auto viewport = targets.viewport;
    viewport.MinDepth = 0.25f;
    viewport.MaxDepth = 0.75f;
    const DX11FixedFunction::ScreenSpaceConstants screen = {
        {viewport.TopLeftX, viewport.TopLeftY}, {1.0f / viewport.Width, 1.0f / viewport.Height},
        viewport.MinDepth, 1.0f / (viewport.MaxDepth - viewport.MinDepth), {}
    };
    D3D11_BUFFER_DESC constantsDesc = {};
    constantsDesc.ByteWidth = sizeof(screen);
    constantsDesc.Usage = D3D11_USAGE_IMMUTABLE;
    constantsDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    const D3D11_SUBRESOURCE_DATA data = {&screen, 0, 0};
    ComPtr<ID3D11Buffer> constants;
    DX11States::DepthStencil depth;
    depth.depthWrite = false;
    depth.depthCompare = Renderer::Compare::Equal;
    ComPtr<ID3D11DepthStencilState> equal;
    if (!Check(device.CreateBuffer(&constantsDesc, &data, constants.GetAddressOf()), "Create XYZRHW viewport constants") ||
        !Check(states.Get(depth, equal), "Create XYZRHW depth state"))
        return false;

    context.RSSetViewports(1, &viewport);
    context.VSSetShader(shader.Get(), nullptr, 0);
    auto *screenSlot = constants.Get();
    context.VSSetConstantBuffers(4, 1, &screenSlot);
    context.IASetInputLayout(input.Get());
    const UploadedGeometry geometry = {vb.Get(), ib.Get(), 4, 4, sizeof(ScreenVertex)};
    context.OMSetBlendState(nullptr, nullptr, 0xffffffffu);
    context.OMSetDepthStencilState(equal.Get(), 0);

    const std::array<unsigned char, 4> bgra = {0xeb, 0xa6, 0x25, 0xb3};
    const float clear[] = {0, 0, 0, 1};
    auto *rtv = targets.rtv.Get();
    for (const float z : {0.5f, 0.625f})
    {
        context.ClearRenderTargetView(rtv, clear);
        context.ClearDepthStencilView(targets.dsv.Get(), D3D11_CLEAR_DEPTH, z, 0);
        context.OMSetRenderTargets(1, &rtv, targets.dsv.Get());
        const bool rejectedFan = !DX11Draw::SubmitIndexed(context, geometry, {}, Topology::TriangleFan, 2, 0, 4);
        const bool submitted = DX11Draw::SubmitIndexed(context, geometry, {}, Topology::TriangleStrip, 2, 0, 4);
        context.OMSetRenderTargets(0, nullptr, nullptr);
        const auto &expected = z == 0.625f ? bgra : ClearPixel;
        if (!rejectedFan || !submitted || !VerifyTarget(context, *targets.color.Get(), staging,
                          {{9, 9, ClearPixel}, {10, 9, expected}, {15, 13, expected},
                           {16, 10, ClearPixel}, {12, 7, ClearPixel}}, "XYZRHW pixel centers and depth"))
            return false;
    }
    std::puts("Transformed XYZRHW coverage, viewport offset and depth verified");
    std::puts("Indexed triangle strip submitted and unsupported triangle fan rejected");
    return true;
}

bool VerifyTargets(ID3D11Device &device, ID3D11DeviceContext &context, DX11States::Cache &states,
                   const UploadedGeometry &geometry)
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

    DX11States::DepthStencil state;
    state.depthWrite = false;
    state.depthCompare = Renderer::Compare::Less;
    state.stencilTest = true;
    state.stencilCompare = Renderer::Compare::Equal;
    ComPtr<ID3D11DepthStencilState> depthState;
    if (!Check(states.Get(state, depthState), "Create depth/stencil test state"))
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

    auto write = state;
    write.depthWrite = true;
    write.stencilCompare = Renderer::Compare::Always;
    write.stencilWriteMask = 0x0f;
    write.stencilPass = Renderer::StencilOp::Replace;
    auto read = state;
    read.depthCompare = Renderer::Compare::Equal;
    ComPtr<ID3D11DepthStencilState> writeState;
    ComPtr<ID3D11DepthStencilState> readState;
    if (!Check(states.Get(write, writeState), "Create depth/stencil write state") ||
        !Check(states.Get(read, readState), "Create depth/stencil read state"))
        return false;

    const float clear[] = {0, 0, 0, 1};
    auto *rtv = targets.rtv.Get();
    context.ClearDepthStencilView(targets.dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0xa0);
    context.OMSetRenderTargets(1, &rtv, targets.dsv.Get());
    context.OMSetDepthStencilState(writeState.Get(), 0x0b);
    if (!Submit(context, geometry, {3, 3}))
        return false;
    // Preserve the depth/stencil from the write pass while clearing the color.
    for (const UINT reference : {0x0bu, 0xabu})
    {
        context.ClearRenderTargetView(rtv, clear);
        context.OMSetDepthStencilState(readState.Get(), reference);
        const bool submitted = Submit(context, geometry, {3, 3});
        context.OMSetRenderTargets(0, nullptr, nullptr);
        const auto &expected = reference == 0xab ? center : ClearPixel;
        if (!submitted || !VerifyTarget(context, *targets.color.Get(), *staging.Get(),
                                        {{16, 16, expected}, {0, 0, ClearPixel}}, "Depth and masked stencil write"))
            return false;
        context.OMSetRenderTargets(1, &rtv, targets.dsv.Get());
    }
    context.OMSetRenderTargets(0, nullptr, nullptr);
    std::puts("Depth and masked stencil re-read across passes verified");
    return VerifyStencilComposite(context, states, targets, *staging.Get(), geometry) &&
        VerifyScreenSpace(device, context, states, targets, *staging.Get());
}
}

namespace
{
bool VerifyConstantUploadCache(ID3D11Device &device, ID3D11DeviceContext &context)
{
    using DX11FixedFunction::ConstantUploadCache;
    using DX11FixedFunction::FogConstants;
    const D3D11_BUFFER_DESC native = {sizeof(FogConstants), D3D11_USAGE_DEFAULT,
                                      D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
    const D3D11_BUFFER_DESC readback = {sizeof(FogConstants), D3D11_USAGE_STAGING,
                                        0, D3D11_CPU_ACCESS_READ, 0, 0};
    ComPtr<ID3D11Buffer> buffer, staging;
    if (!Check(device.CreateBuffer(&native, nullptr, buffer.GetAddressOf()), "Create cache test constants") ||
        !Check(device.CreateBuffer(&readback, nullptr, staging.GetAddressOf()), "Create constant readback"))
        return false;

    const auto matches = [&](const FogConstants &expected)
    {
        context.CopyResource(staging.Get(), buffer.Get());
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        if (!Check(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped), "Read cached constants"))
            return false;
        const bool same = mapped.pData && std::memcmp(mapped.pData, &expected, sizeof(expected)) == 0;
        context.Unmap(staging.Get(), 0);
        return same;
    };

    ConstantUploadCache<FogConstants> cache;
    FogConstants values = {};
    if (!cache.UploadIfChanged(context, *buffer.Get(), values) || !matches(values) ||
        cache.UploadIfChanged(context, *buffer.Get(), values))
        return false;

    // Bitwise, not numerical comparison: a negative zero must be uploaded.
    const std::uint32_t negativeZero = 0x80000000u;
    std::memcpy(&values.start, &negativeZero, sizeof(negativeZero));
    if (!cache.UploadIfChanged(context, *buffer.Get(), values) || !matches(values) ||
        cache.UploadIfChanged(context, *buffer.Get(), values))
        return false;

    values.end = 25.0f;
    if (!cache.UploadIfChanged(context, *buffer.Get(), values) || !matches(values))
        return false;

    // Replacing a resource requires an upload even for unchanged values.
    ComPtr<ID3D11Buffer> replacement;
    if (!Check(device.CreateBuffer(&native, nullptr, replacement.GetAddressOf()), "Recreate cached constants"))
        return false;
    buffer = replacement;
    cache.Invalidate();
    if (!cache.UploadIfChanged(context, *buffer.Get(), values) || !matches(values))
        return false;

    std::puts("Constant upload cache: first, equal, signed zero, changed, replacement verified");
    return true;
}
}

bool RunIndexedDrawTests(ID3D11Device &device, ID3D11DeviceContext &context)
{
    if (!VerifyConstantUploadCache(device, context))
        return false;
    const std::array<Vertex, 6> vertices = {{
        {0xffff0000u, {0, 0, 0}, 0, {}, {}, {}},
        {0xffff0000u, {0, 0, 0}, 0, {}, {}, {}},
        {0xffff0000u, {0, 0, 0}, 0, {}, {}, {}},
        {0xb325a6ebu, {-0.75f, -0.75f, 0}, 0, {0, 0.5f}, {1, 0.5f}, {0, 0, 2}},
        {0xb325a6ebu, {0, 0.75f, 0}, 0, {0.5f, 0.5f}, {0.5f, 0.5f}, {0, 0, 2}},
        {0xb325a6ebu, {0.75f, -0.75f, 0}, 0, {1, 0.5f}, {0, 0.5f}, {0, 0, 2}}
    }};
    const std::array<std::uint16_t, 6> indices = {0, 0, 0, 0, 1, 2};
    const VertexLayout layout = {sizeof(Vertex), 4, {
        {Semantic::Diffuse, 0, ElementType::PackedArgb8, offsetof(Vertex, color)},
        {Semantic::Position, 0, ElementType::Float3, offsetof(Vertex, position)},
        {Semantic::TexCoord, 0, ElementType::Float2, offsetof(Vertex, uv)},
        {Semantic::TexCoord, 1, ElementType::Float2, offsetof(Vertex, detailUV)}
    }};
    const BufferDesc vertexDesc = {Role::Vertex, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                   6, sizeof(Vertex), IndexFormat::Absent, layout};
    const BufferDesc indexDesc = {Role::Index, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                  6, sizeof(indices[0]), IndexFormat::UInt16, {}};
    DX11Draw::ImmutableGeometry buffers;
    const DX11Draw::ImmutableBufferSource vertexData = {vertexDesc, vertices.data(), sizeof(Vertex) * vertices.size()};
    const DX11Draw::ImmutableBufferSource indexData = {indexDesc, indices.data(), sizeof(indices[0]) * indices.size()};
    if (!Check(buffers.Create(device, vertexData, indexData), "Create indexed immutable buffers"))
        return false;

    const auto immutable = buffers.Borrow();
    const DX11Draw::ImmutableBufferSource truncatedIndices = {indexDesc, indices.data(), indexData.byteCount - 1};
    if (buffers.Create(device, vertexData, truncatedIndices) != E_INVALIDARG ||
        buffers.Borrow().vertices != immutable.vertices || buffers.Borrow().indices != immutable.indices)
        return false;

    DX11States::Cache states(device);
    Pipeline pipeline;
    LitPipeline lit;
    if (!CreatePipeline(device, states, buffers.Layout(), pipeline) || !CreateLitPipeline(device, buffers.Layout(), lit))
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
    auto *fog = pipeline.fog.Get();
    context.VSSetConstantBuffers(2, 1, &fog);
    context.PSSetConstantBuffers(2, 1, &fog);
    auto *coordinates = pipeline.textureCoordinates.Get();
    context.VSSetConstantBuffers(5, 1, &coordinates);
    context.PSSetShader(pipeline.pixelShader.Get(), nullptr, 0);
    context.IASetInputLayout(pipeline.layout.Get());
    const UploadedGeometry streaming = {streamingVertices.Get(), streamingIndices.Get(),
                                        streamingVertices.WrittenElements(), streamingIndices.WrittenElements(),
                                        sizeof(Vertex)};
    const bool passed = VerifyIndexedGeometry(context, pipeline, immutable, "Immutable indexed draw") &&
                        VerifyIndexedGeometry(context, pipeline, streaming, "Streaming indexed draw") &&
                        VerifyFixedFunctionTransforms(context, pipeline, immutable) &&
                        VerifyFog(context, pipeline, immutable) &&
                        VerifyLighting(context, pipeline, lit, immutable) &&
                        VerifyTextureStages(device, context, states, pipeline, lit, immutable) &&
                        VerifyClipSpaceTextured2D(device, context, states, pipeline) &&
                        VerifyTerrainShaders(device, context, states, pipeline, layout, immutable) &&
                        VerifyShorelineBlend(device, context, states, pipeline, immutable) &&
                        VerifyRasterizerAndBlend(context, states, pipeline, immutable) &&
                        VerifyStreamingRestart(context, pipeline, streamingVertices, streamingIndices, streaming) &&
                        VerifyTargets(device, context, states, immutable);
    context.ClearState();
    return passed;
}
