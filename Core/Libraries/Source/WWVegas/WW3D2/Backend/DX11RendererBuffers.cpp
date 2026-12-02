// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11RewritableBuffer.h"
#include "WW3D2/Backend/DX8VertexLayout.h"
#include "WW3D2/RenderBuffer.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"

#include <algorithm>

namespace
{
using namespace RenderBuffers;
using DX11Backend::RendererDevice;
using DX11Backend::ReportRendererResult;

class RewritableVertices final : public VertexBufferClass
{
public:
    RewritableVertices(unsigned short count, unsigned fvf) : VertexBufferClass(BUFFER_TYPE_DX11, fvf, count) {}
    DX11Buffers::RewritableBuffer resource;
};

class RewritableIndices final : public IndexBufferClass
{
public:
    explicit RewritableIndices(unsigned short count) : IndexBufferClass(BUFFER_TYPE_DX11, count) {}
    DX11Buffers::RewritableBuffer resource;
};

bool SameAttribute(const Attribute &left, const Attribute &right)
{
    return left.semantic == right.semantic && left.semantic_index == right.semantic_index &&
        left.type == right.type && left.byte_offset == right.byte_offset;
}

template <typename Buffer, typename... Args>
Buffer *Allocate(const BufferDesc &desc, Role role, Args... args)
{
    const auto &device = RendererDevice();
    std::uint32_t bytes;
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()) || desc.role != role || !TryBufferSize(desc, bytes))
        return nullptr;
    auto *buffer = new Buffer(static_cast<unsigned short>(desc.element_count), args...);
    const HRESULT result = buffer->resource.Create(*device.NativeDevice(), desc);
    if (!DX11Backend::ReportRendererResult(result, "allocate DX11 rewritable geometry"))
    {
        buffer->Release_Ref();
        return nullptr;
    }
    return buffer;
}

template <typename Buffer, typename Base>
void *BeginRewrite(Base *buffer, unsigned first, unsigned count)
{
    if (!buffer || buffer->Type() != BUFFER_TYPE_DX11 || buffer->Engine_Refs() || !RendererDevice().IsRenderThread())
        return nullptr;
    return static_cast<Buffer *>(buffer)->resource.Begin(first, count);
}

template <typename Buffer>
bool FinishRewrite(RefCountClass *buffer)
{
    auto *context = RendererDevice().ImmediateContext();
    return context && static_cast<Buffer *>(buffer)->resource.Finish(*context);
}

bool Upload(std::unique_ptr<DX11Buffers::StreamingBuffer> &stream, const BufferDesc &desc, const void *source,
            unsigned &first)
{
    const auto &device = RendererDevice();
    std::uint32_t bytes;
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()) || !source || !TryBufferSize(desc, bytes))
        return false;
    auto &context = *device.ImmediateContext();
    if (!stream || !stream->Get() || stream->Stride() != desc.stride_bytes || stream->Capacity() < desc.element_count)
    {
        auto next = std::make_unique<DX11Buffers::StreamingBuffer>();
        auto capacity = desc;
        capacity.element_count = std::max(desc.element_count, 1024u);
        const HRESULT result = next->Create(*device.NativeDevice(), capacity);
        if (!ReportRendererResult(result, "allocate DX11 streaming geometry"))
            return false;
        if (!ReportRendererResult(next->Append(context, desc.element_count, source, bytes, first), "append DX11 geometry"))
            return false;
        stream = std::move(next);
        return true;
    }

    if (desc.element_count <= stream->Capacity() - stream->WrittenElements())
        return ReportRendererResult(stream->Append(context, desc.element_count, source, bytes, first), "append DX11 geometry");
    first = 0;
    return ReportRendererResult(stream->Restart(context, desc.element_count, source, bytes), "restart DX11 geometry stream");
}
}

VertexBufferClass *Renderer::Create_Rewritable_Vertex_Buffer(const RenderBuffers::BufferDesc &desc)
{
    constexpr unsigned supported[] = {DX8_FVF_XYZDUV1, DX8_FVF_XYZDUV2, DX8_FVF_XYZNUV2,
                                      DX8_FVF_XYZNDUV1, DX8_FVF_XYZNDUV2};
    for (unsigned fvf : supported)
    {
        RenderBuffers::VertexLayout expected;
        if (DX8VertexLayout::TryDecode(fvf, desc.stride_bytes, expected) && desc.layout.count == expected.count &&
            std::equal(expected.attributes, expected.attributes + expected.count, desc.layout.attributes, SameAttribute))
            return Allocate<RewritableVertices>(desc, RenderBuffers::Role::Vertex, fvf);
    }
    return nullptr;
}

