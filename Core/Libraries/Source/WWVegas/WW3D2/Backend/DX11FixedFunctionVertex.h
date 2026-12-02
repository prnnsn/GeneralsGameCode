// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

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

// Matches the bound viewport. For a collapsed depth range, use zero scale.
struct alignas(16) ScreenSpaceConstants
{
    float topLeft[2];
    float inverseSize[2];
    float minDepth;
    float inverseDepthRange;
    float padding[2];
};
static_assert(sizeof(ScreenSpaceConstants) == 32);

enum class DetailColor : std::uint32_t
{
    Keep = 0, Select = 1, Scale = 2, AddSmooth = 3, Add = 4, Subtract = 5, ReverseSubtract = 6,
    BlendTextureAlpha = 7, BlendCurrentAlpha = 8, AddSigned = 9, AddSigned2X = 10, Scale2X = 11,
    ModulateAlphaAddColor = 12
};
enum class DetailAlpha : std::uint32_t { Keep = 0, Select = 1, Scale = 2, AddSmooth = 3 };
enum class PrimaryColor : std::uint32_t { Select = 0, Scale = 1, Add = 2, Scale2X = 3, Diffuse = 4, Grayscale = 5, DiffuseWithTextureAlpha = 6, ScaleWithDiffuseAlpha = 7, BumpEnvironment = 8 };
enum class AlphaTest : std::uint32_t { Disabled = 0, GreaterEqual = 1, LessEqual = 2 };
enum class MeshShroudMode : std::uint32_t { Disabled = 0, Modulate = 1, Blend = 2 };
enum class WaterHighlights : std::uint32_t { Disabled = 0, Flat = 1, River = 2 };

inline constexpr unsigned MeshShadowCount = 8;

// These values are consumed by the constant buffer in the shader below.
struct alignas(16) TextureStageConstants
{
    PrimaryColor primary;
    DetailColor detail;
    DetailAlpha alpha;
    AlphaTest alphaTest;
    std::uint32_t alphaReference = 0; // Legacy 8-bit alpha reference.
    MeshShroudMode shroud = MeshShroudMode::Disabled;
    float outputAlphaScale = 1.0f;
    float outputColorScale = 1.0f;
    unsigned projectedShadowCount = 0;
    WaterHighlights water = WaterHighlights::Disabled;
    unsigned viewportEffect = 0;
    unsigned shadowPadding = 0;
    float projectedShadows[MeshShadowCount][3][4] = {};
    float bumpMatrix[4] = {};
    float waterNoiseProjection[2][4] = {};
    float viewportEffectParameters[4] = {};
};
static_assert(sizeof(TextureStageConstants) == 112 + MeshShadowCount * 48);

enum class UVSource : std::uint32_t
{
    StageDefault = 0, UV0 = 1, UV1 = 2, ViewPosition = 3, ViewNormal = 4, ViewReflection = 5, ScreenPosition = 6
};
enum class UVTransformMode : std::uint32_t { Disabled = 0, Affine = 1, Projected = 2 };

struct alignas(16) TextureCoordinateTransform
{
    // Rows from the WW3D matrix. UV2 input is (u, v, 1, 0) and view position is (x, y, z, 1).
    float u[4] = {};
    float v[4] = {};
    UVSource source = UVSource::StageDefault;
    UVTransformMode mode = UVTransformMode::Disabled;
    std::uint32_t padding[2] = {};
    float q[4] = {};
};
static_assert(sizeof(TextureCoordinateTransform) == 64);

struct alignas(16) TextureCoordinateConstants
{
    TextureCoordinateTransform primary;
    TextureCoordinateTransform detail;
    float meshShroud[2][4] = {};
};
static_assert(sizeof(TextureCoordinateConstants) == 160);

// Affine camera-to-texture maps for shroud and terrain noise.
struct alignas(16) TerrainTextureCoordinates
{
    float shroud[2][4];
    float stageTwo[2][4];
    float stageThree[2][4];
};
static_assert(sizeof(TerrainTextureCoordinates) == 96);

