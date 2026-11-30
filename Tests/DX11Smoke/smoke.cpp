// SPDX-License-Identifier: GPL-3.0-or-later
#include <windows.h>
#include <d3d11.h>
#include <d3d11sdklayers.h>
#include <dxgi.h>
#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>

#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SwapChain.h"

template<class T> struct ReleaseCom { void operator()(T* p) const { if (p) p->Release(); } };
template<class T> using Com = std::unique_ptr<T, ReleaseCom<T>>;

static bool Check(HRESULT hr, const char* operation)
{
    if (SUCCEEDED(hr)) return true;
    std::fprintf(stderr, "%s failed: 0x%08lx\n", operation, static_cast<unsigned long>(hr));
    return false;
}

// Test seams deliberately return E_FAIL at specific boundaries; they do not
// pretend to reproduce an actual driver/device removal error.
enum class FailurePoint { None, AfterDevice, AfterTargets, BeforeResize, AfterResize, BeforePresent };

bool VerifyRendererLifecycle(HWND window, bool warp);

struct Smoke
{
    DX11Presentation::DeviceSwapChain gpu;
    DX11Targets::TargetSet targets;
    UINT width = 0, height = 0;
    FailurePoint fail_at = FailurePoint::None;
    bool injected = false;
    bool presented = false;

    bool Inject(FailurePoint point, const char* operation)
    {
        if (fail_at != point || injected) return false;
        injected = true;
        Check(E_FAIL, operation);
        return true;
    }

    bool HasViews() const { return targets.rtv && targets.dsv && width && height; }

    ~Smoke()
    {
        if (gpu.context) gpu.context->ClearState();
        targets = {};
        gpu.swap_chain.Reset();
        if (gpu.context) gpu.context->Flush();
        gpu.context.Reset();

        if (gpu.device && (gpu.device->GetCreationFlags() & D3D11_CREATE_DEVICE_DEBUG))
        {
            ID3D11Debug* debug = nullptr;
            if (Check(gpu.device->QueryInterface(__uuidof(ID3D11Debug),
                       reinterpret_cast<void**>(&debug)), "Query ID3D11Debug"))
            {
                const Com<ID3D11Debug> owner(debug);
                const auto flags = static_cast<D3D11_RLDO_FLAGS>(D3D11_RLDO_DETAIL | D3D11_RLDO_IGNORE_INTERNAL);
                Check(owner->ReportLiveDeviceObjects(flags), "Report live D3D11 objects");
            }
        }
    }

    bool VerifyPresentation() const
    {
        if (presented) return true;
        std::fputs("DX11 presentation not verified: no Present call returned S_OK\n", stderr);
        return false;
    }

