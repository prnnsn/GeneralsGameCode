// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/rddesc.h"
#include "WWMath/vector3.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <gtest/gtest.h>

using Microsoft::WRL::ComPtr;

static bool Check(bool ok, const char *description)
{
    if (!ok)
        std::fprintf(stderr, "Renderer lifecycle check failed: %s\n", description);
    return ok;
}

static ComPtr<ID3D11Texture2D> CurrentColorTarget(ID3D11DeviceContext &context)
{
    ComPtr<ID3D11RenderTargetView> target;
    context.OMGetRenderTargets(1, target.GetAddressOf(), nullptr);
    if (!target)
        return {};
    ComPtr<ID3D11Resource> resource;
    target->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> color;
    resource.As(&color);
    return color;
}

static bool ReadColorPixel(ID3D11DeviceContext &context, ID3D11Texture2D &color, UINT x, UINT y,
                           std::array<unsigned char, 4> &pixel)
{
    D3D11_TEXTURE2D_DESC desc{};
    color.GetDesc(&desc);
    if (x >= desc.Width || y >= desc.Height || desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM ||
        desc.SampleDesc.Count != 1)
        return false;
    desc.Width = desc.Height = 1;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = 0;
    ComPtr<ID3D11Device> device;
    context.GetDevice(device.GetAddressOf());
    ComPtr<ID3D11Texture2D> staging;
    if (FAILED(device->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())))
        return false;
    context.OMSetRenderTargets(0, nullptr, nullptr);
    const D3D11_BOX src{x, y, 0, x + 1, y + 1, 1};
    context.CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, &color, 0, &src);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        return false;
    std::memcpy(pixel.data(), mapped.pData, pixel.size());
    context.Unmap(staging.Get(), 0);
    return true;
}

static bool VerifyFrame(UINT width, UINT height)
{
    using DX11Backend::LastRendererResult;
    const auto &device = DX11Backend::RendererDevice();
    auto &context = *device.ImmediateContext();
    Renderer::Begin_Scene();
    if (LastRendererResult() != S_OK)
        return false;
    Renderer::Clear(true, true, Vector3(1, 0, 0), 1.0f);
    if (LastRendererResult() != S_OK)
        return false;

    D3D11_VIEWPORT viewport = {};
    UINT count = 1;
    context.RSGetViewports(&count, &viewport);
    auto color = CurrentColorTarget(context);
    if (!color || count != 1 || viewport.Width != width || viewport.Height != height)
        return false;

    D3D11_TEXTURE2D_DESC desc = {};
    color->GetDesc(&desc);
    if (desc.Width != width || desc.Height != height || desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM)
        return false;
    std::array<unsigned char, 4> pixel{};
    const bool match = ReadColorPixel(context, *color.Get(), width - 1, height - 1, pixel) &&
        pixel == std::array<unsigned char, 4>{255, 0, 0, 255};
    Renderer::End_Scene();
    return match && LastRendererResult() == S_OK;
}


static bool VerifyDisplayModes()
{
    if (Renderer::Get_Render_Device_Count() != 2)
        return false;

    const auto &hardware = Renderer::Get_Render_Device_Desc(0);
    const auto &warp = Renderer::Get_Render_Device_Desc(1);
    const auto &modes = hardware.Enumerate_Resolutions();
    if (&Renderer::Get_Render_Device_Desc(-1) != &hardware ||
        !Renderer::Get_Render_Device_Desc(2).Enumerate_Resolutions().empty() ||
        std::strcmp(hardware.Get_Device_Name(), Renderer::Get_Render_Device_Name(0)) ||
        std::strcmp(warp.Get_Device_Name(), Renderer::Get_Render_Device_Name(1)) ||
        modes.empty() || modes != warp.Enumerate_Resolutions())
        return false;

    for (auto mode = modes.begin(); mode != modes.end(); ++mode)
    {
        if (mode->BitDepth != 32 || mode->Width <= 0 || mode->Height <= 0 ||
            std::find(modes.begin(), mode, *mode) != mode)
            return false;
    }
    std::printf("DX11 windowed display modes passed: %zu distinct resolutions for hardware and WARP\n", modes.size());
    return true;
}

