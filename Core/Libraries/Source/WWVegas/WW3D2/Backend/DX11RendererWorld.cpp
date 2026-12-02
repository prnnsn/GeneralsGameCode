// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/RenderShaderOutput.h"
#include "WW3D2/light.h"
#include "WW3D2/lightenvironment.h"
#include "WW3D2/matpass.h"
#include "WW3D2/texture.h"
#include "WW3D2/vertmaterial.h"
#include "WW3D2/ww3d.h"
#include "WWMath/matrix4.h"

#include <algorithm>

using DX11Backend::RendererDevice;
using DX11Backend::ReportRendererResult;
using DX11FixedFunction::AlphaTest;
using DX11FixedFunction::DetailAlpha;
using DX11FixedFunction::DetailColor;
using DX11FixedFunction::FogMode;
using DX11FixedFunction::PrimaryColor;
using DX11FixedFunction::UVSource;
using DX11FixedFunction::UVTransformMode;
using DX11FixedFunction::WaterHighlights;

namespace
{
using MatrixRows = float[4][4];

MatrixRows &Matrix(DX11FixedFunction::TransformConstants &transforms, RenderTransform type)
{
    switch (type)
    {
    case RenderTransform_World: return transforms.world;
    case RenderTransform_View: return transforms.view;
    case RenderTransform_Projection: return transforms.projection;
    }
    return transforms.world;
}

Matrix4x4 ReadMatrix(const MatrixRows &matrix)
{
    Matrix4x4 result;
    for (unsigned row = 0; row < 4; ++row)
        result[row].Set(matrix[row][0], matrix[row][1], matrix[row][2], matrix[row][3]);
    return result;
}

void StoreVector(float (&output)[4], const Vector3 &value, float w = 0)
{
    output[0] = value.X;
    output[1] = value.Y;
    output[2] = value.Z;
    output[3] = w;
}

void StoreLight(unsigned index, const Vector3 &direction, const Vector3 &diffuse)
{
    auto &data = RendererDevice().World().constants;
    const auto &view = data.transforms.view;
    Vector3 viewDirection(view[0][0] * direction.X + view[0][1] * direction.Y + view[0][2] * direction.Z,
                          view[1][0] * direction.X + view[1][1] * direction.Y + view[1][2] * direction.Z,
                          view[2][0] * direction.X + view[2][1] * direction.Y + view[2][2] * direction.Z);
    viewDirection.Normalize();
    StoreVector(data.lights.lights[index].toLight, viewDirection);
    StoreVector(data.lights.lights[index].diffuse, diffuse);
}

DX11FixedFunction::TextureCoordinateTransform *Coordinates(unsigned stage)
{
    auto &uv = RendererDevice().World().constants.coordinates;
    if (stage == 0)
        return &uv.primary;
    if (stage == 1)
        return &uv.detail;
    return nullptr;
}

void StoreCoordinates(unsigned stage, UVSource source, UVTransformMode mode, const Matrix4x4 *matrix)
{
    auto *uv = Coordinates(stage);
    if (!uv)
    {
        ReportRendererResult(E_NOTIMPL, "select DX11 texture coordinate stage");
        return;
    }
    uv->source = source;
    uv->mode = mode;
    if (matrix)
    {
        for (unsigned i = 0; i < 4; ++i)
        {
            uv->u[i] = (*matrix)[0][i];
            uv->v[i] = (*matrix)[1][i];
            if (mode == UVTransformMode::Projected)
                uv->q[i] = (*matrix)[3][i];
        }
    }
}
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix4x4 &value)
{
    auto &constants = RendererDevice().World().constants;
    auto &rows = Matrix(constants.transforms, transform);
    for (unsigned row = 0; row < 4; ++row)
        for (unsigned column = 0; column < 4; ++column)
            rows[row][column] = value[row][column];

    if (transform == RenderTransform_Projection)
        return;
    const Matrix4x4 modelView = ReadMatrix(constants.transforms.view) * ReadMatrix(constants.transforms.world);
    Matrix4x4 inverse(true);
    if (!Matrix4x4::Inverse(&inverse, nullptr, &modelView))
        inverse.Make_Identity();
    for (unsigned row = 0; row < 3; ++row)
        for (unsigned column = 0; column < 3; ++column)
            constants.lights.normalToView[row][column] = inverse[column][row];
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix3D &matrix)
{
    Set_Transform(transform, Matrix4x4(matrix));
}

