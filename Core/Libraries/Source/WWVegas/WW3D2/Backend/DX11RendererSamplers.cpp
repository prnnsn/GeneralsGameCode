// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Backend/DX11RendererLifecycle.h"

#include <algorithm>

namespace
{
template <typename T>
void SetSamplerValue(unsigned stage, T Renderer::TextureSampler::*member, T value)
{
    const auto &device = DX11Backend::RendererDevice();
    if (stage >= Renderer::TextureStageCount)
    {
        DX11Backend::ReportRendererResult(E_INVALIDARG, "select DX11 sampler stage");
        return;
    }
    if (!device.IsRenderThread() || !device.NativeDevice())
    {
        DX11Backend::ReportRendererResult(E_UNEXPECTED, "set DX11 sampler state");
        return;
    }
    device.StateCache().RequestedSampler(stage).*member = value;
}
}

Renderer::TextureFilterCaps Renderer::Get_Texture_Filter_Caps()
{
    const bool ready = Is_Device_Ready();
    return {ready, ready, ready, ready, ready};
}

void Renderer::Set_Texture_Address_U(unsigned stage, TextureAddress address)
{
    SetSamplerValue(stage, &TextureSampler::u, address);
}

void Renderer::Set_Texture_Address_V(unsigned stage, TextureAddress address)
{
    SetSamplerValue(stage, &TextureSampler::v, address);
}

void Renderer::Set_Texture_Address_W(unsigned stage, TextureAddress address)
{
    SetSamplerValue(stage, &TextureSampler::w, address);
}

void Renderer::Set_Texture_Border_Color(unsigned stage, unsigned argb)
{
    SetSamplerValue(stage, &TextureSampler::borderArgb, argb);
}

void Renderer::Set_Texture_Min_Filter(unsigned stage, TextureFilter filter)
{
    SetSamplerValue(stage, &TextureSampler::min, filter);
}

void Renderer::Set_Texture_Mag_Filter(unsigned stage, TextureFilter filter)
{
    SetSamplerValue(stage, &TextureSampler::mag, filter);
}

void Renderer::Set_Texture_Mip_Filter(unsigned stage, TextureFilter filter)
{
    SetSamplerValue(stage, &TextureSampler::mip, filter);
}

void Renderer::Set_Texture_Max_Anisotropy(unsigned stage, unsigned level)
{
    SetSamplerValue(stage, &TextureSampler::maxAnisotropy, std::clamp<unsigned>(level, 1, D3D11_MAX_MAXANISOTROPY));
}

void Renderer::Apply_Render_State_Changes()
{
    const auto &device = DX11Backend::RendererDevice();
    HRESULT result = device.IsRenderThread() ? device.DeviceStatus() : E_UNEXPECTED;
    if (SUCCEEDED(result))
        result = device.StateCache().ApplySamplers(*device.ImmediateContext());
    DX11Backend::ReportRendererResult(result, "apply DX11 sampler states");
}
