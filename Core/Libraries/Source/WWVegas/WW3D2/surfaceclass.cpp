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
 *                 Project Name : WW3D                                                         *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/ww3d2/surfaceclass.cpp                       $*
 *                                                                                             *
 *              Original Author:: Nathaniel Hoffman                                            *
 *                                                                                             *
 *                      $Author:: Greg_h2                                                     $*
 *                                                                                             *
 *                     $Modtime:: 8/30/01 2:01p                                               $*
 *                                                                                             *
 *                    $Revision:: 25                                                          $*
 *                                                                                             *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#include "surfaceclass.h"
#ifdef RTS_DX11_GAME
#include "texture.h"
#include "WWLib/ref_ptr.h"
#else
#include "formconv.h"
#include "dx8wrapper.h"
#include <d3dx8.h>
#endif
#include "WWMath/vector2i.h"
#include "colorspace.h"
#include "WWLib/bound.h"
#include "Renderer.h"
#include <algorithm>
#include <cstring>
#include <limits>
#include <utility>
#include <vector>

void Convert_Pixel(Vector3 &rgb, const SurfaceClass::SurfaceDescription &sd, const unsigned char * pixel)
{
	const float scale=1/255.0f;
	switch (sd.Format)
	{
	case WW3D_FORMAT_A8R8G8B8:
	case WW3D_FORMAT_X8R8G8B8:
	case WW3D_FORMAT_R8G8B8:
		{
			rgb.X=pixel[2]; // R
			rgb.Y=pixel[1]; // G
			rgb.Z=pixel[0]; // B
		}
		break;
	case WW3D_FORMAT_A4R4G4B4:
		{
			unsigned short tmp;
			tmp=*(unsigned short*)&pixel[0];
			rgb.X=((tmp&0x0f00)>>4);   // R
			rgb.Y=((tmp&0x00f0));		// G
			rgb.Z=((tmp&0x000f)<<4);	// B
		}
		break;
	case WW3D_FORMAT_A1R5G5B5:
		{
			unsigned short tmp;
			tmp=*(unsigned short*)&pixel[0];
			rgb.X=(tmp>>7)&0xf8; // R
			rgb.Y=(tmp>>2)&0xf8; // G
			rgb.Z=(tmp<<3)&0xf8; // B
		}
		break;
	case WW3D_FORMAT_R5G6B5:
		{
			unsigned short tmp;
			tmp=*(unsigned short*)&pixel[0];
			rgb.X=(tmp>>8)&0xf8;
			rgb.Y=(tmp>>3)&0xfc;
			rgb.Z=(tmp<<3)&0xf8;
		}
		break;

	default:
		// TODO: Implement other pixel formats
		WWASSERT(0);
	}
	rgb*=scale;
}

// Note: This function must never overwrite the original alpha
void Convert_Pixel(unsigned char * pixel,const SurfaceClass::SurfaceDescription &sd, const Vector3 &rgb)
{
	unsigned char r,g,b;
	r=(unsigned char) (rgb.X*255.0f);
	g=(unsigned char) (rgb.Y*255.0f);
	b=(unsigned char) (rgb.Z*255.0f);
	switch (sd.Format)
	{
	case WW3D_FORMAT_A8R8G8B8:
	case WW3D_FORMAT_X8R8G8B8:
	case WW3D_FORMAT_R8G8B8:
		pixel[0]=b;
		pixel[1]=g;
		pixel[2]=r;
		break;
	case WW3D_FORMAT_A4R4G4B4:
		{
			unsigned short tmp;
			tmp=*(unsigned short*)&pixel[0];
			tmp&=0xF000;
			tmp|=(r&0xF0) << 4;
			tmp|=(g&0xF0);
			tmp|=(b&0xF0) >> 4;
			*(unsigned short*)&pixel[0]=tmp;
		}
		break;
	case WW3D_FORMAT_A1R5G5B5:
		{
			unsigned short tmp;
			tmp=*(unsigned short*)&pixel[0];
			tmp&=0x8000;
			tmp|=(r&0xF8) << 7;
			tmp|=(g&0xF8) << 2;
			tmp|=(b&0xF8) >> 3;
			*(unsigned short*)&pixel[0]=tmp;
		}
		break;
	case WW3D_FORMAT_R5G6B5:
		{
			unsigned short tmp;
			tmp=(r&0xf8) << 8;
			tmp|=(g&0xfc) << 3;
			tmp|=(b&0xf8) >> 3;
			*(unsigned short*)&pixel[0]=tmp;
		}
		break;
	default:
		// TODO: Implement other pixel formats
		WWASSERT(0);
	}
}