static bool ReadSampler(unsigned stage, D3D11_SAMPLER_DESC &desc)
{
    ComPtr<ID3D11SamplerState> bound;
    DX11Backend::RendererDevice().ImmediateContext()->PSGetSamplers(stage, 1, bound.GetAddressOf());
    if (!bound)
        return false;
    bound->GetDesc(&desc);
    return true;
}

static bool VerifyProgrammedSamplers()
{
    D3D11_SAMPLER_DESC aniso = {}, mixed = {};
    return ReadSampler(0, aniso) && ReadSampler(1, mixed) &&
        aniso.Filter == D3D11_FILTER_ANISOTROPIC && aniso.MaxAnisotropy == 8 &&
        aniso.AddressU == D3D11_TEXTURE_ADDRESS_BORDER && aniso.AddressV == D3D11_TEXTURE_ADDRESS_MIRROR &&
        aniso.AddressW == D3D11_TEXTURE_ADDRESS_WRAP && aniso.BorderColor[0] == 1 &&
        aniso.BorderColor[1] == 0 && aniso.BorderColor[2] == 1 && aniso.BorderColor[3] == 1 &&
        mixed.Filter == D3D11_FILTER_MIN_LINEAR_MAG_MIP_POINT && mixed.MaxLOD == 0 &&
        mixed.AddressU == D3D11_TEXTURE_ADDRESS_CLAMP && mixed.AddressV == D3D11_TEXTURE_ADDRESS_WRAP &&
        mixed.AddressW == D3D11_TEXTURE_ADDRESS_CLAMP;
}

static bool VerifySamplerBindings()
{
    using Address = Renderer::TextureAddress;
    using Filter = Renderer::TextureFilter;
    const auto caps = Renderer::Get_Texture_Filter_Caps();
    if (!caps.minLinear || !caps.magLinear || !caps.mipLinear || !caps.minAnisotropic || !caps.magAnisotropic)
        return false;

    Renderer::Set_Texture_Address_U(0, Address::Border);
    Renderer::Set_Texture_Address_V(0, Address::Mirror);
    Renderer::Set_Texture_Address_W(0, Address::Wrap);
    Renderer::Set_Texture_Border_Color(0, 0xffff00ff);
    Renderer::Set_Texture_Min_Filter(0, Filter::Anisotropic);
    Renderer::Set_Texture_Mag_Filter(0, Filter::Anisotropic);
    Renderer::Set_Texture_Mip_Filter(0, Filter::Linear);
    Renderer::Set_Texture_Max_Anisotropy(0, 8);
    Renderer::Set_Texture_Address_U(1, Address::Clamp);
    Renderer::Set_Texture_Min_Filter(1, Filter::Anisotropic);
    Renderer::Set_Texture_Mag_Filter(1, Filter::None);
    Renderer::Set_Texture_Mip_Filter(1, Filter::None);

    Renderer::Set_Texture_Address_W(Renderer::TextureStageCount, Address::Clamp);
    if (DX11Backend::LastRendererResult() != E_INVALIDARG)
        return false;
    Renderer::Apply_Render_State_Changes();
    if (DX11Backend::LastRendererResult() != S_OK || !VerifyProgrammedSamplers())
        return false;

    // A discarded batch leaves the previously bound states intact.
    Renderer::Set_Texture_Address_U(0, Address::Wrap);
    Renderer::Set_Texture_Mip_Filter(1, Filter::Anisotropic);
    Renderer::Apply_Render_State_Changes();
    if (DX11Backend::LastRendererResult() != E_INVALIDARG || !VerifyProgrammedSamplers())
        return false;
    Renderer::Set_Texture_Address_U(0, Address::Border);
    Renderer::Set_Texture_Mip_Filter(1, Filter::None);
    Renderer::Apply_Render_State_Changes();
    if (DX11Backend::LastRendererResult() != S_OK || !VerifyProgrammedSamplers())
        return false;

    // Resolved sampler objects remain usable after the native slots are cleared.
    DX11Backend::RendererDevice().ImmediateContext()->ClearState();
    Renderer::Apply_Render_State_Changes();
    return DX11Backend::LastRendererResult() == S_OK && VerifyProgrammedSamplers();
}

