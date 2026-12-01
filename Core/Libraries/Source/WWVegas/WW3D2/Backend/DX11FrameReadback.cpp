// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"

HRESULT DX11Backend::Device::ReadBackBuffer(RenderReadback::Image &image) const
{
    const HRESULT status = ResolveBackBuffer();
    if (FAILED(status))
        return status;
    return DX11Textures::ReadSurfaceRegion(*ImmediateContext(), *BackBuffer(), 0, {0, 0, Width(), Height()}, image);
}
