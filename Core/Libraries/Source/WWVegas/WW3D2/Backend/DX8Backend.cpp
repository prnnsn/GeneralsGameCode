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

// TheSuperHackers @refactor bobtista 08/10/2026 DX8 definition of the Renderer
// methods. Init and Shutdown own the DX8Wrapper lifecycle. The rendering methods
// are one-line trampolines to the existing DX8Wrapper static API.

#include "WW3D2/Renderer.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <memory>

#include "WW3D2/Backend/DX8ManagedBufferWrite.h"
#include "WW3D2/Backend/DX8StreamingBufferWrite.h"
#include "WW3D2/Backend/DX8TextureMipWrite.h"
#include "WW3D2/Backend/DX8VertexLayout.h"
#include "WW3D2/RenderTexture.h"
#include "WW3D2/RenderReadback.h"
#include "WW3D2/dx8renderer.h"
#include "WW3D2/dx8texman.h"
#include "WW3D2/dx8wrapper.h"
#include "WW3D2/formconv.h"
#include "WW3D2/missingtexture.h"
#include "WW3D2/surfaceclass.h"
#include "WW3D2/texture.h"
#include "WW3D2/vertmaterial.h"
#include "WWMath/matrix4.h"
#include "WWMath/vector2.h"
#include "WWMath/vector3.h"
#include "WWLib/ref_ptr.h"
#include "WWLib/thread.h"
#include "WW3D2/lightenvironment.h"
#include "WWDebug/wwdebug.h"

static D3DTRANSFORMSTATETYPE To_D3D_Transform(RenderTransform transform)
{
    switch (transform)
    {
    case RenderTransform_World:
        return D3DTS_WORLD;
    case RenderTransform_View:
        return D3DTS_VIEW;
    case RenderTransform_Projection:
        return D3DTS_PROJECTION;
    }
    WWASSERT(0);
    return D3DTS_WORLD;
}

static bool Initialized = false;
static bool Lite = false;

bool Renderer::Init(void * window, bool lite)
{
    WWASSERT(!Initialized);
    if (Initialized)
    {
        return true;
    }

    Init_D3D_To_WW3_Conversion();
    WWDEBUG_SAY(("Init DX8Wrapper"));
    if (!DX8Wrapper::Init(window, lite))
    {
        return false;
    }

    Initialized = true;
    Lite = lite;
    return true;
}

void Renderer::Shutdown()
{
    DX8TextureManagerClass::Shutdown();
    if (Initialized && !Lite)
    {
        DX8Wrapper::Shutdown();
    }
    Initialized = false;
}

bool Renderer::Requires_Screen_UV_Bias()
{
    return true;
}

bool Renderer::Supports_Legacy_Shader_Programs()
{
    return true;
}

bool Renderer::Set_Render_Device(const char * name, int width, int height, int bits,
                                 int windowed, bool resize_window)
{
    return DX8Wrapper::Set_Render_Device(name, width, height, bits, windowed, resize_window);
}

bool Renderer::Set_Render_Device(int device, int width, int height, int bits, int windowed,
                                 bool resize_window, bool reset_device, bool restore_assets)
{
    return DX8Wrapper::Set_Render_Device(device, width, height, bits, windowed,
                                         resize_window, reset_device, restore_assets);
}

bool Renderer::Set_Any_Render_Device()
{
    return DX8Wrapper::Set_Any_Render_Device();
}

bool Renderer::Set_Next_Render_Device()
{
    return DX8Wrapper::Set_Next_Render_Device();
}

bool Renderer::Toggle_Windowed()
{
    return DX8Wrapper::Toggle_Windowed();
}

bool Renderer::Set_Device_Resolution(int width, int height, int bits, int windowed, bool resize_window)
{
    return DX8Wrapper::Set_Device_Resolution(width, height, bits, windowed, resize_window);
}

int Renderer::Get_Render_Device_Count()
{
    return DX8Wrapper::Get_Render_Device_Count();
}

int Renderer::Get_Render_Device()
{
    return DX8Wrapper::Get_Render_Device();
}

const RenderDeviceDescClass & Renderer::Get_Render_Device_Desc(int device_index)
{
    return DX8Wrapper::Get_Render_Device_Desc(device_index);
}

const char * Renderer::Get_Render_Device_Name(int device_index)
{
    return DX8Wrapper::Get_Render_Device_Name(device_index);
}

void Renderer::Get_Device_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    DX8Wrapper::Get_Device_Resolution(width, height, bits, windowed);
}

void Renderer::Get_Render_Target_Resolution(int & width, int & height, int & bits, bool & windowed)
{
    DX8Wrapper::Get_Render_Target_Resolution(width, height, bits, windowed);
}

int Renderer::Get_Device_Resolution_Width()
{
    return DX8Wrapper::Get_Device_Resolution_Width();
}

int Renderer::Get_Device_Resolution_Height()
{
    return DX8Wrapper::Get_Device_Resolution_Height();
}

bool Renderer::Is_Windowed()
{
    return DX8Wrapper::Is_Windowed();
}

void Renderer::Set_Texture_Bitdepth(int bitdepth)
{
    DX8Wrapper::Set_Texture_Bitdepth(bitdepth);
}

int Renderer::Get_Texture_Bitdepth()
{
    return DX8Wrapper::Get_Texture_Bitdepth();
}

void Renderer::Set_MSAA_Samples(unsigned samples)
{
    D3DMULTISAMPLE_TYPE mode;
    switch (samples)
    {
        case 2: mode = D3DMULTISAMPLE_2_SAMPLES; break;
        case 4: mode = D3DMULTISAMPLE_4_SAMPLES; break;
        case 8: mode = D3DMULTISAMPLE_8_SAMPLES; break;
        default: mode = D3DMULTISAMPLE_NONE; break;
    }
    DX8Wrapper::Set_MSAA_Mode(mode);
}

unsigned Renderer::Get_MSAA_Samples()
{
    switch (DX8Wrapper::Get_MSAA_Mode())
    {
        case D3DMULTISAMPLE_2_SAMPLES: return 2;
        case D3DMULTISAMPLE_4_SAMPLES: return 4;
        case D3DMULTISAMPLE_8_SAMPLES: return 8;
        default: return 0;
    }
}

int Renderer::Get_Swap_Interval()
{
    return DX8Wrapper::Get_Swap_Interval();
}

void Renderer::Set_Swap_Interval(int interval)
{
    DX8Wrapper::Set_Swap_Interval(interval);
}

bool Renderer::Has_Stencil()
{
    return DX8Wrapper::Has_Stencil();
}

WW3DFormat Renderer::Get_Back_Buffer_Format()
{
    return DX8Wrapper::getBackBufferFormat();
}

bool Renderer::Registry_Save_Render_Device(const char * sub_key)
{
    return DX8Wrapper::Registry_Save_Render_Device(sub_key);
}

bool Renderer::Registry_Save_Render_Device(const char * sub_key, int device, int width, int height,
                                           int depth, bool windowed, int texture_depth)
{
    return DX8Wrapper::Registry_Save_Render_Device(sub_key, device, width, height, depth, windowed, texture_depth);
}

bool Renderer::Registry_Load_Render_Device(const char * sub_key, bool resize_window)
{
    return DX8Wrapper::Registry_Load_Render_Device(sub_key, resize_window);
}

bool Renderer::Registry_Load_Render_Device(const char * sub_key, char * device, int device_len,
                                           int & width, int & height, int & depth, int & windowed,
                                           int & texture_depth)
{
    return DX8Wrapper::Registry_Load_Render_Device(sub_key, device, device_len, width, height, depth,
                                                  windowed, texture_depth);
}