static bool VerifyPipelineBindings()
{
    using DX11Backend::LastRendererResult;
    using Compare = Renderer::Compare;
    using StencilOp = Renderer::StencilOp;
    using Factor = Renderer::BlendFactor;
    using Mode = Renderer::StateWrite;

    Renderer::Set_Depth_Test(true);
    Renderer::Set_Depth_Write(false);
    Renderer::Set_Depth_Compare(Compare::GreaterEqual);
    Renderer::Set_Stencil_Enable(true);
    Renderer::Set_Stencil_Compare(Compare::NotEqual);
    Renderer::Set_Stencil_Read_Mask(0x24);
    Renderer::Set_Stencil_Write_Mask(0x42);
    Renderer::Set_Stencil_Fail(StencilOp::Zero);
    Renderer::Set_Stencil_Depth_Fail(StencilOp::IncrementWrap);
    Renderer::Set_Stencil_Pass(StencilOp::Replace);
    Renderer::Set_Blend_Enable(true);
    Renderer::Set_Source_Blend(Factor::SrcAlpha);
    Renderer::Set_Destination_Blend(Factor::InvSrcAlpha);
    Renderer::Set_Color_Write_Mask(Renderer::ColorWriteRGB);
    Renderer::Set_Cull(Renderer::Cull::Clockwise);
    Renderer::Set_Fill_Mode(Renderer::FillMode::Wireframe);
    Renderer::Set_Fill_Mode(Renderer::FillMode::Point);
    if (LastRendererResult() != E_NOTIMPL || !Renderer::Supports_Color_Write_Mask() ||
        Renderer::Get_Color_Write_Mask(0) != Renderer::ColorWriteRGB)
        return false;
    Renderer::Set_Stencil_Reference(7, Mode::Immediate);
    if (LastRendererResult() != S_OK)
        return false;

    auto &context = *DX11Backend::RendererDevice().ImmediateContext();
    ComPtr<ID3D11DepthStencilState> depth;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11RasterizerState> raster;
    UINT reference = 0, sampleMask = 0;
    FLOAT factors[4] = {};
    context.OMGetDepthStencilState(depth.GetAddressOf(), &reference);
    context.OMGetBlendState(blend.GetAddressOf(), factors, &sampleMask);
    context.RSGetState(raster.GetAddressOf());
    if (!depth || !blend || !raster || reference != 7)
        return false;

    D3D11_DEPTH_STENCIL_DESC depthDesc = {};
    D3D11_BLEND_DESC blendDesc = {};
    D3D11_RASTERIZER_DESC rasterDesc = {};
    depth->GetDesc(&depthDesc);
    blend->GetDesc(&blendDesc);
    raster->GetDesc(&rasterDesc);
    const auto &face = depthDesc.FrontFace;
    const auto &target = blendDesc.RenderTarget[0];
    const bool match = depthDesc.DepthEnable && depthDesc.DepthWriteMask == D3D11_DEPTH_WRITE_MASK_ZERO &&
        depthDesc.DepthFunc == D3D11_COMPARISON_GREATER_EQUAL && depthDesc.StencilEnable &&
        depthDesc.StencilReadMask == 0x24 && depthDesc.StencilWriteMask == 0x42 &&
        face.StencilFunc == D3D11_COMPARISON_NOT_EQUAL && face.StencilFailOp == D3D11_STENCIL_OP_ZERO &&
        face.StencilDepthFailOp == D3D11_STENCIL_OP_INCR && face.StencilPassOp == D3D11_STENCIL_OP_REPLACE &&
        target.BlendEnable && target.SrcBlend == D3D11_BLEND_SRC_ALPHA && target.DestBlend == D3D11_BLEND_INV_SRC_ALPHA &&
        target.RenderTargetWriteMask == Renderer::ColorWriteRGB && rasterDesc.FillMode == D3D11_FILL_WIREFRAME &&
        rasterDesc.CullMode == D3D11_CULL_BACK && rasterDesc.FrontCounterClockwise;
    if (!match)
    {
        std::fprintf(stderr, "DX11 pipeline state mismatch: depth=%d write=%u compare=%u stencil=%d masks=%u/%u cull=%u fill=%u blend=%d write mask=%u\n",
                     depthDesc.DepthEnable, unsigned(depthDesc.DepthWriteMask), unsigned(depthDesc.DepthFunc),
                     depthDesc.StencilEnable, unsigned(depthDesc.StencilReadMask), unsigned(depthDesc.StencilWriteMask),
                     unsigned(rasterDesc.CullMode), unsigned(rasterDesc.FillMode), target.BlendEnable,
                     unsigned(target.RenderTargetWriteMask));
        return false;
    }

    Renderer::Set_Depth_Test(false, Mode::Immediate);
    context.OMGetDepthStencilState(depth.ReleaseAndGetAddressOf(), &reference);
    if (!depth || LastRendererResult() != S_OK)
        return false;
    depth->GetDesc(&depthDesc);
    return !depthDesc.DepthEnable;
}

