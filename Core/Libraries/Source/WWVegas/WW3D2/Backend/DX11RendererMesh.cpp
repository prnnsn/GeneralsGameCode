// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Backend/DX8VertexLayout.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/camera.h"
#include "WW3D2/dx8fvf.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/mapper.h"
#include "WW3D2/matpass.h"
#include "WW3D2/mesh.h"
#include "WW3D2/meshmdl.h"
#include "WW3D2/matrixmapper.h"
#include "WW3D2/rinfo.h"
#include "WW3D2/texproject.h"
#include "WW3D2/texture.h"
#include "WW3D2/vertmaterial.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <new>
#include <unordered_map>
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

constexpr unsigned MaxBatchTriangles = (std::numeric_limits<unsigned short>::max)() / 3;
constexpr unsigned FirstProjectedShadowSlot = DX11States::ShaderTextureSlots;
static_assert(FirstProjectedShadowSlot == 9);
using ShadowTexture = Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>;

struct MeshProjection
{
    ShadowTexture texture;
    Matrix4x4 viewToTexture;
};

std::unordered_map<const MeshClass *, std::vector<MeshProjection>> meshProjections;

void RegisterMeshProjection(const MeshClass &mesh, const TexProjectClass &projector)
{
    auto *texture = projector.Peek_Texture();
    if (!texture || !WW3D::Is_Texturing_Enabled())
        return;
    if (!texture->Is_Initialized())
        texture->Init();
    auto *view = static_cast<ID3D11ShaderResourceView *>(texture->Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
    if (!view)
        return;

    auto &projections = meshProjections[&mesh];
    if (projections.size() == DX11FixedFunction::MeshShadowCount)
        return;

    auto *mapper = projector.Peek_Mapper();
    Matrix4x4 transform;
    mapper->Calculate_Texture_Matrix(transform);
    if (mapper->Get_Type() == MatrixMapperClass::ORTHO_PROJECTION)
        transform[3].Set(0, 0, 0, 1);
    projections.push_back({ShadowTexture(view), transform});
}

class MeshShadowBindings
{
public:
    explicit MeshShadowBindings(DX11Backend::Device &device) : device(device) {}
    ~MeshShadowBindings() { if (bound) Apply(nullptr); }

    void Apply(const MeshClass *mesh)
    {
        auto &stages = device.World().stages;
        stages.projectedShadowCount = 0;
        const auto projections = meshProjections.find(mesh);
        if (!bound && projections == meshProjections.end())
            return;

        ID3D11ShaderResourceView *views[DX11FixedFunction::MeshShadowCount] = {};
        auto &context = *device.ImmediateContext();
        if (projections != meshProjections.end())
        {
            Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler;
            Renderer::TextureSampler filter;
            filter.u = filter.v = Renderer::TextureAddress::Clamp;
            filter.min = filter.mag = Renderer::TextureFilter::Linear;
            if (DX11Backend::ReportRendererResult(device.StateCache().Get(filter, sampler), "bind projected shadow sampler"))
            {
                auto *state = sampler.Get();
                context.PSSetSamplers(FirstProjectedShadowSlot, 1, &state);
                for (const auto &projection : projections->second)
                {
                    const unsigned count = stages.projectedShadowCount++;
                    views[count] = projection.texture.Get();
                    auto &rows = stages.projectedShadows[count];
                    for (unsigned col = 0; col < 4; ++col)
                    {
                        rows[0][col] = projection.viewToTexture[0][col];
                        rows[1][col] = projection.viewToTexture[1][col];
                        rows[2][col] = projection.viewToTexture[3][col];
                    }
                }
            }
        }
        context.PSSetShaderResources(FirstProjectedShadowSlot, DX11FixedFunction::MeshShadowCount, views);
        bound = stages.projectedShadowCount != 0;
    }

private:
    DX11Backend::Device &device;
    bool bound = false;
};

struct MeshDrawState
{
    explicit MeshDrawState(DX11Backend::Device &device)
        : parameters(device.World()), pipeline(device.StateCache().RequestedPipeline())
    {
        auto &cache = device.StateCache();
        for (unsigned slot = 0; slot < DX11States::ShaderTextureSlots; ++slot)
        {
            samplers[slot] = cache.RequestedSampler(slot);
            textures[slot] = cache.GetTexture(slot);
        }
    }

    void Apply(DX11Backend::Device &device) const
    {
        static_cast<DX11Backend::WorldDrawParameters &>(device.World()) = parameters;
        auto &cache = device.StateCache();
        cache.RequestedPipeline() = pipeline;
        for (unsigned slot = 0; slot < DX11States::ShaderTextureSlots; ++slot)
        {
            cache.RequestedSampler(slot) = samplers[slot];
            DX11Backend::ReportRendererResult(cache.SetTexture(slot, textures[slot].Get()), "restore DX11 mesh texture");
        }
    }

    DX11Backend::WorldDrawParameters parameters;
    DX11States::Pipeline pipeline;
    std::array<DX11States::Sampler, DX11States::ShaderTextureSlots> samplers;
    std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, DX11States::ShaderTextureSlots> textures;
};

struct DeferredBatch
{
    MeshDrawState state;
    const MeshClass *shadowReceiver;
    unsigned firstVertex;
    unsigned vertexCount;
};

struct DeferredTriangle
{
    unsigned batch;
    std::array<unsigned short, 3> indices;
    float depth;
};

// The engine's ordinary operator new can return eight-byte-aligned storage.
// Explicit aligned allocation preserves the alignment of the copied draw constants.
template <typename T>
struct AlignedMeshAllocator
{
    using value_type = T;

    AlignedMeshAllocator() = default;
    template <typename U>
    AlignedMeshAllocator(const AlignedMeshAllocator<U> &) noexcept {}

    T *allocate(std::size_t count)
    {
        if (count > (std::numeric_limits<std::size_t>::max)() / sizeof(T))
            throw std::bad_array_new_length();
        return static_cast<T *>(::operator new(count * sizeof(T), std::align_val_t{alignof(T)}));
    }

    void deallocate(T *memory, std::size_t) noexcept
    {
        ::operator delete(memory, std::align_val_t{alignof(T)});
    }

    bool operator==(const AlignedMeshAllocator &) const = default;
};

struct DeferredMeshes
{
    std::vector<VertexFormatXYZNDUV2> vertices;
    std::vector<DeferredBatch, AlignedMeshAllocator<DeferredBatch>> batches;
    std::vector<DeferredTriangle> triangles;
};

DeferredMeshes deferred;

struct DeferredGeometry
{
    unsigned firstVertex = 0;
    std::vector<float> depths;
};

bool QueueMeshDraw(DX11Backend::Device &device, DeferredGeometry &geometry,
                   const std::vector<VertexFormatXYZNDUV2> &vertices, const unsigned short *indices,
                   unsigned triangles, bool sortByDepth, const MeshClass *shadowReceiver, bool billboardQuads = false)
{
    if (geometry.depths.empty())
    {
        constexpr auto maxArenaVertices = DX11Buffers::MaxVertexArenaBytes / sizeof(VertexFormatXYZNDUV2);
        if (vertices.size() > RenderBuffers::MaxElements || deferred.vertices.size() + vertices.size() > maxArenaVertices)
            return false;
        geometry.firstVertex = static_cast<unsigned>(deferred.vertices.size());
        deferred.vertices.insert(deferred.vertices.end(), vertices.begin(), vertices.end());
        geometry.depths.resize(vertices.size(), 0.0f);

        Matrix4x4 view, world;
        Renderer::Get_Transform(RenderTransform_View, view);
        Renderer::Get_Transform(RenderTransform_World, world);
        const auto row = (view * world)[2];
        for (unsigned i = 0; i < vertices.size(); ++i)
        {
            const auto &v = vertices[i];
            geometry.depths[i] = row[0] * v.x + row[1] * v.y + row[2] * v.z + row[3];
        }
    }
    const auto batch = static_cast<unsigned>(deferred.batches.size());
    deferred.batches.push_back({MeshDrawState(device), shadowReceiver, geometry.firstVertex, static_cast<unsigned>(vertices.size())});
    float quadDepth = 0.0f;
    for (unsigned i = 0; i < triangles; ++i, indices += 3)
    {
        // Additional-only draws run after depth writers and before the blended meshes.
        const float depth = sortByDepth ?
            (geometry.depths[indices[0]] + geometry.depths[indices[1]] + geometry.depths[indices[2]]) / 3.0f :
            -(std::numeric_limits<float>::max)();
        if (billboardQuads && i % 2 == 0)
            quadDepth = (geometry.depths[indices[0]] + geometry.depths[indices[1]] +
                geometry.depths[indices[2]] + geometry.depths[indices[4]]) * 0.25f;
        const float sortDepth = billboardQuads ? quadDepth : depth;
        deferred.triangles.push_back({batch, {indices[0], indices[1], indices[2]},
            std::isfinite(sortDepth) ? sortDepth : 0.0f});
    }
    return true;
}

MaterialBatch GetMaterialBatch(const MeshModelClass &model, unsigned polygon, unsigned short vertex, int pass)
{
    return {model.Peek_Material(vertex, pass), model.Peek_Texture(polygon, pass, 0),
            model.Peek_Texture(polygon, pass, 1), model.Get_Shader(polygon, pass)};
}
}