IndexBufferClass *Renderer::Create_Rewritable_Index_Buffer(const RenderBuffers::BufferDesc &desc)
{
    return Allocate<RewritableIndices>(desc, RenderBuffers::Role::Index);
}

Renderer::BufferWrite::BufferWrite(VertexBufferClass *buffer, unsigned first, unsigned count)
{
    data = BeginRewrite<RewritableVertices>(buffer, first, count);
    if (data)
    {
        buffer->Add_Ref();
        owner = buffer;
        finish = FinishRewrite<RewritableVertices>;
    }
}

Renderer::BufferWrite::BufferWrite(IndexBufferClass *buffer, unsigned first, unsigned count)
{
    data = BeginRewrite<RewritableIndices>(buffer, first, count);
    if (data)
    {
        buffer->Add_Ref();
        owner = buffer;
        finish = FinishRewrite<RewritableIndices>;
    }
}

Renderer::BufferWrite::~BufferWrite()
{
    if (owner)
        Finish();
}

bool Renderer::BufferWrite::Finish()
{
    if (!owner)
        return false;
    data = nullptr;
    const bool result = finish(owner);
    owner->Release_Ref();
    owner = nullptr;
    finish = nullptr;
    return result;
}

void Renderer::Set_Vertex_Buffer(const VertexBufferClass *buffer, unsigned stream)
{
    auto &world = RendererDevice().World();
    if (stream != 0)
    {
        ReportRendererResult(E_NOTIMPL, "bind additional DX11 vertex stream");
        return;
    }
    world.vertexOffset = 0;
    world.sortedVertices.clear();
    world.vertices.Reset();
    world.vertexCount = 0;
    if (!buffer)
        return;
    if (buffer->Type() != BUFFER_TYPE_DX11 ||
        !DX8VertexLayout::TryDecode(buffer->FVF_Info().Get_FVF(), buffer->FVF_Info().Get_FVF_Size(), world.layout))
    {
        ReportRendererResult(E_NOTIMPL, "bind legacy vertex buffer on DX11");
        return;
    }
    world.vertices = static_cast<const RewritableVertices *>(buffer)->resource.Get();
    world.vertexCount = buffer->Get_Vertex_Count();
}

void Renderer::Set_Index_Buffer(const IndexBufferClass *buffer, unsigned short indexBase)
{
    auto &world = RendererDevice().World();
    world.indexBase = indexBase;
    world.indexOffset = 0;
    world.sortedIndices.clear();
    world.indices.Reset();
    world.indexCount = 0;
    if (!buffer)
        return;
    if (buffer->Type() != BUFFER_TYPE_DX11)
    {
        ReportRendererResult(E_NOTIMPL, "bind legacy index buffer on DX11");
        return;
    }
    world.indices = static_cast<const RewritableIndices *>(buffer)->resource.Get();
    world.indexCount = buffer->Get_Index_Count();
}

void Renderer::Set_Index_Buffer_Index_Offset(unsigned offset) { RendererDevice().World().indexBase = offset; }

bool Renderer::Upload_Dynamic_Vertices(DynamicVBAccessClass &access, const void *source, unsigned stride)
{
    auto &world = RendererDevice().World();
    world.pendingVertices = nullptr;
    const unsigned count = access.Get_Vertex_Count();
    RenderBuffers::VertexLayout layout;
    if (!DX8VertexLayout::TryDecode(access.FVF_Info().Get_FVF(), stride, layout))
        return false;
    const RenderBuffers::BufferDesc desc = {RenderBuffers::Role::Vertex, RenderBuffers::Storage::Gpu,
        RenderBuffers::Update::Streaming, RenderBuffers::Recreation::Regenerate, count, stride, RenderBuffers::IndexFormat::Absent, layout};

    unsigned first = 0;
    if (world.streamVertices && world.streamVertices->Stride() != stride)
    {
        auto &spares = world.spareStreamVertices;
        auto spare = std::find_if(spares.begin(), spares.end(), [stride](const auto &stream) {
            return stream && stream->Stride() == stride;
        });
        if (spare == spares.end())
            spare = spares.end() - 1;
        if (!Upload(*spare, desc, source, first))
            return false;
        world.streamVertices.swap(*spare);
        std::rotate(spares.begin(), spare, spare + 1);
    }
    else if (!Upload(world.streamVertices, desc, source, first))
        return false;
    world.streamedVertexFirst = first;
    world.sortedVertices.clear();
    if (access.SortedStaging && access.FVF_Info().Get_FVF() == DX8_FVF_XYZNDUV2 && stride == sizeof(VertexFormatXYZNDUV2))
    {
        const auto *vertices = static_cast<const VertexFormatXYZNDUV2 *>(source);
        world.sortedVertices.assign(vertices, vertices + count);
    }
    world.streamedLayout = layout;
    world.pendingVertices = &access;
    return true;
}