bool Renderer::Is_Device_Ready()
{
    auto * device = DX8Wrapper::_Get_D3D_Device8();
    return device && device->TestCooperativeLevel() == D3D_OK;
}

bool Renderer::Is_Render_Thread()
{
    return ThreadClass::_Get_Current_Thread_ID() == DX8Wrapper::_Get_Main_Thread_ID();
}

bool Renderer::Prepare_Frame()
{
    auto * device = DX8Wrapper::_Get_D3D_Device8();
    // Preserve WW3D::Begin_Render's behavior when no native device is present.
    if (!device)
        return true;

    const HRESULT result = device->TestCooperativeLevel();
    if (result == D3DERR_DEVICENOTRESET)
    {
        WWDEBUG_SAY(("WW3D::Begin_Render is resetting the device."));
        DX8Wrapper::Reset_Device();
    }
    return result == D3D_OK;
}

void Renderer::Set_Gamma(float gamma, float bright, float contrast, bool calibrate, bool uselimit)
{
    DX8Wrapper::Set_Gamma(gamma, bright, contrast, calibrate, uselimit);
}

void Renderer::Begin_Scene()
{
    DX8Wrapper::Begin_Scene();
}

void Renderer::End_Scene(bool flip_frame)
{
    DX8Wrapper::End_Scene(flip_frame);
}

void Renderer::Flip_To_Primary()
{
    DX8Wrapper::Flip_To_Primary();
}

void Renderer::Clear(bool clear_color, bool clear_z_stencil,
                     const Vector3 & color,
                     float dest_alpha, float z, unsigned int stencil)
{
    DX8Wrapper::Clear(clear_color, clear_z_stencil, color, dest_alpha, z, stencil);
}

void Renderer::Set_Viewport(const RenderViewport & viewport)
{
    D3DVIEWPORT8 vp;
    vp.X      = viewport.x;
    vp.Y      = viewport.y;
    vp.Width  = viewport.width;
    vp.Height = viewport.height;
    vp.MinZ   = viewport.min_z;
    vp.MaxZ   = viewport.max_z;
    DX8Wrapper::Set_Viewport(&vp);
}

void Renderer::Invalidate_Cached_Render_States()
{
    DX8Wrapper::Invalidate_Cached_Render_States();
}

void Renderer::Set_Mesh_Camera(CameraClass & camera)
{
    TheDX8MeshRenderer.Set_Camera(&camera);
}

void Renderer::Flush_Meshes()
{
    TheDX8MeshRenderer.Flush();
}

void Renderer::Flush_Deferred_Meshes() {}
bool Renderer::Try_Queue_Sorted_Triangles(unsigned, unsigned, bool) { return false; }

bool Renderer::Try_Draw_Mesh(MeshClass &, RenderInfoClass &)
{
    // DX8 queues the mesh in its FVF category after this call.
    return false;
}

void Renderer::Clear_Pending_Mesh_Deletes()
{
    TheDX8MeshRenderer.Clear_Pending_Delete_Lists();
}

void Renderer::Invalidate_Mesh_Cache()
{
    TheDX8MeshRenderer.Invalidate();
}

void Renderer::Set_Shader(const ShaderClass & shader)
{
    DX8Wrapper::Set_Shader(shader);
}

void Renderer::Set_Texture(unsigned stage, TextureBaseClass * texture)
{
    DX8Wrapper::Set_Texture(stage, texture);
}

static void Apply_2D_Grayscale_State()
{
    DX8Wrapper::Set_Shader(ShaderClass::_PresetOpaqueShader);
    DX8Wrapper::Apply_Render_State_Changes();
    if (DX8Wrapper::Get_Current_Caps()->Support_Dot3())
    {
        DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, 0x80A5CA8E);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG0, D3DTA_TFACTOR | D3DTA_ALPHAREPLICATE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG2, D3DTA_TFACTOR | D3DTA_ALPHAREPLICATE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLORARG1, D3DTA_CURRENT);
        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLOROP, D3DTOP_DOTPRODUCT3);
    }
    else
    {
        DX8Wrapper::Set_DX8_Render_State(D3DRS_TEXTUREFACTOR, 0x60606060);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        DX8Wrapper::Set_DX8_Texture_Stage_State(0, D3DTSS_COLOROP, D3DTOP_MODULATE);

        // TheSuperHackers @bugfix Stubbjax 08/01/2026 Fix possible greyscale rendering issues on hardware without DOT3 support.
        DX8Wrapper::Set_DX8_Texture_Stage_State(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    }
}

RenderTexture2DHandle Renderer::Create_Load_Texture_2D(unsigned width, unsigned height,
                                                       WW3DFormat format, unsigned mip_levels)
{
    WWASSERT(ThreadClass::_Get_Current_Thread_ID() == DX8Wrapper::_Get_Main_Thread_ID());
    return { DX8Wrapper::_Create_DX8_Texture(width, height, format,
                                            static_cast<MipCountType>(mip_levels), D3DPOOL_MANAGED) };
}

void Renderer::Release_Texture_2D(RenderTexture2DHandle & texture)
{
    WWASSERT(ThreadClass::_Get_Current_Thread_ID() == DX8Wrapper::_Get_Main_Thread_ID());
    if (auto * native = static_cast<IDirect3DTexture8 *>(texture.Borrow(RenderTextures::TextureBackend::DX8)))
    {
        native->Release();
        texture = {};
    }
}

bool Renderer::Apply_Load_Texture_2D(TextureBaseClass & target, RenderTexture2DHandle & texture,
                                     bool initialize)
{
    WWASSERT(ThreadClass::_Get_Current_Thread_ID() == DX8Wrapper::_Get_Main_Thread_ID());
    WWASSERT(texture && target.Get_Asset_Type() == TextureBaseClass::TEX_REGULAR);
    auto * native = static_cast<IDirect3DTexture8 *>(texture.Borrow(RenderTextures::TextureBackend::DX8));
    if (!native || target.Get_Asset_Type() != TextureBaseClass::TEX_REGULAR)
        return false;
    target.Apply_New_Surface(native, initialize);
    Release_Texture_2D(texture);
    return true;
}

bool Renderer::Apply_Spatial_Texture(TextureBaseClass &, const RenderTextures::SpatialTextureData &)
{
    return false;
}

bool Renderer::Is_Missing_Texture_2D(const TextureBaseClass &target)
{
    auto *missing = MissingTexture::_Get_Missing_Texture();
    const bool match = target.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX8) == missing;
    if (missing)
        missing->Release();
    return match;
}

void Renderer::Apply_Missing_Texture_2D(TextureBaseClass & target)
{
    auto *missing = MissingTexture::_Get_Missing_Texture();
    target.Apply_New_Surface(missing, true);
    missing->Release();
}

unsigned Renderer::Map_Texture_2D_Mips(RenderTexture2DHandle texture, unsigned char ** data,
                                       unsigned * pitch, unsigned capacity)
{
    WWASSERT(ThreadClass::_Get_Current_Thread_ID() == DX8Wrapper::_Get_Main_Thread_ID());
    auto * native = static_cast<IDirect3DTexture8 *>(texture.Borrow(RenderTextures::TextureBackend::DX8));
    return native ? DX8TextureMipWrite::Lock(*native, data, pitch, capacity) : 0;
}