/*************************************************************************
**                             SurfaceClass
*************************************************************************/
SurfaceClass::SurfaceClass(unsigned width, unsigned height, WW3DFormat format):
	SurfaceFormat(format)
{
	WWASSERT(width);
	WWASSERT(height);
	Renderer::Allocate_Offscreen_Surface(*this, width, height, format);
}

namespace
{
class CPUSurfaceStorage final : public SurfaceClass::Storage
{
public:
	CPUSurfaceStorage(unsigned width, unsigned height, unsigned bytesPerPixel)
		: width(width), height(height), bytesPerPixel(bytesPerPixel),
		  stride(width * bytesPerPixel), pixels(std::size_t(stride) * height) {}

	void *Lock(int &pitch, const Vector2i *min, const Vector2i *max, bool) override
	{
		if (locked || (min == nullptr) != (max == nullptr))
			return nullptr;
		std::size_t offset = 0;
		if (min)
		{
			if (min->I < 0 || min->J < 0 || max->I <= min->I || max->J <= min->J ||
				static_cast<unsigned>(max->I) > width || static_cast<unsigned>(max->J) > height)
				return nullptr;
			offset = std::size_t(min->J) * stride + std::size_t(min->I) * bytesPerPixel;
		}
		locked = true;
		pitch = static_cast<int>(stride);
		return pixels.data() + offset;
	}

	bool Unlock() override { return std::exchange(locked, false); }

private:
	const unsigned width, height, bytesPerPixel, stride;
	std::vector<unsigned char> pixels;
	bool locked = false;
};
}

bool SurfaceClass::Allocate_CPU_Surface(unsigned width, unsigned height, WW3DFormat format)
{
	const unsigned bytesPerPixel = ::Get_Bytes_Per_Pixel(format);
	if (!width || !height || !bytesPerPixel || width > INT_MAX / bytesPerPixel || height > INT_MAX ||
		height > (std::numeric_limits<std::size_t>::max)() / (width * bytesPerPixel))
		return false;
	storage = std::make_unique<CPUSurfaceStorage>(width, height, bytesPerPixel);
	storageDesc = {format, width, height};
	return true;
}

SurfaceClass::SurfaceClass(const char *filename)
	: SurfaceFormat(WW3D_FORMAT_UNKNOWN)
{
#ifdef RTS_DX11_GAME
	auto texture = RefCountPtr<TextureClass>::Create_No_Add_Ref(
		NEW_REF(TextureClass, (filename, nullptr, MIP_LEVELS_1, WW3D_FORMAT_A8R8G8B8, false, false)));
	texture->Init();
	auto source = RefCountPtr<SurfaceClass>::Create_No_Add_Ref(texture->Get_Surface_Level());
	if (source)
	{
		storage = std::move(source->storage);
		storageDesc = source->storageDesc;
		SurfaceFormat = storageDesc.Format;
	}
#else
	D3DSurface = DX8Wrapper::_Create_DX8_Surface(filename);
	SurfaceDescription desc;
	Get_Description(desc);
	SurfaceFormat = desc.Format;
#endif
}

#ifndef RTS_DX11_GAME
SurfaceClass::SurfaceClass(IDirect3DSurface8 *d3d_surface)
{
	Attach (d3d_surface);
	SurfaceDescription desc;
	Get_Description(desc);
	SurfaceFormat=desc.Format;
}
#endif

