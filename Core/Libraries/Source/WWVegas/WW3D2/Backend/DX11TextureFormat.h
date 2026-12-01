// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <dxgiformat.h>
#include "WW3D2/SurfaceFormat.h"

namespace DX11Textures
{
// Byte-compatible storage only. DXT2/4 still carry premultiplied alpha in
// the neutral format; the DXGI resource itself does not encode that property.
inline DXGI_FORMAT NativeTextureFormat(WW3DFormat format)
{
    switch (format)
    {
    case WW3D_FORMAT_A8R8G8B8: return DXGI_FORMAT_B8G8R8A8_UNORM;
    case WW3D_FORMAT_X8R8G8B8: return DXGI_FORMAT_B8G8R8X8_UNORM;
    case WW3D_FORMAT_R5G6B5: return DXGI_FORMAT_B5G6R5_UNORM;
    case WW3D_FORMAT_A1R5G5B5: return DXGI_FORMAT_B5G5R5A1_UNORM;
    case WW3D_FORMAT_A4R4G4B4: return DXGI_FORMAT_B4G4R4A4_UNORM;
    case WW3D_FORMAT_A8: return DXGI_FORMAT_A8_UNORM;
    case WW3D_FORMAT_U8V8: return DXGI_FORMAT_R8G8_SNORM;
    case WW3D_FORMAT_DXT1: return DXGI_FORMAT_BC1_UNORM;
    case WW3D_FORMAT_DXT2:
    case WW3D_FORMAT_DXT3: return DXGI_FORMAT_BC2_UNORM;
    case WW3D_FORMAT_DXT4:
    case WW3D_FORMAT_DXT5: return DXGI_FORMAT_BC3_UNORM;
    default: return DXGI_FORMAT_UNKNOWN;
    }
}
}
