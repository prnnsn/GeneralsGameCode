// SPDX-License-Identifier: GPL-3.0-or-later
#include "DX11StartupCheck.h"
#include "WW3D2/Backend/DX11Backend.h"
#include "WW3D2/Backend/DX11FixedFunctionProgram.h"
#include "WW3D2/Backend/DX11FixedFunctionStates.h"
#include "WW3D2/Backend/DX11ImmutableBuffer.h"
#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/Backend/DX11TextureFormat.h"
#include "WW3D2/Backend/DX11TextureLoadDevice.h"
#include "WW3D2/Backend/DX11W3DSurface.h"
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/RenderReadback.h"
#include "WW3D2/ddsfile.h"
#include "WW3D2/missingtexture.h"
#include "WW3D2/render2d.h"
#include "WW3D2/texture.h"
#include "WWLib/ref_ptr.h"
#include "WWMath/vector2i.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

using Microsoft::WRL::ComPtr;

static int StartupFailure(const char *operation, HRESULT result)
{
    std::fprintf(stderr, "DX11 startup check: %s failed (0x%08lx)\n",
                 operation, static_cast<unsigned long>(result));
    return 1;
}

static HRESULT VerifyTexturedPixels(const DX11Backend::Device &device)
{
    RenderReadback::Image frame;
    const HRESULT result = device.ReadBackBuffer(frame);
    if (FAILED(result))
        return result;
    if (frame.format != WW3D_FORMAT_A8R8G8B8 || frame.width != device.Width() || frame.height != device.Height() ||
        frame.width < 4 || frame.height < 4 || frame.rowPitch != frame.width * 4)
        return E_FAIL;

    const UINT sampleX[] = {frame.width / 4, frame.width - 1 - frame.width / 4};
    const UINT sampleY[] = {frame.height / 4, frame.height - 1 - frame.height / 4};
    constexpr unsigned char expected[][4] = {
        {121, 27, 9, 191}, {16, 197, 83, 255}, {73, 149, 211, 255}, {135, 135, 135, 255}
    };
    const int tolerance[] = {1, 0, 0, 1};
    std::vector<unsigned char> rgb(std::size_t(frame.width) * frame.height * 3);
    if (!RenderReadback::ConvertTo24Bit(frame, rgb.data(), rgb.size()))
        return E_FAIL;

    for (unsigned i = 0; i < 4; ++i)
    {
        const UINT x = sampleX[i % 2];
        const UINT y = sampleY[i / 2];
        const auto *actual = rgb.data() + (std::size_t(y) * frame.width + x) * 3;
        const auto alpha = frame.bytes[std::size_t(y) * frame.rowPitch + 4 * x + 3];
        bool matches = std::abs(int(alpha) - int(expected[i][3])) <= tolerance[i];
        for (unsigned channel = 0; channel < 3; ++channel)
            matches &= std::abs(int(actual[channel]) - int(expected[i][channel])) <= tolerance[i];
        if (!matches)
        {
            std::fprintf(stderr, "2D sample %u actual RGBA %u %u %u %u\n", i,
                         unsigned(actual[0]), unsigned(actual[1]), unsigned(actual[2]), unsigned(alpha));
            return E_FAIL;
        }
    }

    // Two padded RGB565 rows, captured to a bottom-up padded BGR buffer.
    const RenderReadback::Image rgb565 = {2, 2, 6, {0, 248, 224, 7, 0, 0, 31, 0, 255, 255}, WW3D_FORMAT_R5G6B5};
    unsigned char bgr[16];
    constexpr unsigned char expectedBgr[] = {248, 0, 0, 248, 252, 248, 0, 0, 0, 0, 248, 0, 252, 0, 0, 0};
    if (!RenderReadback::ConvertTo24Bit(rgb565, bgr, sizeof(bgr), true, true, nullptr, 8) ||
        std::memcmp(bgr, expectedBgr, sizeof(bgr)) != 0 ||
        RenderReadback::ConvertTo24Bit(rgb565, bgr, sizeof(bgr) - 1, true, true, nullptr, 8))
        return E_FAIL;
    std::puts("DX11 back-buffer readback, RGB conversion and padded RGB565 conversion passed");
    return S_OK;
}

