// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace DX11FixedFunction
{
// Matrices use WW3D row storage with column-vector multiplication. The caller
// supplies the camera's already converted Direct3D projection (clip z in [0,w]).
struct alignas(16) TransformConstants
{
    float world[4][4];
    float view[4][4];
    float projection[4][4];
};
static_assert(sizeof(TransformConstants) == 192);

inline constexpr char PositionDiffuseUVShader[] = R"(
cbuffer Transforms : register(b0)
{
    row_major float4x4 world;
    row_major float4x4 view;
    row_major float4x4 projection;
};
struct VertexOutput
{
    float4 position : SV_Position;
    float4 diffuse : COLOR0;
    float2 uv : TEXCOORD0;
};
VertexOutput TransformPositionDiffuseUV(float3 position : POSITION, float4 diffuse : COLOR0, float2 uv : TEXCOORD0)
{
    const float4 worldPosition = mul(world, float4(position, 1));
    const float4 viewPosition = mul(view, worldPosition);
    VertexOutput result;
    result.position = mul(projection, viewPosition);
    result.diffuse = diffuse.bgra;
    result.uv = uv;
    return result;
}
float4 OutputDiffuse(VertexOutput input) : SV_Target0
{
    return input.diffuse;
}

Texture2D<float4> stageZeroTexture : register(t0);
SamplerState stageZeroSampler : register(s0);

float4 OutputDecal(VertexOutput input) : SV_Target0
{
    return stageZeroTexture.Sample(stageZeroSampler, input.uv);
}
float4 OutputModulated(VertexOutput input) : SV_Target0
{
    return OutputDecal(input) * input.diffuse;
}
float4 OutputDecalAlphaTest(VertexOutput input) : SV_Target0
{
    const float4 color = OutputDecal(input);
    clip(color.a - (96.0 / 255.0));
    return color;
}
)";
}