SurfaceClass::SurfaceClass(const SurfaceDescription &desc, std::unique_ptr<Storage> backing)
	: storage(std::move(backing)), storageDesc(desc), SurfaceFormat(desc.Format)
{
}

SurfaceClass::~SurfaceClass()
{
	Detach();
}

void SurfaceClass::Get_Description(SurfaceDescription &surface_desc)
{
	if (storage)
	{
		surface_desc = storageDesc;
		return;
	}
#ifndef RTS_DX11_GAME
	if (D3DSurface)
	{
		D3DSURFACE_DESC d3d_desc;
		::ZeroMemory(&d3d_desc, sizeof(D3DSURFACE_DESC));
		DX8_ErrorCode(D3DSurface->GetDesc(&d3d_desc));
		surface_desc.Format = D3DFormat_To_WW3DFormat(d3d_desc.Format);
		surface_desc.Height = d3d_desc.Height;
		surface_desc.Width = d3d_desc.Width;
		return;
	}
#endif
	surface_desc = {WW3D_FORMAT_UNKNOWN, 0, 0};
}

unsigned int SurfaceClass::Get_Bytes_Per_Pixel()
{
	SurfaceDescription surfaceDesc;
	Get_Description(surfaceDesc);
	return ::Get_Bytes_Per_Pixel(surfaceDesc.Format);
}

SurfaceClass::LockedSurfacePtr SurfaceClass::Lock(int *pitch)
{
	return Lock_Region(pitch, nullptr, nullptr, false);
}

SurfaceClass::LockedSurfacePtr SurfaceClass::Lock(int *pitch, const Vector2i &min, const Vector2i &max)
{
	return Lock_Region(pitch, &min, &max, false);
}

const void *SurfaceClass::Lock_Read_Only(int *pitch)
{
	return Lock_Region(pitch, nullptr, nullptr, true);
}


SurfaceClass::LockedSurfacePtr SurfaceClass::Lock_Region(int *pitch, const Vector2i *min, const Vector2i *max, bool readOnly)
{
	*pitch = 0;
	if (storage)
		return storage->Lock(*pitch, min, max, readOnly);
#ifdef RTS_DX11_GAME
	return nullptr;
#else
	if (!D3DSurface)
		return nullptr;
	D3DLOCKED_RECT lock_rect = {};
	RECT rect = {};
	if (min && max)
		rect = {min->I, min->J, max->I, max->J};
	const HRESULT result = D3DSurface->LockRect(&lock_rect, min && max ? &rect : nullptr, readOnly ? D3DLOCK_READONLY : 0);
	DX8_ErrorCode(result);
	if (FAILED(result))
		return nullptr;
	*pitch = lock_rect.Pitch;
	return static_cast<LockedSurfacePtr>(lock_rect.pBits);
#endif
}

void SurfaceClass::Unlock()
{
	Try_Unlock();
}

bool SurfaceClass::Try_Unlock()
{
	if (storage)
		return storage->Unlock();
#ifdef RTS_DX11_GAME
	return false;
#else
	if (!D3DSurface)
		return false;
	const HRESULT result = D3DSurface->UnlockRect();
	DX8_ErrorCode(result);
	return SUCCEEDED(result);
#endif
}

void SurfaceClass::Clear()
{
	SurfaceDescription sd;
	Get_Description(sd);

	// size of each pixel in bytes
	unsigned int size=::Get_Bytes_Per_Pixel(sd.Format);

	int pitch;
	auto *mem = static_cast<unsigned char *>(Lock(&pitch));
	if (!mem)
		return;
	unsigned int i;

	for (i=0; i<sd.Height; i++)
	{
		memset(mem,0,size*sd.Width);
		mem+=pitch;
	}

	Unlock();
}


