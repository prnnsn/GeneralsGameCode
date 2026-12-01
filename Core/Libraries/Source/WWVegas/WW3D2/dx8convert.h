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

#pragma once

#include "WWLib/win.h"
#include "WWMath/vector3.h"
#include <d3d8types.h>

inline D3DVECTOR To_D3DVECTOR(const Vector3& v)
{
	D3DVECTOR dxv;
	dxv.x = v.X;
	dxv.y = v.Y;
	dxv.z = v.Z;
	return dxv;
}

inline D3DCOLORVALUE To_D3DCOLORVALUE(const Vector3& rgb, float a)
{
	D3DCOLORVALUE dxc;
	dxc.r = rgb.X;
	dxc.g = rgb.Y;
	dxc.b = rgb.Z;
	dxc.a = a;
	return dxc;
}

class Matrix3D;
class Matrix4x4;

// Transpose between W3D matrices and the D3D row-vector convention.
void To_D3DMATRIX(D3DMATRIX& dxm, const Matrix3D& m);
D3DMATRIX To_D3DMATRIX(const Matrix3D& m);
void To_D3DMATRIX(D3DMATRIX& dxm, const Matrix4x4& m);
D3DMATRIX To_D3DMATRIX(const Matrix4x4& m);
void To_Matrix4x4(Matrix4x4& m, const D3DMATRIX& dxm);
Matrix4x4 To_Matrix4x4(const D3DMATRIX& dxm);