enum class FogMode : std::uint32_t { Disabled = 0, Color = 1, Black = 2, White = 3 };
enum class FogDistance : std::uint32_t { ViewDepth = 0, Range = 1 };
struct alignas(16) FogConstants
{
    float color[4];
    float start;
    float end;
    FogMode mode;
    FogDistance distance;
};
static_assert(sizeof(FogConstants) == 32);

struct DirectionalLight
{
    float toLight[4]; // Normalized direction toward the light, in view space.
    float diffuse[4];
};
struct alignas(16) LightingConstants
{
    float normalToView[3][4]; // Inverse-transpose normal rows, padded to registers.
    float materialDiffuse[4];
    float materialAmbient[4];
    float sceneAmbient[4];
    float materialEmissive[4];
    DirectionalLight lights[4];
    std::uint32_t normalizeNormals;
    std::uint32_t useVertexDiffuse;
    std::uint32_t localViewer = 1;
    std::uint32_t lightingEnabled = 1;
};
static_assert(sizeof(LightingConstants) == 256);

struct alignas(16) TreeConstants
{
    static constexpr unsigned SwayTypes = 11;
    float offsets[SwayTypes][4];
};

struct WorldConstants
{
    TransformConstants transforms = {};
    FogConstants fog = {};
    TextureCoordinateConstants coordinates;
    ScreenSpaceConstants screen;
    LightingConstants lights = {};
    TreeConstants trees = {};
};