    bool Init(HWND window, bool warp, bool debug)
    {
        const UINT width = 320, height = 240;
        if (!Check(DX11Presentation::Create(window, width, height, warp, debug, gpu),
                   "CreateDeviceAndSwapChain"))
            return false;
        if (gpu.debug_layer_unavailable)
            std::puts("Debug layer unavailable; retry without it");
        if (Inject(FailurePoint::AfterDevice, "Injected failure after device creation")) return false;
        std::printf("Driver: %s; feature level: 0x%x\n", warp ? "WARP" : "hardware", unsigned(gpu.feature_level));
        IDXGIDevice* dxgi_raw = nullptr;
        if (!Check(gpu.device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi_raw)), "Query IDXGIDevice")) return false;
        Com<IDXGIDevice> dxgi(dxgi_raw);
        IDXGIAdapter* adapter_raw = nullptr;
        if (!Check(dxgi->GetAdapter(&adapter_raw), "GetAdapter")) return false;
        Com<IDXGIAdapter> adapter(adapter_raw);
        DXGI_ADAPTER_DESC ad = {};
        if (!Check(adapter->GetDesc(&ad), "GetAdapterDesc")) return false;
        std::printf("Adapter vendor 0x%x device 0x%x\n", ad.VendorId, ad.DeviceId);
        UINT support = 0;
        if (!Check(gpu.device->CheckFormatSupport(DXGI_FORMAT_D24_UNORM_S8_UINT, &support), "Check depth format") ||
            !(support & D3D11_FORMAT_SUPPORT_DEPTH_STENCIL)) return false;
        return CreateViews(width, height);
    }

    bool CreateViews(UINT expected_width, UINT expected_height)
    {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> back;
        if (!Check(gpu.swap_chain->GetBuffer(0, IID_PPV_ARGS(back.GetAddressOf())), "GetBuffer")) return false;
        DX11Targets::TargetSet next;
        if (!Check(DX11Targets::CreateBackBufferTargets(*gpu.device.Get(), *back.Get(), next), "Create back-buffer targets")) return false;
        D3D11_TEXTURE2D_DESC depth_desc = {};
        next.depth->GetDesc(&depth_desc);
        if (next.viewport.Width != expected_width || next.viewport.Height != expected_height ||
            depth_desc.Width != expected_width || depth_desc.Height != expected_height ||
            depth_desc.Format != DXGI_FORMAT_D24_UNORM_S8_UINT || depth_desc.SampleDesc.Count != 1)
        {
            std::fputs("Unexpected back-buffer viewport or depth buffer description\n", stderr);
            return false;
        }
        if (Inject(FailurePoint::AfterTargets, "Injected failure after target creation")) return false;
        targets = std::move(next);
        width = expected_width;
        height = expected_height;
        return true;
    }

    bool Resize(UINT w, UINT h)
    {
        if (!w || !h) return true; // minimized: keep existing resources, no present
        gpu.context->OMSetRenderTargets(0, nullptr, nullptr);
        gpu.context->ClearState();
        targets = {};
        width = height = 0;
        gpu.context->Flush();
        if (Inject(FailurePoint::BeforeResize, "Injected failure before ResizeBuffers")) return false;
        if (!Check(gpu.swap_chain->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0), "ResizeBuffers"))
        {
            std::fprintf(stderr, "Device reason: 0x%08lx\n", static_cast<unsigned long>(gpu.device->GetDeviceRemovedReason()));
            return false;
        }
        if (Inject(FailurePoint::AfterResize, "Injected failure after ResizeBuffers")) return false;
        return CreateViews(w, h);
    }

    bool DrawAndVerify(bool green = false)
    {
        if (!HasViews()) return false;
        ID3D11RenderTargetView* target = targets.rtv.Get();
        gpu.context->OMSetRenderTargets(1, &target, targets.dsv.Get());
        gpu.context->RSSetViewports(1, &targets.viewport);
        const float color[] = {green ? 0.0f : 1.0f, green ? 1.0f : 0.0f, 0, 1};
        gpu.context->ClearRenderTargetView(target, color);
        gpu.context->ClearDepthStencilView(targets.dsv.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        D3D11_TEXTURE2D_DESC rd = {};
        targets.color->GetDesc(&rd);
        rd.Usage = D3D11_USAGE_STAGING; rd.BindFlags = 0; rd.MiscFlags = 0;
        rd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        ID3D11Texture2D* staging = nullptr;
        if (!Check(gpu.device->CreateTexture2D(&rd, nullptr, &staging), "Create readback")) return false;
        Com<ID3D11Texture2D> read(staging);
        gpu.context->OMSetRenderTargets(0, nullptr, nullptr);
        gpu.context->CopyResource(read.get(), targets.color.Get());
        D3D11_MAPPED_SUBRESOURCE map = {};
        if (!Check(gpu.context->Map(read.get(), 0, D3D11_MAP_READ, 0, &map), "Map readback")) return false;
        const unsigned char expected[] = {static_cast<unsigned char>(green ? 0 : 255),
            static_cast<unsigned char>(green ? 255 : 0), 0, 255};
        bool ok = map.pData && map.RowPitch >= width * 4u;
        if (ok)
        {
            for (UINT y = 0; y < height && ok; ++y)
            {
                const auto* row = static_cast<const unsigned char*>(map.pData) + size_t(y)*map.RowPitch;
                for (UINT x = 0; x < width; ++x)
                    if (std::memcmp(row + x*4u, expected, 4) != 0) { ok = false; break; }
            }
        }
        gpu.context->Unmap(read.get(), 0);
        if (!ok) { std::fputs("Readback mismatch\n", stderr); return false; }
        if (Inject(FailurePoint::BeforePresent, "Injected failure before Present")) return false;
        HRESULT hr = gpu.swap_chain->Present(0, 0);
        if (hr == S_OK) presented = true;
        if (FAILED(hr)) std::fprintf(stderr, "Device reason: 0x%08lx\n", static_cast<unsigned long>(gpu.device->GetDeviceRemovedReason()));
        if (hr == DXGI_STATUS_OCCLUDED) std::puts("Present occluded (readback verified)");
        return Check(hr, "Present");
    }
};

