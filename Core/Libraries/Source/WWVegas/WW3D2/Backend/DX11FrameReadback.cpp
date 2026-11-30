// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11SurfaceReadback.h"

HRESULT DX11Backend::Device::ReadBackBuffer(RenderReadback::Image &image) const
{
    if (!IsRenderThread())
        return E_UNEXPECTED;
    const HRESULT status = DeviceStatus();
    if (FAILED(status))
        return status;
    return DX11Textures::ReadSurfaceRegion(*ImmediateContext(), *targets.color.Get(), 0, {0, 0, Width(), Height()}, image);
}