static HRESULT DrawW3DTexture(const DX11Backend::Device &device, TextureClass &texture)
{
    const RectClass range(0.0f, 0.0f, 2.0f, 2.0f);
    const RectClass firstTexel(0.0f, 0.0f, 0.5f, 1.0f);
    const RectClass secondTexel(0.5f, 0.0f, 1.0f, 1.0f);
    Render2DClass quads[5];
    for (auto &quad : quads)
    {
        quad.Set_Coordinate_Range(range);
        quad.Set_Z_Value(0.5f);
    }
    quads[0].Add_Quad(RectClass(0, 0, 1, 1), firstTexel, 0x80ffffffu);
    quads[0].Get_Shader()->Set_Alpha_Test(ShaderClass::ALPHATEST_ENABLE);
    quads[1].Add_Quad(RectClass(1, 0, 2, 1), secondTexel, 0xff80ffffu);
    quads[1].Enable_Alpha(false);
    quads[2].Add_Quad(RectClass(0, 1, 1, 2), firstTexel, 0xff4995d3u);
    quads[2].Enable_Alpha(false);
    quads[2].Enable_Texturing(false);
    quads[3].Add_Quad(RectClass(1, 1, 2, 2), secondTexel);
    quads[3].Enable_Grayscale(true);
    quads[4].Add_Quad(RectClass(0, 1, 1, 2), secondTexel, 0x40ffffffu);
    quads[4].Enable_Alpha(false);
    quads[4].Get_Shader()->Set_Alpha_Test(ShaderClass::ALPHATEST_ENABLE);

    Render2DTriangles firstBatch;
    if (!quads[0].Get_Triangle_Batch(firstBatch))
        return E_FAIL;
    const RenderViewport viewport = {0, 0, device.Width(), device.Height(), 0.0f, 1.0f};
    auto warmup = *quads[0].Get_Shader();
    warmup.Set_Color_Mask(ShaderClass::COLOR_WRITE_DISABLE);
    // Exceed the initial stream space without changing the back-buffer color.
    for (unsigned i = 0; i < 16; ++i)
    {
        const HRESULT result = device.Draw2D(firstBatch, viewport, warmup, &texture, false);
        if (FAILED(result))
            return result;
    }
    const unsigned short invalidIndices[] = {0, 1, 4};
    auto rejected = firstBatch;
    rejected.indices = invalidIndices;
    rejected.index_count = 3;
    if (device.Draw2D(rejected, viewport, *quads[0].Get_Shader(), &texture, false) != E_INVALIDARG)
        return E_FAIL;

    auto fog = *quads[0].Get_Shader();
    fog.Set_Fog_Func(ShaderClass::FOG_ENABLE);
    if (device.Draw2D(firstBatch, viewport, fog, &texture, false) != E_NOTIMPL)
        return E_FAIL;
    auto invalidViewport = viewport;
    invalidViewport.width = 0;
    if (device.Draw2D(firstBatch, invalidViewport, *quads[0].Get_Shader(), &texture, false) != E_INVALIDARG)
        return E_FAIL;
    for (unsigned index = 0; index < 5; ++index)
    {
        Render2DTriangles batch;
        if (!quads[index].Get_Triangle_Batch(batch))
            return E_FAIL;
        const HRESULT result = device.Draw2D(batch, viewport, *quads[index].Get_Shader(), &texture, index == 3);
        if (FAILED(result))
            return result;
    }
    return VerifyTexturedPixels(device);
}