static LRESULT CALLBACK WindowProc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    return DefWindowProcW(w,m,wp,lp);
}

static bool PumpMessages()
{
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
    {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return true;
}

static bool ResizeClient(HWND window, Smoke& smoke, UINT w, UINT h)
{
    RECT rect = {0,0,static_cast<LONG>(w),static_cast<LONG>(h)};
    if (!AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE) ||
        !SetWindowPos(window,nullptr,0,0,rect.right-rect.left,rect.bottom-rect.top,
                      SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE) ||
        !PumpMessages() || !GetClientRect(window,&rect))
        return false;
    if (rect.right != static_cast<LONG>(w) || rect.bottom != static_cast<LONG>(h))
    {
        std::fputs("Requested client dimensions not obtained\n", stderr);
        return false;
    }
    return smoke.Resize(w, h) && smoke.HasViews() && smoke.width == w && smoke.height == h;
}

static bool MinimizeRestore(HWND window, Smoke& smoke)
{
    if (!smoke.HasViews()) return false;
    const UINT w = smoke.width, h = smoke.height;
    const auto* color = smoke.targets.rtv.Get();
    const auto* depth = smoke.targets.dsv.Get();
    ShowWindow(window,SW_MINIMIZE);
    if (!PumpMessages() || !IsIconic(window) || !smoke.Resize(0,0) ||
        smoke.width != w || smoke.height != h || smoke.targets.rtv.Get() != color || smoke.targets.dsv.Get() != depth)
        return false;
    ShowWindow(window,SW_RESTORE);
    if (!PumpMessages() || IsIconic(window))
        return false;
    RECT rect = {};
    return GetClientRect(window,&rect) && rect.right > 0 && rect.bottom > 0 &&
           smoke.Resize(static_cast<UINT>(rect.right),static_cast<UINT>(rect.bottom)) &&
           smoke.HasViews() && smoke.width == static_cast<UINT>(rect.right) &&
           smoke.height == static_cast<UINT>(rect.bottom);
}

