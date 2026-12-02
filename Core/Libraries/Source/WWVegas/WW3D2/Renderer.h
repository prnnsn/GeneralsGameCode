/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// TheSuperHackers @refactor bobtista 08/10/2026 Static rendering interface so WW3D2
// rendering can be re-targeted to other backends. The build links exactly one
// backend, and that backend defines the methods below. The DX8 backend is the
// reference implementation.

#pragma once

#include "WW3D2/RenderTexture.h"

// Forward declarations keep this header includable without pulling in the full
// WW3D2 header graph. All W3D classes below are passed by pointer or reference.

class CameraClass;
class LightClass;
class LightEnvironmentClass;
class Matrix3D;
class Matrix4x4;
class RenderDeviceDescClass;
class Vector2;
class Vector3;
class ShaderClass;
class TextureBaseClass;
namespace RenderTextures { struct SpatialTextureData; }
class TextureClass;
class ZTextureClass;
class SurfaceClass;
class VertexMaterialClass;
class VertexBufferClass;
class IndexBufferClass;
class MeshClass;
class RenderInfoClass;
class DynamicVBAccessClass;
class DynamicIBAccessClass;
class RefCountClass;
namespace RenderBuffers { struct BufferDesc; }
namespace RenderReadback { struct Image; }

// A backend texture reference. Mapping borrows it, while creation returns one
// reference that the caller must publish or release.
struct RenderTexture2DHandle
{
    void * value = nullptr;
    RenderTextures::TextureBackend backend = RenderTextures::TextureBackend::DX8;

    explicit operator bool() const { return value != nullptr; }
    void *Borrow(RenderTextures::TextureBackend requested) const { return backend == requested ? value : nullptr; }
};

struct RenderViewport
{
    unsigned int x;
    unsigned int y;
    unsigned int width;
    unsigned int height;
    float min_z;
    float max_z;
};

struct Render2DTriangles
{
    const Vector2 *positions;
    const Vector2 *uv;
    const unsigned long *colors;
    const unsigned short *indices;
    unsigned vertex_count;
    unsigned index_count;
    float z;
};

struct RenderViewportEffect
{
    enum class Mode { Copy = 1, Monochrome, FrameMask, CircleMask };
    Mode mode = Mode::Copy;
    TextureClass *mask = nullptr;
    // Monochrome uses RGB tint and fade. CircleMask uses UV scale and offset.
    float parameters[4] = {};
};

enum RenderTransform
{
    RenderTransform_World,
    RenderTransform_View,
    RenderTransform_Projection
};

// The interface holds only the methods that callers route through. The rest of
// the DX8Wrapper API is called directly.

class Renderer
{
public:
    // Initialized in WW3D::Init and shut down in WW3D::Shutdown.
    static bool Init(void * window, bool lite);
    static void Shutdown();
    static bool Requires_Screen_UV_Bias();
    static bool Supports_Legacy_Shader_Programs();

    static bool Set_Render_Device(const char * name, int width, int height, int bits,
                                  int windowed, bool resize_window);
    static bool Set_Render_Device(int device, int width, int height, int bits, int windowed,
                                  bool resize_window, bool reset_device, bool restore_assets);
    static bool Set_Any_Render_Device();
    static bool Set_Next_Render_Device();
    static bool Toggle_Windowed();
    static bool Set_Device_Resolution(int width, int height, int bits, int windowed, bool resize_window);

