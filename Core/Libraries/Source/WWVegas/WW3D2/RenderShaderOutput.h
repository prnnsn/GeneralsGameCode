// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Renderer.h"
#include "WW3D2/shader.h"

struct RenderShaderOutput
{
    Renderer::BlendFactor source;
    Renderer::BlendFactor destination;
    bool blendEnabled;
    bool alphaTest;
    Renderer::Compare alphaCompare;
    unsigned alphaReference;
};

inline RenderShaderOutput Get_Render_Shader_Output(const ShaderClass &shader)
{
    using Blend = Renderer::BlendFactor;
    constexpr Blend sourceFactors[] = {
        Blend::Zero, Blend::One, Blend::SrcAlpha,
        // This legacy enum slot selects destination color in the DX8 renderer.
        Blend::DestColor
    };
    constexpr Blend destFactors[] = {
        Blend::Zero, Blend::One, Blend::SrcColor, Blend::InvSrcColor, Blend::SrcAlpha, Blend::InvSrcAlpha
    };
    static_assert(sizeof(sourceFactors) / sizeof(*sourceFactors) == ShaderClass::SRCBLEND_MAX);
    static_assert(sizeof(destFactors) / sizeof(*destFactors) == ShaderClass::DSTBLEND_MAX);

    Blend source = Blend::Zero;
    Blend destination = Blend::One;
    if (shader.Get_Color_Mask() == ShaderClass::COLOR_WRITE_ENABLE)
    {
        const auto dst = shader.Get_Dst_Blend_Func();
        source = sourceFactors[shader.Get_Src_Blend_Func()];
        destination = dst < ShaderClass::DSTBLEND_MAX ? destFactors[dst] : Blend::Zero;
    }
    const bool inverseAlpha = source == Blend::InvSrcAlpha;
    constexpr unsigned alphaReference = 0x60; // Legacy threshold for mipmapped textures.
    return {source, destination, source != Blend::One || destination != Blend::Zero,
            shader.Get_Alpha_Test() == ShaderClass::ALPHATEST_ENABLE,
            inverseAlpha ? Renderer::Compare::LessEqual : Renderer::Compare::GreaterEqual,
            inverseAlpha ? 0xff - alphaReference : alphaReference};
}