bool Renderer::Unmap_Texture_2D_Mips(RenderTexture2DHandle texture, unsigned char ** data,
                                     unsigned * pitch, unsigned mip_count)
{
    WWASSERT(ThreadClass::_Get_Current_Thread_ID() == DX8Wrapper::_Get_Main_Thread_ID());
    auto * native = static_cast<IDirect3DTexture8 *>(texture.Borrow(RenderTextures::TextureBackend::DX8));
    return native && DX8TextureMipWrite::Unlock(*native, data, pitch, mip_count);
}

namespace
{
struct DX8SurfaceRelease
{
    void operator()(IDirect3DSurface8 * surface) const { surface->Release(); }
};
using DX8SurfaceRef = std::unique_ptr<IDirect3DSurface8, DX8SurfaceRelease>;

DX8SurfaceRef Acquire_Native_Mip_Surface(const TextureClass & texture, unsigned mip)
{
    auto * native = texture.Peek_D3D_Texture();
    if (!native)
        return {};

    IDirect3DSurface8 * surface = nullptr;
    const HRESULT result = native->GetSurfaceLevel(mip, &surface);
    if (FAILED(result) || !surface)
    {
        Non_Fatal_Log_DX8_ErrorCode(FAILED(result) ? result : E_FAIL, __FILE__, __LINE__);
        return {};
    }

    return DX8SurfaceRef(surface);
}
}

TextureClass * Renderer::Create_Render_Target_Texture(int width, int height, WW3DFormat format)
{
    return DX8Wrapper::Create_Render_Target(width, height, format);
}

void Renderer::Allocate_Procedural_Texture_2D(TextureClass &texture, bool renderTarget)
{
    D3DPOOL pool = D3DPOOL_DEFAULT;
    switch (texture.Pool)
    {
    case TextureClass::POOL_DEFAULT: break;
    case TextureClass::POOL_MANAGED: pool = D3DPOOL_MANAGED; break;
    case TextureClass::POOL_SYSTEMMEM: pool = D3DPOOL_SYSTEMMEM; break;
    default: WWASSERT(0);
    }

    const unsigned width = texture.Width;
    const unsigned height = texture.Height;
    const auto format = texture.TextureFormat;
    const auto mipCount = texture.MipLevelCount;
    texture.Poke_Texture(DX8Wrapper::_Create_DX8_Texture(width, height, format, mipCount, pool, renderTarget));
    if (texture.Pool == TextureClass::POOL_DEFAULT)
    {
        texture.Set_Dirty();
        DX8TextureManagerClass::Add(new DX8TextureTrackerClass(width, height, format, mipCount, &texture, renderTarget));
    }
}

void Renderer::Allocate_Texture_2D_From_Surface(TextureClass &texture, SurfaceClass &surface)
{
    texture.Poke_Texture(DX8Wrapper::_Create_DX8_Texture(surface.Peek_D3D_Surface(), texture.MipLevelCount));
}

bool Renderer::Is_Render_To_Texture()
{
    return DX8Wrapper::Is_Render_To_Texture();
}

bool Renderer::Set_Render_Target_Texture(TextureClass *color, ZTextureClass *depth)
{
    if (!color || !color->Peek_D3D_Base_Texture() || (depth && !depth->Peek_D3D_Base_Texture()))
        return false;
    DX8Wrapper::Set_Render_Target_With_Z(color, depth);
    return true;
}

void Renderer::Restore_Default_Render_Target()
{
    DX8Wrapper::Set_Render_Target(static_cast<IDirect3DSurface8 *>(nullptr));
}

SurfaceClass * Renderer::Get_Texture_2D_Mip_Surface(const TextureClass & texture, unsigned mip)
{
    const auto surface = Acquire_Native_Mip_Surface(texture, mip);
    // The wrapper retains a separate reference before the query reference is released.
    return surface ? new SurfaceClass(surface.get()) : nullptr;
}

static bool Try_Copy_Surface(SurfaceClass & source, SurfaceClass & destination)
{
    auto * src = source.Peek_D3D_Surface();
    auto * dst = destination.Peek_D3D_Surface();
    if (!DX8Wrapper::_Get_D3D_Device8() || !src || !dst)
        return false;

    HRESULT result;
    DX8CALL_HRES(CopyRects(src, nullptr, 0, dst, nullptr), result);
    return SUCCEEDED(result);
}

void Renderer::Allocate_Offscreen_Surface(SurfaceClass &surface, unsigned width, unsigned height, WW3DFormat format)
{
    surface.D3DSurface = DX8Wrapper::_Create_DX8_Surface(width, height, format);
}

void Renderer::Copy_Surface(SurfaceClass & source, SurfaceClass & destination)
{
    Try_Copy_Surface(source, destination);
}

static bool ReadSurface(SurfaceClass *surface, RenderReadback::Image &image)
{
    const auto source = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(surface);
    if (!source.Peek())
        return false;

    SurfaceClass::SurfaceDescription desc;
    source->Get_Description(desc);
    RenderTextures::MipLayout layout;
    if (!RenderReadback::SupportsCapture(desc.Format) ||
        !RenderTextures::TryMipLayout({desc.Width, desc.Height, 1, desc.Format}, 0, layout))
        return false;

    auto copy = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(new SurfaceClass(desc.Width, desc.Height, desc.Format));
    if (!Try_Copy_Surface(*source, *copy))
        return false;

    RenderReadback::Image next;
    next.width = desc.Width;
    next.height = desc.Height;
    next.format = desc.Format;
    next.rowPitch = layout.row_bytes;
    if (next.rowPitch > UINT32_MAX / next.height)
        return false;
    next.bytes.resize(std::size_t(next.rowPitch) * next.height);

    int pitch = 0;
    const auto *bytes = static_cast<const unsigned char *>(copy->Lock(&pitch));
    if (!bytes)
        return false;
    std::uint32_t span = 0;
    const bool valid = pitch > 0 && RenderTextures::TryRowSpan(layout, pitch, UINT32_MAX, span);
    if (valid)
    {
        for (unsigned y = 0; y < next.height; ++y)
            std::memcpy(next.bytes.data() + std::size_t(y) * next.rowPitch, bytes + std::size_t(y) * pitch, next.rowPitch);
    }
    copy->Unlock();
    if (valid)
        image = std::move(next);
    return valid;
}

bool Renderer::Read_Back_Buffer(RenderReadback::Image &image)
{
    return ReadSurface(Get_Back_Buffer_Surface(), image);
}

bool Renderer::Read_Texture_2D(const TextureClass &texture, RenderReadback::Image &image)
{
    return ReadSurface(Get_Texture_2D_Mip_Surface(texture, 0), image);
}

SurfaceClass * Renderer::Get_Back_Buffer_Surface()
{
    return DX8Wrapper::_Get_D3D_Device8() ? DX8Wrapper::_Get_DX8_Back_Buffer() : nullptr;
}

bool Renderer::Copy_Current_Color_To_Texture(TextureClass *&texture)
{
    if (!texture)
        return false;
    const auto source = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(Get_Back_Buffer_Surface());
    const auto destination = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(texture->Get_Surface_Level());
    if (!source || !destination)
        return false;
    SurfaceClass::SurfaceDescription desc;
    source->Get_Description(desc);
    destination->Copy(0, 0, 0, 0, desc.Width, desc.Height, &*source);
    return true;
}

bool Renderer::Try_Describe_Texture_2D_Mip(const TextureClass & texture, unsigned mip,
                                            unsigned & width, unsigned & height, WW3DFormat & format)
{
    auto * native = texture.Peek_D3D_Texture();
    if (!native)
        return false;

    D3DSURFACE_DESC desc = {};
    const HRESULT result = native->GetLevelDesc(mip, &desc);
    if (FAILED(result))
    {
        Non_Fatal_Log_DX8_ErrorCode(result, __FILE__, __LINE__);
        return false;
    }

    width = desc.Width;
    height = desc.Height;
    format = D3DFormat_To_WW3DFormat(desc.Format);
    return true;
}

