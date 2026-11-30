// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11Backend.h"

namespace DX11Backend
{
// Borrowed by the DX11 renderer and its diagnostics, on the render thread.
const Device &RendererDevice();
HRESULT LastRendererResult();
bool ReportRendererResult(HRESULT result, const char *operation);
}