static bool VerifyAlternatingVertexStreams()
{
    auto &world = DX11Backend::RendererDevice().World();
    std::array<VertexFormatXYZNDUV2, 3> mesh{};
    std::array<VertexFormatXYZDUV1, 3> effects{};
    std::array<VertexFormatXYZ, 3> positions{};
    std::array<VertexFormatXYZUV1, 3> texcoords{};
    std::array<VertexFormatXYZDUV2, 3> detail{};
    DynamicVBAccessClass sorted(BUFFER_TYPE_DYNAMIC_SORTING, DX8_FVF_XYZNDUV2, 3);
    DynamicVBAccessClass plain(BUFFER_TYPE_DYNAMIC_DX8, DX8_FVF_XYZDUV1, 3);
    DynamicVBAccessClass positionOnly(BUFFER_TYPE_DYNAMIC_DX8, DX8_FVF_XYZ, 3);
    DynamicVBAccessClass textured(BUFFER_TYPE_DYNAMIC_DX8, DX8_FVF_XYZUV1, 3);
    DynamicVBAccessClass twoTexcoords(BUFFER_TYPE_DYNAMIC_DX8, DX8_FVF_XYZDUV2, 3);

    if (!Renderer::Upload_Dynamic_Vertices(sorted, mesh.data(), sizeof(mesh[0])))
        return false;
    Renderer::Set_Vertex_Buffer(sorted);
    const auto firstMesh = world.vertices;
    const auto meshOffset = world.vertexOffset;
    if (!firstMesh || world.sortedVertices.size() != mesh.size() ||
        !Renderer::Upload_Dynamic_Vertices(plain, effects.data(), sizeof(effects[0])))
        return false;
    Renderer::Set_Vertex_Buffer(plain);
    const auto firstEffects = world.vertices;
    if (!firstEffects || firstEffects.Get() == firstMesh.Get() || !world.sortedVertices.empty() ||
        !Renderer::Upload_Dynamic_Vertices(positionOnly, positions.data(), sizeof(positions[0])))
        return false;
    Renderer::Set_Vertex_Buffer(positionOnly);
    const auto firstPositions = world.vertices;
    if (!firstPositions ||
        !Renderer::Upload_Dynamic_Vertices(textured, texcoords.data(), sizeof(texcoords[0])) ||
        !Renderer::Upload_Dynamic_Vertices(sorted, mesh.data(), sizeof(mesh[0])))
        return false;
    Renderer::Set_Vertex_Buffer(sorted);
    if (world.vertices.Get() != firstMesh.Get() || world.vertexOffset != meshOffset + mesh.size() ||
        world.sortedVertices.size() != mesh.size())
        return false;

    if (!Renderer::Upload_Dynamic_Vertices(plain, effects.data(), sizeof(effects[0])) ||
        world.streamVertices->Get() != firstEffects.Get() ||
        Renderer::Upload_Dynamic_Vertices(plain, effects.data(), 0) || world.pendingVertices)
        return false;

    // A fifth stride replaces the position-only stream, the least recently used one.
    if (!Renderer::Upload_Dynamic_Vertices(twoTexcoords, detail.data(), sizeof(detail[0])) ||
        !Renderer::Upload_Dynamic_Vertices(positionOnly, positions.data(), sizeof(positions[0])))
        return false;
    return world.streamVertices->Get() != firstPositions.Get() && world.streamedVertexFirst == 0;
}