void Renderer::Get_Transform(RenderTransform transform, Matrix4x4 &matrix)
{
    matrix = ReadMatrix(Matrix(RendererDevice().World().constants.transforms, transform));
}

void Renderer::Set_World_Identity() { Set_Transform(RenderTransform_World, Matrix4x4(true)); }
void Renderer::Set_View_Identity() { Set_Transform(RenderTransform_View, Matrix4x4(true)); }

void Renderer::Set_Projection_Transform_With_Z_Bias(const Matrix4x4 &matrix, float, float)
{
    Set_Transform(RenderTransform_Projection, matrix);
}

void Renderer::Set_Ambient(const Vector3 &color)
{
    StoreVector(RendererDevice().World().constants.lights.sceneAmbient, color, 1);
}

void Renderer::Clear_Light(unsigned index)
{
    auto &lights = RendererDevice().World().constants.lights.lights;
    if (index < std::size(lights))
        lights[index] = {};
}

void Renderer::Set_Light(unsigned index, const LightClass &light)
{
    if (index >= std::size(RendererDevice().World().constants.lights.lights))
        return;
    if (light.Get_Type() != LightClass::DIRECTIONAL)
    {
        Clear_Light(index);
        return;
    }
    Vector3 diffuse;
    light.Get_Diffuse(&diffuse);
    StoreLight(index, -light.Get_Transform().Get_Z_Vector(), diffuse);
}

void Renderer::Set_Light_Environment(LightEnvironmentClass *environment)
{
    const auto count = std::size(RendererDevice().World().constants.lights.lights);
    if (environment)
        Set_Ambient(environment->Get_Equivalent_Ambient());
    for (unsigned i = 0; i < count; ++i)
    {
        if (environment && i < static_cast<unsigned>(environment->Get_Light_Count()))
            StoreLight(i, environment->Get_Light_Direction(i), environment->Get_Light_Diffuse(i));
        else
            Clear_Light(i);
    }
}

void Renderer::Set_Material(const VertexMaterialClass *material)
{
    auto &world = RendererDevice().World();
    auto &lights = world.constants.lights;
    Vector3 diffuse(1, 1, 1), ambient(1, 1, 1), emissive(0, 0, 0);
    float opacity = 1;
    if (material)
    {
        material->Get_Diffuse(&diffuse);
        material->Get_Ambient(&ambient);
        material->Get_Emissive(&emissive);
        opacity = material->Get_Opacity();
    }
    StoreVector(lights.materialDiffuse, diffuse, opacity);
    StoreVector(lights.materialAmbient, ambient, 1);
    StoreVector(lights.materialEmissive, emissive);
    world.lighting = material && material->Get_Lighting();
    lights.normalizeNormals = false;
    lights.useVertexDiffuse = material && const_cast<VertexMaterialClass *>(material)->Get_Diffuse_Color_Source() == VertexMaterialClass::COLOR1;
}

void Renderer::Set_Normalize_Normals(bool value) { RendererDevice().World().constants.lights.normalizeNormals = value; }

void Renderer::Set_Tree_Sway(const Vector3 *offsets, unsigned count)
{
    auto &world = RendererDevice().World();
    world.treeVertices = offsets != nullptr;
    if (!world.treeVertices)
        return;

    auto &sway = world.constants.trees;
    sway = {};
    for (unsigned i = 0; i < count && i + 1 < DX11FixedFunction::TreeConstants::SwayTypes; ++i)
    {
        sway.offsets[i + 1][0] = offsets[i].X;
        sway.offsets[i + 1][1] = offsets[i].Y;
        sway.offsets[i + 1][2] = offsets[i].Z;
    }
}
void Renderer::Set_Lighting(bool value) { RendererDevice().World().lighting = value; }

