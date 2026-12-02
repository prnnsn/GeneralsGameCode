// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "WW3D2/Backend/DX11FixedFunctionVertex.h"
#include "WW3D2/RenderBuffer.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <type_traits>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

namespace DX11FixedFunction
{
HRESULT Compile(const char *entry, const char *profile, Microsoft::WRL::ComPtr<ID3DBlob> &bytecode,
                Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics);

struct ClipSpace2DVertex
{
    float position[3];
    std::uint32_t color;
    float uv[2];
};
static_assert(sizeof(ClipSpace2DVertex) == 24);

inline constexpr RenderBuffers::VertexLayout ClipSpace2DLayout = {sizeof(ClipSpace2DVertex), 3, {
    {RenderBuffers::Semantic::Position, 0, RenderBuffers::ElementType::Float3, offsetof(ClipSpace2DVertex, position)},
    {RenderBuffers::Semantic::Diffuse, 0, RenderBuffers::ElementType::PackedArgb8, offsetof(ClipSpace2DVertex, color)},
    {RenderBuffers::Semantic::TexCoord, 0, RenderBuffers::ElementType::Float2, offsetof(ClipSpace2DVertex, uv)}
}};

class ClipSpace2DProgram
{
public:
    HRESULT Create(ID3D11Device &device, Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics);
    HRESULT Bind(ID3D11DeviceContext &context) const;

private:
    Microsoft::WRL::ComPtr<ID3D11VertexShader> shader;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> layout;
};

// Cache only the bytes last uploaded to one private constant buffer. This is
// not a context binding cache: each Bind still sets all its shader slots.
// The owner must invalidate on successful replacement of the native buffer.
template <typename T>
class ConstantUploadCache
{
    static_assert(std::is_trivially_copyable<T>::value, "Constant data must be byte-copyable");

public:
    ConstantUploadCache() = default;
    ConstantUploadCache(const ConstantUploadCache &) = delete;
    ConstantUploadCache &operator=(const ConstantUploadCache &) = delete;
    ConstantUploadCache(ConstantUploadCache &&) = default;
    ConstantUploadCache &operator=(ConstantUploadCache &&) = default;

    bool UploadIfChanged(ID3D11DeviceContext &context, ID3D11Buffer &buffer, const T &values)
    {
        if (valid && std::memcmp(bytes.data(), &values, sizeof(T)) == 0)
            return false;
        context.UpdateSubresource(&buffer, 0, nullptr, &values, 0, 0);
        std::memcpy(bytes.data(), &values, sizeof(T));
        valid = true;
        return true;
    }

    void Invalidate() { valid = false; }

private:
    std::array<unsigned char, sizeof(T)> bytes = {};
    bool valid = false;
};

enum class WorldLayout { Color, ColorUV, ColorUV2, LitUV, LitColorUV2, Tree, Position, ScreenColor };

class WorldProgram
{
public:
    HRESULT Create(ID3D11Device &device, WorldLayout kind, const RenderBuffers::VertexLayout &vertices,
                   Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics);
    HRESULT Bind(ID3D11DeviceContext &context, const WorldConstants &values) const;

private:
    Microsoft::WRL::ComPtr<ID3D11VertexShader> shader;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> layout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> transforms, fog, coordinates, lights, trees, screen;
    mutable ConstantUploadCache<TransformConstants> uploadedTransforms;
    mutable ConstantUploadCache<FogConstants> uploadedFog;
    mutable ConstantUploadCache<TextureCoordinateConstants> uploadedCoordinates;
    mutable ConstantUploadCache<LightingConstants> uploadedLights;
    mutable ConstantUploadCache<TreeConstants> uploadedTrees;
    mutable ConstantUploadCache<ScreenSpaceConstants> uploadedScreen;
};

// Pixel program for the translated legacy texture stages. Vertex layout,
// sampler selection and resource binding are supplied by the draw pass.
class TextureStageProgram
{
public:
    HRESULT Create(ID3D11Device &device, Microsoft::WRL::ComPtr<ID3DBlob> &diagnostics);
    HRESULT Bind(ID3D11DeviceContext &context, const TextureStageConstants &stages) const;

private:
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants;
    mutable ConstantUploadCache<TextureStageConstants> uploadedStages;
};
}