    static int Get_Render_Device_Count();
    static int Get_Render_Device();
    static const RenderDeviceDescClass & Get_Render_Device_Desc(int device_index);
    static const char * Get_Render_Device_Name(int device_index);
    static void Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed);
    static void Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed);
    static int Get_Device_Resolution_Width();
    static int Get_Device_Resolution_Height();
    static bool Is_Windowed();
    static void Set_Texture_Bitdepth(int bitdepth);
    static int Get_Texture_Bitdepth();
    // Zero disables multisampling. The getter reports the mode selected by the backend.
    static void Set_MSAA_Samples(unsigned samples);
    static unsigned Get_MSAA_Samples();
    struct TextureLimits
    {
        unsigned width;
        unsigned height;
        unsigned volume_extent;
        unsigned aspect_ratio;
    };
    static TextureLimits Get_Texture_Limits();
    static unsigned Get_Max_Square_Texture_Size();
    static bool Supports_Texture_2D_Format(WW3DFormat format);
    static bool Supports_Block_Compression();
    static int Get_Swap_Interval();
    static void Set_Swap_Interval(int interval);
    static bool Has_Stencil();
    static WW3DFormat Get_Back_Buffer_Format();

    static bool Registry_Save_Render_Device(const char * sub_key);
    static bool Registry_Save_Render_Device(const char * sub_key, int device, int width, int height,
                                            int depth, bool windowed, int texture_depth);
    static bool Registry_Load_Render_Device(const char * sub_key, bool resize_window);
    static bool Registry_Load_Render_Device(const char * sub_key, char * device, int device_len,
                                            int & width, int & height, int & depth, int & windowed,
                                            int & texture_depth);

    // A readiness query leaves device state untouched. Prepare_Frame may
    // attempt recovery and tell the caller to skip the current frame.
    static bool Is_Device_Ready();
    static bool Prepare_Frame();
    static bool Is_Render_Thread();

    static void Set_Gamma(float gamma, float bright, float contrast, bool calibrate = true, bool uselimit = true);

    static void Begin_Scene();
    static void End_Scene(bool flip_frame = true);
    static void Flip_To_Primary();
    static void Clear(bool clear_color, bool clear_z_stencil,
                      const Vector3 & color,
                      float dest_alpha = 0.0f, float z = 1.0f, unsigned int stencil = 0);
    static void Set_Viewport(const RenderViewport & viewport);
    static void Invalidate_Cached_Render_States();

    // The camera is borrowed for the mesh submissions in the current pass.
    static void Set_Mesh_Camera(CameraClass & camera);
    static void Flush_Meshes();
    static void Flush_Deferred_Meshes();
    static bool Try_Queue_Sorted_Triangles(unsigned startIndex, unsigned triangles, bool billboardQuads);
    static bool Try_Draw_Mesh(MeshClass &mesh, RenderInfoClass &renderInfo);
    static void Clear_Pending_Mesh_Deletes();
    static void Invalidate_Mesh_Cache();

    // Existing W3D material and indexed triangle submission semantics.
    // Buffer allocation/binding and texture sampler policy remain separate.
    static void Set_Shader(const ShaderClass & shader);
    static void Set_Texture(unsigned stage, TextureBaseClass * texture);
    // Positions are already in W3D's normalized 2D coordinates. The renderer
    // supplies the device-specific state for the whole 2D draw.
    static void Draw_2D_Triangles(const Render2DTriangles & batch, const RenderViewport & viewport,
                                  const ShaderClass & shader, TextureClass * texture, bool grayscale);
    static bool Draw_Viewport_Effect(const Render2DTriangles &batch, const RenderViewport &viewport,
                                     const ShaderClass &shader, TextureClass &source, const RenderViewportEffect &effect);

    // An ordinary sampled texture for the loader. Zero mip levels requests the
    // full chain, preserving the W3D loader's convention.
    static RenderTexture2DHandle Create_Load_Texture_2D(unsigned width, unsigned height,
                                                        WW3DFormat format, unsigned mip_levels);
    static void Release_Texture_2D(RenderTexture2DHandle & texture);
    // On success the target retains its reference and this consumes the loader's reference.
    // Failure leaves both the target and the pending resource unchanged.
    static bool Apply_Load_Texture_2D(TextureBaseClass & target, RenderTexture2DHandle & texture,
                                      bool initialize);
    static void Apply_Missing_Texture_2D(TextureBaseClass & target);
    static bool Is_Missing_Texture_2D(const TextureBaseClass &target);
    static bool Apply_Spatial_Texture(TextureBaseClass &target, const RenderTextures::SpatialTextureData &data);

    // Map all levels or release any partial mapping and return zero.
    // Both arrays must have capacity entries. Call Unmap on the render thread
    // with the successful count before releasing or publishing the resource.
    static unsigned Map_Texture_2D_Mips(RenderTexture2DHandle texture, unsigned char ** data,
                                        unsigned * pitch, unsigned capacity);
    static bool Unmap_Texture_2D_Mips(RenderTexture2DHandle texture, unsigned char ** data,
                                      unsigned * pitch, unsigned mip_count);

    // The caller owns one reference. An unknown format uses the display format.
    static TextureClass * Create_Render_Target_Texture(int width, int height,
                                                       WW3DFormat format = WW3D_FORMAT_UNKNOWN);
    static void Allocate_Procedural_Texture_2D(TextureClass &texture, bool renderTarget);
    static void Allocate_Texture_2D_From_Surface(TextureClass &texture, SurfaceClass &surface);
    // The color target is required. Null depth uses compatible backend-owned depth.
    // A rejected request leaves the previous target bound.
    static bool Is_Render_To_Texture();
    static bool Set_Render_Target_Texture(TextureClass *color, ZTextureClass *depth = nullptr);
    static void Restore_Default_Render_Target();

    // The caller owns one SurfaceClass reference. Use the usual Release_Ref.
    static SurfaceClass * Get_Texture_2D_Mip_Surface(const TextureClass & texture, unsigned mip);
    // One reference to the current back buffer. Release it before a device reset.
    static SurfaceClass * Get_Back_Buffer_Surface();
    static bool Copy_Current_Color_To_Texture(TextureClass *& texture);
    // While active, world draws write a camera-projected texture's alpha and depth.
    static void Set_Projected_Alpha_Mask(TextureClass *texture, const Matrix4x4 *projection);
    static bool Is_Projected_Alpha_Mask_Active();
    static void Allocate_Offscreen_Surface(SurfaceClass &surface, unsigned width, unsigned height, WW3DFormat format);
    // Copy a whole surface to the origin of a compatible destination.
    static void Copy_Surface(SurfaceClass & source, SurfaceClass & destination);
    // Copies the current back buffer to CPU memory on the render thread.
    // The caller's image is retained on failure.
    static bool Read_Back_Buffer(RenderReadback::Image & image);
    static bool Read_Texture_2D(const TextureClass &texture, RenderReadback::Image &image);
    // On failure the output arguments keep their previous values.
    static bool Try_Describe_Texture_2D_Mip(const TextureClass & texture, unsigned mip,
                                            unsigned & width, unsigned & height, WW3DFormat & format);

    // Owns a checked write mapping of a single uncompressed mip.
    class TextureMipWrite
    {
    public:
        TextureMipWrite() = default;
        ~TextureMipWrite();

        TextureMipWrite(const TextureMipWrite &) = delete;
        TextureMipWrite & operator=(const TextureMipWrite &) = delete;

        bool Try_Begin(const TextureClass & texture, unsigned mip = 0);
        const RenderTextures::SurfaceWriteView & View() const { return view; }
        bool Finish();

    private:
        void * native_surface = nullptr;
        RenderTextures::SurfaceWriteView view;
    };

    // Zero the active bytes of an uncompressed mip while preserving row padding.
    static bool Clear_Texture_2D_Mip(const TextureClass & texture, unsigned mip = 0);

    // Set addressing and border colour for one sampler. Colour is packed ARGB.
    enum class TextureAddress { Wrap, Mirror, Clamp, Border, MirrorOnce };
    static void Set_Texture_Address_U(unsigned stage, TextureAddress address);
    static void Set_Texture_Address_V(unsigned stage, TextureAddress address);
    static void Set_Texture_Address_W(unsigned stage, TextureAddress address);
    static void Set_Texture_Border_Color(unsigned stage, unsigned argb);
    enum class TextureFilter { None, Point, Linear, Anisotropic };
    static constexpr unsigned TextureStageCount = 8;
    struct TextureSampler
    {
        TextureAddress u = TextureAddress::Wrap;
        TextureAddress v = TextureAddress::Wrap;
        TextureAddress w = TextureAddress::Clamp;
        TextureFilter min = TextureFilter::Point;
        TextureFilter mag = TextureFilter::Point;
        TextureFilter mip = TextureFilter::None;
        unsigned maxAnisotropy = 1;
        unsigned borderArgb = 0;
    };
    struct TextureFilterCaps
    {
        bool minLinear, magLinear, mipLinear, minAnisotropic, magAnisotropic;
    };
    static TextureFilterCaps Get_Texture_Filter_Caps();
    static void Set_Texture_Min_Filter(unsigned stage, TextureFilter filter);
    static void Set_Texture_Mag_Filter(unsigned stage, TextureFilter filter);
    static void Set_Texture_Mip_Filter(unsigned stage, TextureFilter filter);
    static void Set_Texture_Max_Anisotropy(unsigned stage, unsigned level);
    // Cached requests preserve the wrapper cache. Immediate requests preserve
    // legacy raw-device calls (caller is responsible for cache invalidation).
    enum class StateWrite { Cached, Immediate };
    enum class Compare { Never, Less, Equal, LessEqual, Greater, NotEqual, GreaterEqual, Always };
    enum class BlendFactor { Zero, One, SrcColor, InvSrcColor, SrcAlpha, InvSrcAlpha, DestAlpha, InvDestAlpha, DestColor, InvDestColor, SrcAlphaSat };
    enum class BlendOperation { Add, ReverseSubtract };
    enum class Cull { None, Clockwise, CounterClockwise };
    enum class FillMode { Solid, Wireframe, Point };
    enum class StencilOp { Keep, Zero, Replace, IncrementSaturate, DecrementSaturate, Invert, IncrementWrap, DecrementWrap };
    static void Set_Depth_Compare(Compare value, StateWrite mode = StateWrite::Cached);
    static void Set_Depth_Write(bool value, StateWrite mode = StateWrite::Cached);
    static void Set_Depth_Test(bool value, StateWrite mode = StateWrite::Cached);
    static void Set_Source_Blend(BlendFactor value, StateWrite mode = StateWrite::Cached);
    static void Set_Destination_Blend(BlendFactor value, StateWrite mode = StateWrite::Cached);
    static void Set_Blend_Enable(bool value, StateWrite mode = StateWrite::Cached);
    static void Set_Blend_Operation(BlendOperation value, StateWrite mode = StateWrite::Cached);
    // Bits 0 through 3 control writes to R, G, B and A respectively.
    static constexpr unsigned ColorWriteRGB = 0x07;
    static constexpr unsigned ColorWriteAlpha = 0x08;
    static bool Supports_Color_Write_Mask();
    static unsigned Get_Color_Write_Mask(unsigned fallback);
    static void Set_Color_Write_Mask(unsigned value);
    static void Set_Alpha_Test(bool value, StateWrite mode = StateWrite::Cached);
    static void Set_Alpha_Reference(unsigned value, StateWrite mode = StateWrite::Cached);
    static void Set_Alpha_Compare(Compare value, StateWrite mode = StateWrite::Cached);
    static void Set_Normalize_Normals(bool value);
    // Select the tree vertex path until called with a null array. Sway types start at one.
    static void Set_Tree_Sway(const Vector3 * offsets, unsigned count);
    static void Set_Cull(Cull value, StateWrite mode = StateWrite::Cached);
    static void Set_Fill_Mode(FillMode value);
    static void Set_Lighting(bool value);
    static void Set_Stencil_Enable(bool value, StateWrite mode = StateWrite::Cached);
    static void Set_Stencil_Compare(Compare value, StateWrite mode = StateWrite::Cached);
    static void Set_Stencil_Reference(unsigned value, StateWrite mode = StateWrite::Cached);
    static void Set_Stencil_Read_Mask(unsigned value, StateWrite mode = StateWrite::Cached);
    static void Set_Stencil_Write_Mask(unsigned value, StateWrite mode = StateWrite::Cached);
    static void Set_Stencil_Fail(StencilOp value, StateWrite mode = StateWrite::Cached);
    static void Set_Stencil_Depth_Fail(StencilOp value, StateWrite mode = StateWrite::Cached);
    static void Set_Stencil_Pass(StencilOp value, StateWrite mode = StateWrite::Cached);

    enum class TextureOperation { SelectArg1, Disable, Modulate, Add, BumpEnvMap, BumpEnvMapLuminance, Modulate2X, SelectArg2, AddSmooth, Subtract, BlendTextureAlpha, BlendCurrentAlpha, AddSigned, AddSigned2X, ModulateAlphaAddColor };
    enum class TextureArgument { Diffuse, Texture, Current, Factor };
    // Untracked stage writes preserve the legacy DX8CALL instrumentation and
    // bypass the two-stage wrapper cache, unlike ordinary cached requests.
    enum class TextureStageWrite { Cached, Untracked };
    static void Set_Color_Operation(unsigned stage, TextureOperation value, TextureStageWrite mode = TextureStageWrite::Cached);
    static void Set_Alpha_Operation(unsigned stage, TextureOperation value, TextureStageWrite mode = TextureStageWrite::Cached);
    static void Set_Color_Argument1(unsigned stage, TextureArgument value, TextureStageWrite mode = TextureStageWrite::Cached);
    static void Set_Color_Argument2(unsigned stage, TextureArgument value, TextureStageWrite mode = TextureStageWrite::Cached);
    static void Set_Alpha_Argument1(unsigned stage, TextureArgument value, TextureStageWrite mode = TextureStageWrite::Cached);
    static void Set_Alpha_Argument2(unsigned stage, TextureArgument value, TextureStageWrite mode = TextureStageWrite::Cached);
    static void Set_Affine_Texture_Coordinates(unsigned stage, unsigned coordinate_index, const Matrix4x4 & transform);
    static void Set_Camera_Space_Texture_Coordinates(unsigned stage);
    static void Set_Projected_Texture_Coordinates(unsigned stage, const Matrix4x4 & transform);
    static void Set_Screen_Texture_Coordinates(unsigned stage);
    enum class EnvironmentCoordinates { CameraNormal, CameraReflection };
    static void Set_Bump_Environment_Matrix(unsigned stage, float cosine, float sine);
    // Native water program: stages 2 and 3 supply highlights and moving noise.
    static void Set_Water_Highlights(bool enabled, bool river, float noiseScale, float noiseOffset);
    static void Set_Environment_Texture_Coordinates(unsigned stage, EnvironmentCoordinates source,
                                                    const Matrix4x4 & transform);
    static void Set_Passthrough_Coordinates(unsigned stage, unsigned coordinate_index);
    static void Set_Untracked_Passthrough_Coordinates(unsigned stage, unsigned coordinate_index);
    static void Clear_Untracked_Texture(unsigned stage);

    static void Set_Material(const VertexMaterialClass * material);
    static void Apply_Render_State_Changes();
    // Scoped terrain bias uses legacy strength units, not a raw API constant.
    // Only acquire when supported and no previous bias is active.
    static bool Supports_Depth_Bias();
    static void Set_Depth_Bias(unsigned strength);
    static bool Try_Begin_Terrain_Depth_Bias(unsigned strength);
    static void End_Terrain_Depth_Bias();
    static void Draw_Triangles(unsigned short start_index, unsigned short polygon_count,
                               unsigned short min_vertex_index, unsigned short vertex_count);

    // Route preserves the legacy deferred CPU sorting vs immediate draw choice.
    enum class DrawRoute { Gpu, CpuSorting, DynamicGpu, DynamicCpuSorting };
    static void Draw_Triangles(DrawRoute route, unsigned short start_index, unsigned short polygon_count,
                               unsigned short min_vertex_index, unsigned short vertex_count);
    static void Draw_Strip(unsigned short start_index, unsigned short polygon_count,
                           unsigned short min_vertex_index, unsigned short vertex_count);

    // Bind existing W3D buffer resources/access ranges; allocation and locking
    // remain in the resource layer. Preserve DX8 index offsets and stream defaults.
    static void Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream = 0);
    static void Set_Vertex_Buffer(const DynamicVBAccessClass & vba);
    static void Set_Index_Buffer(const IndexBufferClass * ib, unsigned short index_base_offset);
    static void Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned short index_base_offset);
    static void Set_Index_Buffer_Index_Offset(unsigned offset);

    // The returned W3D object owns one reference. Use the usual Release_Ref.
    static VertexBufferClass * Create_Rewritable_Vertex_Buffer(const RenderBuffers::BufferDesc & desc);
    static IndexBufferClass * Create_Rewritable_Index_Buffer(const RenderBuffers::BufferDesc & desc);
    static bool Upload_Dynamic_Vertices(DynamicVBAccessClass & access, const void * source, unsigned stride);
    static bool Upload_Dynamic_Indices(DynamicIBAccessClass & access, const unsigned short * source);
    // Bind the validated span after both uploads have succeeded.
    static bool Bind_Dynamic_Triangle_List(const DynamicVBAccessClass & vertices,
                                           const DynamicIBAccessClass & indices);

    class BufferWrite
    {
    public:
        BufferWrite(VertexBufferClass * buffer, unsigned first, unsigned count);
        BufferWrite(IndexBufferClass * buffer, unsigned first, unsigned count);
        ~BufferWrite();

        BufferWrite(const BufferWrite &) = delete;
        BufferWrite & operator=(const BufferWrite &) = delete;

        void * Data() const { return data; }
        // Call Finish before publishing the data. The destructor cleans up an unfinished map.
        bool Finish();

    private:
        RefCountClass * owner = nullptr;
        void * data = nullptr;
        bool (*finish)(RefCountClass *) = nullptr;
    };

    static void Set_Transform(RenderTransform transform, const Matrix4x4 & m);
    static void Set_Transform(RenderTransform transform, const Matrix3D & m);
    static void Get_Transform(RenderTransform transform, Matrix4x4 & m);
    static void Set_World_Identity();
    static void Set_View_Identity();
    static void Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float znear, float zfar);

    static void Set_Ambient(const Vector3 & color);
    static void Set_Light_Environment(LightEnvironmentClass * light_env);
    static void Set_Light(unsigned index, const LightClass & light);
    static void Clear_Light(unsigned index);
    static void Set_Fog(bool enable, const Vector3 & color, float start, float end);

private:
    static void Submit_2D_Triangles(const Render2DTriangles &batch, const ShaderClass &shader, bool grayscale);
};
