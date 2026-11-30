// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Renderer.h"

bool Renderer::Read_Back_Buffer(RenderReadback::Image &image)
{
    return DX11Backend::ReportRendererResult(DX11Backend::RendererDevice().ReadBackBuffer(image), "read DX11 back buffer");
}
