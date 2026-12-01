// SPDX-License-Identifier: GPL-3.0-or-later
#include "WW3D2/Renderer.h"
#include "WWLib/registry.h"

#include <string>

namespace
{
// Store the experimental windowed mode separately from the legacy adapter.
std::string DX11Key(const char *subkey)
{
    return std::string(subkey) + "\\DX11";
}
}

bool Renderer::Registry_Save_Render_Device(const char *subkey)
{
    int width, height, depth;
    bool windowed;
    Get_Device_Resolution(width, height, depth, windowed);
    return Registry_Save_Render_Device(subkey, Get_Render_Device(), width, height, depth, windowed, Get_Texture_Bitdepth());
}

bool Renderer::Registry_Save_Render_Device(const char *subkey, int adapter, int width, int height, int depth,
                                           bool windowed, int textureDepth)
{
    const char *name = Get_Render_Device_Name(adapter);
    if (!subkey || !name || width <= 0 || height <= 0 || depth != 32 || !windowed || textureDepth != 32)
        return false;
    const auto key = DX11Key(subkey);
    RegistryClass registry(key.c_str());
    if (!registry.Is_Valid())
        return false;
    registry.Set_String("RenderDeviceName", name);
    registry.Set_Int("RenderDeviceWidth", width);
    registry.Set_Int("RenderDeviceHeight", height);
    return true;
}

bool Renderer::Registry_Load_Render_Device(const char *subkey, bool resizeWindow)
{
    char name[64];
    int width, height, depth, windowed, textureDepth;
    return Registry_Load_Render_Device(subkey, name, sizeof(name), width, height, depth, windowed, textureDepth) &&
        Set_Render_Device(name, width, height, depth, windowed, resizeWindow);
}

bool Renderer::Registry_Load_Render_Device(const char *subkey, char *name, int size, int &width, int &height,
                                           int &depth, int &windowed, int &textureDepth)
{
    if (!subkey || !name || size <= 0)
        return false;
    const auto key = DX11Key(subkey);
    RegistryClass registry(key.c_str(), false);
    if (!registry.Is_Valid())
        return false;
    registry.Get_String("RenderDeviceName", name, size, "");
    width = registry.Get_Int("RenderDeviceWidth", -1);
    height = registry.Get_Int("RenderDeviceHeight", -1);
    depth = textureDepth = 32;
    windowed = 1;
    return *name && width > 0 && height > 0;
}