static HRESULT CheckW3DTexture(const DX11Backend::Device &device)
{
    TextureClass texture(1, 1, MIP_LEVELS_1);
    DX11Textures::StagedTexture2D staged;
    constexpr unsigned char texels[] = {17, 53, 241, 255, 83, 197, 31, 255};
    HRESULT result = staged.Allocate(2, 1, WW3D_FORMAT_A8R8G8B8, 1);
    if (FAILED(result))
        return result;
    unsigned char *data = nullptr;
    unsigned pitch = 0;
    if (staged.Map(&data, &pitch, 1) != 1 || pitch < sizeof(texels))
        return E_FAIL;
    std::memcpy(data, texels, sizeof(texels));
    if (!staged.Unmap(&data, &pitch, 1))
        return E_FAIL;

    result = DX11Textures::PublishW3DTexture2D(*device.NativeDevice(), staged, texture);
    if (FAILED(result))
        return result;
    if (DX11Textures::PublishW3DTexture2D(*device.NativeDevice(), staged, texture) != E_UNEXPECTED ||
        texture.Peek_D3D_Base_Texture() || !texture.Is_Initialized() || texture.Get_Width() != 2 ||
        texture.Get_Height() != 1 || texture.Get_Texture_Format() != WW3D_FORMAT_A8R8G8B8)
        return E_FAIL;

    result = DrawW3DTexture(device, texture);
    auto &context = *device.ImmediateContext();
    ID3D11ShaderResourceView *empty = nullptr;
    context.PSSetShaderResources(0, 1, &empty);
    texture.Invalidate();
    if (texture.Is_Initialized() || DX11Textures::BindW3DTexture2D(context, 0, texture) != E_INVALIDARG)
        return E_FAIL;
    return result;
}

static HRESULT VerifyPackedMips(ID3D11Device &device, ID3D11DeviceContext &context,
                                const TextureClass &texture, const RenderTextures::PackedDDSData &packed,
                                const RenderTextures::Texture2DDesc &desc)
{
    auto *view = static_cast<ID3D11ShaderResourceView *>(
        texture.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
    if (!view)
        return E_UNEXPECTED;

    ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> texture2D;
    HRESULT result = resource.As(&texture2D);
    if (FAILED(result))
        return result;

    D3D11_TEXTURE2D_DESC native = {};
    texture2D->GetDesc(&native);
    if (native.Width != desc.width || native.Height != desc.height || native.MipLevels != desc.mip_levels ||
        native.Format != DX11Textures::NativeTextureFormat(desc.format))
        return E_FAIL;

    native.Usage = D3D11_USAGE_STAGING;
    native.BindFlags = native.MiscFlags = 0;
    native.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> readback;
    result = device.CreateTexture2D(&native, nullptr, readback.GetAddressOf());
    if (FAILED(result))
        return result;

    context.CopyResource(readback.Get(), texture2D.Get());
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        D3D11_MAPPED_SUBRESOURCE mapped = {};
        result = context.Map(readback.Get(), level, D3D11_MAP_READ, 0, &mapped);
        if (FAILED(result))
            return result;

        const auto &mip = packed.mips[level];
        const auto *actual = static_cast<const unsigned char *>(mapped.pData);
        const auto *expected = packed.bytes.get() + mip.offset;
        bool matches = mapped.RowPitch >= mip.layout.row_bytes;
        for (unsigned row = 0; matches && row < mip.layout.row_count; ++row)
            matches = std::memcmp(actual + row * mapped.RowPitch, expected + row * mip.layout.row_bytes,
                                  mip.layout.row_bytes) == 0;
        context.Unmap(readback.Get(), level);
        if (!matches)
            return E_FAIL;
    }
    return S_OK;
}

static bool HasMissingTexture(const TextureClass &texture)
{
    return texture.Is_Initialized() && texture.Get_Width() == MissingTexture::Width &&
           texture.Get_Height() == MissingTexture::Height && texture.Get_Texture_Format() == WW3D_FORMAT_A8R8G8B8 &&
           texture.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11) && !texture.Peek_D3D_Base_Texture();
}