void Renderer::Set_Fog(bool enabled, const Vector3 &color, float start, float end)
{
    auto &world = RendererDevice().World();
    world.fogEnabled = enabled;
    auto &fog = world.constants.fog;
    StoreVector(fog.color, color, 1);
    fog.start = start;
    fog.end = end;
}

void Renderer::Set_Alpha_Test(bool value, StateWrite) { RendererDevice().World().alphaEnabled = value; }

void Renderer::Set_Alpha_Reference(unsigned value, StateWrite)
{
    RendererDevice().World().stages.alphaReference = value & 0xff;
}

void Renderer::Set_Alpha_Compare(Compare value, StateWrite)
{
    if (value != Compare::LessEqual && value != Compare::GreaterEqual)
    {
        ReportRendererResult(E_NOTIMPL, "set DX11 alpha comparison");
        return;
    }
    RendererDevice().World().alphaCompare = value == Compare::LessEqual ? AlphaTest::LessEqual : AlphaTest::GreaterEqual;
}

void Renderer::Set_Shader(const ShaderClass &shader)
{
    auto &device = RendererDevice();
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()))
        return;

    auto &world = device.World();
    const auto output = Get_Render_Shader_Output(shader);
    auto &pipeline = device.StateCache().RequestedPipeline();
    pipeline.depthStencil.depthCompare = static_cast<Compare>(shader.Get_Depth_Compare());
    pipeline.depthStencil.depthWrite = shader.Get_Depth_Mask() == ShaderClass::DEPTH_WRITE_ENABLE;
    pipeline.blend.enabled = output.blendEnabled;
    pipeline.blend.source = output.source;
    pipeline.blend.destination = output.destination;
    pipeline.rasterizer.cull = shader.Get_Cull_Mode() ?
        (ShaderClass::Is_Backface_Culling_Inverted() ? Cull::CounterClockwise : Cull::Clockwise) : Cull::None;

    world.alphaEnabled = output.alphaTest;
    world.alphaCompare = output.alphaCompare == Compare::LessEqual ? AlphaTest::LessEqual : AlphaTest::GreaterEqual;
    world.stages.alphaReference = output.alphaReference;
    world.stages.water = WaterHighlights::Disabled;
    world.shaderFog = static_cast<FogMode>(shader.Get_Fog_Func());

    constexpr PrimaryColor primary[] = {PrimaryColor::Select, PrimaryColor::Scale, PrimaryColor::Add,
        PrimaryColor::BumpEnvironment, PrimaryColor::Diffuse, PrimaryColor::Scale2X};
    std::fill(std::begin(world.stages.bumpMatrix), std::end(world.stages.bumpMatrix), 0.0f);
    const auto gradient = static_cast<unsigned>(shader.Get_Primary_Gradient());
    world.stages.primary = shader.Uses_Texture() && gradient < std::size(primary) ? primary[gradient] : PrimaryColor::Diffuse;
    if (shader.Uses_Post_Detail_Texture())
    {
        constexpr DetailColor detail[] = {DetailColor::Keep, DetailColor::Select, DetailColor::Scale, DetailColor::AddSmooth,
            DetailColor::Add, DetailColor::ReverseSubtract, DetailColor::Subtract, DetailColor::BlendCurrentAlpha,
            DetailColor::BlendTextureAlpha, DetailColor::AddSigned, DetailColor::AddSigned2X, DetailColor::Scale2X,
            DetailColor::ModulateAlphaAddColor};
        const auto color = static_cast<unsigned>(shader.Get_Post_Detail_Color_Func());
        world.stages.detail = color < std::size(detail) ? detail[color] : DetailColor::Keep;
        world.stages.alpha = static_cast<DetailAlpha>(shader.Get_Post_Detail_Alpha_Func());
    }
    else
    {
        world.stages.detail = DetailColor::Keep;
        world.stages.alpha = DetailAlpha::Keep;
    }
}