void SurfaceClass::Copy(const unsigned char *other)
{
	SurfaceDescription sd;
	Get_Description(sd);

	// size of each pixel in bytes
	unsigned int size=::Get_Bytes_Per_Pixel(sd.Format);

	int pitch;
	auto *mem = static_cast<unsigned char *>(Lock(&pitch));
	if (!mem)
		return;
	unsigned int i;

	for (i=0; i<sd.Height; i++)
	{
		memcpy(mem,&other[i*sd.Width*size],size*sd.Width);
		mem+=pitch;
	}

	Unlock();
}


void SurfaceClass::Copy(const Vector2i &min, const Vector2i &max, const unsigned char *other)
{
	SurfaceDescription sd;
	Get_Description(sd);

	// size of each pixel in bytes
	unsigned int size=::Get_Bytes_Per_Pixel(sd.Format);

	int pitch;
	auto *mem = static_cast<unsigned char *>(Lock(&pitch, min, max));
	if (!mem)
		return;
	int i;
	int dx=max.I-min.I;

	for (i=min.J; i<max.J; i++)
	{
		memcpy(mem,&other[(i*sd.Width+min.I)*size],size*dx);
		mem+=pitch;
	}

	Unlock();
}


unsigned char *SurfaceClass::CreateCopy(int *width,int *height,int*size,bool flip)
{
	SurfaceDescription sd;
	Get_Description(sd);

	// size of each pixel in bytes
	unsigned int mysize=::Get_Bytes_Per_Pixel(sd.Format);

	*width=sd.Width;
	*height=sd.Height;
	*size=mysize;

	if (!mysize || !sd.Width || !sd.Height)
		return nullptr;
	const auto rowBytes = std::size_t(sd.Width) * mysize;
	std::unique_ptr<unsigned char[]> other(W3DNEWARRAY unsigned char[sd.Height * rowBytes]);
	int pitch;
	const auto *mem = static_cast<const unsigned char *>(Lock_Read_Only(&pitch));
	if (!mem)
		return nullptr;
	unsigned int i;

	for (i=0; i<sd.Height; i++)
	{
		if (flip)
		{
			memcpy(&other[(sd.Height-i-1)*rowBytes],mem,rowBytes);
		} else
		{
			memcpy(&other[i*rowBytes],mem,rowBytes);
		}
		mem+=pitch;
	}

	Unlock();

	return other.release();
}


void SurfaceClass::Copy(
	unsigned int dstx, unsigned int dsty,
	unsigned int srcx, unsigned int srcy,
	unsigned int width, unsigned int height,
	const SurfaceClass *other)
{
	WWASSERT(other);
	WWASSERT(width);
	WWASSERT(height);
	if (storage || other->storage)
	{
		Copy_Storage_Region(dstx, dsty, srcx, srcy, width, height, *const_cast<SurfaceClass *>(other));
		return;
	}
#ifndef RTS_DX11_GAME
	if (!D3DSurface || !other->D3DSurface)
		return;

	SurfaceDescription sd,osd;
	Get_Description(sd);
	const_cast <SurfaceClass*>(other)->Get_Description(osd);

	RECT src;
	src.left=srcx;
	src.right=srcx+width;
	src.top=srcy;
	src.bottom=srcy+height;

	if (src.right>int(osd.Width)) src.right=int(osd.Width);
	if (src.bottom>int(osd.Height)) src.bottom=int(osd.Height);

	if (sd.Format==osd.Format && sd.Width==osd.Width && sd.Height==osd.Height)
	{
		POINT dst;
		dst.x=dstx;
		dst.y=dsty;
		DX8Wrapper::_Copy_DX8_Rects(other->D3DSurface,&src,1,D3DSurface,&dst);
	}
	else
	{
		RECT dest;
		dest.left=dstx;
		dest.right=dstx+width;
		dest.top=dsty;
		dest.bottom=dsty+height;

		if (dest.right>int(sd.Width)) dest.right=int(sd.Width);
		if (dest.bottom>int(sd.Height)) dest.bottom=int(sd.Height);

		DX8_ErrorCode(D3DXLoadSurfaceFromSurface(D3DSurface,nullptr,&dest,other->D3DSurface,nullptr,&src,D3DX_FILTER_NONE,0));
	}
#endif
}

