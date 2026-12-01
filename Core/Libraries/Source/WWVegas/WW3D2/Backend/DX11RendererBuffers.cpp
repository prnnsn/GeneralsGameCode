// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11RewritableBuffer.h"
#include "WW3D2/Backend/DX8VertexLayout.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/dx8fvf.h"
#include "WW3D2/dx8wrapper.h"

#include <algorithm>

namespace
{
using namespace RenderBuffers;
using DX11Backend::RendererDevice;

class RewritableVertices final : public VertexBufferClass
{
public:
    explicit RewritableVertices(unsigned short count) : VertexBufferClass(BUFFER_TYPE_DX11, DX8_FVF_XYZDUV1, count) {}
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

template <typename Buffer>
Buffer *Allocate(const BufferDesc &desc, Role role)
{
    const auto &device = RendererDevice();
    std::uint32_t bytes;
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()) || desc.role != role || !TryBufferSize(desc, bytes))
        return nullptr;
    auto *buffer = new Buffer(static_cast<unsigned short>(desc.element_count));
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
}

VertexBufferClass *Renderer::Create_Rewritable_Vertex_Buffer(const RenderBuffers::BufferDesc &desc)
{
    RenderBuffers::VertexLayout expected;
    if (!DX8VertexLayout::TryDecode(DX8_FVF_XYZDUV1, desc.stride_bytes, expected) ||
        desc.layout.count != expected.count ||
        !std::equal(expected.attributes, expected.attributes + expected.count, desc.layout.attributes, SameAttribute))
        return nullptr;
    return Allocate<RewritableVertices>(desc, RenderBuffers::Role::Vertex);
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