void Renderer::Set_Water_Highlights(bool enabled, bool river, float scale, float offset)
{
    auto &device = RendererDevice();
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()))
        return;

    auto &stages = device.World().stages;
    stages.water = !enabled ? WaterHighlights::Disabled : river ? WaterHighlights::River : WaterHighlights::Flat;
    if (enabled)
    {
        Matrix4x4 view;
        Get_Transform(RenderTransform_View, view);
        const Matrix4x4 inverseView = view.Inverse();
        for (unsigned row = 0; row < 2; ++row)
        {
            for (unsigned column = 0; column < 4; ++column)
                stages.waterNoiseProjection[row][column] = inverseView[row][column] * scale;
            stages.waterNoiseProjection[row][3] += offset;
        }
    }
}

void Renderer::Set_Texture(unsigned stage, TextureBaseClass *texture)
{
    auto &device = RendererDevice();
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()) || stage >= TextureStageCount)
        return;
    ID3D11ShaderResourceView *view = nullptr;
    if (texture && WW3D::Is_Texturing_Enabled())
    {
        if (!texture->Is_Initialized())
            texture->Init();
        view = static_cast<ID3D11ShaderResourceView *>(texture->Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
        if (auto *regular = texture->As_TextureClass())
        {
            const auto filters = regular->Get_Filter().Get_Resolved_Sampler(stage);
            auto &sampler = device.StateCache().RequestedSampler(stage);
            sampler.min = filters.min;
            sampler.mag = filters.mag;
            sampler.mip = filters.mip;
            sampler.u = filters.u;
            sampler.v = filters.v;
        }
    }
    ReportRendererResult(device.StateCache().SetTexture(stage, view), "bind DX11 texture stage");
}

void MaterialPassClass::Install_Materials() const
{
    Renderer::Set_Material(Peek_Material());
    Renderer::Set_Shader(Peek_Shader());
    for (unsigned stage = 0; stage < MAX_TEX_STAGES; ++stage)
        Renderer::Set_Texture(stage, Peek_Texture(stage));
}

void Renderer::Clear_Untracked_Texture(unsigned stage) { Set_Texture(stage, nullptr); }

bool Renderer::Is_Projected_Alpha_Mask_Active()
{
    return RendererDevice().World().alphaMask.Get() != nullptr;
}