Renderer::TextureMipWrite::~TextureMipWrite()
{
    Finish();
}

bool Renderer::TextureMipWrite::Try_Begin(const TextureClass & texture, unsigned mip)
{
    if (native_surface)
        return false;

    auto surface = Acquire_Native_Mip_Surface(texture, mip);
    if (!surface)
        return false;

    D3DSURFACE_DESC desc = {};
    const HRESULT describe = surface->GetDesc(&desc);
    if (FAILED(describe))
    {
        Non_Fatal_Log_DX8_ErrorCode(describe, __FILE__, __LINE__);
        return false;
    }

    const auto format = D3DFormat_To_WW3DFormat(desc.Format);
    RenderTextures::FormatLayout storage;
    RenderTextures::MipLayout layout;
    if (!RenderTextures::TryFormatLayout(format, storage) ||
        storage.block_width != 1 || storage.block_height != 1 ||
        !RenderTextures::TryMipLayout({ desc.Width, desc.Height, 1, format }, 0, layout))
        return false;

    D3DLOCKED_RECT rect = {};
    const HRESULT lock = surface->LockRect(&rect, nullptr, 0);
    if (FAILED(lock))
    {
        Non_Fatal_Log_DX8_ErrorCode(lock, __FILE__, __LINE__);
        return false;
    }

    std::uint32_t span;
    if (!rect.pBits || rect.Pitch <= 0 ||
        !RenderTextures::TryRowSpan(layout, static_cast<unsigned>(rect.Pitch), INT_MAX, span))
    {
        const HRESULT unlock = surface->UnlockRect();
        Non_Fatal_Log_DX8_ErrorCode(FAILED(unlock) ? unlock : E_FAIL, __FILE__, __LINE__);
        return false;
    }

    view = { static_cast<unsigned char *>(rect.pBits), layout, static_cast<unsigned>(rect.Pitch),
             span, storage.bytes_per_block, format };
    native_surface = surface.release();
    return true;
}

bool Renderer::TextureMipWrite::Finish()
{
    const DX8SurfaceRef surface(static_cast<IDirect3DSurface8 *>(native_surface));
    native_surface = nullptr;
    view = {};
    if (!surface)
        return true;

    const HRESULT result = surface->UnlockRect();
    if (FAILED(result))
        Non_Fatal_Log_DX8_ErrorCode(result, __FILE__, __LINE__);
    return SUCCEEDED(result);
}

bool Renderer::Clear_Texture_2D_Mip(const TextureClass & texture, unsigned mip)
{
    TextureMipWrite write;
    if (!write.Try_Begin(texture, mip))
        return false;

    const auto & mapped = write.View();
    const bool cleared = RenderTextures::TryClearRows(
        mapped.layout, mapped.data, mapped.pitch, mapped.byte_count);
    return write.Finish() && cleared;
}

static DWORD To_D3D_Texture_Address(Renderer::TextureAddress address)
{
    switch (address)
    {
    case Renderer::TextureAddress::Wrap: return D3DTADDRESS_WRAP;
    case Renderer::TextureAddress::Mirror: return D3DTADDRESS_MIRROR;
    case Renderer::TextureAddress::Clamp: return D3DTADDRESS_CLAMP;
    case Renderer::TextureAddress::Border: return D3DTADDRESS_BORDER;
    case Renderer::TextureAddress::MirrorOnce: return D3DTADDRESS_MIRRORONCE;
    }
    WWASSERT(0);
    return D3DTADDRESS_WRAP;
}

void Renderer::Set_Texture_Address_U(unsigned stage, TextureAddress address)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSU, To_D3D_Texture_Address(address));
}

void Renderer::Set_Texture_Address_V(unsigned stage, TextureAddress address)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSV, To_D3D_Texture_Address(address));
}

void Renderer::Set_Texture_Address_W(unsigned stage, TextureAddress address)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_ADDRESSW, To_D3D_Texture_Address(address));
}

void Renderer::Set_Texture_Border_Color(unsigned stage, unsigned argb)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BORDERCOLOR, argb);
}

static DWORD To_D3D_Texture_Filter(Renderer::TextureFilter filter)
{
    switch (filter)
    {
    case Renderer::TextureFilter::None: return D3DTEXF_NONE;
    case Renderer::TextureFilter::Point: return D3DTEXF_POINT;
    case Renderer::TextureFilter::Linear: return D3DTEXF_LINEAR;
    case Renderer::TextureFilter::Anisotropic: return D3DTEXF_ANISOTROPIC;
    }
    WWASSERT(0);
    return D3DTEXF_POINT;
}

Renderer::TextureLimits Renderer::Get_Texture_Limits()
{
    const D3DCAPS8 & caps = DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps();
    return {caps.MaxTextureWidth, caps.MaxTextureHeight, caps.MaxVolumeExtent, caps.MaxTextureAspectRatio};
}

unsigned Renderer::Get_Max_Square_Texture_Size()
{
    const auto limits = Get_Texture_Limits();
    return (std::min)(limits.width, limits.height);
}

bool Renderer::Supports_Texture_2D_Format(WW3DFormat format)
{
    return format > WW3D_FORMAT_UNKNOWN && format < WW3D_FORMAT_COUNT &&
           DX8Wrapper::Get_Current_Caps()->Support_Texture_Format(format);
}

bool Renderer::Supports_Block_Compression()
{
    return DX8Wrapper::Get_Current_Caps()->Support_DXTC();
}

Renderer::TextureFilterCaps Renderer::Get_Texture_Filter_Caps()
{
    const DWORD caps = DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps().TextureFilterCaps;
    return {
        (caps & D3DPTFILTERCAPS_MINFLINEAR) != 0,
        (caps & D3DPTFILTERCAPS_MAGFLINEAR) != 0,
        (caps & D3DPTFILTERCAPS_MIPFLINEAR) != 0,
        (caps & D3DPTFILTERCAPS_MINFANISOTROPIC) != 0,
        (caps & D3DPTFILTERCAPS_MAGFANISOTROPIC) != 0
    };
}

void Renderer::Set_Texture_Min_Filter(unsigned stage, TextureFilter filter)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MINFILTER, To_D3D_Texture_Filter(filter));
}

void Renderer::Set_Texture_Mag_Filter(unsigned stage, TextureFilter filter)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MAGFILTER, To_D3D_Texture_Filter(filter));
}

void Renderer::Set_Texture_Mip_Filter(unsigned stage, TextureFilter filter)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MIPFILTER, To_D3D_Texture_Filter(filter));
}

void Renderer::Set_Texture_Max_Anisotropy(unsigned stage, unsigned level)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_MAXANISOTROPY, level);
}

void Renderer::Set_Material(const VertexMaterialClass * material)
{
    DX8Wrapper::Set_Material(material);
}

void Renderer::Apply_Render_State_Changes()
{
    DX8Wrapper::Apply_Render_State_Changes();
}

bool Renderer::Supports_Depth_Bias()
{
    return DX8Wrapper::_Get_D3D_Device8() && DX8Wrapper::Get_Current_Caps()->Support_ZBias();
}

void Renderer::Set_Depth_Bias(unsigned strength)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_ZBIAS, strength);
}

