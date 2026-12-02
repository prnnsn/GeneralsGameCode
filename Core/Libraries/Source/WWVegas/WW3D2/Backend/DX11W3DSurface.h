// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/SurfaceFormat.h"

struct ID3D11Texture2D;
class SurfaceClass;
namespace DX11Backend { class Device; }

namespace DX11Textures
{
// Returns a W3D reference to a single, uncompressed mip of the supplied texture.
// References to swap-chain surfaces must be released before resize.
SurfaceClass *MakeW3DMipSurface(const DX11Backend::Device &device, ID3D11Texture2D &texture,
                               unsigned mip, WW3DFormat format);
}