static bool VerifyInjectedFailures(HWND window, bool warp, bool debug)
{
    {
        Smoke test;
        if (DX11Presentation::Create(window, 0, 240, warp, debug, test.gpu) != E_INVALIDARG ||
            test.gpu.device || test.gpu.context || test.gpu.swap_chain)
        {
            std::fputs("Zero-width creation did not leave an empty device\n", stderr);
            return false;
        }
        if (!test.Init(window, warp, debug)) return false;
        auto* swap = test.gpu.swap_chain.Get();
        if (DX11Presentation::Create(window, 320, 240, warp, debug, test.gpu) != E_INVALIDARG ||
            test.gpu.swap_chain.Get() != swap)
        {
            std::fputs("Repeated creation did not preserve the active swap chain\n", stderr);
            return false;
        }
        D3D11_TEXTURE2D_DESC desc = {};
        test.targets.color->GetDesc(&desc);
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        if (!Check(test.gpu.device->CreateTexture2D(&desc, nullptr, texture.GetAddressOf()), "Create non-renderable texture")) return false;
        const auto* color = test.targets.rtv.Get();
        const auto* depth = test.targets.dsv.Get();
        if (DX11Targets::CreateBackBufferTargets(*test.gpu.device.Get(), *texture.Get(), test.targets) != E_INVALIDARG ||
            test.targets.rtv.Get() != color || test.targets.dsv.Get() != depth || !test.DrawAndVerify())
        {
            std::fputs("Invalid back buffer did not preserve the active targets\n", stderr);
            return false;
        }
    }

    const FailurePoint points[] = {FailurePoint::AfterDevice, FailurePoint::AfterTargets,
        FailurePoint::BeforeResize, FailurePoint::AfterResize, FailurePoint::BeforePresent};
    for (FailurePoint point : points)
    {
        {
            Smoke test;
            bool rejected = false;
            if (point == FailurePoint::AfterDevice || point == FailurePoint::AfterTargets)
            {
                test.fail_at = point;
                rejected = !test.Init(window, warp, debug) && !test.targets.color && !test.targets.depth;
            }
            else
            {
                if (!test.Init(window, warp, debug)) return false;
                test.fail_at = point;
                if (point == FailurePoint::BeforePresent)
                    rejected = !test.DrawAndVerify();
                else
                    rejected = !test.Resize(512, 256) && !test.targets.color && !test.targets.depth &&
                               test.width == 0 && test.height == 0 && !test.DrawAndVerify();
            }
            // Unexpected real API failure before the seam must not count as a passed test.
            if (!rejected || !test.injected)
            {
                std::fputs("Injected failure not reached or invalid state published\n", stderr);
                return false;
            }
        }
        // The failed instance has been destroyed. Check that a fresh device/swap chain
        // can be created for this same window and completes a readback/present.
        Smoke fresh;
        if (!fresh.Init(window, warp, debug) || !ResizeClient(window, fresh, 320, 240) ||
            !fresh.DrawAndVerify(true) || !fresh.VerifyPresentation()) return false;
    }
    std::puts("Injected failure seams and fresh-device checks passed");
    return true;
}

int main(int argc, char** argv)
{
    bool warp = false, debug = false, failures = false;
    for (int i = 1; i < argc; ++i)
    {
        if (!std::strcmp(argv[i], "--warp")) warp = true;
        else if (!std::strcmp(argv[i], "--debug")) debug = true;
        else if (!std::strcmp(argv[i], "--failures")) failures = true;
        else { std::fprintf(stderr, "Unknown argument: %s\n", argv[i]); return 2; }
    }
    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW wc = {}; wc.lpfnWndProc = WindowProc; wc.hInstance = instance;
    wc.lpszClassName = L"GeneralsDX11Smoke";
    if (!RegisterClassW(&wc)) return 1;
    HWND window = CreateWindowW(wc.lpszClassName, L"DX11 smoke test", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 400, 300, nullptr, nullptr, instance, nullptr);
    if (!window) { UnregisterClassW(wc.lpszClassName, instance); return 1; }
    ShowWindow(window, SW_SHOW); UpdateWindow(window);
    bool ok = true;
    for (int pass = 0; pass < 2 && ok; ++pass)
    {
        Smoke test;
        ok = test.Init(window, warp, debug) &&
             ResizeClient(window,test,320,240) && test.DrawAndVerify() &&
             MinimizeRestore(window,test) && test.DrawAndVerify(true) &&
             ResizeClient(window,test,512,256) && test.DrawAndVerify() &&
             ResizeClient(window,test,320,240) && test.DrawAndVerify(true) &&
             test.VerifyPresentation();
    }
    if (ok && failures) ok = VerifyInjectedFailures(window, warp, debug);
    if (ok) ok = VerifyRendererLifecycle(window, warp);
    DestroyWindow(window);
    UnregisterClassW(wc.lpszClassName, instance);
    std::puts(ok ? "DX11 smoke passed" : "DX11 smoke failed");
    return ok ? 0 : 1;
}
