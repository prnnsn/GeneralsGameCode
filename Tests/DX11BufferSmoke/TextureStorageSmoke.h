// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct ID3D11Device;
struct ID3D11DeviceContext;
bool RunTextureStorageTests(ID3D11Device &device, ID3D11DeviceContext &context);
bool RunSRGBDDSFileTest(ID3D11Device &device, ID3D11DeviceContext &context, const char *path);