void DX11Backend::DiscardDeferredMeshes()
{
    deferred.vertices.clear();
    deferred.batches.clear();
    deferred.triangles.clear();
    meshProjections.clear();
}

bool Renderer::Try_Queue_Sorted_Triangles(unsigned startIndex, unsigned triangles, bool billboardQuads)
{
    auto &device = DX11Backend::RendererDevice();
    if (!device.IsRenderingToBackBuffer() || !device.IsRenderThread() || FAILED(device.DeviceStatus()) ||
        !triangles || (billboardQuads && triangles % 2))
        return false;

    const auto &pipeline = device.StateCache().RequestedPipeline();
    if (!pipeline.blend.enabled || pipeline.depthStencil.stencilTest)
        return false;

    const auto &world = device.World();
    const auto &indices = world.sortedIndices;
    if (startIndex >= indices.size() || triangles > (indices.size() - startIndex) / 3 || world.indexBase)
        return false;
    const auto *first = indices.data() + startIndex;
    for (unsigned i = 0; i < triangles * 3; ++i)
        if (first[i] >= world.sortedVertices.size())
            return false;

    DeferredGeometry geometry;
    return QueueMeshDraw(device, geometry, world.sortedVertices, first, triangles, true, nullptr, billboardQuads);
}

void Renderer::Flush_Deferred_Meshes()
{
    if (deferred.triangles.empty())
    {
        meshProjections.clear();
        return;
    }

    auto &device = DX11Backend::RendererDevice();
    if (!device.IsRenderThread() || FAILED(device.DeviceStatus()))
    {
        DX11Backend::DiscardDeferredMeshes();
        return;
    }
    auto &world = device.World();
    // Upload the retained vertices together. They must survive dynamic buffer DISCARDs
    // caused by any immediate draws submitted before this flush.
    const auto count = static_cast<unsigned>(deferred.vertices.size());
    const auto bytes = deferred.vertices.size() * sizeof(VertexFormatXYZNDUV2);
    RenderBuffers::VertexLayout layout;
    if (!DX8VertexLayout::TryDecode(DX8_FVF_XYZNDUV2, sizeof(VertexFormatXYZNDUV2), layout))
    {
        DX11Backend::DiscardDeferredMeshes();
        return;
    }
    auto &stream = world.deferredVertices;
    if (!stream || !stream->Get() || stream->Capacity() < count)
    {
        auto replacement = std::make_unique<DX11Buffers::StreamingBuffer>();
        const HRESULT result = replacement->CreateVertexArena(*device.NativeDevice(), count, layout);
        if (!DX11Backend::ReportRendererResult(result, "allocate deferred DX11 vertices"))
        {
            std::fprintf(stderr, "DX11 deferred vertex allocation rejected %u vertices (%zu bytes)\n", count, bytes);
            DX11Backend::DiscardDeferredMeshes();
            return;
        }
        stream = std::move(replacement);
        if (count > RenderBuffers::MaxElements && std::getenv("RTS_DX11_TRACE_DEFERRED_VERTICES"))
            std::fprintf(stderr, "DX11 deferred vertex allocation accepted %u vertices (%zu bytes)\n", count, bytes);
    }
    if (!DX11Backend::ReportRendererResult(stream->Restart(*device.ImmediateContext(), count,
        deferred.vertices.data(), bytes), "stream deferred DX11 vertices"))
    {
        DX11Backend::DiscardDeferredMeshes();
        return;
    }

    std::stable_sort(deferred.triangles.begin(), deferred.triangles.end(),
                     [](const DeferredTriangle &a, const DeferredTriangle &b) { return a.depth < b.depth; });

    const MeshDrawState previous(device);
    MeshShadowBindings shadowBindings(device);
    const auto oldVertices = world.vertices;
    const auto oldIndices = world.indices;
    const auto oldLayout = world.layout;
    const auto oldVertexCount = world.vertexCount;
    const auto oldIndexCount = world.indexCount;
    const auto oldVertexOffset = world.vertexOffset;
    const auto oldIndexOffset = world.indexOffset;
    const auto oldIndexBase = world.indexBase;
    world.vertices = stream->Get();
    world.layout = layout;
    world.vertexCount = count;

    std::vector<unsigned short> indices;
    indices.reserve(std::min<size_t>(MaxBatchTriangles, deferred.triangles.size()) * 3);
    // Share one upload across consecutive draw runs while keeping each index
    // local to its original vertex base. Each chunk fits the 16-bit buffer contract.
    for (size_t chunkFirst = 0; chunkFirst < deferred.triangles.size();)
    {
        const size_t chunkLast = chunkFirst + std::min<size_t>(MaxBatchTriangles, deferred.triangles.size() - chunkFirst);
        indices.clear();
        for (size_t i = chunkFirst; i < chunkLast; ++i)
        {
            const auto &triangle = deferred.triangles[i].indices;
            indices.insert(indices.end(), triangle.begin(), triangle.end());
        }

        DynamicIBAccessClass chunkAccess(static_cast<unsigned short>(indices.size()));
        const bool chunkUploaded = Upload_Dynamic_Indices(chunkAccess, indices.data());
        if (chunkUploaded)
            Set_Index_Buffer(chunkAccess, 0);

        for (size_t first = chunkFirst; first < chunkLast;)
        {
            const auto batchIndex = deferred.triangles[first].batch;
            const auto &batch = deferred.batches[batchIndex];
            size_t next = first + 1;
            while (next < chunkLast && deferred.triangles[next].batch == batchIndex)
                ++next;

            const auto triangles = static_cast<unsigned short>(next - first);
            auto firstIndex = static_cast<unsigned short>((first - chunkFirst) * 3);
            // Recover from a failed large upload with the existing per-run upload path.
            if (!chunkUploaded)
            {
                DynamicIBAccessClass runAccess(static_cast<unsigned short>(triangles * 3));
                if (!Upload_Dynamic_Indices(runAccess, indices.data() + firstIndex))
                {
                    first = next;
                    continue;
                }
                Set_Index_Buffer(runAccess, 0);
                firstIndex = 0;
            }

            batch.state.Apply(device);
            shadowBindings.Apply(batch.shadowReceiver);
            world.vertexOffset = batch.firstVertex;
            Draw_Triangles(firstIndex, triangles, 0, static_cast<unsigned short>(batch.vertexCount));
            first = next;
        }
        chunkFirst = chunkLast;
    }

    shadowBindings.Apply(nullptr);
    previous.Apply(device);
    world.vertices = oldVertices;
    world.indices = oldIndices;
    world.layout = oldLayout;
    world.vertexCount = oldVertexCount;
    world.indexCount = oldIndexCount;
    world.vertexOffset = oldVertexOffset;
    world.indexOffset = oldIndexOffset;
    world.indexBase = oldIndexBase;
    DX11Backend::DiscardDeferredMeshes();
}