bool Renderer::Try_Begin_Terrain_Depth_Bias(unsigned strength)
{
    if (strength == 0 || strength > 16 || !Supports_Depth_Bias() ||
        DX8Wrapper::Get_DX8_Render_State(D3DRS_ZBIAS) != 0)
        return false;

    Set_Depth_Bias(strength);
    return true;
}

void Renderer::End_Terrain_Depth_Bias()
{
    Set_Depth_Bias(0);
}

void Renderer::Draw_Triangles(unsigned short start_index, unsigned short polygon_count,
                              unsigned short min_vertex_index, unsigned short vertex_count)
{
    DX8Wrapper::Draw_Triangles(start_index, polygon_count, min_vertex_index, vertex_count);
}

void Renderer::Set_Vertex_Buffer(const VertexBufferClass * vb, unsigned stream)
{
    DX8Wrapper::Set_Vertex_Buffer(vb, stream);
}

void Renderer::Set_Vertex_Buffer(const DynamicVBAccessClass & vba)
{
    DX8Wrapper::Set_Vertex_Buffer(vba);
}

void Renderer::Set_Index_Buffer(const IndexBufferClass * ib, unsigned short index_base_offset)
{
    DX8Wrapper::Set_Index_Buffer(ib, index_base_offset);
}

void Renderer::Set_Index_Buffer(const DynamicIBAccessClass & iba, unsigned short index_base_offset)
{
    DX8Wrapper::Set_Index_Buffer(iba, index_base_offset);
}

void Renderer::Set_Index_Buffer_Index_Offset(unsigned offset)
{
    DX8Wrapper::Set_Index_Buffer_Index_Offset(offset);
}

static bool Can_Create_Rewritable_Buffer(const RenderBuffers::BufferDesc & desc, RenderBuffers::Role role)
{
    using namespace RenderBuffers;
    std::uint32_t bytes;
    return DX8Wrapper::_Get_D3D_Device8() && desc.role == role && desc.storage == Storage::Gpu &&
           desc.update == Update::Rewritable && desc.recreation == Recreation::Regenerate &&
           TryBufferSize(desc, bytes);
}

VertexBufferClass * Renderer::Create_Rewritable_Vertex_Buffer(const RenderBuffers::BufferDesc & desc)
{
    using namespace RenderBuffers;
    if (!Can_Create_Rewritable_Buffer(desc, Role::Vertex))
        return nullptr;

    constexpr unsigned supported[] = {DX8_FVF_XYZDUV1, DX8_FVF_XYZDUV2, DX8_FVF_XYZNUV2, DX8_FVF_XYZNDUV2};
    unsigned matchedFVF = 0;
    for (unsigned fvf : supported)
    {
        VertexLayout expected;
        if (DX8VertexLayout::TryDecode(fvf, desc.stride_bytes, expected) && desc.layout.count == expected.count &&
            std::equal(expected.attributes, expected.attributes + expected.count, desc.layout.attributes,
                [](const Attribute &a, const Attribute &b) {
                    return a.semantic == b.semantic && a.semantic_index == b.semantic_index &&
                        a.type == b.type && a.byte_offset == b.byte_offset;
                }))
        {
            matchedFVF = fvf;
            break;
        }
    }
    if (!matchedFVF)
        return nullptr;

    auto * buffer = NEW_REF(DX8VertexBufferClass, (matchedFVF, static_cast<unsigned short>(desc.element_count),
                                                  DX8VertexBufferClass::USAGE_DEFAULT, false));
    if (!buffer->Get_DX8_Vertex_Buffer())
        REF_PTR_RELEASE(buffer);
    return buffer;
}

IndexBufferClass * Renderer::Create_Rewritable_Index_Buffer(const RenderBuffers::BufferDesc & desc)
{
    if (!Can_Create_Rewritable_Buffer(desc, RenderBuffers::Role::Index))
        return nullptr;
    auto * buffer = NEW_REF(DX8IndexBufferClass, (static_cast<unsigned short>(desc.element_count),
                                                 DX8IndexBufferClass::USAGE_DEFAULT, false));
    if (!buffer->Get_DX8_Index_Buffer())
        REF_PTR_RELEASE(buffer);
    return buffer;
}

bool Renderer::Upload_Dynamic_Vertices(DynamicVBAccessClass & access, const void * source, unsigned stride)
{
    auto * buffer = access.VertexBuffer;
    if (access.Type != BUFFER_TYPE_DYNAMIC_DX8 || !buffer || !DX8Wrapper::_Get_D3D_Device8() ||
        !source || stride != buffer->FVF_Info().Get_FVF_Size())
        return false;
    DX8_THREAD_ASSERT();
    DX8_Assert();
    auto * native = static_cast<DX8VertexBufferClass *>(buffer)->Get_DX8_Vertex_Buffer();
    const bool uploaded = DX8StreamingBufferWrite::Upload(native, buffer->Get_Vertex_Count(), stride,
        access.VertexBufferOffset, access.VertexCount, source, D3DLOCK_NOSYSLOCK);
    if (!uploaded)
        access.Retire_DX8_Buffer();
    return uploaded;
}

void Renderer::Submit_2D_Triangles(const Render2DTriangles & batch, const ShaderClass & shader, bool grayscale)
{
    if (!DX8Wrapper::_Get_D3D_Device8() || !batch.vertex_count || !batch.index_count ||
        batch.vertex_count > RenderBuffers::MaxElements || batch.index_count > RenderBuffers::MaxElements ||
        batch.index_count % 3 != 0)
        return;

    DX8_THREAD_ASSERT();
    DX8_Assert();
    DynamicVBAccessClass vertices(BUFFER_TYPE_DYNAMIC_DX8, dynamic_fvf_type,
                                  static_cast<unsigned short>(batch.vertex_count));
    if (!vertices.VertexBuffer)
        return;

    auto * buffer = static_cast<DX8VertexBufferClass *>(vertices.VertexBuffer);
    const auto & format = vertices.FVF_Info();
    const unsigned stride = format.Get_FVF_Size();
    const bool uploaded = DX8StreamingBufferWrite::Write(buffer->Get_DX8_Vertex_Buffer(),
        buffer->Get_Vertex_Count(), stride, vertices.VertexBufferOffset, batch.vertex_count, D3DLOCK_NOSYSLOCK,
        [&](unsigned char * destination, unsigned) {
            for (unsigned i = 0; i < batch.vertex_count; ++i, destination += stride)
            {
                const Vector3 position(batch.positions[i].X, batch.positions[i].Y, batch.z);
                const auto color = static_cast<unsigned>(batch.colors[i]);
                std::memcpy(destination + format.Get_Location_Offset(), &position, sizeof(position));
                std::memcpy(destination + format.Get_Diffuse_Offset(), &color, sizeof(color));
                std::memcpy(destination + format.Get_Tex_Offset(0), &batch.uv[i], sizeof(batch.uv[i]));
            }
        });
    if (!uploaded)
    {
        vertices.Retire_DX8_Buffer();
        return;
    }

    DynamicIBAccessClass indices(BUFFER_TYPE_DYNAMIC_DX8, static_cast<unsigned short>(batch.index_count));
    if (!Upload_Dynamic_Indices(indices, batch.indices))
        return;

    Set_Vertex_Buffer(vertices);
    Set_Index_Buffer(indices, 0);
    if (grayscale)
        Apply_2D_Grayscale_State();
    else
        Set_Shader(shader);
    Draw_Triangles(0, static_cast<unsigned short>(batch.index_count / 3), 0,
                   static_cast<unsigned short>(batch.vertex_count));
}