bool SurfaceClass::Copy_Storage_Region(unsigned dstx, unsigned dsty, unsigned srcx, unsigned srcy,
	unsigned width, unsigned height, SurfaceClass &source)
{
	SurfaceDescription destDesc, sourceDesc;
	Get_Description(destDesc);
	source.Get_Description(sourceDesc);
	if (&source == this || !width || !height || destDesc.Format != sourceDesc.Format ||
		dstx >= destDesc.Width || dsty >= destDesc.Height || srcx >= sourceDesc.Width || srcy >= sourceDesc.Height)
		return false;
	width = std::min(width, std::min(destDesc.Width - dstx, sourceDesc.Width - srcx));
	height = std::min(height, std::min(destDesc.Height - dsty, sourceDesc.Height - srcy));
	const auto pixelWidth = ::Get_Bytes_Per_Pixel(destDesc.Format);
	if (!pixelWidth)
		return false;

	const Vector2i sourceMin(srcx, srcy), sourceMax(srcx + width, srcy + height);
	const Vector2i destMin(dstx, dsty), destMax(dstx + width, dsty + height);
	int sourcePitch, destPitch;
	const auto *read = static_cast<const unsigned char *>(source.Lock_Region(&sourcePitch, &sourceMin, &sourceMax, true));
	if (!read)
		return false;
	auto *write = static_cast<unsigned char *>(Lock(&destPitch, destMin, destMax));
	if (!write)
	{
		source.Unlock();
		return false;
	}
	const std::size_t rowBytes = std::size_t(width) * pixelWidth;
	for (unsigned y = 0; y < height; ++y)
		std::memcpy(write + std::size_t(y) * destPitch, read + std::size_t(y) * sourcePitch, rowBytes);
	source.Unlock();
	return Try_Unlock();
}

void SurfaceClass::Stretch_Copy(
	unsigned int dstx, unsigned int dsty, unsigned int dstwidth, unsigned int dstheight,
	unsigned int srcx, unsigned int srcy, unsigned int srcwidth, unsigned int srcheight,
	const SurfaceClass *other)
{
	WWASSERT(other);
	if (storage || other->storage)
	{
		if (dstwidth == srcwidth && dstheight == srcheight)
			Copy_Storage_Region(dstx, dsty, srcx, srcy, dstwidth, dstheight, *const_cast<SurfaceClass *>(other));
		return;
	}
#ifndef RTS_DX11_GAME
	if (!D3DSurface || !other->D3DSurface)
		return;

	SurfaceDescription sd,osd;
	Get_Description(sd);
	const_cast <SurfaceClass*>(other)->Get_Description(osd);

	RECT src;
	src.left=srcx;
	src.right=srcx+srcwidth;
	src.top=srcy;
	src.bottom=srcy+srcheight;

	RECT dest;
	dest.left=dstx;
	dest.right=dstx+dstwidth;
	dest.top=dsty;
	dest.bottom=dsty+dstheight;

	DX8_ErrorCode(D3DXLoadSurfaceFromSurface(D3DSurface,nullptr,&dest,other->D3DSurface,nullptr,&src,D3DX_FILTER_TRIANGLE ,0));
#endif
}

