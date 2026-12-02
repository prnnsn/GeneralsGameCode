// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11RendererLifecycle.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/boxrobj.h"
#include "WW3D2/pointgr.h"
#include "WW3D2/rddesc.h"
#include "WW3D2/render2d.h"
#include "WW3D2/shattersystem.h"
#include "WW3D2/textureloader.h"
#include "WW3D2/vertmaterial.h"
#include "WW3D2/ww3d.h"
#include "WWMath/vector3.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
constexpr const char *deviceNames[] = {"Direct3D 11", "Direct3D 11 WARP"};
constexpr int deviceCount = sizeof(deviceNames) / sizeof(deviceNames[0]);

enum class DeviceLossTest { Disabled, Menu, World };

struct RendererState
{
    DX11Backend::Device device;
    HWND window = nullptr;
    DWORD thread = 0;
    int adapter = -1;
    int interval = 0;
    unsigned requestedSamples = 0;
    HRESULT lastResult = E_UNEXPECTED;
    HRESULT deviceLoss = S_OK;
    DeviceLossTest lossTest = DeviceLossTest::Disabled;
    bool windowed = true;
    DWORD windowedStyle = 0;
    RECT windowedBounds = {};
    bool reportedUI = false;
    bool reportedWorldAndUI = false;
    unsigned worldAndUIFrames = 0;
    RenderDeviceDescClass descriptions[deviceCount];
};

RendererState state;
void (*deviceLossHandler)(HRESULT) = nullptr;

bool EnvEnabled(const char *variable)
{
    const char *value = std::getenv(variable);
    return value && std::strcmp(value, "1") == 0;
}

bool Report(HRESULT result, const char *operation)
{
    if (FAILED(state.deviceLoss))
        return false;
    state.lastResult = result;
    if (SUCCEEDED(result))
        return true;

    auto *device = state.device.NativeDevice();
    const HRESULT reason = device && state.device.IsRenderThread() ? device->GetDeviceRemovedReason() : S_OK;
    if (FAILED(reason) || result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET ||
        result == DXGI_ERROR_DEVICE_HUNG || result == DXGI_ERROR_DRIVER_INTERNAL_ERROR)
    {
        state.deviceLoss = FAILED(reason) ? reason : result;
        state.lastResult = state.deviceLoss;
        std::fprintf(stderr, "DX11 Renderer: device lost during %s (operation 0x%08lx, removal reason 0x%08lx)\n",
                     operation, static_cast<unsigned long>(result), static_cast<unsigned long>(reason));
        if (deviceLossHandler)
            deviceLossHandler(state.deviceLoss);
    }
    else
        std::fprintf(stderr, "DX11 Renderer: %s failed (0x%08lx)\n", operation, static_cast<unsigned long>(result));
    return false;
}

bool SetWindowBounds(HWND window, const RECT &rect, UINT flags)
{
    return SetWindowPos(window, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                        flags | SWP_NOZORDER | SWP_NOACTIVATE) != FALSE;
}

bool SetWindowFrame(HWND window, DWORD style, const RECT &rect)
{
    SetLastError(ERROR_SUCCESS);
    if (!SetWindowLongPtrW(window, GWL_STYLE, style) && GetLastError() != ERROR_SUCCESS)
        return false;
    return SetWindowBounds(window, rect, SWP_FRAMECHANGED);
}

bool SizeWindowFrame(HWND window, DWORD style, DWORD extended, int width, int height, RECT &bounds)
{
    RECT client = {0, 0, width, height};
    if (!AdjustWindowRectEx(&client, style, GetMenu(window) != nullptr, extended))
        return false;
    bounds.right = bounds.left + (client.right - client.left);
    bounds.bottom = bounds.top + (client.bottom - client.top);
    return true;
}
}

DX11Backend::Device &DX11Backend::RendererDevice()
{
    return state.device;
}

HRESULT DX11Backend::LastRendererResult()
{
    return state.lastResult;
}

bool DX11Backend::ReportRendererResult(HRESULT result, const char *operation)
{
    return Report(result, operation);
}

void DX11Backend::SetDeviceLossHandler(void (*handler)(HRESULT reason))
{
    deviceLossHandler = handler;
}