static HRESULT CheckStockDDS(const DX11Backend::Device &device, const char *path)
{
    DX11Textures::LoadDevice loader(device);
    if (!loader.Supports_Block_Compression() || !loader.Supports_Format(WW3D_FORMAT_A8R8G8B8) ||
        loader.Supports_Format(WW3D_FORMAT_UNKNOWN))
        return E_FAIL;
    TextureClass texture(path, path);
    TextureLoadTaskClass task(loader);
    task.Init(&texture, TextureLoadTaskClass::TASK_LOAD, TextureLoadTaskClass::PRIORITY_HIGH);
    if (!task.Begin_Load())
    {
        task.Apply_Missing_Texture();
        if (!HasMissingTexture(texture))
            return E_UNEXPECTED;
        std::puts("Missing DDS published the DX11 fallback texture");
        return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES ? HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND) : E_FAIL;
    }

    bool decoded = false;
    std::thread worker([&] { decoded = task.Load(); });
    worker.join();
    task.End_Load();
    if (!decoded || !texture.Is_Initialized() || task.Get_State() != TextureLoadTaskClass::STATE_LOAD_COMPLETE)
        return E_FAIL;

    const RenderTextures::Texture2DDesc desc = {task.Get_Width(), task.Get_Height(), task.Get_Mip_Level_Count(), task.Get_Format()};
    const DDSFileClass file(path, task.Get_Reduction());
    RenderTextures::PackedDDSData packed;
    if (file.Try_Read_Packed_2D(desc.format, desc.width, desc.height, desc.mip_levels, packed) !=
        DDSFileClass::PackedLoadResult::Loaded)
        return E_INVALIDARG;

    RenderTextures::MipLayout layout = {};
    for (unsigned level = 0; level < desc.mip_levels; ++level)
    {
        const auto &expected = packed.mips[level].layout;
        if (!loader.Try_Describe_Mip(texture, level, layout) || layout.width != expected.width ||
            layout.height != expected.height || layout.row_bytes != expected.row_bytes ||
            layout.row_count != expected.row_count)
            return E_FAIL;
    }
    if (loader.Try_Describe_Mip(texture, desc.mip_levels, layout) || layout.width != packed.mips[desc.mip_levels - 1].layout.width)
        return E_FAIL;

    const HRESULT result = VerifyPackedMips(*device.NativeDevice(), *device.ImmediateContext(), texture, packed, desc);
    if (FAILED(result))
        return result;
    std::printf("Stock W3D DDS %s (%ux%u, %u mips) matched GPU readback byte for byte after a W3D load task\n",
                path, desc.width, desc.height, desc.mip_levels);

    TextureClass unreadable(path, path);
    TextureLoadTaskClass failed(loader);
    failed.Init(&unreadable, TextureLoadTaskClass::TASK_LOAD, TextureLoadTaskClass::PRIORITY_HIGH);
    if (!failed.Begin_Load())
        return E_FAIL;
    unreadable.Set_Full_Path("w3d-diagnostics-unavailable-after-begin.dds");
    const bool unexpectedDecode = failed.Load();
    failed.End_Load();
    if (unexpectedDecode || !HasMissingTexture(unreadable))
        return E_FAIL;
    std::puts("W3D decode failure after staging published the DX11 fallback texture");

    TextureClass secondMissing(1, 1, MIP_LEVELS_ALL);
    DX11Textures::LoadDevice secondAdapter(device);
    secondAdapter.Apply_Missing(secondMissing);
    if (!HasMissingTexture(secondMissing) ||
        secondMissing.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11) !=
        unreadable.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11))
        return E_FAIL;
    std::puts("W3D DX11 mip descriptors and shared device fallback passed");
    return S_OK;
}

