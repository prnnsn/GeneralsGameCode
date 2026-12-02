// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Renderer.h"

bool Renderer::Draw_Viewport_Effect(const Render2DTriangles &batch, const RenderViewport &viewport,
                                     const ShaderClass &shader, TextureClass &source, const RenderViewportEffect &effect)
{
    return DX11Backend::ReportRendererResult(
        DX11Backend::RendererDevice().Draw2D(batch, viewport, shader, &source, false, &effect),
        "composite DX11 viewport effect");
}

void Renderer::Draw_2D_Triangles(const Render2DTriangles &batch, const RenderViewport &viewport,
                                 const ShaderClass &shader, TextureClass *texture, bool grayscale)
{
    DX11Backend::ReportRendererResult(DX11Backend::RendererDevice().Draw2D(batch, viewport, shader, texture, grayscale),
                                      "submit W3D 2D batch");
}
