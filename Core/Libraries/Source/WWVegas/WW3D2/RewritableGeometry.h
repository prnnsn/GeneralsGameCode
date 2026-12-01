// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX8VertexLayout.h"
#include "WW3D2/Renderer.h"

namespace RenderBuffers
{
inline VertexBufferClass *CreateRewritableVertices(unsigned fvf, unsigned stride, unsigned count)
{
    VertexLayout layout;
    if (!DX8VertexLayout::TryDecode(fvf, stride, layout))
        return nullptr;
    return Renderer::Create_Rewritable_Vertex_Buffer({Role::Vertex, Storage::Gpu, Update::Rewritable,
        Recreation::Regenerate, count, stride, IndexFormat::Absent, layout});
}

inline IndexBufferClass *CreateRewritableIndices(unsigned count)
{
    return Renderer::Create_Rewritable_Index_Buffer({Role::Index, Storage::Gpu, Update::Rewritable,
        Recreation::Regenerate, count, sizeof(unsigned short), IndexFormat::UInt16, {}});
}
}
