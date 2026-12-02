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
 *                     $Archive:: /Commando/Code/ww3d2/rddesc.h                               $*
 *                                                                                             *
 *                      $Author:: Jani_p                                                      $*
 *                                                                                             *
 *                     $Modtime:: 12/04/01 5:20p                                              $*
 *                                                                                             *
 *                    $Revision:: 6                                                           $*
 *                                                                                             *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#pragma once

#include <string>
#include <vector>

class ResolutionDescClass
{
public:
	ResolutionDescClass() : ResolutionDescClass(0, 0, 0) {}
	ResolutionDescClass(int width, int height, int bitDepth)
		: Width(width), Height(height), BitDepth(bitDepth), RefreshRate(0) {}

	bool operator == (const ResolutionDescClass &other) const
	{
		return Width == other.Width && Height == other.Height && BitDepth == other.BitDepth;
	}

	bool operator != (const ResolutionDescClass &other) const { return !(*this == other); }

	int Width;
	int Height;
	int BitDepth;
	int RefreshRate;
};

class RenderDeviceDescClass
{
public:
	bool operator == (const RenderDeviceDescClass &) const { return false; }
	bool operator != (const RenderDeviceDescClass &) const { return true; }

	const char *Get_Device_Name() const { return DeviceName.c_str(); }
	const char *Get_Device_Vendor() const { return DeviceVendor.c_str(); }
	const char *Get_Device_Platform() const { return DevicePlatform.c_str(); }
	const char *Get_Driver_Name() const { return DriverName.c_str(); }
	const char *Get_Driver_Vendor() const { return DriverVendor.c_str(); }
	const char *Get_Driver_Version() const { return DriverVersion.c_str(); }
	const char *Get_Hardware_Name() const { return HardwareName.c_str(); }
	const char *Get_Hardware_Vendor() const { return HardwareVendor.c_str(); }
	const char *Get_Hardware_Chipset() const { return HardwareChipset.c_str(); }

	const std::vector<ResolutionDescClass> &Enumerate_Resolutions() const { return ResArray; }

private:
	void set_device_name(const char *name) { DeviceName = name; }
	void set_driver_name(const char *name) { DriverName = name; }
	void set_driver_version(const char *name) { DriverVersion = name; }

	void add_resolution(int width, int height, int bitDepth)
	{
		const ResolutionDescClass mode(width, height, bitDepth);
		for (const auto &existing : ResArray)
		{
			if (existing == mode)
				return;
		}
		ResArray.push_back(mode);
	}

	std::string DeviceName;
	std::string DeviceVendor;
	std::string DevicePlatform;
	std::string DriverName;
	std::string DriverVendor;
	std::string DriverVersion;
	std::string HardwareName;
	std::string HardwareVendor;
	std::string HardwareChipset;
	std::vector<ResolutionDescClass> ResArray;

	friend class DX8Wrapper;
	friend class Renderer;
};