void Renderer::Set_Projected_Alpha_Mask(TextureClass *texture, const Matrix4x4 *projection)
{
    auto &world = RendererDevice().World();
    world.alphaMask.Reset();
    if (!texture || !projection)
        return;

    if (!texture->Is_Initialized())
        texture->Init();
    world.alphaMask = static_cast<ID3D11ShaderResourceView *>(
        texture->Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
    auto &uv = world.alphaMaskCoordinates;
    uv.source = UVSource::ViewPosition;
    uv.mode = UVTransformMode::Affine;
    for (unsigned i = 0; i < 4; ++i)
    {
        uv.u[i] = (*projection)[0][i];
        uv.v[i] = (*projection)[1][i];
    }
}

void Renderer::Set_Affine_Texture_Coordinates(unsigned stage, unsigned index, const Matrix4x4 &transform)
{
    StoreCoordinates(stage, index == 0 ? UVSource::UV0 : UVSource::UV1, UVTransformMode::Affine, &transform);
}

void Renderer::Set_Camera_Space_Texture_Coordinates(unsigned stage)
{
    StoreCoordinates(stage, UVSource::ViewPosition, UVTransformMode::Affine, nullptr);
}

void Renderer::Set_Projected_Texture_Coordinates(unsigned stage, const Matrix4x4 &transform)
{
    StoreCoordinates(stage, UVSource::ViewPosition, UVTransformMode::Projected, &transform);
}

void Renderer::Set_Screen_Texture_Coordinates(unsigned stage)
{
    StoreCoordinates(stage, UVSource::ScreenPosition, UVTransformMode::Disabled, nullptr);
}

void Renderer::Set_Bump_Environment_Matrix(unsigned stage, float cosine, float sine)
{
    if (stage != 0)
        return;
    auto &matrix = RendererDevice().World().stages.bumpMatrix;
    matrix[0] = matrix[3] = cosine;
    matrix[1] = sine;
    matrix[2] = -sine;
}

void Renderer::Set_Environment_Texture_Coordinates(unsigned stage, EnvironmentCoordinates source, const Matrix4x4 &transform)
{
    StoreCoordinates(stage, source == EnvironmentCoordinates::CameraNormal ? UVSource::ViewNormal : UVSource::ViewReflection,
                     UVTransformMode::Affine, &transform);
}

void Renderer::Set_Passthrough_Coordinates(unsigned stage, unsigned index)
{
    StoreCoordinates(stage, index == 0 ? UVSource::UV0 : UVSource::UV1, UVTransformMode::Disabled, nullptr);
}

void Renderer::Set_Untracked_Passthrough_Coordinates(unsigned stage, unsigned index)
{
    Set_Passthrough_Coordinates(stage, index);
}

void Renderer::Invalidate_Cached_Render_States()
{
    auto &device = RendererDevice();
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()))
        return;
    for (unsigned stage = 0; stage < DX11States::ShaderTextureSlots; ++stage)
        ReportRendererResult(device.StateCache().SetTexture(stage, nullptr), "invalidate DX11 texture stage");
    Clear_Pending_Mesh_Deletes();
}

void Renderer::Set_Mesh_Camera(CameraClass &)
{
    // WW3D applies the camera matrices before submitting the scene.
}

void Renderer::Flush_Meshes()
{
    // Opaque draws are immediate. Deferred translucent draws use the sorting flush.
}

void Renderer::Clear_Pending_Mesh_Deletes()
{
    auto &world = RendererDevice().World();
    Set_Vertex_Buffer(nullptr);
    Set_Index_Buffer(nullptr, 0);
    world.pendingVertices = nullptr;
    world.pendingIndices = nullptr;
}

void Renderer::Invalidate_Mesh_Cache()
{
    Clear_Pending_Mesh_Deletes();
}

// Most DX11 draws take the stage descriptor through Set_Shader.
void Renderer::Set_Color_Operation(unsigned, TextureOperation, TextureStageWrite)
{
    ReportRendererResult(E_NOTIMPL, "set legacy DX11 color-stage operation");
}

void Renderer::Set_Alpha_Operation(unsigned stage, TextureOperation op, TextureStageWrite)
{
    auto &primary = RendererDevice().World().stages.primary;
    if (stage == 0 && op == TextureOperation::SelectArg2 && primary == PrimaryColor::Scale)
        primary = PrimaryColor::ScaleWithDiffuseAlpha;
    else if (stage == 0 && op == TextureOperation::Modulate && primary == PrimaryColor::ScaleWithDiffuseAlpha)
        primary = PrimaryColor::Scale;
    else
        ReportRendererResult(E_NOTIMPL, "set legacy DX11 alpha-stage operation");
}

void Renderer::Set_Color_Argument1(unsigned, TextureArgument, TextureStageWrite)
{
    ReportRendererResult(E_NOTIMPL, "set legacy DX11 color-stage argument");
}

void Renderer::Set_Color_Argument2(unsigned, TextureArgument, TextureStageWrite)
{
    ReportRendererResult(E_NOTIMPL, "set legacy DX11 color-stage argument");
}

void Renderer::Set_Alpha_Argument1(unsigned, TextureArgument, TextureStageWrite)
{
    ReportRendererResult(E_NOTIMPL, "set legacy DX11 alpha-stage argument");
}

void Renderer::Set_Alpha_Argument2(unsigned, TextureArgument, TextureStageWrite)
{
    ReportRendererResult(E_NOTIMPL, "set legacy DX11 alpha-stage argument");
}
