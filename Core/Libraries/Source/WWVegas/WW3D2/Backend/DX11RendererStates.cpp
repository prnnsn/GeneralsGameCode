// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Backend/DX11RendererLifecycle.h"

using DX11Backend::RendererDevice;
using DX11Backend::ReportRendererResult;
using DX11States::Blend;
using DX11States::DepthStencil;
using DX11States::Pipeline;
using DX11States::Rasterizer;

namespace
{
Pipeline *RequestedPipeline()
{
    const auto &device = RendererDevice();
    if (!device.IsRenderThread() || !device.NativeDevice())
        return nullptr;
    return &device.StateCache().RequestedPipeline();
}

template <typename Group, typename Value>
void WriteState(Group Pipeline::*group, Value Group::*member, Value value, Renderer::StateWrite mode)
{
    auto *pipeline = RequestedPipeline();
    if (!pipeline)
    {
        ReportRendererResult(E_UNEXPECTED, "set DX11 pipeline state");
        return;
    }
    (pipeline->*group).*member = value;
    if (mode == Renderer::StateWrite::Immediate)
        Renderer::Apply_Render_State_Changes();
}
}

void Renderer::Set_Depth_Compare(Compare value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::depthCompare, value, mode);
}

void Renderer::Set_Depth_Write(bool value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::depthWrite, value, mode);
}

void Renderer::Set_Depth_Test(bool value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::depthTest, value, mode);
}

void Renderer::Set_Source_Blend(BlendFactor value, StateWrite mode)
{
    WriteState(&Pipeline::blend, &Blend::source, value, mode);
}

void Renderer::Set_Destination_Blend(BlendFactor value, StateWrite mode)
{
    WriteState(&Pipeline::blend, &Blend::destination, value, mode);
}

void Renderer::Set_Blend_Enable(bool value, StateWrite mode)
{
    WriteState(&Pipeline::blend, &Blend::enabled, value, mode);
}

void Renderer::Set_Blend_Operation(BlendOperation value, StateWrite mode)
{
    WriteState(&Pipeline::blend, &Blend::operation, value, mode);
}

bool Renderer::Supports_Color_Write_Mask()
{
    return Is_Device_Ready();
}

unsigned Renderer::Get_Color_Write_Mask(unsigned fallback)
{
    const auto *pipeline = RequestedPipeline();
    return pipeline ? pipeline->blend.colorWriteMask : fallback;
}

void Renderer::Set_Color_Write_Mask(unsigned value)
{
    if (value & ~(ColorWriteRGB | ColorWriteAlpha))
    {
        ReportRendererResult(E_INVALIDARG, "set DX11 color write mask");
        return;
    }
    WriteState(&Pipeline::blend, &Blend::colorWriteMask, static_cast<UINT8>(value), StateWrite::Cached);
}

void Renderer::Set_Cull(Cull value, StateWrite mode)
{
    WriteState(&Pipeline::rasterizer, &Rasterizer::cull, value, mode);
}

void Renderer::Set_Fill_Mode(FillMode value)
{
    if (value == FillMode::Point)
    {
        ReportRendererResult(E_NOTIMPL, "set DX11 point polygon fill");
        return;
    }
    WriteState(&Pipeline::rasterizer, &Rasterizer::fill, value, StateWrite::Cached);
}

void Renderer::Set_Stencil_Enable(bool value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::stencilTest, value, mode);
}

void Renderer::Set_Stencil_Compare(Compare value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::stencilCompare, value, mode);
}

void Renderer::Set_Stencil_Reference(unsigned value, StateWrite mode)
{
    auto *pipeline = RequestedPipeline();
    if (!pipeline)
    {
        ReportRendererResult(E_UNEXPECTED, "set DX11 stencil reference");
        return;
    }
    pipeline->stencilReference = value & 0xff;
    if (mode == StateWrite::Immediate)
        Apply_Render_State_Changes();
}

void Renderer::Set_Stencil_Read_Mask(unsigned value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::stencilReadMask, static_cast<UINT8>(value), mode);
}

void Renderer::Set_Stencil_Write_Mask(unsigned value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::stencilWriteMask, static_cast<UINT8>(value), mode);
}

void Renderer::Set_Stencil_Fail(StencilOp value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::stencilFail, value, mode);
}

void Renderer::Set_Stencil_Depth_Fail(StencilOp value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::stencilDepthFail, value, mode);
}

void Renderer::Set_Stencil_Pass(StencilOp value, StateWrite mode)
{
    WriteState(&Pipeline::depthStencil, &DepthStencil::stencilPass, value, mode);
}

void Renderer::Apply_Render_State_Changes()
{
    const auto &device = RendererDevice();
    HRESULT result = device.IsRenderThread() ? device.DeviceStatus() : E_UNEXPECTED;
    if (SUCCEEDED(result))
        result = device.StateCache().Apply(*device.ImmediateContext(), device.ActiveTargets().color.Get());
    ReportRendererResult(result, "apply DX11 pipeline states");
}

bool Renderer::Supports_Depth_Bias()
{
    return RequestedPipeline() != nullptr;
}

void Renderer::Set_Depth_Bias(unsigned strength)
{
    if (auto *pipeline = RequestedPipeline())
        pipeline->rasterizer.depthBias = -static_cast<int>(strength);
}

bool Renderer::Try_Begin_Terrain_Depth_Bias(unsigned strength)
{
    auto *pipeline = RequestedPipeline();
    if (!pipeline || !strength || strength > 16 || pipeline->rasterizer.depthBias)
        return false;
    pipeline->rasterizer.depthBias = -static_cast<int>(strength);
    return true;
}

void Renderer::End_Terrain_Depth_Bias()
{
    Set_Depth_Bias(0);
}

void Renderer::Set_Gamma(float, float, float, bool, bool)
{
    ReportRendererResult(E_NOTIMPL, "change desktop gamma for a windowed DX11 device");
}