inline constexpr char PositionDiffuseUVShader[] = R"(
cbuffer Transforms : register(b0)
{
    row_major float4x4 world;
    row_major float4x4 view;
    row_major float4x4 projection;
};
cbuffer Fog : register(b2)
{
    float4 fogColor;
    float fogStart;
    float fogEnd;
    uint fogMode;
    uint fogDistance;
};
struct TextureCoordinateTransform
{
    float4 u;
    float4 v;
    uint source;
    uint mode;
    float4 q;
};
cbuffer TextureCoordinates : register(b5)
{
    TextureCoordinateTransform primaryCoordinates;
    TextureCoordinateTransform detailCoordinates;
    row_major float2x4 meshShroudCoordinates;
};
struct VertexOutput
{
    float4 position : SV_Position;
    float4 diffuse : COLOR0;
    float3 uv : TEXCOORD0;
    float3 detailUV : TEXCOORD1;
    float fog : TEXCOORD2;
    float2 meshShroudUV : TEXCOORD3;
    float3 viewPosition : TEXCOORD4;
};
float FogFactor(float3 viewPosition)
{
    if (fogMode == 0) return 1.0;
    const float distance = fogDistance == 1 ? length(viewPosition) : abs(viewPosition.z);
    if (fogEnd <= fogStart) return distance <= fogStart ? 1.0 : 0.0;
    return saturate((fogEnd - distance) / (fogEnd - fogStart));
}
float4 ApplyFog(float4 color, float factor)
{
    const float3 target = fogMode == 2 ? 0.0 : (fogMode == 3 ? 1.0 : fogColor.rgb);
    return float4(lerp(target, color.rgb, factor), color.a);
}
float3 MapTextureCoordinates(TextureCoordinateTransform mapping, float2 uv0, float2 uv1, float2 stageDefault,
                             float3 viewPosition, float3 viewNormal, bool localViewer)
{
    const float2 selected = mapping.source == 1 ? uv0 : (mapping.source == 2 ? uv1 : stageDefault);
    if (!mapping.mode) return float3(selected, 1.0);
    float4 coordinates = float4(selected, 1.0, 0.0);
    if (mapping.source == 3) coordinates = float4(viewPosition, 1.0);
    if (mapping.source == 4) coordinates = float4(viewNormal, 1.0);
    if (mapping.source == 5)
    {
        const float lengthSquared = dot(viewPosition, viewPosition);
        const float3 incident = localViewer
            ? (lengthSquared > 0.0 ? viewPosition * rsqrt(lengthSquared) : float3(0, 0, 0))
            : float3(0, 0, 1);
        coordinates = float4(reflect(incident, viewNormal), 1.0);
    }
    const float q = mapping.mode == 2 ? dot(mapping.q, coordinates) : 1.0;
    return float3(dot(mapping.u, coordinates), dot(mapping.v, coordinates), q);
}
VertexOutput TransformVertex(float3 position, float4 diffuse, float2 uv, float2 detailUV, float3 viewNormal,
                             bool localViewer)
{
    const float4 worldPosition = mul(world, float4(position, 1));
    const float4 viewPosition = mul(view, worldPosition);
    VertexOutput result;
    result.position = mul(projection, viewPosition);
    result.diffuse = diffuse.bgra;
    result.uv = MapTextureCoordinates(primaryCoordinates, uv, detailUV, uv, viewPosition.xyz, viewNormal, localViewer);
    result.detailUV = MapTextureCoordinates(detailCoordinates, uv, detailUV, detailUV, viewPosition.xyz, viewNormal,
                                           localViewer);
    // The original wave vertex shader computes NDC UV per vertex before interpolation.
    if (primaryCoordinates.source == 6 || detailCoordinates.source == 6)
    {
        const float safeW = abs(result.position.w) < 1e-6 ? 1e-6 : result.position.w;
        const float2 screenUV = result.position.xy / safeW * float2(0.5, -0.5) + 0.5;
        if (primaryCoordinates.source == 6) result.uv = float3(screenUV, 1.0);
        if (detailCoordinates.source == 6) result.detailUV = float3(screenUV, 1.0);
    }
    result.fog = FogFactor(viewPosition.xyz);
    result.meshShroudUV = mul(meshShroudCoordinates, viewPosition);
    result.viewPosition = viewPosition.xyz;
    return result;
}
VertexOutput TransformPosition(float3 position : POSITION)
{
    return TransformVertex(position, float4(1, 1, 1, 1), float2(0, 0), float2(0, 0), float3(0, 0, 0), true);
}
VertexOutput TransformPositionDiffuseUV(float3 position : POSITION, float4 diffuse : COLOR0,
                                       float2 uv : TEXCOORD0, float2 detailUV : TEXCOORD1)
{
    return TransformVertex(position, diffuse, uv, detailUV, float3(0, 0, 0), true);
}
VertexOutput TransformPositionDiffuseSingleUV(float3 position : POSITION, float4 diffuse : COLOR0, float2 uv : TEXCOORD0)
{
    return TransformVertex(position, diffuse, uv, uv, float3(0, 0, 0), true);
}
cbuffer TreeSway : register(b7)
{
    float4 swayOffsets[11];
};
VertexOutput TransformTree(float3 position : POSITION, float3 tree : NORMAL, float4 diffuse : COLOR0,
                           float2 uv : TEXCOORD0)
{
    // The W3D tree stream stores sway type, push darkening and base height in NORMAL.
    const float3 bent = position + (position.z - tree.z) * swayOffsets[min((uint)tree.x, 10u)].xyz;
    VertexOutput result = TransformVertex(bent, diffuse * tree.y, uv, uv, float3(0, 0, 0), true);
    // Keep the shroud anchored to the unbent tree, as in the original Trees.vso.
    const float3 unbentView = mul(view, mul(world, float4(position, 1))).xyz;
    result.detailUV = MapTextureCoordinates(detailCoordinates, uv, uv, uv, unbentView, float3(0, 0, 0), true);
    return result;
}
VertexOutput TransformPositionDiffuse(float3 position : POSITION, float4 diffuse : COLOR0)
{
    return TransformVertex(position, diffuse, float2(0, 0), float2(0, 0), float3(0, 0, 0), true);
}
VertexOutput TransformClipSpace2D(float3 position : POSITION, float4 diffuse : COLOR0, float2 uv : TEXCOORD0)
{
    VertexOutput result;
    result.position = float4(position, 1.0);
    result.diffuse = diffuse.bgra;
    result.uv = float3(uv, 1.0);
    result.detailUV = float3(0.0, 0.0, 1.0);
    result.fog = 1.0;
    result.meshShroudUV = 0.0;
    result.viewPosition = 0.0;
    return result;
}
cbuffer ScreenSpace : register(b4)
{
    float2 viewportTopLeft;
    float2 inverseViewportSize;
    float viewportMinDepth;
    float inverseViewportDepthRange;
};
VertexOutput TransformScreenDiffuse(float4 xyzrhw : POSITION, float4 diffuse : COLOR0)
{
    // DX8 screen coordinates place the pixel center at integer X/Y.
    // DX11 places it half a pixel from the top-left corner.
    const float2 fraction = (xyzrhw.xy + 0.5 - viewportTopLeft) * inverseViewportSize;
    const float depth = (xyzrhw.z - viewportMinDepth) * inverseViewportDepthRange;
    const float w = rcp(xyzrhw.w);
    VertexOutput result;
    result.position = float4((fraction * float2(2.0, -2.0) + float2(-1.0, 1.0)) * w, depth * w, w);
    result.diffuse = diffuse.bgra;
    result.uv = float3(0.0, 0.0, 1.0);
    result.detailUV = float3(0.0, 0.0, 1.0);
    result.fog = 1.0;
    result.meshShroudUV = 0.0;
    result.viewPosition = 0.0;
    return result;
}
float4 OutputDiffuse(VertexOutput input) : SV_Target0
{
    return ApplyFog(input.diffuse, input.fog);
}