bool Renderer::Try_Draw_Mesh(MeshClass &mesh, RenderInfoClass &renderInfo)
{
    const auto flags = renderInfo.Current_Override_Flags();
    auto *projector = renderInfo.Texture_Projector;
    const bool alphaMask = DX11Backend::RendererDevice().World().alphaMask.Get() != nullptr;
    const bool additionalOnly = !alphaMask && (flags & RenderInfoClass::RINFO_OVERRIDE_ADDITIONAL_PASSES_ONLY);
    const bool receiveShadow = projector && additionalOnly;
    const int additionalPasses = alphaMask ? 0 : renderInfo.Additional_Pass_Count();
    if (additionalOnly && !receiveShadow && !additionalPasses)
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
    const bool sorted = !alphaMask && !castShadow && !receiveShadow && model.Get_Sort_Level() != SORT_LEVEL_NONE &&
        !renderInfo.shroud_projection && !additionalPasses;
    // TheSuperHackers @bugfix Use the W3D scene opacity for placement previews
    // and fades. Static-sort meshes carry the opacity saved at submission.
    const float opacity = alphaMask || castShadow || receiveShadow ? 1.0f :
        std::clamp(sorted ? mesh.Get_Alpha_Override() : renderInfo.alphaOverride, 0.0f, 1.0f);
    if (opacity == 0.0f)
        return true;
    auto &device = DX11Backend::RendererDevice();
    auto &world = device.World();
    auto &stages = world.stages;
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
        RegisterMeshProjection(mesh, *projector);
        projector->Peek_Mapper()->Apply(0);
        Set_Passthrough_Coordinates(1, 0);
    }

    const bool sortPolygons = !castShadow && !receiveShadow &&
        (model.Get_Flag(MeshGeometryClass::SORT) || (flags & RenderInfoClass::RINFO_OVERRIDE_FORCE_SORTING));
    std::vector<VertexFormatXYZNDUV2> vertices(vertexCount);
    std::vector<unsigned short> indices(std::min(MaxBatchTriangles, polygonCount) * 3);
    const bool shadowDraw = castShadow || receiveShadow;
    const int basePasses = shadowDraw || alphaMask ? std::min(1, model.Get_Pass_Count()) : additionalOnly ? 0 : model.Get_Pass_Count();
    const int passCount = basePasses + (shadowDraw ? 0 : additionalPasses);
    for (int drawPass = 0; drawPass < passCount; ++drawPass)
    {
        auto *extra = drawPass < basePasses ? nullptr : renderInfo.Peek_Additional_Pass(drawPass - basePasses);
        if (drawPass >= basePasses && (!extra || !extra->Peek_Material() ||
                (mesh.Is_Translucent() && !extra->Is_Enabled_On_Translucent_Meshes())))
            continue;
        const int pass = extra ? 0 : drawPass;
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
        DeferredGeometry deferredGeometry;
        DynamicVBAccessClass vertexAccess(static_cast<unsigned short>(vertexCount));
        if (!Upload_Dynamic_Vertices(vertexAccess, vertices.data(), sizeof(VertexFormatXYZNDUV2)))
            return true;
        Set_Vertex_Buffer(vertexAccess);

        for (unsigned first = 0; first < polygonCount;)
        {
            const unsigned count = std::min(polygonCount - first, MaxBatchTriangles);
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
                const auto batch = extra ? MaterialBatch{extra->Peek_Material(), extra->Peek_Texture(0),
                    extra->Peek_Texture(1), extra->Peek_Shader()} :
                    GetMaterialBatch(model, first + triangle, polygons[first + triangle].I, pass);
                unsigned end = extra ? count : triangle + 1;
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
                    auto shader = batch.shader;
                    if (extra)
                    {
                        auto &lights = world.constants.lights;
                        if (renderInfo.materialPassAlphaOverride != 1.0f)
                            lights.materialDiffuse[3] = renderInfo.materialPassAlphaOverride;
                        for (unsigned channel = 0; channel < 3; ++channel)
                            lights.materialEmissive[channel] *= renderInfo.materialPassEmissiveOverride;
                    }
                    else if (opacity < 1.0f && shader.Get_Color_Mask() == ShaderClass::COLOR_WRITE_ENABLE)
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
                    ApplyMeshCoordinates(batch.material, 0, 0, uvOverride);
                    ApplyMeshCoordinates(batch.material, 1, 1, uvOverride);
                    Set_Texture(0, batch.primary);
                    Set_Texture(1, batch.detail);
                }
                const auto &pipeline = device.StateCache().RequestedPipeline();
                const bool delayedPass = extra && additionalOnly;
                const bool alphaReceiver = !shadowDraw && !extra && pipeline.blend.enabled &&
                    pipeline.blend.source == BlendFactor::SrcAlpha &&
                    pipeline.blend.destination == BlendFactor::InvSrcAlpha;
                const bool depthSorted = !alphaMask && !extra && pipeline.blend.enabled && (sortPolygons || alphaReceiver);
                if ((!delayedPass && !depthSorted) || pipeline.depthStencil.stencilTest ||
                    !device.IsRenderingToBackBuffer() ||
                    !QueueMeshDraw(device, deferredGeometry, vertices, indices.data() + triangle * 3, end - triangle,
                                   depthSorted, alphaReceiver ? &mesh : nullptr))
                {
                    Draw_Triangles(static_cast<unsigned short>(triangle * 3), static_cast<unsigned short>(end - triangle),
                                   0, static_cast<unsigned short>(vertexCount));
                }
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