void Renderer::Set_Projected_Alpha_Mask(TextureClass *, const Matrix4x4 *) {}
bool Renderer::Is_Projected_Alpha_Mask_Active() { return false; }

bool Renderer::Draw_Viewport_Effect(const Render2DTriangles &, const RenderViewport &,
                                     const ShaderClass &, TextureClass &, const RenderViewportEffect &)
{
    return false;
}

void Renderer::Draw_2D_Triangles(const Render2DTriangles &batch, const RenderViewport &viewport,
                                 const ShaderClass &shader, TextureClass *texture, bool grayscale)
{
    Matrix4x4 view, projection;
    const Matrix4x4 identity(true);
    Get_Transform(RenderTransform_View, view);
    Get_Transform(RenderTransform_Projection, projection);

    Set_Viewport(viewport);
    Set_Texture(0, texture);
    auto *material = VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
    Set_Material(material);
    REF_PTR_RELEASE(material);
    Set_World_Identity();
    Set_View_Identity();
    Set_Transform(RenderTransform_Projection, identity);

    Submit_2D_Triangles(batch, shader, grayscale);

    Set_Transform(RenderTransform_View, view);
    Set_Transform(RenderTransform_Projection, projection);
    if (grayscale)
        ShaderClass::Invalidate();
}

bool Renderer::Upload_Dynamic_Indices(DynamicIBAccessClass & access, const unsigned short * source)
{
    auto * buffer = access.IndexBuffer;
    if (access.Type != BUFFER_TYPE_DYNAMIC_DX8 || !buffer || !DX8Wrapper::_Get_D3D_Device8() || !source)
        return false;
    DX8_THREAD_ASSERT();
    DX8_Assert();
    auto * native = static_cast<DX8IndexBufferClass *>(buffer)->Get_DX8_Index_Buffer();
    buffer->Add_Ref();
    const bool uploaded = DX8StreamingBufferWrite::Upload(native, buffer->Get_Index_Count(), sizeof(WORD),
        access.IndexBufferOffset, access.IndexCount, source, 0);
    if (!uploaded)
        access.Retire_DX8_Buffer();
    buffer->Release_Ref();
    return uploaded;
}

bool Renderer::Bind_Dynamic_Triangle_List(const DynamicVBAccessClass & vertices, const DynamicIBAccessClass & indices)
{
    if (vertices.Type != BUFFER_TYPE_DYNAMIC_DX8 || indices.Type != BUFFER_TYPE_DYNAMIC_DX8 ||
        !vertices.VertexBuffer || !indices.IndexBuffer || indices.IndexCount % 3 != 0)
        return false;
    RenderBuffers::DrawOffsets offsets;
    if (!RenderBuffers::TryDrawOffsets(vertices.VertexBufferOffset, 0, indices.IndexBufferOffset, 0, offsets) ||
        !RenderBuffers::ValidIndexedDraw(offsets, RenderBuffers::Topology::TriangleList, indices.IndexCount / 3,
            indices.IndexBuffer->Get_Index_Count(), 0, vertices.VertexCount, vertices.VertexBuffer->Get_Vertex_Count()))
        return false;
    Set_Index_Buffer(indices, 0);
    Set_Vertex_Buffer(vertices);
    return true;
}

Renderer::BufferWrite::BufferWrite(VertexBufferClass * buffer, unsigned first, unsigned count)
{
    if (!buffer || buffer->Type() != BUFFER_TYPE_DX8 || !DX8Wrapper::_Get_D3D_Device8())
        return;
    DX8_THREAD_ASSERT();
    WWASSERT(!buffer->Engine_Refs());
    DX8_Assert();
    buffer->Add_Ref();
    data = DX8ManagedBufferWrite::Lock(static_cast<DX8VertexBufferClass *>(buffer)->Get_DX8_Vertex_Buffer(),
        buffer->Get_Vertex_Count(), buffer->FVF_Info().Get_FVF_Size(), first, count, true);
    if (!data)
    {
        buffer->Release_Ref();
        return;
    }
    owner = buffer;
    finish = [](RefCountClass * ref) {
        return DX8ManagedBufferWrite::Unlock(*static_cast<DX8VertexBufferClass *>(ref)->Get_DX8_Vertex_Buffer());
    };
}

Renderer::BufferWrite::BufferWrite(IndexBufferClass * buffer, unsigned first, unsigned count)
{
    if (!buffer || buffer->Type() != BUFFER_TYPE_DX8 || !DX8Wrapper::_Get_D3D_Device8())
        return;
    DX8_THREAD_ASSERT();
    WWASSERT(!buffer->Engine_Refs());
    DX8_Assert();
    buffer->Add_Ref();
    data = DX8ManagedBufferWrite::Lock(static_cast<DX8IndexBufferClass *>(buffer)->Get_DX8_Index_Buffer(),
        buffer->Get_Index_Count(), sizeof(WORD), first, count, false);
    if (!data)
    {
        buffer->Release_Ref();
        return;
    }
    owner = buffer;
    finish = [](RefCountClass * ref) {
        return DX8ManagedBufferWrite::Unlock(*static_cast<DX8IndexBufferClass *>(ref)->Get_DX8_Index_Buffer());
    };
}

Renderer::BufferWrite::~BufferWrite()
{
    if (owner)
        Finish();
}