struct DirectionalLight
{
    float4 toLight;
    float4 diffuse;
};
cbuffer Lighting : register(b3)
{
    row_major float3x4 normalToView;
    float4 materialDiffuse;
    float4 materialAmbient;
    float4 sceneAmbient;
    float4 materialEmissive;
    DirectionalLight lights[4];
    uint normalizeNormals;
    uint useVertexDiffuse;
    uint localViewer;
    uint lightingEnabled;
};
VertexOutput TransformLitVertex(float3 position, float4 diffuse, float2 uv, float2 detailUV, float3 normal,
                                bool hasVertexDiffuse)
{
    float3 normalVS = mul(normalToView, float4(normal, 0.0));
    const float lengthSquared = dot(normalVS, normalVS);
    if (normalizeNormals && lengthSquared > 0.0) normalVS *= rsqrt(lengthSquared);
    VertexOutput result = TransformVertex(position, diffuse, uv, detailUV, normalVS, localViewer != 0);
    if (!lightingEnabled) return result;

    float3 lightDiffuse = 0.0;
    [unroll] for (uint i = 0; i < 4; ++i)
        lightDiffuse += lights[i].diffuse.rgb * max(dot(normalVS, lights[i].toLight.xyz), 0.0);

    const float4 material = hasVertexDiffuse && useVertexDiffuse ? result.diffuse : materialDiffuse;
    const float3 color = materialEmissive.rgb + materialAmbient.rgb * sceneAmbient.rgb + material.rgb * lightDiffuse;
    result.diffuse = float4(saturate(color), material.a);
    return result;
}

VertexOutput TransformLitPositionDiffuseUV(float3 position : POSITION, float4 diffuse : COLOR0,
                                          float2 uv : TEXCOORD0, float2 detailUV : TEXCOORD1, float3 normal : NORMAL0)
{
    return TransformLitVertex(position, diffuse, uv, detailUV, normal, true);
}

VertexOutput TransformLitPositionUV(float3 position : POSITION, float3 normal : NORMAL0, float2 uv : TEXCOORD0)
{
    return TransformLitVertex(position, 1.0, uv, uv, normal, false);
}