// Finds the bounding box of non zero pixels in the region.
void SurfaceClass::FindBB(Vector2i *min,Vector2i*max)
{
	SurfaceDescription sd;
	Get_Description(sd);

	WWASSERT(Has_Alpha(sd.Format));

	int alphabits=Alpha_Bits(sd.Format);
	int mask=0;
	switch (alphabits)
	{
	case 1: mask=1;
		break;
	case 4: mask=0xf;
		break;
	case 8: mask=0xff;
		break;
	}

	int pitch;
	const auto *bits = static_cast<const unsigned char *>(Lock_Region(&pitch, min, max, true));
	if (!bits)
		return;

	int x,y;
	unsigned int size=::Get_Bytes_Per_Pixel(sd.Format);
	Vector2i realmin=*max;
	Vector2i realmax=*min;

	// the assumption here is that whenever a pixel has alpha it's in the MSB
	for (y = min->J; y < max->J; y++) {
		for (x = min->I; x < max->I; x++) {

			// HY - this is not endian safe
			const auto *alpha = bits + (y - min->J) * pitch + (x - min->I) * size;
			unsigned char myalpha=alpha[size-1];
			myalpha=(myalpha>>(8-alphabits)) & mask;
			if (myalpha) {
				realmin.I = MIN(realmin.I, x);
				realmax.I = MAX(realmax.I, x);
				realmin.J = MIN(realmin.J, y);
				realmax.J = MAX(realmax.J, y);
			}
		}
	}

	Unlock();

	*max=realmax;
	*min=realmin;
}


bool SurfaceClass::Is_Transparent_Column(unsigned int column)
{
	SurfaceDescription sd;
	Get_Description(sd);

	WWASSERT(column<sd.Width);
	WWASSERT(Has_Alpha(sd.Format));

	int alphabits=Alpha_Bits(sd.Format);
	int mask=0;
	switch (alphabits)
	{
	case 1: mask=1;
		break;
	case 4: mask=0xf;
		break;
	case 8: mask=0xff;
		break;
	}

	unsigned int size=::Get_Bytes_Per_Pixel(sd.Format);

	const Vector2i min(column, 0), max(column + 1, sd.Height);
	int pitch;
	const auto *bits = static_cast<const unsigned char *>(Lock_Region(&pitch, &min, &max, true));
	if (!bits)
		return false;

	int y;

	// the assumption here is that whenever a pixel has alpha it's in the MSB
	for (y = 0; y < (int) sd.Height; y++)
	{
		// HY - this is not endian safe
		const auto *alpha = bits + y * pitch;
		unsigned char myalpha=alpha[size-1];
		myalpha=(myalpha>>(8-alphabits)) & mask;
		if (myalpha) {
			Unlock();
			return false;
		}
	}

	Unlock();
	return true;
}

// TheSuperHackers @performance Added bits and pitch to the argument list.
void SurfaceClass::Get_Pixel(Vector3 &rgb, int x, int y, LockedSurfacePtr pBits, int pitch)
{
	SurfaceDescription sd;
	Get_Description(sd);

	unsigned int bytesPerPixel = ::Get_Bytes_Per_Pixel(sd.Format);
	unsigned char* dst = static_cast<unsigned char *>(pBits) + y * pitch + x * bytesPerPixel;
	Convert_Pixel(rgb,sd,dst);
}

#ifndef RTS_DX11_GAME
void SurfaceClass::Attach (IDirect3DSurface8 *surface)
{
	Detach ();
	D3DSurface = surface;

	//
	//	Lock a reference onto the object
	//
	if (D3DSurface != nullptr) {
		D3DSurface->AddRef ();
	}
}


#endif

// Release storage owned by the surface.
void SurfaceClass::Detach ()
{
	storage.reset();
#ifndef RTS_DX11_GAME
	//
	//	Release the hold we have on the D3D object
	//
	if (D3DSurface != nullptr) {
		D3DSurface->Release ();
	}

	D3DSurface = nullptr;
#endif
}


// TheSuperHackers @performance Added bits and pitch to the argument list.
void SurfaceClass::Draw_Pixel(const unsigned int x, const unsigned int y, unsigned int color,
	unsigned int bytesPerPixel, LockedSurfacePtr pBits, int pitch)
{
	unsigned char* dst = static_cast<unsigned char*>(pBits) + y * pitch + x * bytesPerPixel;
	memcpy(dst, &color, bytesPerPixel);
}