static HRESULT VerifyW3DTargets(DX11Backend::Device &device)
{
    auto &gpu = *device.NativeDevice();
    constexpr auto format = WW3D_FORMAT_A8R8G8B8;
    constexpr unsigned width = 17, height = 11;
    ComPtr<ID3D11Texture2D> target, wrongDepth;
    HRESULT result = DX11Targets::CreateColor(gpu, {width, height, format, 1}, target);
    if (SUCCEEDED(result))
        result = DX11Targets::CreateDepth(gpu, {width, height + 1, WW3D_ZFORMAT_D24S8, 1}, wrongDepth);
    if (FAILED(result))
        return result;

    ComPtr<ID3D11ShaderResourceView> sampled;
    result = gpu.CreateShaderResourceView(target.Get(), nullptr, sampled.GetAddressOf());
    if (FAILED(result))
        return result;
    auto *srv = sampled.Get();
    device.ImmediateContext()->PSSetShaderResources(0, 1, &srv);
    if (device.SetTarget(*target.Get(), wrongDepth.Get()) != E_INVALIDARG ||
        device.ActiveTargets().color.Get() != device.BackBuffer())
        return E_FAIL;
    result = device.SetTarget(*target.Get());
    if (FAILED(result))
        return result;
    ComPtr<ID3D11ShaderResourceView> bound;
    device.ImmediateContext()->PSGetShaderResources(0, 1, bound.GetAddressOf());
    if (bound || device.ActiveTargets().color.Get() != target.Get() ||
        device.ActiveTargets().viewport.Width != width || device.ActiveTargets().viewport.Height != height)
        return E_FAIL;

    const float color[] = {1, 0, 0, 1};
    result = device.Clear(color, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0);
    if (SUCCEEDED(result))
        result = device.RestoreDefaultTarget();
    if (FAILED(result))
        return result;

    auto surface = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(DX11Textures::MakeW3DMipSurface(device, *target.Get(), 0, format));
    if (!surface.Peek() || DX11Textures::MakeW3DMipSurface(device, *target.Get(), 1, format))
        return E_FAIL;

    const Vector2i start(1, 1), end(2, 2);
    int pitch;
    auto *pixel = static_cast<unsigned char *>(surface->Lock(&pitch, start, end));
    constexpr unsigned char red[] = {0, 0, 255, 255}, blue[] = {255, 0, 0, 255};
    if (!pixel || pitch != sizeof(red) || std::memcmp(pixel, red, sizeof(red)) != 0)
        return E_FAIL;
    std::memcpy(pixel, blue, sizeof(blue));
    if (!surface->Try_Unlock())
        return E_FAIL;

    const auto *pixels = static_cast<const unsigned char *>(surface->Lock_Read_Only(&pitch));
    if (!pixels || std::memcmp(pixels, red, sizeof(red)) != 0 ||
        std::memcmp(pixels + pitch + sizeof(red), blue, sizeof(blue)) != 0 || !surface->Try_Unlock())
        return E_FAIL;

    ComPtr<ID3D11Texture2D> blank;
    result = DX11Textures::CreateBlankTexture2D(gpu, {4, 4, 3, format}, blank);
    if (FAILED(result))
        return result;
    surface = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(DX11Textures::MakeW3DMipSurface(device, *blank.Get(), 2, format));
    if (!surface.Peek())
        return E_FAIL;
    pixels = static_cast<const unsigned char *>(surface->Lock_Read_Only(&pitch));
    constexpr unsigned char zero[] = {0, 0, 0, 0};
    if (!pixels || pitch != sizeof(zero) || std::memcmp(pixels, zero, sizeof(zero)) != 0 || !surface->Try_Unlock())
        return E_FAIL;

    std::puts("DX11 offscreen targets, rejected depth, surface region write and procedural mips passed");
    return S_OK;
}

