// SPDX-License-Identifier: GPL-3.0-or-later

#include "WW3D2/Backend/DX11ImmutableBuffer.h"
#include "WW3D2/Backend/DX11RewritableBuffer.h"
#include "WW3D2/Backend/DX11StreamingBuffer.h"
#include "IndexedDrawSmoke.h"
#include "ResourceRecoverySmoke.h"
#include "TextureUploadSmoke.h"
#include "TextureStorageSmoke.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dxgi.h>

namespace
{
using Microsoft::WRL::ComPtr;

struct Vertex
{
    float position[3];
    std::uint32_t color;
};
static_assert(sizeof(Vertex) == 16 && offsetof(Vertex, color) == 12);

bool Check(HRESULT result, const char *operation)
{
    if (SUCCEEDED(result))
        return true;
    std::fprintf(stderr, "%s failed: 0x%08lx\n", operation, static_cast<unsigned long>(result));
    return false;
}

bool ReportAdapter(const ComPtr<ID3D11Device> &device, bool warp, D3D_FEATURE_LEVEL level)
{
    ComPtr<IDXGIDevice> dxgi;
    if (!Check(device.As(&dxgi), "Query IDXGIDevice"))
        return false;
    ComPtr<IDXGIAdapter> adapter;
    if (!Check(dxgi->GetAdapter(adapter.GetAddressOf()), "Get DXGI adapter"))
        return false;
    DXGI_ADAPTER_DESC desc = {};
    if (!Check(adapter->GetDesc(&desc), "Get adapter description"))
        return false;
    std::printf("Driver: %s; feature level: 0x%x; vendor: 0x%x; device: 0x%x\n",
                warp ? "WARP" : "hardware", static_cast<unsigned>(level), desc.VendorId, desc.DeviceId);
    return true;
}

bool VerifyBuffer(ID3D11Device &device, ID3D11DeviceContext &context, ID3D11Buffer &buffer,
                  const D3D11_BUFFER_DESC &expectedDesc, const void *expected,
                  std::size_t expectedBytes, const char *name)
{
    D3D11_BUFFER_DESC desc = {};
    buffer.GetDesc(&desc);
    if (expectedBytes > desc.ByteWidth || desc.ByteWidth != expectedDesc.ByteWidth ||
        desc.Usage != expectedDesc.Usage || desc.BindFlags != expectedDesc.BindFlags ||
        desc.CPUAccessFlags != expectedDesc.CPUAccessFlags || desc.MiscFlags != 0 || desc.StructureByteStride != 0)
    {
        std::fprintf(stderr, "%s: unexpected native buffer description\n", name);
        return false;
    }

    D3D11_BUFFER_DESC stagingDesc = {};
    stagingDesc.ByteWidth = desc.ByteWidth;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Buffer> staging;
    if (!Check(device.CreateBuffer(&stagingDesc, nullptr, staging.GetAddressOf()), "Create staging buffer"))
        return false;

    context.CopyResource(staging.Get(), &buffer);
    D3D11_MAPPED_SUBRESOURCE data = {};
    if (!Check(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &data), "Map staging buffer"))
        return false;
    const bool matches = data.pData && std::memcmp(data.pData, expected, expectedBytes) == 0;
    context.Unmap(staging.Get(), 0);
    if (!matches)
    {
        std::fprintf(stderr, "%s: byte-for-byte comparison failed\n", name);
        return false;
    }

    std::printf("%s: verified %zu bytes\n", name, expectedBytes);
    return true;
}

template <typename T, std::size_t N>
bool VerifyRewritable(ID3D11Device &device, ID3D11DeviceContext &context, RenderBuffers::BufferDesc desc,
                      const std::array<T, N> &data, UINT binding, const char *name)
{
    static_assert(N >= 4);
    const D3D11_BUFFER_DESC expectedDesc = {sizeof(T) * N, D3D11_USAGE_DEFAULT, binding, 0, 0, 0};
    desc.update = RenderBuffers::Update::Rewritable;
    DX11Buffers::RewritableBuffer buffer;
    if (!Check(buffer.Create(device, desc), "Create rewritable buffer") || buffer.Begin(N, 1) || buffer.Begin(0, 0))
        return false;

    const auto *identity = buffer.Get();
    auto *write = buffer.Begin(1, N - 2);
    if (!write || buffer.Begin(0, 1) || buffer.Create(device, desc) != E_UNEXPECTED || buffer.Get() != identity)
        return false;
    std::memcpy(write, data.data() + 1, (N - 2) * sizeof(T));
    if (!buffer.Finish(context) || buffer.Finish(context))
        return false;

    std::array<T, N> expected = {};
    std::copy(data.begin() + 1, data.end() - 1, expected.begin() + 1);
    if (!VerifyBuffer(device, context, *buffer.Get(), expectedDesc, expected.data(), sizeof(expected), name))
        return false;

    ComPtr<ID3D11DeviceContext> deferred;
    if (!Check(device.CreateDeferredContext(0, deferred.GetAddressOf()), "Create rejected deferred rewrite context"))
        return false;
    write = buffer.Begin(1, 1);
    if (!write)
        return false;
    std::memset(write, 0xfe, sizeof(T));
    if (buffer.Finish(*deferred.Get()))
        return false;

    const void *retained = buffer.Begin(1, 1);
    return retained && std::memcmp(retained, data.data() + 1, sizeof(T)) == 0 && buffer.Finish(context) &&
        VerifyBuffer(device, context, *buffer.Get(), expectedDesc, expected.data(), sizeof(expected), name);
}