bool Renderer::Upload_Dynamic_Indices(DynamicIBAccessClass &access, const unsigned short *source)
{
    auto &world = RendererDevice().World();
    const RenderBuffers::BufferDesc desc = {RenderBuffers::Role::Index, RenderBuffers::Storage::Gpu,
        RenderBuffers::Update::Streaming, RenderBuffers::Recreation::Regenerate, access.Get_Index_Count(),
        sizeof(unsigned short), RenderBuffers::IndexFormat::UInt16, {}};
    world.pendingIndices = nullptr;
    if (!Upload(world.streamIndices, desc, source, world.streamedIndexFirst))
        return false;
    world.sortedIndices.clear();
    if (access.SortedStaging)
        world.sortedIndices.assign(source, source + access.Get_Index_Count());
    world.pendingIndices = &access;
    return true;
}

void Renderer::Set_Vertex_Buffer(const DynamicVBAccessClass &access)
{
    auto &world = RendererDevice().World();
    if (world.pendingVertices != &access || !world.streamVertices)
    {
        Set_Vertex_Buffer(nullptr);
        ReportRendererResult(E_INVALIDARG, "bind unpublished DX11 dynamic vertices");
        return;
    }
    world.vertices = world.streamVertices->Get();
    world.vertexOffset = world.streamedVertexFirst;
    world.vertexCount = world.streamedVertexFirst + access.Get_Vertex_Count();
    world.layout = world.streamedLayout;
    world.pendingVertices = nullptr;
}

void Renderer::Set_Index_Buffer(const DynamicIBAccessClass &access, unsigned short indexBase)
{
    auto &world = RendererDevice().World();
    if (world.pendingIndices != &access || !world.streamIndices)
    {
        Set_Index_Buffer(nullptr, 0);
        ReportRendererResult(E_INVALIDARG, "bind unpublished DX11 dynamic indices");
        return;
    }
    world.indices = world.streamIndices->Get();
    world.indexOffset = world.streamedIndexFirst;
    world.indexCount = world.streamedIndexFirst + access.Get_Index_Count();
    world.indexBase = indexBase;
    world.pendingIndices = nullptr;
}

bool Renderer::Bind_Dynamic_Triangle_List(const DynamicVBAccessClass &vertices, const DynamicIBAccessClass &indices)
{
    const auto &world = RendererDevice().World();
    if (world.pendingVertices != &vertices || world.pendingIndices != &indices || indices.Get_Index_Count() % 3)
        return false;
    Set_Vertex_Buffer(vertices);
    Set_Index_Buffer(indices, 0);
    return true;
}

void Renderer::Draw_Triangles(unsigned short start, unsigned short count, unsigned short minVertex, unsigned short vertices)
{
    ReportRendererResult(RendererDevice().DrawWorld(RenderBuffers::Topology::TriangleList, start, count, minVertex, vertices),
                         "draw DX11 triangle list");
}

void Renderer::Draw_Triangles(DrawRoute route, unsigned short start, unsigned short count,
                              unsigned short minVertex, unsigned short vertices)
{
    if (route == DrawRoute::Gpu || route == DrawRoute::DynamicGpu)
        Draw_Triangles(start, count, minVertex, vertices);
    else
        ReportRendererResult(E_NOTIMPL, "submit DX11 CPU-sorted geometry");
}

void Renderer::Draw_Strip(unsigned short start, unsigned short count, unsigned short minVertex, unsigned short vertices)
{
    ReportRendererResult(RendererDevice().DrawWorld(RenderBuffers::Topology::TriangleStrip, start, count, minVertex, vertices),
                         "draw DX11 triangle strip");
}