static HRESULT VerifyWorldDraw(DX11Backend::Device &device)
{
    using namespace RenderBuffers;
    using DX11FixedFunction::ClipSpace2DLayout;
    using DX11FixedFunction::ClipSpace2DVertex;
    constexpr ClipSpace2DVertex vertices[] = {
        {{0, 0, 0}, 0, {0, 0}},
        {{-0.8f, -0.8f, 0.25f}, 0xffffffff, {0.25f, 0.5f}},
        {{0.8f, -0.8f, 0.25f}, 0xffffffff, {0.25f, 0.5f}},
        {{0, 0.8f, 0.25f}, 0xffffffff, {0.25f, 0.5f}}
    };
    constexpr unsigned short indices[] = {99, 0, 1, 2};
    const BufferDesc vb = {Role::Vertex, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
        4, sizeof(vertices[0]), IndexFormat::Absent, ClipSpace2DLayout};
    const BufferDesc ib = {Role::Index, Storage::Gpu, Update::Immutable, Recreation::Regenerate,
        4, sizeof(indices[0]), IndexFormat::UInt16, {}};
    ComPtr<ID3D11Buffer> vertexBuffer, indexBuffer;
    auto &gpu = *device.NativeDevice();
    HRESULT result = DX11Buffers::CreateImmutableBuffer(gpu, vb, vertices, sizeof(vertices), vertexBuffer);
    if (SUCCEEDED(result))
        result = DX11Buffers::CreateImmutableBuffer(gpu, ib, indices, sizeof(indices), indexBuffer);
    if (FAILED(result))
        return result;

    constexpr unsigned char texels[] = {31, 123, 241, 255, 0, 0, 0, 0};
    const DX11Textures::MipSource source = {texels, sizeof(texels), sizeof(texels)};
    DX11Textures::SampledTexture2D texture;
    result = texture.Create(gpu, {2, 1, 1, WW3D_FORMAT_A8R8G8B8}, &source, 1);
    if (FAILED(result))
        return result;
    auto &states = device.StateCache();
    result = states.SetTexture(0, texture.View());
    if (FAILED(result))
        return result;
    states.RequestedPipeline().rasterizer.cull = Renderer::Cull::None;

    auto &world = device.World();
    world.vertices = vertexBuffer;
    world.indices = indexBuffer;
    world.layout = ClipSpace2DLayout;
    world.vertexCount = world.indexCount = 4;
    world.vertexOffset = world.indexOffset = 1;
    world.constants.transforms.world[0][3] = 0.125f;
    world.stages.primary = DX11FixedFunction::PrimaryColor::Scale;
    result = device.DrawWorld(Topology::TriangleList, 0, 1, 0, 3);
    if (FAILED(result))
        return result;

    RenderReadback::Image frame;
    result = device.ReadBackBuffer(frame);
    if (FAILED(result))
        return result;
    const auto *center = frame.bytes.data() + frame.rowPitch * (frame.height / 2) + 4 * (frame.width / 2);
    if (std::memcmp(center, texels, 4) != 0)
        return E_FAIL;
    states.SetTexture(0, nullptr);
    world = {};
    std::puts("DX11 indexed world draw passed: transformed textured triangle and nonzero offsets");
    const float black[] = {0, 0, 0, 1};
    return device.Clear(black, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0);
}