template <typename T, std::size_t N>
bool VerifyStreaming(ID3D11Device &device, ID3D11DeviceContext &context, RenderBuffers::BufferDesc desc,
                     const std::array<T, N> &data, UINT binding, const char *name)
{
    static_assert(N >= 4 && N <= RenderBuffers::MaxElements);
    constexpr auto count = static_cast<std::uint32_t>(N);
    constexpr auto split = count / 2;
    constexpr std::uint32_t unset = UINT32_MAX;
    const D3D11_BUFFER_DESC expected = {sizeof(T) * N, D3D11_USAGE_DYNAMIC, binding, D3D11_CPU_ACCESS_WRITE, 0, 0};
    desc.update = RenderBuffers::Update::Streaming;
    DX11Buffers::StreamingBuffer buffer;
    if (!Check(buffer.Create(device, desc), "Create streaming buffer"))
        return false;

    std::uint32_t first = unset;
    if (buffer.Append(context, 0, data.data(), 0, first) != E_INVALIDARG ||
        first != unset || buffer.WrittenElements() != 0)
    {
        std::fprintf(stderr, "%s: empty append changed the buffer state\n", name);
        return false;
    }
    if (!Check(buffer.Append(context, split, data.data(), split * sizeof(T), first), "Initial DISCARD write") ||
        first != 0 || buffer.WrittenElements() != split ||
        !Check(buffer.Append(context, count - split, data.data() + split, (count - split) * sizeof(T), first),
               "Append NO_OVERWRITE write") || first != split || buffer.WrittenElements() != count)
    {
        std::fprintf(stderr, "%s: unexpected append range\n", name);
        return false;
    }

    first = unset;
    if (buffer.Append(context, 1, data.data(), sizeof(T), first) != E_INVALIDARG || first != unset ||
        buffer.Restart(context, 2, data.data(), sizeof(T)) != E_INVALIDARG || buffer.WrittenElements() != count)
    {
        std::fprintf(stderr, "%s: rejected write changed the buffer state\n", name);
        return false;
    }
    if (!VerifyBuffer(device, context, *buffer.Get(), expected, data.data(), sizeof(T) * N, name))
        return false;

    if (!Check(buffer.Restart(context, 2, data.data() + N - 2, 2 * sizeof(T)), "Restart DISCARD write") ||
        buffer.WrittenElements() != 2 ||
        !Check(buffer.Append(context, 2, data.data(), 2 * sizeof(T), first), "Append after restart") ||
        first != 2 || buffer.WrittenElements() != 4)
    {
        std::fprintf(stderr, "%s: unexpected write range after restart\n", name);
        return false;
    }
    const std::array<T, 4> restarted = {data[N - 2], data[N - 1], data[0], data[1]};
    return VerifyBuffer(device, context, *buffer.Get(), expected, restarted.data(), restarted.size() * sizeof(T), name);
}

