/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : ww3d                                                         *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/ww3d2/dx8fvf.h                               $*
 *                                                                                             *
 *              Original Author:: Jani Penttinen                                               *
 *                                                                                             *
 *                      $Author:: Kenny Mitchell                                               *
 *                                                                                             *
 *                     $Modtime:: 06/26/02 5:06p                                             $*
 *                                                                                             *
 *                    $Revision:: 7                                                          $*
 *                                                                                             *
 * 06/26/02 KM VB Vertex format update for shaders                                       *
 * 07/17/02 KM VB Vertex format update for displacement mapping                               *
 * 08/01/02 KM VB Vertex format update for cube mapping                               *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#pragma once

#include "WWLib/always.h"
#include "WWDebug/wwdebug.h"
#include "VertexFormats.h"

class StringClass;

namespace W3DFVF
{
// Values from the legacy FVF encoding used by W3D vertex producers.
enum
{
    PositionMask = 0x00e,
    Position = 0x002,
    TransformedPosition = 0x004,
    Blend1 = 0x006,
    Blend2 = 0x008,
    Blend3 = 0x00a,
    Blend4 = 0x00c,
    Blend5 = 0x00e,
    Normal = 0x010,
    PointSize = 0x020,
    Diffuse = 0x040,
    Specular = 0x080,
    TexCountShift = 8,
    TexCountMask = 0xf00,
    Tex1 = 1 << TexCountShift,
    Tex2 = 2 << TexCountShift,
    Tex3 = 3 << TexCountShift,
    Tex4 = 4 << TexCountShift,
    LastBetaUByte4 = 0x1000,
    MaxTexCoords = 8,
    Coord1 = 3,
    Coord2 = 0,
    Coord3 = 1,
    Coord4 = 2
};

inline unsigned TexCoordBits(unsigned widthCode, unsigned index)
{
    return widthCode << (16 + 2 * index);
}
} // namespace W3DFVF

enum {
	DX8_FVF_XYZ				= W3DFVF::Position,
	DX8_FVF_XYZN			= W3DFVF::Position|W3DFVF::Normal,
	DX8_FVF_XYZNUV1		= W3DFVF::Position|W3DFVF::Normal|W3DFVF::Tex1,
	DX8_FVF_XYZNUV2		= W3DFVF::Position|W3DFVF::Normal|W3DFVF::Tex2,
	DX8_FVF_XYZNDUV1		= W3DFVF::Position|W3DFVF::Normal|W3DFVF::Tex1|W3DFVF::Diffuse,
	DX8_FVF_XYZNDUV2		= W3DFVF::Position|W3DFVF::Normal|W3DFVF::Tex2|W3DFVF::Diffuse,
	DX8_FVF_XYZDUV1		= W3DFVF::Position|W3DFVF::Tex1|W3DFVF::Diffuse,
	DX8_FVF_XYZDUV2		= W3DFVF::Position|W3DFVF::Tex2|W3DFVF::Diffuse,
	DX8_FVF_XYZUV1			= W3DFVF::Position|W3DFVF::Tex1,
	DX8_FVF_XYZUV2			= W3DFVF::Position|W3DFVF::Tex2,
	DX8_FVF_XYZNDUV1TG3	= W3DFVF::Position | W3DFVF::Normal | W3DFVF::Diffuse | W3DFVF::Tex4 |
                          (W3DFVF::Coord3 << 18) | (W3DFVF::Coord3 << 20) | (W3DFVF::Coord3 << 22),
	DX8_FVF_XYZNUV2DMAP	= W3DFVF::Position | W3DFVF::Normal | W3DFVF::Tex3 |
                          (W3DFVF::Coord1 << 16) | (W3DFVF::Coord4 << 18),
	DX8_FVF_XYZNDCUBEMAP	= W3DFVF::Position|W3DFVF::Normal|W3DFVF::Diffuse
};

// FVF info class can be created for any legal FVF. It constructs information
// of offsets to various elements in the vertex buffer.

class FVFInfoClass
{
	W3DMPO_CODE(FVFInfoClass)

	mutable unsigned						FVF;
	mutable unsigned						fvf_size;

	unsigned							location_offset;
	unsigned							normal_offset;
	unsigned							blend_offset;
	unsigned							texcoord_offset[W3DFVF::MaxTexCoords];
	unsigned							diffuse_offset;
	unsigned							specular_offset;
public:
	FVFInfoClass(unsigned FVF);

	static unsigned Get_FVF_Vertex_Size(unsigned FVF);

	unsigned Get_Location_Offset() const { return location_offset; }
	unsigned Get_Normal_Offset() const { return normal_offset; }
	unsigned Get_Tex_Offset(unsigned int n) const { WWASSERT(n<W3DFVF::MaxTexCoords); return texcoord_offset[n]; }

	unsigned Get_Diffuse_Offset() const { return diffuse_offset; }
	unsigned Get_Specular_Offset() const { return specular_offset; }
	unsigned Get_FVF() const { return FVF; }
	unsigned Get_FVF_Size() const { return fvf_size; }

	void Get_FVF_Name(StringClass& fvfname) const;	// For debug purposes

	// for enabling vertex shaders
	void Set_FVF(unsigned fvf) const { FVF=fvf; }
	void Set_FVF_Size(unsigned size) const { fvf_size=size; }
};