static HRESULT VerifyResolvedTriangle(DX11Backend::Device &device)
{
    const float black[] = {0, 0, 0, 1};
    HRESULT result = device.BeginFrame();
    if (SUCCEEDED(result))
        result = device.Clear(black, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0);
    if (FAILED(result))
        return result;

    const Vector2 positions[] = {{-0.75f, 0.75f}, {0.75f, 0.75f}, {-0.75f, -0.75f}};
    const Vector2 uv[] = {{0, 0}, {0, 0}, {0, 0}};
    const unsigned long colors[] = {0xffffffff, 0xffffffff, 0xffffffff};
    const unsigned short indices[] = {0, 1, 2};
    const Render2DTriangles triangle = {positions, uv, colors, indices, 3, 3, 0.5f};
    const RenderViewport viewport = {0, 0, device.Width(), device.Height(), 0, 1};
    ShaderClass shader = Render2DClass::Get_Default_Shader();
    shader.Set_Texturing(ShaderClass::TEXTURING_DISABLE);
    shader.Set_Cull_Mode(ShaderClass::CULL_MODE_DISABLE);
    result = device.Draw2D(triangle, viewport, shader, nullptr, false);
    if (FAILED(result))
        return result;

    RenderReadback::Image frame;
    result = device.ReadBackBuffer(frame);
    if (FAILED(result))
        return result;
    if (frame.format != WW3D_FORMAT_A8R8G8B8 || frame.width != device.Width() || frame.height != device.Height())
        return E_FAIL;

    unsigned blackPixels = 0, whitePixels = 0, edgePixels = 0;
    for (unsigned y = 0; y < frame.height; ++y)
    {
        const auto *row = frame.bytes.data() + std::size_t(y) * frame.rowPitch;
        for (unsigned x = 0; x < frame.width; ++x)
        {
            const unsigned channel = row[4 * x];
            blackPixels += channel == 0;
            whitePixels += channel == 255;
            edgePixels += channel > 0 && channel < 255;
        }
    }
    std::printf("DX11 MSAA %ux at %ux%u: %u resolved edge pixels\n",
                device.SampleCount(), frame.width, frame.height, edgePixels);
    return blackPixels && whitePixels && (edgePixels > 0) == (device.SampleCount() > 1) ? S_OK : E_FAIL;
}

static HRESULT VerifySampleCounts(const DX11Backend::Device &device, unsigned active, unsigned present)
{
    if (!device.ActiveTargets().color || !device.ActiveTargets().depth || !device.BackBuffer())
        return E_FAIL;
    D3D11_TEXTURE2D_DESC color = {}, depth = {}, swap = {};
    device.ActiveTargets().color->GetDesc(&color);
    device.ActiveTargets().depth->GetDesc(&depth);
    device.BackBuffer()->GetDesc(&swap);
    return color.SampleDesc.Count == active && depth.SampleDesc.Count == active &&
        color.SampleDesc.Quality == depth.SampleDesc.Quality && swap.SampleDesc.Count == present ? S_OK : E_FAIL;
}

static HRESULT VerifyMSAATargetSwitchAndResize(DX11Backend::Device &device, UINT width, UINT height)
{
    ComPtr<ID3D11Texture2D> texture;
    HRESULT result = DX11Targets::CreateColor(*device.NativeDevice(), {width, height, WW3D_FORMAT_A8R8G8B8, 1}, texture);
    if (FAILED(result))
        return result;
    const unsigned samples = device.SampleCount();
    if (samples > 1 && device.SetTarget(*texture.Get(), device.ActiveTargets().depth.Get()) != E_INVALIDARG)
        return E_FAIL;
    result = device.SetTarget(*texture.Get());
    if (FAILED(result) || device.IsRenderingToBackBuffer() || FAILED(VerifySampleCounts(device, 1, 1)))
        return E_FAIL;
    const float red[] = {1, 0, 0, 1};
    result = device.Clear(red, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1, 0);
    if (FAILED(result))
        return result;
    result = device.RestoreDefaultTarget();
    if (FAILED(result) || !device.IsRenderingToBackBuffer() || FAILED(VerifySampleCounts(device, samples, 1)))
        return E_FAIL;

    RenderReadback::Image frame;
    result = device.ReadBackBuffer(frame);
    if (FAILED(result))
        return result;
    if (frame.bytes[2] != 0)
        return E_FAIL;

    // Holding a DXGI buffer reference makes ResizeBuffers reject the resize.
    ComPtr<ID3D11Texture2D> held = device.BackBuffer();
    if (device.Resize(width + 16, height + 8).code != DXGI_ERROR_INVALID_CALL ||
        device.Width() != width || device.Height() != height || FAILED(VerifySampleCounts(device, samples, 1)))
        return E_FAIL;
    result = VerifyResolvedTriangle(device);
    if (FAILED(result))
        return result;
    held.Reset();

    result = device.Resize(width + 16, height + 8).code;
    if (FAILED(result) || device.Width() != width + 16 || device.Height() != height + 8 ||
        FAILED(VerifySampleCounts(device, samples, 1)))
        return E_FAIL;
    return VerifyResolvedTriangle(device);
}