bool RunBufferTests(ID3D11Device &device, ID3D11DeviceContext &context)
{
    using namespace RenderBuffers;

    std::array<Vertex, 260> vertices = {};
    for (std::size_t i = 0; i < vertices.size(); ++i)
    {
        const auto index = static_cast<std::uint32_t>(i);
        const float position = static_cast<float>(index);
        vertices[i] = {{position, -position, position * 0.5f},
                       0xff000000u | ((index * 0x030507u) & 0x00ffffffu)};
    }
    // Exercise both bytes of UInt16 while keeping every index in the vertex range.
    const std::array<std::uint16_t, 6> indices = {0, 2, 1, 257, 259, 258};
    const std::size_t vertexBytes = vertices.size() * sizeof(Vertex);
    const std::size_t indexBytes = indices.size() * sizeof(indices[0]);

    const VertexLayout layout = {sizeof(Vertex), 2, {
        {Semantic::Position, 0, ElementType::Float3, offsetof(Vertex, position)},
        {Semantic::Diffuse, 0, ElementType::PackedArgb8, offsetof(Vertex, color)}
    }};
    const BufferDesc vertexDesc = {Role::Vertex, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                   static_cast<std::uint32_t>(vertices.size()), sizeof(Vertex), IndexFormat::Absent, layout};
    const BufferDesc indexDesc = {Role::Index, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
                                  static_cast<std::uint32_t>(indices.size()), sizeof(indices[0]), IndexFormat::UInt16, {}};
    const D3D11_BUFFER_DESC expectedVertex = {static_cast<UINT>(vertexBytes), D3D11_USAGE_IMMUTABLE,
                                             D3D11_BIND_VERTEX_BUFFER, 0, 0, 0};
    const D3D11_BUFFER_DESC expectedIndex = {static_cast<UINT>(indexBytes), D3D11_USAGE_IMMUTABLE,
                                            D3D11_BIND_INDEX_BUFFER, 0, 0, 0};

    ComPtr<ID3D11Buffer> vertexBuffer;
    if (!Check(DX11Buffers::CreateImmutableBuffer(device, vertexDesc, vertices.data(), vertexBytes, vertexBuffer),
               "Create immutable vertex buffer") ||
        !VerifyBuffer(device, context, *vertexBuffer.Get(), expectedVertex,
                      vertices.data(), vertexBytes, "Vertex buffer"))
        return false;

    ComPtr<ID3D11Buffer> indexBuffer;
    if (!Check(DX11Buffers::CreateImmutableBuffer(device, indexDesc, indices.data(), indexBytes, indexBuffer),
               "Create immutable index buffer") ||
        !VerifyBuffer(device, context, *indexBuffer.Get(), expectedIndex,
                      indices.data(), indexBytes, "UInt16 index buffer"))
        return false;

    const ComPtr<ID3D11Buffer> original = vertexBuffer;
    const auto rejects = [&](const char *name, const BufferDesc &desc, const void *data, std::size_t bytes)
    {
        const HRESULT failure = DX11Buffers::CreateImmutableBuffer(device, desc, data, bytes, vertexBuffer);
        if (failure == E_INVALIDARG && vertexBuffer.Get() == original.Get())
            return true;
        std::fprintf(stderr, "%s: expected E_INVALIDARG with the existing buffer preserved\n", name);
        return false;
    };

    auto cpuDesc = vertexDesc;
    cpuDesc.storage = Storage::CpuSorting;
    auto streamingDesc = vertexDesc;
    streamingDesc.update = Update::Streaming;
    auto invalidLayout = vertexDesc;
    invalidLayout.layout.attributes[1].byte_offset = 0;
    auto invalidIndex = indexDesc;
    invalidIndex.index_format = IndexFormat::Absent;
    if (!rejects("Null source", vertexDesc, nullptr, vertexBytes) ||
        !rejects("Short source", vertexDesc, vertices.data(), vertexBytes - 1) ||
        !rejects("Oversized source", indexDesc, indices.data(), indexBytes + 1) ||
        !rejects("CPU-only storage", cpuDesc, vertices.data(), vertexBytes) ||
        !rejects("Streaming update", streamingDesc, vertices.data(), vertexBytes) ||
        !rejects("Overlapping vertex fields", invalidLayout, vertices.data(), vertexBytes) ||
        !rejects("Missing index format", invalidIndex, indices.data(), indexBytes))
        return false;

    std::puts("Invalid inputs rejected and existing buffer preserved");
    if (!VerifyRewritable(device, context, vertexDesc, vertices, D3D11_BIND_VERTEX_BUFFER, "Rewritable vertex buffer") ||
        !VerifyRewritable(device, context, indexDesc, indices, D3D11_BIND_INDEX_BUFFER, "Rewritable UInt16 index buffer"))
        return false;
    std::puts("DX11 rewritable geometry passed: partial writes, retained bytes and rejected deferred updates");

    if (!VerifyStreaming(device, context, vertexDesc, vertices, D3D11_BIND_VERTEX_BUFFER, "Streaming vertex buffer") ||
        !VerifyStreaming(device, context, indexDesc, indices, D3D11_BIND_INDEX_BUFFER, "Streaming UInt16 index buffer"))
        return false;
    std::puts("Streaming append, overflow and restart checks passed");
    return true;
}
}

int main(int argc, char **argv)
{
    bool warp = false;
    const char *dds = nullptr;
    for (int i = 1; i < argc; ++i)
    {
        if (!std::strcmp(argv[i], "--warp") && !warp)
            warp = true;
        else if (!std::strcmp(argv[i], "--dds") && !dds && i + 1 < argc)
            dds = argv[++i];
        else
        {
            std::fputs("Usage: gfx_dx11_buffer_smoke [--warp] [--dds file]\n", stderr);
            return 2;
        }
    }
    constexpr D3D_FEATURE_LEVEL required = D3D_FEATURE_LEVEL_11_0;
    D3D_FEATURE_LEVEL level = {};
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    if (!Check(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
                                nullptr, 0, &required, 1, D3D11_SDK_VERSION, device.GetAddressOf(),
                                &level, context.GetAddressOf()), "Create D3D11 device") ||
        !ReportAdapter(device, warp, level) || !RunBufferTests(*device.Get(), *context.Get()) ||
        !RunIndexedDrawTests(*device.Get(), *context.Get()) ||
        !RunTextureUploadTests(*device.Get(), *context.Get()) ||
        !RunTextureStorageTests(*device.Get(), *context.Get()) ||
        !RunResourceRecoveryTests(*device.Get(), *context.Get(), warp) ||
        (dds && !RunSRGBDDSFileTest(*device.Get(), *context.Get(), dds)))
        return 1;

    std::puts("DX11 buffer and texture smoke passed");
    return 0;
}