bool Renderer::BufferWrite::Finish()
{
    if (!owner)
        return false;
    DX8_THREAD_ASSERT();
    DX8_Assert();
    data = nullptr;
    const bool result = finish(owner);
    REF_PTR_RELEASE(owner);
    return result;
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix4x4 & m)
{
    DX8Wrapper::Set_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Set_Transform(RenderTransform transform, const Matrix3D & m)
{
    DX8Wrapper::Set_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Get_Transform(RenderTransform transform, Matrix4x4 & m)
{
    DX8Wrapper::Get_Transform(To_D3D_Transform(transform), m);
}

void Renderer::Set_World_Identity()
{
    DX8Wrapper::Set_World_Identity();
}

void Renderer::Set_View_Identity()
{
    DX8Wrapper::Set_View_Identity();
}

void Renderer::Set_Projection_Transform_With_Z_Bias(const Matrix4x4 & matrix, float znear, float zfar)
{
    DX8Wrapper::Set_Projection_Transform_With_Z_Bias(matrix, znear, zfar);
}

void Renderer::Set_Ambient(const Vector3 & color)
{
    DX8Wrapper::Set_Ambient(color);
}

void Renderer::Set_Light_Environment(LightEnvironmentClass * light_env)
{
    DX8Wrapper::Set_Light_Environment(light_env);
}

void Renderer::Set_Light(unsigned index, const LightClass & light)
{
    DX8Wrapper::Set_Light(index, light);
}

void Renderer::Clear_Light(unsigned index)
{
    DX8Wrapper::Set_Light(index, nullptr);
}

void Renderer::Set_Fog(bool enable, const Vector3 & color, float start, float end)
{
    DX8Wrapper::Set_Fog(enable, color, start, end);
}


namespace
{
void Write_Render_State(D3DRENDERSTATETYPE state, DWORD value, Renderer::StateWrite mode)
{
    if (mode == Renderer::StateWrite::Cached)
        DX8Wrapper::Set_DX8_Render_State(state,value);
    else
        DX8Wrapper::_Get_D3D_Device8()->SetRenderState(state,value);
}
DWORD To_D3D_Compare(Renderer::Compare value)
{
    switch (value)
    {
    case Renderer::Compare::Never: return D3DCMP_NEVER;
    case Renderer::Compare::Less: return D3DCMP_LESS;
    case Renderer::Compare::Equal: return D3DCMP_EQUAL;
    case Renderer::Compare::LessEqual: return D3DCMP_LESSEQUAL;
    case Renderer::Compare::Greater: return D3DCMP_GREATER;
    case Renderer::Compare::NotEqual: return D3DCMP_NOTEQUAL;
    case Renderer::Compare::GreaterEqual: return D3DCMP_GREATEREQUAL;
    case Renderer::Compare::Always: return D3DCMP_ALWAYS;
    }
    WWASSERT(0);
    return D3DCMP_NEVER;
}
DWORD To_D3D_BlendFactor(Renderer::BlendFactor value)
{
    switch (value)
    {
    case Renderer::BlendFactor::Zero: return D3DBLEND_ZERO;
    case Renderer::BlendFactor::One: return D3DBLEND_ONE;
    case Renderer::BlendFactor::SrcColor: return D3DBLEND_SRCCOLOR;
    case Renderer::BlendFactor::InvSrcColor: return D3DBLEND_INVSRCCOLOR;
    case Renderer::BlendFactor::SrcAlpha: return D3DBLEND_SRCALPHA;
    case Renderer::BlendFactor::InvSrcAlpha: return D3DBLEND_INVSRCALPHA;
    case Renderer::BlendFactor::DestAlpha: return D3DBLEND_DESTALPHA;
    case Renderer::BlendFactor::InvDestAlpha: return D3DBLEND_INVDESTALPHA;
    case Renderer::BlendFactor::DestColor: return D3DBLEND_DESTCOLOR;
    case Renderer::BlendFactor::InvDestColor: return D3DBLEND_INVDESTCOLOR;
    case Renderer::BlendFactor::SrcAlphaSat: return D3DBLEND_SRCALPHASAT;
    }
    WWASSERT(0);
    return D3DBLEND_ZERO;
}
DWORD To_D3D_Cull(Renderer::Cull value)
{
    switch (value)
    {
    case Renderer::Cull::None: return D3DCULL_NONE;
    case Renderer::Cull::Clockwise: return D3DCULL_CW;
    case Renderer::Cull::CounterClockwise: return D3DCULL_CCW;
    }
    WWASSERT(0);
    return D3DCULL_NONE;
}
DWORD To_D3D_StencilOp(Renderer::StencilOp value)
{
    switch (value)
    {
    case Renderer::StencilOp::Keep: return D3DSTENCILOP_KEEP;
    case Renderer::StencilOp::Zero: return D3DSTENCILOP_ZERO;
    case Renderer::StencilOp::Replace: return D3DSTENCILOP_REPLACE;
    case Renderer::StencilOp::IncrementSaturate: return D3DSTENCILOP_INCRSAT;
    case Renderer::StencilOp::DecrementSaturate: return D3DSTENCILOP_DECRSAT;
    case Renderer::StencilOp::Invert: return D3DSTENCILOP_INVERT;
    case Renderer::StencilOp::IncrementWrap: return D3DSTENCILOP_INCR;
    case Renderer::StencilOp::DecrementWrap: return D3DSTENCILOP_DECR;
    }
    WWASSERT(0);
    return D3DSTENCILOP_KEEP;
}
}
void Renderer::Set_Depth_Compare(Compare value, StateWrite mode)
{
    Write_Render_State(D3DRS_ZFUNC,To_D3D_Compare(value),mode);
}
void Renderer::Set_Depth_Write(bool value, StateWrite mode)
{
    Write_Render_State(D3DRS_ZWRITEENABLE,value ? TRUE : FALSE,mode);
}
void Renderer::Set_Depth_Test(bool value, StateWrite mode)
{
    Write_Render_State(D3DRS_ZENABLE,value ? D3DZB_TRUE : D3DZB_FALSE,mode);
}
void Renderer::Set_Source_Blend(BlendFactor value, StateWrite mode)
{
    Write_Render_State(D3DRS_SRCBLEND,To_D3D_BlendFactor(value),mode);
}
void Renderer::Set_Destination_Blend(BlendFactor value, StateWrite mode)
{
    Write_Render_State(D3DRS_DESTBLEND,To_D3D_BlendFactor(value),mode);
}
void Renderer::Set_Blend_Enable(bool value, StateWrite mode)
{
    Write_Render_State(D3DRS_ALPHABLENDENABLE,value ? TRUE : FALSE,mode);
}
void Renderer::Set_Blend_Operation(BlendOperation value, StateWrite mode)
{
    Write_Render_State(D3DRS_BLENDOP, value == BlendOperation::ReverseSubtract ? D3DBLENDOP_REVSUBTRACT : D3DBLENDOP_ADD, mode);
}
bool Renderer::Supports_Color_Write_Mask()
{
    return (DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps().PrimitiveMiscCaps & D3DPMISCCAPS_COLORWRITEENABLE) != 0;
}
unsigned Renderer::Get_Color_Write_Mask(unsigned fallback)
{
    DWORD mask = fallback;
    DX8Wrapper::_Get_D3D_Device8()->GetRenderState(D3DRS_COLORWRITEENABLE, &mask);
    return mask;
}
void Renderer::Set_Color_Write_Mask(unsigned value)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE, value);
}
void Renderer::Set_Alpha_Test(bool value, StateWrite mode)
{
    Write_Render_State(D3DRS_ALPHATESTENABLE,value ? TRUE : FALSE,mode);
}
void Renderer::Set_Alpha_Reference(unsigned value, StateWrite mode)
{
    Write_Render_State(D3DRS_ALPHAREF,value,mode);
}
void Renderer::Set_Alpha_Compare(Compare value, StateWrite mode)
{
    Write_Render_State(D3DRS_ALPHAFUNC,To_D3D_Compare(value),mode);
}
void Renderer::Set_Tree_Sway(const Vector3 *, unsigned) {}

void Renderer::Set_Normalize_Normals(bool value)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_NORMALIZENORMALS, value ? TRUE : FALSE);
}
void Renderer::Set_Cull(Cull value, StateWrite mode)
{
    Write_Render_State(D3DRS_CULLMODE,To_D3D_Cull(value),mode);
}

void Renderer::Set_Fill_Mode(FillMode value)
{
    D3DFILLMODE fill = D3DFILL_SOLID;
    switch (value)
    {
        case FillMode::Solid: break;
        case FillMode::Wireframe: fill = D3DFILL_WIREFRAME; break;
        case FillMode::Point: fill = D3DFILL_POINT; break;
    }
    DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE, fill);
}

void Renderer::Set_Lighting(bool value)
{
    DX8Wrapper::Set_DX8_Render_State(D3DRS_LIGHTING, value ? TRUE : FALSE);
}

void Renderer::Set_Stencil_Enable(bool value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILENABLE,value ? TRUE : FALSE,mode);
}
void Renderer::Set_Stencil_Compare(Compare value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILFUNC,To_D3D_Compare(value),mode);
}
void Renderer::Set_Stencil_Reference(unsigned value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILREF,value,mode);
}
void Renderer::Set_Stencil_Read_Mask(unsigned value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILMASK,value,mode);
}
void Renderer::Set_Stencil_Write_Mask(unsigned value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILWRITEMASK,value,mode);
}
void Renderer::Set_Stencil_Fail(StencilOp value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILFAIL,To_D3D_StencilOp(value),mode);
}
void Renderer::Set_Stencil_Depth_Fail(StencilOp value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILZFAIL,To_D3D_StencilOp(value),mode);
}
void Renderer::Set_Stencil_Pass(StencilOp value, StateWrite mode)
{
    Write_Render_State(D3DRS_STENCILPASS,To_D3D_StencilOp(value),mode);
}