static bool VerifyDeferredGeometry(unsigned verticesPerBatch, bool drawThirdTriangle = false,
                                   unsigned trianglesPerBatch = 1)
{
    using DX11Backend::LastRendererResult;
    auto &device = DX11Backend::RendererDevice();
    auto &context = *device.ImmediateContext();
    auto &world = device.World();

    Renderer::Begin_Scene();
    Renderer::Clear(true, true, Vector3(0, 0, 0), 1.0f);
    Renderer::Set_World_Identity();
    Renderer::Set_View_Identity();
    Renderer::Set_Lighting(false);
    Renderer::Set_Depth_Test(false);
    Renderer::Set_Depth_Write(false);
    Renderer::Set_Stencil_Enable(false);
    Renderer::Set_Fill_Mode(Renderer::FillMode::Solid);
    Renderer::Set_Cull(Renderer::Cull::None);
    Renderer::Set_Color_Write_Mask(Renderer::ColorWriteRGB | Renderer::ColorWriteAlpha);
    Renderer::Set_Blend_Enable(true);
    Renderer::Set_Source_Blend(Renderer::BlendFactor::SrcAlpha);
    Renderer::Set_Destination_Blend(Renderer::BlendFactor::InvSrcAlpha);
    world.indexBase = 0;
    // Degenerate triangles fill the index upload without contributing color.
    // The last triangle of each batch still tests blend order and index offsets.
    world.sortedIndices.assign(trianglesPerBatch * 3, 0);
    world.sortedIndices[world.sortedIndices.size() - 2] = 1;
    world.sortedIndices.back() = 2;
    world.sortedVertices.assign(verticesPerBatch, {});
    const auto queue = [&](float depth, unsigned color) {
        world.sortedVertices[0] = {-0.75f, -0.75f, depth, 0, 0, 1, color, 0, 0, 0, 0};
        world.sortedVertices[1] = {0, 0.75f, depth, 0, 0, 1, color, 0, 0, 0, 0};
        world.sortedVertices[2] = {0.75f, -0.75f, depth, 0, 0, 1, color, 0, 0, 0, 0};
        return Renderer::Try_Queue_Sorted_Triangles(0, trianglesPerBatch, false);
    };
    // Enqueue in reverse depth order. In the three-draw case, red starts past index 65535.
    if (!queue(0.75f, 0x800000ff) || (drawThirdTriangle && !queue(0.5f, 0x8000ff00)) ||
        !queue(0.25f, 0x80ff0000))
        return false;

    Renderer::Flush_Deferred_Meshes();
    const auto draw = LastRendererResult();
    const auto target = CurrentColorTarget(context);
    std::array<unsigned char, 4> pixel{};
    const bool read = target && ReadColorPixel(context, *target.Get(), device.Width() / 2, device.Height() / 2, pixel);
    Renderer::End_Scene();
    const unsigned vertices = (drawThirdTriangle ? 3 : 2) * verticesPerBatch;
    std::printf("Deferred geometry: %u vertices, %zu bytes, draw 0x%08lx, pixel %u,%u,%u,%u\n",
        vertices, vertices * sizeof(VertexFormatXYZNDUV2), static_cast<unsigned long>(draw),
        unsigned(pixel[0]), unsigned(pixel[1]), unsigned(pixel[2]), unsigned(pixel[3]));
    // Alpha blending distinguishes both missing draws and reversed submission order.
    const int red = drawThirdTriangle ? 32 : 64;
    const int green = drawThirdTriangle ? 64 : 0;
    return draw == S_OK && read && std::abs(int(pixel[0]) - red) <= 1 &&
        std::abs(int(pixel[1]) - green) <= 1 && std::abs(int(pixel[2]) - 128) <= 1;
}