// TheSuperHackers @performance Added bits and pitch to the argument list.
void SurfaceClass::Draw_H_Line(const unsigned int y, const unsigned int x1, const unsigned int x2,
	unsigned int color, unsigned int bytesPerPixel, LockedSurfacePtr pBits, int pitch)
{
	unsigned char* row = static_cast<unsigned char*>(pBits) + y * pitch;

	for (unsigned int x = x1; x <= x2; ++x)
	{
		unsigned char* dst = row + x * bytesPerPixel;
		memcpy(dst, &color, bytesPerPixel);
	}
}


bool SurfaceClass::Is_Monochrome()
{
	unsigned int x,y;
	SurfaceDescription sd;
	Get_Description(sd);
	bool is_compressed = false;

	switch (sd.Format)
	{
		// these formats are always monochrome
		case WW3D_FORMAT_A8L8:
		case WW3D_FORMAT_A8:
		case WW3D_FORMAT_L8:
		case WW3D_FORMAT_A4L4:
			return true;
		break;
		// these formats cannot be determined to be monochrome or not
		case WW3D_FORMAT_UNKNOWN:
		case WW3D_FORMAT_A8P8:
		case WW3D_FORMAT_P8:
		case WW3D_FORMAT_U8V8:		// Bumpmap
		case WW3D_FORMAT_L6V5U5:	// Bumpmap
		case WW3D_FORMAT_X8L8V8U8:	// Bumpmap
			return false;
		break;
		// these formats need decompression first
		case WW3D_FORMAT_DXT1:
		case WW3D_FORMAT_DXT2:
		case WW3D_FORMAT_DXT3:
		case WW3D_FORMAT_DXT4:
		case WW3D_FORMAT_DXT5:
			is_compressed = true;
		break;
	}

	// if it's in some compressed texture format, be sure to decompress first
	if (is_compressed) {
		WW3DFormat new_format = Get_Valid_Texture_Format(sd.Format, false);
		SurfaceClass *new_surf = NEW_REF( SurfaceClass, (sd.Width, sd.Height, new_format) );
		new_surf->Copy(0, 0, 0, 0, sd.Width, sd.Height, this);
		bool result = new_surf->Is_Monochrome();
		REF_PTR_RELEASE(new_surf);
		return result;
	}

	int pitch,size;

	size=::Get_Bytes_Per_Pixel(sd.Format);
	unsigned char *bits=(unsigned char*) Lock(&pitch);

	Vector3 rgb;
	bool mono=true;

	for (y=0; y<sd.Height; y++)
	{
		for (x=0; x<sd.Width; x++)
		{
			Convert_Pixel(rgb,sd,&bits[x*size]);
			mono&=(rgb.X==rgb.Y);
			mono&=(rgb.X==rgb.Z);
			mono&=(rgb.Z==rgb.Y);
			if (!mono)
			{
				Unlock();
				return false;
			}
		}
		bits+=pitch;
	}

	Unlock();

	return true;
}

void SurfaceClass::Hue_Shift(const Vector3 &hsv_shift)
{
	unsigned int x,y;
	SurfaceDescription sd;
	Get_Description(sd);
	int pitch,size;

	size=::Get_Bytes_Per_Pixel(sd.Format);
	unsigned char *bits=(unsigned char*) Lock(&pitch);
	if (!bits)
		return;

	Vector3 rgb;

	for (y=0; y<sd.Height; y++)
	{
		for (x=0; x<sd.Width; x++)
		{
			Convert_Pixel(rgb,sd,&bits[x*size]);
			Recolor(rgb,hsv_shift);
			rgb.X=Bound(rgb.X,0.0f,1.0f);
			rgb.Y=Bound(rgb.Y,0.0f,1.0f);
			rgb.Z=Bound(rgb.Z,0.0f,1.0f);
			Convert_Pixel(&bits[x*size],sd,rgb);
		}
		bits+=pitch;
	}

	Unlock();
}
