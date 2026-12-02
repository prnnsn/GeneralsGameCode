// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11RenderTargets.h"
#include "WW3D2/Backend/DX11SwapChain.h"
#include "WW3D2/Backend/DX11FixedFunctionVertex.h"
#include "WW3D2/Backend/DX11StreamingBuffer.h"
#include "WW3D2/RenderBuffer.h"
#include "WW3D2/RenderTexture.h"
#include "WW3D2/VertexFormats.h"
#include <array>
#include <vector>

namespace DX11Textures { class LoadDevice; }
namespace DX11Draw { class Render2DPass; class WorldPass; }
namespace DX11States { class Cache; }
namespace RenderReadback { struct Image; }
struct RenderViewport;
struct RenderViewportEffect;
struct Render2DTriangles;
class ShaderClass;
class TextureClass;

namespace DX11Backend
{
struct DeviceInitResult
{
    HRESULT code;
    const char *failedOperation;
};

void DiscardDeferredMeshes();

struct WorldDrawParameters
{
    WorldDrawParameters()
    {
        for (unsigned i = 0; i < 4; ++i)
        {
            constants.transforms.world[i][i] = 1;
            constants.transforms.view[i][i] = 1;
            constants.transforms.projection[i][i] = 1;
        }
        for (unsigned i = 0; i < 3; ++i)
            constants.lights.normalToView[i][i] = 1;
        for (unsigned i = 0; i < 4; ++i)
        {
            constants.lights.materialDiffuse[i] = 1;
            constants.lights.materialAmbient[i] = 1;
            constants.lights.sceneAmbient[i] = 1;
        }
    }

    DX11FixedFunction::WorldConstants constants;
    DX11FixedFunction::TextureStageConstants stages = {DX11FixedFunction::PrimaryColor::Diffuse,
        DX11FixedFunction::DetailColor::Keep, DX11FixedFunction::DetailAlpha::Keep, DX11FixedFunction::AlphaTest::Disabled};
    bool lighting = false;
    bool treeVertices = false;
    bool fogEnabled = false;
    DX11FixedFunction::FogMode shaderFog = DX11FixedFunction::FogMode::Disabled;
    bool alphaEnabled = false;
    DX11FixedFunction::AlphaTest alphaCompare = DX11FixedFunction::AlphaTest::GreaterEqual;
};

struct WorldDrawState : WorldDrawParameters
{
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> alphaMask;
    DX11FixedFunction::TextureCoordinateTransform alphaMaskCoordinates;
    Microsoft::WRL::ComPtr<ID3D11Buffer> vertices, indices;
    RenderBuffers::VertexLayout layout = {};
    unsigned vertexCount = 0;
    unsigned indexCount = 0;
    unsigned vertexOffset = 0;
    unsigned indexOffset = 0;
    unsigned indexBase = 0;
    // Keep four immediate vertex strides at most. Spare streams are ordered
    // from most to least recently used and released with the device.
    std::array<std::unique_ptr<DX11Buffers::StreamingBuffer>, 3> spareStreamVertices;
    std::unique_ptr<DX11Buffers::StreamingBuffer> streamVertices, streamIndices, deferredVertices;
    std::vector<VertexFormatXYZNDUV2> sortedVertices;
    std::vector<unsigned short> sortedIndices;
    const void *pendingVertices = nullptr;
    const void *pendingIndices = nullptr;
    RenderBuffers::VertexLayout streamedLayout = {};
    unsigned streamedVertexFirst = 0;
    unsigned streamedIndexFirst = 0;
};

// Window, device and default targets for one DX11 renderer. Context operations
// and destruction belong to the render thread.
class Device
{
public:
    struct DrawnTextures { bool ui = false; bool world = false; };
    Device();
    ~Device();
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;

    DeviceInitResult Initialize(HWND window, UINT width, UINT height, bool warp = false, bool debug = false,
                                unsigned requestedSamples = 0);
    DeviceInitResult Resize(UINT width, UINT height);
    void Shutdown();

    HRESULT DeviceStatus() const;
    HRESULT BeginFrame();
    HRESULT SetTarget(ID3D11Texture2D &color, ID3D11Texture2D *depth = nullptr);
    HRESULT RestoreDefaultTarget();
    HRESULT SetViewport(const RenderViewport &viewport) const;
    HRESULT Draw2D(const Render2DTriangles &batch, const RenderViewport &viewport,
                   const ShaderClass &shader, TextureClass *texture, bool grayscale,
                   const RenderViewportEffect *effect = nullptr) const;
    HRESULT DrawWorld(RenderBuffers::Topology topology, unsigned startIndex, unsigned primitives,
                      unsigned minVertex, unsigned vertexCount);
    HRESULT Clear(const float *color, UINT depthStencilFlags, float depth, UINT8 stencil);
    HRESULT Present(UINT syncInterval);
    HRESULT ResolveBackBuffer() const;
    HRESULT ReadBackBuffer(RenderReadback::Image &image) const;
    DrawnTextures TakeDrawnTextures() { const auto frame = drawnTextures; drawnTextures = {}; return frame; }

    D3D_FEATURE_LEVEL FeatureLevel() const { return gpu.feature_level; }
    bool DebugLayerUnavailable() const { return gpu.debug_layer_unavailable; }
    bool IsRenderThread() const { return renderThread == GetCurrentThreadId(); }
    UINT Width() const { return static_cast<UINT>(targets.viewport.Width); }
    UINT Height() const { return static_cast<UINT>(targets.viewport.Height); }
    unsigned SampleCount() const { return samples; }
    bool IsRenderingToBackBuffer() const { return !offscreen.rtv; }
    bool HasOffscreenTarget() const { return offscreen.rtv != nullptr; }
    const DX11Targets::TargetSet &ActiveTargets() const { return HasOffscreenTarget() ? offscreen : targets; }
    ID3D11Texture2D *BackBuffer() const { return presentBuffer.Get(); }
    // Native access stays inside the DX11 implementation. Both pointers are
    // borrowed until Shutdown.
    ID3D11Device *NativeDevice() const { return gpu.device.Get(); }
    ID3D11DeviceContext *ImmediateContext() const { return gpu.context.Get(); }
    DX11States::Cache &StateCache() const { return *stateCache; }
    WorldDrawState &World() { return world; }

private:
    friend class DX11Textures::LoadDevice;

    DX11Presentation::DeviceSwapChain gpu;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> presentBuffer;
    DX11Targets::TargetSet targets;
    DX11Targets::TargetSet offscreen;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> implicitDepth;
    DWORD renderThread = 0;
    unsigned samples = 1;
    mutable RenderTextures::ResidentTexture missingTexture;
    mutable RenderTextures::ResidentTexture missingSpatial[2];
    mutable RenderTextures::Texture2DDesc missingDesc = {};
    std::unique_ptr<DX11States::Cache> stateCache;
    mutable std::unique_ptr<DX11Draw::Render2DPass> pass2D;
    mutable DrawnTextures drawnTextures;
    WorldDrawState world;
    std::unique_ptr<DX11Draw::WorldPass> worldPass;
};
}