static bool VerifyRendererLifecycle(HWND window, bool warp)
{
    using DX11Backend::LastRendererResult;
    struct ShutdownRenderer { ~ShutdownRenderer() { Renderer::Shutdown(); } } cleanup;
    const int driver = warp ? 1 : 0;
    if (!Check(Renderer::Init(window, false) && Renderer::Is_Render_Thread() && !Renderer::Is_Device_Ready(), "initialize window") ||
        !Check(VerifyDisplayModes(), "enumerate display modes before device creation") ||
        !Check(Renderer::Set_Render_Device(Renderer::Get_Render_Device_Name(driver), 320, 240, 32, 1, true) &&
               Renderer::Get_Render_Device() == driver && Renderer::Prepare_Frame(), "select explicit adapter") ||
        !Check(&Renderer::Get_Render_Device_Desc(-1) == &Renderer::Get_Render_Device_Desc(driver) &&
               !Renderer::Set_Next_Render_Device() && LastRendererResult() == E_NOTIMPL &&
               Renderer::Get_Render_Device() == driver, "preserve selected windowed driver") ||
        !Check(VerifySamplerBindings(), "apply independent sampler states and reject invalid changes") ||
        !Check(!Renderer::Supports_Legacy_Shader_Programs() && !Renderer::Requires_Screen_UV_Bias(), "report DX11 capabilities") ||
        !Check(VerifyFrame(320, 240), "first frame"))
        return false;

    const auto &device = DX11Backend::RendererDevice();
    const auto *identity = device.NativeDevice();
    RECT original = {}, fullscreen = {}, restored = {};
    MONITORINFO display = {};
    display.cbSize = sizeof(display);
    const auto originalStyle = GetWindowLongPtrW(window, GWL_STYLE);
    if (!Check(GetWindowRect(window, &original) &&
               GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &display) &&
               Renderer::Toggle_Windowed() && !Renderer::Is_Windowed() &&
               GetWindowRect(window, &fullscreen) && EqualRect(&fullscreen, &display.rcMonitor) &&
               device.NativeDevice() == identity && VerifyFrame(320, 240),
               "cover the monitor while retaining the render resolution and device") ||
        !Check(Renderer::Toggle_Windowed() && Renderer::Is_Windowed() &&
               GetWindowRect(window, &restored) && EqualRect(&restored, &original) &&
               GetWindowLongPtrW(window, GWL_STYLE) == originalStyle &&
               device.NativeDevice() == identity && VerifyFrame(320, 240),
               "restore the original window and render a frame"))
        return false;

    Renderer::Begin_Scene();
    auto held = CurrentColorTarget(*device.ImmediateContext());
    if (!Check(held && !Renderer::Set_Device_Resolution(512, 288, 32, 1, true) &&
               LastRendererResult() == DXGI_ERROR_INVALID_CALL, "resize with outstanding back-buffer reference"))
        return false;
    held.Reset();
    RECT client = {};
    if (!Check(GetClientRect(window, &client) && client.right == 320 && client.bottom == 240 &&
               VerifyFrame(320, 240), "restore original back buffer and window after failed resize") ||
        !Check(Renderer::Set_Device_Resolution(512, 288, 32, 1, true) && device.NativeDevice() == identity &&
               GetClientRect(window, &client) && client.right == 512 && client.bottom == 288 && VerifyFrame(512, 288),
               "resize and rebuild both targets on the same device"))
        return false;

    Renderer::Apply_Render_State_Changes();
    if (!Check(LastRendererResult() == S_OK && VerifyProgrammedSamplers(), "rebind sampler states after resize"))
        return false;

    ShowWindow(window, SW_MINIMIZE);
    const bool skipped = Renderer::Is_Device_Ready() && !Renderer::Prepare_Frame();
    ShowWindow(window, SW_RESTORE);
    if (!Check(skipped && Renderer::Prepare_Frame() && VerifyFrame(512, 288), "minimize and restore"))
        return false;

    if (!Check(!DX11Backend::ReportRendererResult(DXGI_ERROR_DEVICE_RESET, "simulate renderer device reset") &&
               LastRendererResult() == DXGI_ERROR_DEVICE_RESET && !Renderer::Is_Device_Ready() &&
               !Renderer::Prepare_Frame(), "stop submitting frames after device loss"))
        return false;

    Renderer::Shutdown();
    if (!Check(!Renderer::Is_Device_Ready() && !Renderer::Is_Render_Thread() && Renderer::Get_Render_Device() == -1 &&
               Renderer::Get_Render_Device_Count() == 0 && Renderer::Get_Render_Device_Desc(0).Enumerate_Resolutions().empty() &&
               Renderer::Init(window, false), "release device and refresh display information"))
        return false;
    const bool created = warp ? Renderer::Set_Render_Device(driver, -1, -1, 32, 1, false, false, false) :
        Renderer::Set_Any_Render_Device();
    if (!Check(created && Renderer::Get_Render_Device() == driver && VerifyFrame(512, 288), "restart at the current client size"))
        return false;

    Renderer::Apply_Render_State_Changes();
    D3D11_SAMPLER_DESC fresh = {};
    if (!Check(LastRendererResult() == S_OK && ReadSampler(0, fresh) &&
               fresh.Filter == D3D11_FILTER_MIN_MAG_MIP_POINT && fresh.MaxLOD == 0 &&
               fresh.AddressU == D3D11_TEXTURE_ADDRESS_WRAP, "restore sampler defaults on a fresh device"))
        return false;

    if (!Check(VerifyPipelineBindings(), "bind fixed-function depth, stencil, blend and rasterizer states") ||
        !Check(VerifyAlternatingVertexStreams(), "reuse four vertex strides with correct offsets and evict the least recent stream") ||
        !Check(VerifyDeferredGeometry(3), "sorted translucent triangles") ||
        !Check(VerifyDeferredGeometry(3, false, 11000), "sorted triangles across a 16-bit index chunk") ||
        !Check(VerifyDeferredGeometry(33000), "sorted translucent triangles across the 16-bit vertex limit") ||
        !Check(VerifyDeferredGeometry(33000, true), "sorted triangles with a base vertex beyond 65535"))
        return false;
    std::puts("DX11 fixed-function Renderer states passed: depth, stencil, blend, write mask and rasterizer");
    std::puts("DX11 sampler stages passed: independent state, rejection, resize and fresh device");
    std::puts("DX11 Renderer lifecycle passed: mode selection, borderless toggle, resize rollback, minimize/restore and restart");
    return true;
}

static void RunLifecycleTest(bool warp)
{
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    static constexpr wchar_t className[] = L"GeneralsDX11RendererLifecycleSmoke";
    static const ATOM windowClass = [instance] {
        WNDCLASSW descriptor{};
        descriptor.lpfnWndProc = DefWindowProcW;
        descriptor.hInstance = instance;
        descriptor.lpszClassName = className;
        return RegisterClassW(&descriptor);
    }();
    ASSERT_NE(windowClass, 0);
    const HWND window = CreateWindowW(className, L"DX11 renderer lifecycle test", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 640, 480, nullptr, nullptr, instance, nullptr);
    ASSERT_NE(window, nullptr);
    ShowWindow(window, SW_SHOWNORMAL);
    EXPECT_TRUE(VerifyRendererLifecycle(window, warp));
    DestroyWindow(window);
}

TEST(DX11RendererLifecycle, Hardware)
{
    RunLifecycleTest(false);
}

TEST(DX11RendererLifecycle, Warp)
{
    RunLifecycleTest(true);
}