static HRESULT VerifyWindowMSAA(HWND window, bool warp)
{
    constexpr UINT width = 64, height = 64;
    constexpr unsigned modes[] = {0, 2, 4, 8};
    for (unsigned requested : modes)
    {
        DX11Backend::Device device;
        const auto initialized = device.Initialize(window, width, height, warp, false, requested);
        if (FAILED(initialized.code))
        {
            StartupFailure(initialized.failedOperation, initialized.code);
            return initialized.code;
        }
        const unsigned samples = device.SampleCount();
        std::printf("DX11 MSAA request %ux, active %ux\n", requested, samples);
        if ((samples != 1 && samples != 2 && samples != 4 && samples != 8) ||
            (samples > 1 && samples > requested) || FAILED(VerifySampleCounts(device, samples, 1)))
            return E_FAIL;
        HRESULT result = VerifyResolvedTriangle(device);
        if (SUCCEEDED(result) && (requested == 0 || requested == 4))
            result = VerifyMSAATargetSwitchAndResize(device, width, height);
        if (FAILED(result))
            return result;
        result = device.Present(0);
        if (result != S_OK)
            return FAILED(result) ? result : E_FAIL;
    }

    std::puts("DX11 window MSAA resolve, offscreen isolation, resize and rollback passed");
    return S_OK;
}

int RunDX11StartupCheck(HWND window, bool warp, bool injectFailure, const char *legacyDDS)
{
    RECT client = {};
    if (!GetClientRect(window, &client) || client.right <= 0 || client.bottom <= 0)
        return StartupFailure("get window size", E_FAIL);

    const auto width = static_cast<UINT>(client.right);
    const auto height = static_cast<UINT>(client.bottom);
    const char *driver = warp ? "WARP" : "hardware";
    std::printf("Zero Hour DX11 startup check (%s, %ux%u)\n", driver, width, height);

    DX11Backend::Device device;
    const auto initialized = device.Initialize(window, width, height, warp);
    if (FAILED(initialized.code))
        return StartupFailure(initialized.failedOperation, initialized.code);

    HRESULT result = device.BeginFrame();
    if (FAILED(result))
        return StartupFailure("begin frame", result);

    const float clearColor[] = {0.0f, 0.0f, 0.0f, 1.0f};
    result = device.Clear(clearColor, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    if (FAILED(result))
        return StartupFailure("clear targets", result);

    result = VerifyW3DTargets(device);
    if (FAILED(result))
        return StartupFailure("verify DX11 targets and W3D surface writes", result);

    result = VerifyWorldDraw(device);
    if (FAILED(result))
        return StartupFailure("draw and verify DX11 indexed world geometry", result);

    result = CheckW3DTexture(device);
    if (FAILED(result))
        return StartupFailure("publish, bind and verify a W3D 2D texture", result);
    std::puts("W3D texture publication, rejected replacement, four back-buffer pixels and invalidation passed");
    std::puts("W3D Render2D streaming, blend, alpha test, diffuse and grayscale passed");

    if (legacyDDS)
    {
        result = CheckStockDDS(device, legacyDDS);
        if (FAILED(result))
            return StartupFailure("read, publish and verify stock W3D DDS", result);
    }

    result = injectFailure ? E_ABORT : device.Present(0);
    if (result != S_OK)
        return StartupFailure(injectFailure ? "injected failure before Present" : "Present", result);

    const auto featureLevel = device.FeatureLevel();
    device.Shutdown();
    result = VerifyWindowMSAA(window, warp);
    if (FAILED(result))
        return StartupFailure("verify DX11 window multisampling", result);

    std::printf("DX11 startup check passed (feature level 0x%x, Present S_OK)\n",
                static_cast<unsigned int>(featureLevel));
    return 0;
}
