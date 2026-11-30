// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <d3d11.h>
#include <wrl/client.h>

#include "WW3D2/RenderBuffer.h"

namespace DX11Buffers
{
// The caller owns the source data and any recreation policy. On failure, the
// previously owned buffer is left intact.
HRESULT CreateImmutableBuffer(ID3D11Device &device, const RenderBuffers::BufferDesc &desc,
                              const void *source, std::size_t sourceBytes,
                              Microsoft::WRL::ComPtr<ID3D11Buffer> &output);
}