bool Renderer::Init(void *window, bool lite)
{
    if (state.window || !IsWindow(static_cast<HWND>(window)))
        return Report(E_INVALIDARG, "initialize renderer window");
    if (lite)
        return Report(E_NOTIMPL, "initialize without the game device");

    const auto hwnd = static_cast<HWND>(window);
    MONITORINFOEXW monitor = {};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR display = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    const wchar_t *displayName = GetMonitorInfoW(display, &monitor) ? monitor.szDevice : nullptr;

    RenderDeviceDescClass desktop;
    for (DWORD index = 0; ; ++index)
    {
        DEVMODEW mode = {};
        mode.dmSize = sizeof(mode);
        if (!EnumDisplaySettingsW(displayName, index, &mode))
            break;
        if (mode.dmBitsPerPel == 32 && mode.dmPelsWidth && mode.dmPelsHeight &&
            mode.dmPelsWidth <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION &&
            mode.dmPelsHeight <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
            desktop.add_resolution(mode.dmPelsWidth, mode.dmPelsHeight, 32);
    }

    // Both driver profiles use the display that owns the game window.
    for (int adapter = 0; adapter < deviceCount; ++adapter)
    {
        state.descriptions[adapter] = desktop;
        state.descriptions[adapter].set_device_name(deviceNames[adapter]);
    }
    state.window = hwnd;
    state.thread = GetCurrentThreadId();
    const char *test = std::getenv("RTS_DX11_TEST_DEVICE_REMOVAL");
    if (test && std::strcmp(test, "1") == 0)
        state.lossTest = DeviceLossTest::Menu;
    else if (test && std::strcmp(test, "world") == 0)
        state.lossTest = DeviceLossTest::World;
    return Report(S_OK, nullptr);
}

void Renderer::Shutdown()
{
    if (state.adapter >= 0)
    {
        TextureLoader::Deinit();
        ShatterSystem::Shutdown();
        PointGroupClass::_Shutdown();
        VertexMaterialClass::Shutdown();
        BoxRenderObjClass::Shutdown();
    }
    DX11Backend::DiscardDeferredMeshes();
    state.device.Shutdown();
    state.window = nullptr;
    state.thread = 0;
    state.adapter = -1;
    state.interval = 0;
    state.requestedSamples = 0;
    state.windowed = true;
    state.windowedStyle = 0;
    state.windowedBounds = {};
    state.lastResult = E_UNEXPECTED;
    state.deviceLoss = S_OK;
    state.lossTest = DeviceLossTest::Disabled;
    state.reportedUI = state.reportedWorldAndUI = false;
    state.worldAndUIFrames = 0;
    for (auto &description : state.descriptions)
        description = {};
}

bool Renderer::Requires_Screen_UV_Bias() { return false; }
bool Renderer::Supports_Legacy_Shader_Programs() { return false; }
bool Renderer::Is_Render_Thread() { return state.thread && state.thread == GetCurrentThreadId(); }

const char *Renderer::Get_Render_Device_Name(int device)
{
    return device >= 0 && device < deviceCount ? deviceNames[device] : nullptr;
}

int Renderer::Get_Render_Device_Count() { return state.window ? deviceCount : 0; }

const RenderDeviceDescClass &Renderer::Get_Render_Device_Desc(int adapter)
{
    static const RenderDeviceDescClass empty;
    if (adapter == -1)
        adapter = state.adapter < 0 ? 0 : state.adapter;
    return adapter >= 0 && adapter < Get_Render_Device_Count() ? state.descriptions[adapter] : empty;
}

int Renderer::Get_Render_Device()
{
    return state.adapter;
}

bool Renderer::Set_Render_Device(const char *name, int width, int height, int bits, int windowed, bool resizeWindow)
{
    for (int adapter = 0; name && adapter < deviceCount; ++adapter)
    {
        if (std::strcmp(name, deviceNames[adapter]) == 0)
            return Set_Render_Device(adapter, width, height, bits, windowed, resizeWindow, false, true);
    }
    return Report(E_INVALIDARG, "select DX11 adapter by name");
}

bool Renderer::Set_Render_Device(int adapter, int width, int height, int bits, int windowed,
                                 bool resizeWindow, bool resetDevice, bool)
{
    if (FAILED(state.deviceLoss))
        return false;
    if (!Is_Render_Thread())
        return Report(E_UNEXPECTED, "set DX11 mode on the render thread");
    if (adapter == -1)
        adapter = state.adapter < 0 ? 0 : state.adapter;
    if (!Get_Render_Device_Name(adapter))
        return Report(E_INVALIDARG, "select DX11 adapter");
    if ((state.adapter >= 0 && state.adapter != adapter) || resetDevice)
        return Report(E_NOTIMPL, "replace the active DX11 device");
    if (windowed < -1 || windowed > 1 || (bits != 32 && bits != -1))
        return Report(E_INVALIDARG, "validate DX11 presentation mode and bit depth");
    const bool nextWindowed = windowed == -1 ? state.windowed : windowed != 0;

    WINDOWINFO window = {};
    window.cbSize = sizeof(window);
    if (!GetWindowInfo(state.window, &window))
        return Report(E_FAIL, "query DX11 window geometry");
    const int clientWidth = window.rcClient.right - window.rcClient.left;
    const int clientHeight = window.rcClient.bottom - window.rcClient.top;
    if (width == -1)
        width = state.device.Width() ? static_cast<int>(state.device.Width()) : clientWidth;
    if (height == -1)
        height = state.device.Height() ? static_cast<int>(state.device.Height()) : clientHeight;
    if (width <= 0 || height <= 0 || width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
        height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        return Report(E_INVALIDARG, "validate DX11 mode dimensions");

    const bool changeMode = nextWindowed != state.windowed;
    const bool changeSize = resizeWindow && nextWindowed && (width != clientWidth || height != clientHeight);
    RECT bounds = window.rcWindow;
    DWORD style = window.dwStyle;
    if (changeMode && !nextWindowed)
    {
        MONITORINFO display = {};
        display.cbSize = sizeof(display);
        if (!GetMonitorInfoW(MonitorFromWindow(state.window, MONITOR_DEFAULTTONEAREST), &display))
            return Report(E_FAIL, "query DX11 fullscreen monitor bounds");
        bounds = display.rcMonitor;
        // The swap chain stays windowed and scales the game frame to the monitor client area.
        style &= ~(WS_CAPTION | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    }
    else if (nextWindowed)
    {
        if (changeMode)
        {
            style = state.windowedStyle;
            bounds = state.windowedBounds;
        }
        if (resizeWindow && (changeMode || changeSize) &&
            !SizeWindowFrame(state.window, style, window.dwExStyle, width, height, bounds))
            return Report(E_FAIL, "calculate DX11 windowed bounds");
    }

    const bool firstSelection = state.adapter < 0;
    const auto oldWidth = state.device.Width();
    const auto oldHeight = state.device.Height();
    const bool windowChanged = changeMode || changeSize;
    if (windowChanged && !(changeMode ? SetWindowFrame(state.window, style, bounds) :
                                        SetWindowBounds(state.window, bounds, SWP_NOMOVE)))
    {
        SetWindowFrame(state.window, window.dwStyle, window.rcWindow);
        return Report(E_FAIL, "apply DX11 window geometry");
    }
    const bool debug = firstSelection && EnvEnabled("RTS_DX11_DEBUG_LAYER");
    const auto result = firstSelection ?
        state.device.Initialize(state.window, width, height, adapter == 1, debug, state.requestedSamples) :
        state.device.Resize(width, height);
    if (FAILED(result.code))
    {
        if (windowChanged)
            SetWindowFrame(state.window, window.dwStyle, window.rcWindow);
        return Report(result.code, result.failedOperation);
    }
    if (changeMode && !nextWindowed)
    {
        state.windowedStyle = window.dwStyle;
        state.windowedBounds = window.rcWindow;
    }
    if (firstSelection || changeMode || oldWidth != width || oldHeight != height)
    {
        RECT client = {};
        GetClientRect(state.window, &client);
        std::fprintf(stderr, "DX11 Renderer: %s %dx%d (client %ldx%ld, MSAA %ux)\n",
                     nextWindowed ? "windowed" : "fullscreen", width, height, client.right, client.bottom,
                     state.device.SampleCount());
    }
    state.windowed = nextWindowed;
    state.adapter = adapter;
    Render2DClass::Set_Screen_Resolution(RectClass(0, 0, static_cast<float>(width), static_cast<float>(height)));
    if (firstSelection)
    {
        if (debug)
            std::fprintf(stderr, "DX11 Renderer: Debug Layer %s\n",
                         state.device.DebugLayerUnavailable() ? "unavailable" : "enabled");
        std::fprintf(stderr, "DX11 Renderer: MSAA request %ux, active %ux (1x means disabled)\n",
                     state.requestedSamples, state.device.SampleCount());
        BoxRenderObjClass::Init();
        VertexMaterialClass::Init();
        PointGroupClass::_Init();
        ShatterSystem::Init();
        TextureLoader::Init();
    }
    return Report(result.code, nullptr);
}

bool Renderer::Set_Device_Resolution(int width, int height, int bits, int windowed, bool resizeWindow)
{
    return Set_Render_Device(-1, width, height, bits, windowed, resizeWindow, false, true);
}

bool Renderer::Set_Any_Render_Device()
{
    return Set_Render_Device(-1, -1, -1, 32, -1, false, false, false);
}

bool Renderer::Set_Next_Render_Device()
{
    return Report(E_NOTIMPL, "cycle DX11 driver profiles");
}

bool Renderer::Toggle_Windowed()
{
    return Set_Device_Resolution(-1, -1, -1, !Is_Windowed(), true);
}

void Renderer::Get_Device_Resolution(int &width, int &height, int &bits, bool &windowed)
{
    width = Get_Device_Resolution_Width();
    height = Get_Device_Resolution_Height();
    bits = 32;
    windowed = Is_Windowed();
}

int Renderer::Get_Device_Resolution_Width() { return static_cast<int>(state.device.Width()); }
int Renderer::Get_Device_Resolution_Height() { return static_cast<int>(state.device.Height()); }
bool Renderer::Is_Windowed() { return state.windowed; }
bool Renderer::Is_Device_Ready() { return SUCCEEDED(state.deviceLoss) && state.device.DeviceStatus() == S_OK; }

bool Renderer::Prepare_Frame()
{
    if (!Is_Render_Thread() || state.adapter < 0 || FAILED(state.deviceLoss) || IsIconic(state.window))
        return false;
    const HRESULT status = state.device.DeviceStatus();
    return SUCCEEDED(status) || Report(status, "prepare DX11 frame");
}
int Renderer::Get_Swap_Interval() { return state.interval; }

void Renderer::Set_MSAA_Samples(unsigned samples)
{
    state.requestedSamples = samples == 2 || samples == 4 || samples == 8 ? samples : 0;
}

unsigned Renderer::Get_MSAA_Samples()
{
    if (state.adapter < 0)
        return state.requestedSamples;
    const unsigned samples = state.device.SampleCount();
    return samples > 1 ? samples : 0;
}

void Renderer::Set_Swap_Interval(int interval)
{
    if (interval < 0 || interval > 4)
        Report(E_INVALIDARG, "set DX11 swap interval");
    else
        state.interval = interval;
}

void Renderer::Begin_Scene()
{
    Report(state.device.BeginFrame(), "bind DX11 default targets");
}

void Renderer::Clear(bool clearColor, bool clearDepthStencil, const Vector3 &color, float alpha, float depth,
                     unsigned stencil)
{
    const float rgba[] = {color.X, color.Y, color.Z, alpha};
    const UINT flags = clearDepthStencil ? D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL : 0;
    Report(state.device.Clear(clearColor ? rgba : nullptr, flags, depth, static_cast<UINT8>(stencil)),
           "clear DX11 targets");
}

void Renderer::Flip_To_Primary()
{
    if (FAILED(state.deviceLoss))
        return;
    const auto frame = state.device.TakeDrawnTextures();
    const bool firstUI = frame.ui && !state.reportedUI;
    const bool firstWorldAndUI = frame.world && frame.ui && !state.reportedWorldAndUI;
    // Let the replay finish its loading fade before recording the scene.
    if (frame.world && frame.ui && state.worldAndUIFrames < 45)
        ++state.worldAndUIFrames;
    const bool settledScene = frame.world && frame.ui && state.worldAndUIFrames == 45;
    if (settledScene)
        ++state.worldAndUIFrames;
    const char *capture = settledScene ? std::getenv("RTS_DX11_CAPTURE_WORLD") :
        firstUI && !frame.world ? std::getenv("RTS_DX11_CAPTURE_UI") : nullptr;
    if (capture && *capture)
        WW3D::Make_Screen_Shot(capture, 1.0f, WW3D::BMP);

    const bool inject = (state.lossTest == DeviceLossTest::Menu && state.reportedUI) ||
                        (state.lossTest == DeviceLossTest::World && state.reportedWorldAndUI);
    const HRESULT result = inject ? DXGI_ERROR_DEVICE_RESET : state.device.Present(static_cast<UINT>(state.interval));
    if (inject)
        std::fputs("DX11 Renderer: injecting a device reset for the shutdown check\n", stderr);
    Report(result, "present DX11 frame");
    if (result == S_OK && (firstUI || firstWorldAndUI))
    {
        std::fprintf(stderr, "DX11 Renderer: presented at %ux%u (textured UI=%d, textured world=%d)\n",
                     state.device.Width(), state.device.Height(), frame.ui, frame.world);
        state.reportedUI = true;
        state.reportedWorldAndUI |= firstWorldAndUI;
    }
}

void Renderer::End_Scene(bool flipFrame)
{
    if (flipFrame)
        Flip_To_Primary();
}

void Renderer::Set_Viewport(const RenderViewport &viewport)
{
    Report(state.device.SetViewport(viewport), "set DX11 viewport");
}