namespace
{
void Write_Texture_Stage(unsigned stage,D3DTEXTURESTAGESTATETYPE state,DWORD value,Renderer::TextureStageWrite mode)
{
    if (mode == Renderer::TextureStageWrite::Cached)
        DX8Wrapper::Set_DX8_Texture_Stage_State(stage,state,value);
    else
    {
        DX8CALL(SetTextureStageState(stage,state,value));
    }
}
DWORD To_D3D_TextureOperation(Renderer::TextureOperation value)
{
    switch(value)
    {
    case Renderer::TextureOperation::SelectArg1: return D3DTOP_SELECTARG1;
    case Renderer::TextureOperation::Disable: return D3DTOP_DISABLE;
    case Renderer::TextureOperation::Modulate: return D3DTOP_MODULATE;
    case Renderer::TextureOperation::Add: return D3DTOP_ADD;
    case Renderer::TextureOperation::BumpEnvMap: return D3DTOP_BUMPENVMAP;
    case Renderer::TextureOperation::BumpEnvMapLuminance: return D3DTOP_BUMPENVMAPLUMINANCE;
    case Renderer::TextureOperation::Modulate2X: return D3DTOP_MODULATE2X;
    case Renderer::TextureOperation::SelectArg2: return D3DTOP_SELECTARG2;
    case Renderer::TextureOperation::AddSmooth: return D3DTOP_ADDSMOOTH;
    case Renderer::TextureOperation::Subtract: return D3DTOP_SUBTRACT;
    case Renderer::TextureOperation::BlendTextureAlpha: return D3DTOP_BLENDTEXTUREALPHA;
    case Renderer::TextureOperation::BlendCurrentAlpha: return D3DTOP_BLENDCURRENTALPHA;
    case Renderer::TextureOperation::AddSigned: return D3DTOP_ADDSIGNED;
    case Renderer::TextureOperation::AddSigned2X: return D3DTOP_ADDSIGNED2X;
    case Renderer::TextureOperation::ModulateAlphaAddColor: return D3DTOP_MODULATEALPHA_ADDCOLOR;
    }
    WWASSERT(0);
    return D3DTOP_SELECTARG1;
}
DWORD To_D3D_TextureArgument(Renderer::TextureArgument value)
{
    switch(value)
    {
    case Renderer::TextureArgument::Diffuse: return D3DTA_DIFFUSE;
    case Renderer::TextureArgument::Texture: return D3DTA_TEXTURE;
    case Renderer::TextureArgument::Current: return D3DTA_CURRENT;
    case Renderer::TextureArgument::Factor: return D3DTA_TFACTOR;
    }
    WWASSERT(0);
    return D3DTA_DIFFUSE;
}
}
void Renderer::Set_Color_Operation(unsigned stage, TextureOperation value, TextureStageWrite mode)
{
    Write_Texture_Stage(stage,D3DTSS_COLOROP,To_D3D_TextureOperation(value),mode);
}
void Renderer::Set_Alpha_Operation(unsigned stage, TextureOperation value, TextureStageWrite mode)
{
    Write_Texture_Stage(stage,D3DTSS_ALPHAOP,To_D3D_TextureOperation(value),mode);
}
void Renderer::Set_Color_Argument1(unsigned stage, TextureArgument value, TextureStageWrite mode)
{
    Write_Texture_Stage(stage,D3DTSS_COLORARG1,To_D3D_TextureArgument(value),mode);
}
void Renderer::Set_Color_Argument2(unsigned stage, TextureArgument value, TextureStageWrite mode)
{
    Write_Texture_Stage(stage,D3DTSS_COLORARG2,To_D3D_TextureArgument(value),mode);
}
void Renderer::Set_Alpha_Argument1(unsigned stage, TextureArgument value, TextureStageWrite mode)
{
    Write_Texture_Stage(stage,D3DTSS_ALPHAARG1,To_D3D_TextureArgument(value),mode);
}
void Renderer::Set_Alpha_Argument2(unsigned stage, TextureArgument value, TextureStageWrite mode)
{
    Write_Texture_Stage(stage,D3DTSS_ALPHAARG2,To_D3D_TextureArgument(value),mode);
}
void Renderer::Set_Affine_Texture_Coordinates(unsigned stage, unsigned coordinate_index, const Matrix4x4 & transform)
{
    DX8Wrapper::Set_Transform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + stage), transform);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_PASSTHRU | coordinate_index);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
}
void Renderer::Set_Camera_Space_Texture_Coordinates(unsigned stage)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
}
void Renderer::Set_Projected_Texture_Coordinates(unsigned stage, const Matrix4x4 & transform)
{
    Matrix4x4 projected = transform;
    projected[2] = transform[3];
    DX8Wrapper::Set_Transform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + stage), projected);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACEPOSITION);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_PROJECTED | D3DTTFF_COUNT3);
}

void Renderer::Set_Water_Highlights(bool, bool, float, float) {}
void Renderer::Set_Screen_Texture_Coordinates(unsigned) {}

void Renderer::Set_Bump_Environment_Matrix(unsigned stage, float cosine, float sine)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT00, F2DW(cosine));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT01, F2DW(-sine));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT10, F2DW(sine));
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_BUMPENVMAT11, F2DW(cosine));
}

void Renderer::Set_Environment_Texture_Coordinates(unsigned stage, EnvironmentCoordinates source,
                                                  const Matrix4x4 & transform)
{
    DX8Wrapper::Set_Transform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + stage), transform);
    const DWORD coordinates = source == EnvironmentCoordinates::CameraNormal
        ? D3DTSS_TCI_CAMERASPACENORMAL : D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR;
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX, coordinates);
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
}
void Renderer::Set_Passthrough_Coordinates(unsigned stage, unsigned coordinate_index)
{
    DX8Wrapper::Set_DX8_Texture_Stage_State(stage, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_PASSTHRU | coordinate_index);
}
void Renderer::Set_Untracked_Passthrough_Coordinates(unsigned stage,unsigned coordinate_index)
{
    DX8CALL(SetTextureStageState(stage,D3DTSS_TEXCOORDINDEX,D3DTSS_TCI_PASSTHRU | coordinate_index));
}
void Renderer::Clear_Untracked_Texture(unsigned stage)
{
    DX8CALL(SetTexture(stage,nullptr));
}

void Renderer::Draw_Triangles(DrawRoute route, unsigned short start_index, unsigned short polygon_count,
                              unsigned short min_vertex_index, unsigned short vertex_count)
{
    unsigned type;
    switch (route)
    {
    case DrawRoute::Gpu: type = BUFFER_TYPE_DX8; break;
    case DrawRoute::CpuSorting: type = BUFFER_TYPE_SORTING; break;
    case DrawRoute::DynamicGpu: type = BUFFER_TYPE_DYNAMIC_DX8; break;
    case DrawRoute::DynamicCpuSorting: type = BUFFER_TYPE_DYNAMIC_SORTING; break;
    default: WWASSERT(0); return;
    }
    DX8Wrapper::Draw_Triangles(type,start_index,polygon_count,min_vertex_index,vertex_count);
}

void Renderer::Draw_Strip(unsigned short start_index, unsigned short polygon_count,
                          unsigned short min_vertex_index, unsigned short vertex_count)
{
    DX8Wrapper::Draw_Strip(start_index,polygon_count,min_vertex_index,vertex_count);
}
