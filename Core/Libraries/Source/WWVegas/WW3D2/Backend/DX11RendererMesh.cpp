// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/camera.h"
#include "WW3D2/dx8fvf.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/mapper.h"
#include "WW3D2/mesh.h"
#include "WW3D2/meshmdl.h"
#include "WW3D2/matrixmapper.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/texproject.h"
#include "WW3D2/texture.h"
#include "WW3D2/vertmaterial.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

namespace
{
class ScopedMeshShroud
{
public:
    explicit ScopedMeshShroud(const RenderInfoClass::ShroudProjection *projection)
    {
        if (!projection || !projection->texture || !WW3D::Is_Texturing_Enabled())
            return;
        auto *texture = projection->texture;
        if (!texture->Is_Initialized())
            texture->Init();
        auto *view = static_cast<ID3D11ShaderResourceView *>(texture->Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
        auto &device = DX11Backend::RendererDevice();
        auto &cache = device.StateCache();
        if (!view || !DX11Backend::ReportRendererResult(cache.SetTexture(DX11States::MeshShroudSlot, view), "bind DX11 mesh shroud"))
            return;

        auto &world = device.World();
        auto &rows = world.constants.coordinates.meshShroud;
        for (unsigned row = 0; row < 2; ++row)
            for (unsigned col = 0; col < 4; ++col)
                rows[row][col] = projection->viewToTexture[row][col];

        const auto filtering = texture->Get_Filter().Get_Resolved_Sampler(1);
        auto &sampler = cache.RequestedSampler(DX11States::MeshShroudSlot);
        sampler.min = filtering.min;
        sampler.mag = filtering.mag;
        sampler.mip = filtering.mip;
        sampler.u = filtering.u;
        sampler.v = filtering.v;
        world.stages.shroud = texture->Get_Texture_Format() == WW3D_FORMAT_A4R4G4B4 ?
            DX11FixedFunction::MeshShroudMode::Blend : DX11FixedFunction::MeshShroudMode::Modulate;
        bound = true;
    }

    ~ScopedMeshShroud()
    {
        if (!bound)
            return;
        auto &device = DX11Backend::RendererDevice();
        device.StateCache().SetTexture(DX11States::MeshShroudSlot, nullptr);
        device.World().stages.shroud = DX11FixedFunction::MeshShroudMode::Disabled;
    }

private:
    bool bound = false;
};

void ApplyMeshCoordinates(const VertexMaterialClass *material, unsigned stage, unsigned uv,
                          const RenderObjClass::Material_Override *override)
{
    Renderer::Set_Passthrough_Coordinates(stage, uv);
    auto *mapper = material ? material->Peek_Mapper(stage) : nullptr;
    if (!mapper)
        return;

    // Tank treads override stage zero without advancing the shared material.
    if (stage == 0 && override && mapper->Mapper_ID() == TextureMapperClass::MAPPER_ID_LINEAR_OFFSET)
    {
        auto *linear = static_cast<LinearOffsetTextureMapperClass *>(mapper);
        const auto syncTime = linear->Get_LastUsedSyncTime();
        Vector2 offset;
        linear->Get_Current_UV_Offset(offset);
        linear->Set_LastUsedSyncTime(WW3D::Get_Sync_Time());
        linear->Set_Current_UV_Offset(override->customUVOffset);
        linear->Apply(uv);
        linear->Set_Current_UV_Offset(offset);
        linear->Set_LastUsedSyncTime(syncTime);
        return;
    }
    mapper->Apply(uv);
}

struct MaterialBatch
{
    const VertexMaterialClass *material;
    TextureClass *primary;
    TextureClass *detail;
    ShaderClass shader;

