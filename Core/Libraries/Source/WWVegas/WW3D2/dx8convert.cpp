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

#include "dx8convert.h"
#include "WWMath/matrix3d.h"
#include "WWMath/matrix4.h"

void To_D3DMATRIX(D3DMATRIX& dxm, const Matrix3D& m)
{
	dxm.m[0][0] = m[0][0];
	dxm.m[0][1] = m[1][0];
	dxm.m[0][2] = m[2][0];
	dxm.m[0][3] = 0.0f;

	dxm.m[1][0] = m[0][1];
	dxm.m[1][1] = m[1][1];
	dxm.m[1][2] = m[2][1];
	dxm.m[1][3] = 0.0f;

	dxm.m[2][0] = m[0][2];
	dxm.m[2][1] = m[1][2];
	dxm.m[2][2] = m[2][2];
	dxm.m[2][3] = 0.0f;

	dxm.m[3][0] = m[0][3];
	dxm.m[3][1] = m[1][3];
	dxm.m[3][2] = m[2][3];
	dxm.m[3][3] = 1.0f;
}

D3DMATRIX To_D3DMATRIX(const Matrix3D& m)
{
	D3DMATRIX dxm;
	To_D3DMATRIX(dxm, m);
	return dxm;
}

void To_D3DMATRIX(D3DMATRIX& dxm, const Matrix4x4& m)
{
	dxm.m[0][0] = m[0][0];
	dxm.m[0][1] = m[1][0];
	dxm.m[0][2] = m[2][0];
	dxm.m[0][3] = m[3][0];

	dxm.m[1][0] = m[0][1];
	dxm.m[1][1] = m[1][1];
	dxm.m[1][2] = m[2][1];
	dxm.m[1][3] = m[3][1];

	dxm.m[2][0] = m[0][2];
	dxm.m[2][1] = m[1][2];
	dxm.m[2][2] = m[2][2];
	dxm.m[2][3] = m[3][2];

	dxm.m[3][0] = m[0][3];
	dxm.m[3][1] = m[1][3];
	dxm.m[3][2] = m[2][3];
	dxm.m[3][3] = m[3][3];
}

D3DMATRIX To_D3DMATRIX(const Matrix4x4& m)
{
	D3DMATRIX dxm;
	To_D3DMATRIX(dxm, m);
	return dxm;
}

void To_Matrix4x4(Matrix4x4& m, const D3DMATRIX& dxm)
{
	m[0][0] = dxm.m[0][0];
	m[0][1] = dxm.m[1][0];
	m[0][2] = dxm.m[2][0];
	m[0][3] = dxm.m[3][0];

	m[1][0] = dxm.m[0][1];
	m[1][1] = dxm.m[1][1];
	m[1][2] = dxm.m[2][1];
	m[1][3] = dxm.m[3][1];

	m[2][0] = dxm.m[0][2];
	m[2][1] = dxm.m[1][2];
	m[2][2] = dxm.m[2][2];
	m[2][3] = dxm.m[3][2];

	m[3][0] = dxm.m[0][3];
	m[3][1] = dxm.m[1][3];
	m[3][2] = dxm.m[2][3];
	m[3][3] = dxm.m[3][3];
}

Matrix4x4 To_Matrix4x4(const D3DMATRIX& dxm)
{
	Matrix4x4 m;
	To_Matrix4x4(m, dxm);
	return m;
}