Texture2D<float4> stageZeroTexture : register(t0);
SamplerState stageZeroSampler : register(s0);
Texture2D<float4> detailTexture : register(t1);
SamplerState detailSampler : register(s1);
Texture2D<float4> meshShroudTexture : register(t8);
SamplerState meshShroudSampler : register(s8);
Texture2D<float4> projectedShadowTextures[8] : register(t9);
SamplerState projectedShadowSampler : register(s9);
)" R"(
cbuffer TextureStages : register(b1)
{
    uint primaryMode;
    uint detailMode;
    uint detailAlphaMode;
    uint alphaTestMode;
    uint alphaReference;
    uint meshShroudMode;
    float outputAlphaScale;
    float outputColorScale;
    uint projectedShadowCount;
    uint waterMode;
    uint viewportEffect;
    row_major float3x4 projectedShadows[8];
    float4 bumpMatrix;
    row_major float2x4 waterNoiseProjection;
    float4 viewportEffectParameters;
};
Texture2D<float4> terrainStageTwo : register(t2);
Texture2D<float4> terrainStageThree : register(t3);
SamplerState terrainStageTwoSampler : register(s2);
SamplerState terrainStageThreeSampler : register(s3);

float4 OutputDecal(VertexOutput input) : SV_Target0
{
    return stageZeroTexture.Sample(stageZeroSampler, input.uv.xy / input.uv.z);
}
float3 CombineDetailColor(float4 current, float4 detail)
{
    switch (detailMode)
    {
    case 1: return detail.rgb;
    case 2: return detail.rgb * current.rgb;
    case 3: return detail.rgb + current.rgb * (1.0 - detail.rgb);
    case 4: return detail.rgb + current.rgb;
    case 5: return detail.rgb - current.rgb;
    case 6: return current.rgb - detail.rgb;
    case 7: return lerp(current.rgb, detail.rgb, detail.a);
    case 8: return lerp(current.rgb, detail.rgb, current.a);
    case 9: return detail.rgb + current.rgb - 0.5;
    case 10: return 2.0 * (detail.rgb + current.rgb - 0.5);
    case 11: return 2.0 * detail.rgb * current.rgb;
    case 12: return current.rgb + current.a * detail.rgb;
    default: return current.rgb;
    }
}
float CombineDetailAlpha(float current, float detail)
{
    switch (detailAlphaMode)
    {
    case 1: return detail;
    case 2: return detail * current;
    case 3: return detail + current * (1.0 - detail);
    default: return current;
    }
}
float4 OutputTextureStages(VertexOutput input) : SV_Target0
{
    if (viewportEffect)
    {
        const float2 uv = input.uv.xy;
        const float4 scene = stageZeroTexture.Sample(stageZeroSampler, uv);
        if (viewportEffect == 2)
        {
            const float luminance = dot(scene.rgb, float3(0.30, 0.59, 0.11));
            return float4(lerp(scene.rgb, luminance * viewportEffectParameters.rgb, viewportEffectParameters.a), 1.0);
        }
        if (viewportEffect == 3)
            return float4(scene.rgb, detailTexture.Sample(detailSampler, uv).a);
        if (viewportEffect == 4)
            return scene * detailTexture.Sample(detailSampler, uv * viewportEffectParameters.xy + viewportEffectParameters.zw);
        return float4(scene.rgb, input.diffuse.a);
    }
    float4 current = input.diffuse;
    float2 detailUV = input.detailUV.xy / input.detailUV.z;
    if (primaryMode == 8)
    {
        const float2 gradient = OutputDecal(input).rg;
        detailUV += float2(dot(bumpMatrix.xy, gradient), dot(bumpMatrix.zw, gradient));
    }
    else if (primaryMode != 4)
    {
        const float4 first = OutputDecal(input);
        current = first;
        if (primaryMode == 1) current *= input.diffuse;
        if (primaryMode == 2) current = float4(first.rgb + input.diffuse.rgb, first.a * input.diffuse.a);
        if (primaryMode == 3) current = float4(2.0 * first.rgb * input.diffuse.rgb, first.a * input.diffuse.a);
        if (primaryMode == 6) current = float4(input.diffuse.rgb, first.a * input.diffuse.a);
        if (primaryMode == 7) current = float4(first.rgb * input.diffuse.rgb, input.diffuse.a);
        if (primaryMode == 5)
        {
            // Legacy disabled button color uses MULTIPLYADD followed by DOTPRODUCT3.
            const float4 factor = float4(165, 202, 142, 128) / 255.0;
            const float3 biased = saturate(first.rgb * factor.a + factor.a);
            const float gray = saturate(dot(2.0 * biased - 1.0, 2.0 * factor.rgb - 1.0));
            current = float4(gray, gray, gray, first.a * input.diffuse.a);
        }
    }
    if (waterMode)
    {
        const float2 noiseUV = mul(waterNoiseProjection, float4(input.viewPosition, 1.0));
        const float3 highlights = terrainStageTwo.Sample(terrainStageTwoSampler, input.uv.xy / input.uv.z).rgb
                                 * terrainStageThree.Sample(terrainStageThreeSampler, noiseUV).rgb;
        if (waterMode == 2)
        {
            const float4 edge = detailTexture.Sample(detailSampler, detailUV);
            current.rgb += (highlights + edge.rgb) * input.diffuse.a;
            current.a = OutputDecal(input).a * edge.a;
        }
        else
        {
            current.rgb += highlights;
            if (detailMode)
                current.rgb = CombineDetailColor(current, detailTexture.Sample(detailSampler, detailUV));
        }
        current = saturate(current);
    }
    else
    {
        current = saturate(current);
        if (detailMode || detailAlphaMode)
        {
            const float4 detail = detailTexture.Sample(detailSampler, detailUV);
            current = saturate(float4(CombineDetailColor(current, detail), CombineDetailAlpha(current.a, detail.a)));
        }
    }
    // Round the scaled alpha before subtraction. Fusing the operations can
    // move a UNORM texel across an inclusive boundary on some drivers.
    const float reference = float(alphaReference & 0xffu);
    precise float difference = current.a * 255.0 - reference;
    if (alphaTestMode == 1) clip(difference);
    if (alphaTestMode == 2) clip(-difference);
    if (meshShroudMode)
    {
        const float4 shroud = meshShroudTexture.Sample(meshShroudSampler, input.meshShroudUV);
        current.rgb = meshShroudMode == 1 ? current.rgb * shroud.rgb : lerp(current.rgb, shroud.rgb, shroud.a);
    }
    if (projectedShadowCount)
    {
        const float4 position = float4(input.viewPosition, 1.0);
        [unroll] for (uint shadow = 0; shadow < 8; ++shadow)
        {
            if (shadow < projectedShadowCount)
            {
                const float3 stq = mul(projectedShadows[shadow], position);
                const float2 uv = stq.xy / max(stq.z, 1e-6);
                const float3 mask = projectedShadowTextures[shadow].SampleLevel(projectedShadowSampler, uv, 0).rgb;
                if (stq.z > 0.0 && all(uv >= 0.0) && all(uv <= 1.0))
                    current.rgb *= mask;
            }
        }
    }
    const float4 fogged = ApplyFog(current, input.fog);
    return float4(fogged.rgb * outputColorScale, fogged.a * outputAlphaScale);
}

cbuffer TerrainCoordinates : register(b6)
{
    row_major float2x4 shroudCoordinates;
    row_major float2x4 stageTwoCoordinates;
    row_major float2x4 stageThreeCoordinates;
};
struct TerrainVertexOutput
{
    float4 position : SV_Position;
    float4 diffuse : COLOR0;
    float2 uv0 : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
    float2 uv2 : TEXCOORD2;
    float2 uv3 : TEXCOORD3;
};
TerrainVertexOutput TransformTerrainVertex(float3 position : POSITION, float4 diffuse : COLOR0, float2 uv : TEXCOORD0)
{
    const float4 viewPosition = mul(view, mul(world, float4(position, 1.0)));
    TerrainVertexOutput result;
    result.position = mul(projection, viewPosition);
    result.diffuse = diffuse.bgra;
    result.uv0 = mul(shroudCoordinates, viewPosition);
    result.uv1 = uv;
    result.uv2 = mul(stageTwoCoordinates, viewPosition);
    result.uv3 = mul(stageThreeCoordinates, viewPosition);
    return result;
}
float4 OutputTerrainSingle(TerrainVertexOutput input) : SV_Target0
{
    return detailTexture.Sample(detailSampler, input.uv1) * input.diffuse;
}
float4 OutputTerrainBase(TerrainVertexOutput input) : SV_Target0
{
    return detailTexture.Sample(detailSampler, input.uv1) *
           stageZeroTexture.Sample(stageZeroSampler, input.uv0) * input.diffuse;
}
float4 OutputTerrainOneMap(TerrainVertexOutput input) : SV_Target0
{
    return OutputTerrainBase(input) * terrainStageTwo.Sample(terrainStageTwoSampler, input.uv2);
}
float4 OutputTerrainTwoMaps(TerrainVertexOutput input) : SV_Target0
{
    return OutputTerrainOneMap(input) * terrainStageThree.Sample(terrainStageThreeSampler, input.uv3);
}
)";
}