    bool operator==(const MaterialBatch &other) const
    {
        return material == other.material && primary == other.primary && detail == other.detail &&
            shader.Get_Bits() == other.shader.Get_Bits();
    }
};

MaterialBatch GetMaterialBatch(const MeshModelClass &model, unsigned polygon, unsigned short vertex, int pass)
{
    return {model.Peek_Material(vertex, pass), model.Peek_Texture(polygon, pass, 0),
            model.Peek_Texture(polygon, pass, 1), model.Get_Shader(polygon, pass)};
}
}

bool Renderer::Try_Draw_Mesh(MeshClass &mesh, RenderInfoClass &renderInfo)
{
    const auto flags = renderInfo.Current_Override_Flags();
    auto *projector = renderInfo.Texture_Projector;
    const bool receiveShadow = projector && (flags & RenderInfoClass::RINFO_OVERRIDE_ADDITIONAL_PASSES_ONLY);
    if (!receiveShadow && (flags & RenderInfoClass::RINFO_OVERRIDE_ADDITIONAL_PASSES_ONLY))
        return true;

    const bool castShadow = projector && (flags & RenderInfoClass::RINFO_OVERRIDE_SHADOW_RENDERING);
    auto &model = *mesh.Peek_Model();
    const unsigned vertexCount = model.Get_Vertex_Count();
    const unsigned polygonCount = model.Get_Polygon_Count();
    if (!polygonCount || !vertexCount || vertexCount > (std::numeric_limits<unsigned short>::max)())
        return true;

    const auto *polygons = model.Get_Polygon_Array();
    const auto *positions = model.Get_Vertex_Array();
    const auto *normals = model.Get_Vertex_Normal_Array();
    std::vector<Vector3> worldPositions, worldNormals;
    if (model.Get_Flag(MeshGeometryClass::SKIN))
    {
        if (!mesh.Get_Container() || !mesh.Get_Container()->Get_HTree())
            return true;
        worldPositions.resize(vertexCount);
        worldNormals.resize(vertexCount);
        mesh.Get_Deformed_Vertices(worldPositions.data(), worldNormals.data());
        positions = worldPositions.data();
        normals = worldNormals.data();
        Set_World_Identity();
    }
    else
    {
        Matrix3D transform = mesh.Get_Transform();
        if (model.Get_Flag(MeshGeometryClass::ALIGNED) || model.Get_Flag(MeshGeometryClass::ORIENTED))
        {
            const auto &camera = renderInfo.Camera.Get_Transform();
            const Vector3 position = transform.Get_Translation();
            const Vector3 target = model.Get_Flag(MeshGeometryClass::ALIGNED) ? position + camera.Get_Z_Vector() : camera.Get_Translation();
            transform.Obj_Look_At(position, target, 0.0f);
        }
        Set_Transform(RenderTransform_World, transform);
    }
    unsigned maskColor = 0xffffffffu;
    if (castShadow)
    {
        const float intensity = std::clamp(projector->Get_Intensity(), 0.0f, 1.0f);
        const auto channel = static_cast<unsigned>(std::lround((1.0f - intensity) * 255.0f));
        maskColor = 0xff000000u | channel * 0x010101u;
    }
    if (castShadow || receiveShadow)
    {
        auto *material = VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
        Set_Material(material);
        material->Release_Ref();
    }
    const bool sorted = !castShadow && !receiveShadow && model.Get_Sort_Level() != SORT_LEVEL_NONE && !renderInfo.shroud_projection;
    // TheSuperHackers @bugfix Use the W3D scene opacity for placement previews
    // and fades. Static-sort meshes carry the opacity saved at submission.
    const float opacity = castShadow || receiveShadow ? 1.0f :
        std::clamp(sorted ? mesh.Get_Alpha_Override() : renderInfo.alphaOverride, 0.0f, 1.0f);
    if (opacity == 0.0f)
        return true;
    auto &stages = DX11Backend::RendererDevice().World().stages;
    const auto *userData = mesh.Get_User_Data();
    int userDataType = 0;
    if (userData)
        std::memcpy(&userDataType, userData, sizeof(userDataType));
    const auto *uvOverride = userDataType == RenderObjClass::USER_DATA_MATERIAL_OVERRIDE ?
        static_cast<const RenderObjClass::Material_Override *>(userData) : nullptr;
    Set_Light_Environment(sorted ? mesh.Get_Lighting_Environment() : renderInfo.light_environment);
    const ScopedMeshShroud shroud(renderInfo.shroud_projection);
    Set_Passthrough_Coordinates(0, 0);
    Set_Passthrough_Coordinates(1, 1);
    if (receiveShadow)
    {
        projector->Peek_Mapper()->Apply(0);
        Set_Passthrough_Coordinates(1, 0);
    }

    constexpr unsigned maxBatchTriangles = (std::numeric_limits<unsigned short>::max)() / 3;
    std::vector<VertexFormatXYZNDUV2> vertices(vertexCount);
    std::vector<unsigned short> indices(std::min(maxBatchTriangles, polygonCount) * 3);
    const int passCount = (castShadow || receiveShadow) ? std::min(1, model.Get_Pass_Count()) : model.Get_Pass_Count();
    for (int pass = 0; pass < passCount; ++pass)
    {
        const auto *primaryUV = model.Get_UV_Array(pass, 0);
        const auto *detailUV = model.Get_UV_Array(pass, 1);
        const auto *colors = model.Get_DCG_Array(pass);
        for (unsigned i = 0; i < vertexCount; ++i)
        {
            const auto &p = positions[i];
            const auto &n = normals[i];
            const Vector2 uv = primaryUV ? primaryUV[i] : Vector2(0, 0);
            const Vector2 detail = detailUV ? detailUV[i] : uv;
            const auto color = (castShadow || receiveShadow) ? maskColor : (colors ? colors[i] : 0xffffffffu);
            vertices[i] = {p.X, p.Y, p.Z, n.X, n.Y, n.Z, color,
                           uv.X, uv.Y, detail.X, detail.Y};
        }
        DynamicVBAccessClass vertexAccess(static_cast<unsigned short>(vertexCount));
        if (!Upload_Dynamic_Vertices(vertexAccess, vertices.data(), sizeof(VertexFormatXYZNDUV2)))
            return true;
        Set_Vertex_Buffer(vertexAccess);

        for (unsigned first = 0; first < polygonCount;)
        {
            const unsigned count = std::min(polygonCount - first, maxBatchTriangles);
            for (unsigned i = 0; i < count; ++i)
            {
                const auto &polygon = polygons[first + i];
                indices[i * 3] = polygon.I;
                indices[i * 3 + 1] = polygon.J;
                indices[i * 3 + 2] = polygon.K;
                if (polygon.I >= vertexCount || polygon.J >= vertexCount || polygon.K >= vertexCount)
                    return true;
            }
            DynamicIBAccessClass indexAccess(static_cast<unsigned short>(count * 3));
            if (!Upload_Dynamic_Indices(indexAccess, indices.data()))
                return true;
            Set_Index_Buffer(indexAccess, 0);

            for (unsigned triangle = 0; triangle < count;)
            {
                const auto batch = GetMaterialBatch(model, first + triangle, polygons[first + triangle].I, pass);
                unsigned end = triangle + 1;
                while (end < count && batch == GetMaterialBatch(model, first + end, polygons[first + end].I, pass))
                    ++end;
                if (castShadow || receiveShadow)
                {
                    if (batch.shader.Get_Src_Blend_Func() != ShaderClass::SRCBLEND_ONE ||
                        batch.shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO)
                    {
                        triangle = end;
                        continue;
                    }
                    const bool cutout = batch.primary && batch.shader.Get_Alpha_Test() != ShaderClass::ALPHATEST_DISABLE;
                    ShaderClass mask = receiveShadow ? ShaderClass::_PresetMultiplicativeShader :
                        ShaderClass::_PresetOpaqueSolidShader;
                    mask.Set_Cull_Mode(batch.shader.Get_Cull_Mode());
                    mask.Set_Alpha_Test(cutout ? batch.shader.Get_Alpha_Test() : ShaderClass::ALPHATEST_DISABLE);
                    if (receiveShadow)
                    {
                        mask.Set_Depth_Compare(ShaderClass::PASS_EQUAL);
                        if (cutout)
                            mask.Set_Post_Detail_Alpha_Func(ShaderClass::DETAILALPHA_DETAIL);
                        Set_Shader(mask);
                        Set_Texture(0, projector->Peek_Texture());
                        Set_Texture(1, cutout ? batch.primary : nullptr);
                    }
                    else
                    {
                        Set_Shader(mask);
                        if (cutout)
                            DX11Backend::RendererDevice().World().stages.primary = DX11FixedFunction::PrimaryColor::DiffuseWithTextureAlpha;
                        Set_Texture(0, cutout ? batch.primary : nullptr);
                        Set_Texture(1, nullptr);
                    }
                }
                else
                {
                    Set_Material(batch.material);
                    Set_Normalize_Normals(mesh.Get_ObjectScale() != 1.0f);
                    ApplyMeshCoordinates(batch.material, 0, 0, uvOverride);
                    ApplyMeshCoordinates(batch.material, 1, 1, uvOverride);
                    auto shader = batch.shader;
                    if (opacity < 1.0f && shader.Get_Color_Mask() == ShaderClass::COLOR_WRITE_ENABLE)
                    {
                        const bool additive = shader.Get_Src_Blend_Func() == ShaderClass::SRCBLEND_ONE &&
                            shader.Get_Dst_Blend_Func() == ShaderClass::DSTBLEND_ONE;
                        if (additive)
                            stages.outputColorScale = opacity;
                        else
                        {
                            shader.Set_Src_Blend_Func(ShaderClass::SRCBLEND_SRC_ALPHA);
                            shader.Set_Dst_Blend_Func(ShaderClass::DSTBLEND_ONE_MINUS_SRC_ALPHA);
                        }
                        // Cutouts use the authored alpha before the draw fades.
                        stages.outputAlphaScale = opacity;
                    }
                    Set_Shader(shader);
                    Set_Texture(0, batch.primary);
                    Set_Texture(1, batch.detail);
                }
                Draw_Triangles(static_cast<unsigned short>(triangle * 3), static_cast<unsigned short>(end - triangle),
                               0, static_cast<unsigned short>(vertexCount));
                stages.outputAlphaScale = 1.0f;
                stages.outputColorScale = 1.0f;
                triangle = end;
            }
            first += count;
        }
    }
    Set_Passthrough_Coordinates(0, 0);
    Set_Passthrough_Coordinates(1, 1);
    return true;
}
