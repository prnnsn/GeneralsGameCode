// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Backend/DX11W3DTexture.h"
#include "WW3D2/Backend/DX11Texture2D.h"
#include "WW3D2/texture.h"

#include <utility>

namespace DX11Textures
{
HRESULT PublishW3DTexture2D(ID3D11Device &device, StagedTexture2D &staged, TextureClass &texture)
{
    if (texture.Get_Asset_Type() != TextureBaseClass::TEX_REGULAR)
        return E_INVALIDARG;

    RenderTextures::ResidentTexture resource;
    RenderTextures::Texture2DDesc desc = {};
    const HRESULT result = staged.Publish(device, resource, &desc);
    if (SUCCEEDED(result))
        texture.Adopt_Loaded_2D(std::move(resource), desc);
    return result;
}

HRESULT BindW3DTexture2D(ID3D11DeviceContext &context, UINT slot, const TextureClass &texture)
{
    if (slot >= D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT || context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE)
        return E_INVALIDARG;

    auto *view = static_cast<ID3D11ShaderResourceView *>(
        texture.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
    if (!view)
        return E_INVALIDARG;

    Microsoft::WRL::ComPtr<ID3D11Device> owner;
    Microsoft::WRL::ComPtr<ID3D11Device> contextDevice;
    view->GetDevice(owner.GetAddressOf());
    context.GetDevice(contextDevice.GetAddressOf());
    if (owner.Get() != contextDevice.Get())
        return E_INVALIDARG;

    context.PSSetShaderResources(slot, 1, &view);
    return S_OK;
}

HRESULT GetW3DTexture2D(const TextureClass &texture, Microsoft::WRL::ComPtr<ID3D11Texture2D> &output)
{
    auto *view = static_cast<ID3D11ShaderResourceView *>(texture.Borrow_Resident_Texture(RenderTextures::TextureBackend::DX11));
    if (!view)
        return E_INVALIDARG;
    Microsoft::WRL::ComPtr<ID3D11Resource> resource;
    view->GetResource(resource.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> textureResource;
    const HRESULT result = resource.As(&textureResource);
    if (SUCCEEDED(result))
        output = std::move(textureResource);
    return result;
}
}
