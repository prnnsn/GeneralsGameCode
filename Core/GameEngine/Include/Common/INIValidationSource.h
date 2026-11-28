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

#include <string>

namespace INIValidation
{
	enum SourceType
	{
		SOURCE_UNKNOWN,
		SOURCE_LOOSE,
		SOURCE_BIG
	};

	inline const char* sourceTypeName(SourceType type)
	{
		switch (type)
		{
		case SOURCE_LOOSE: return "LOOSE";
		case SOURCE_BIG: return "BIG";
		case SOURCE_UNKNOWN: return "UNKNOWN";
		}
		return "UNKNOWN";
	}

	// Owned snapshot of the actual successful VFS open, not a later lookup.
	// The caller supplies the archive identity verbatim; never infer it from
	// the virtual path, mount order, or a second file open.
	class SourceFile
	{
	public:
		SourceFile() : m_type(SOURCE_UNKNOWN) {}

		static SourceFile unknown(const std::string& file)
		{
			return SourceFile(SOURCE_UNKNOWN, file, std::string(), std::string());
		}

		static SourceFile loose(const std::string& file)
		{
			return SourceFile(SOURCE_LOOSE, file, std::string(), std::string());
		}

		static SourceFile big(const std::string& file, const std::string& archive,
			const std::string& archivePath = std::string())
		{
			// An unverified archive name is not provenance.
			if (archive.empty())
				return unknown(file);
			return SourceFile(SOURCE_BIG, file, archive, archivePath);
		}

		SourceType type() const { return m_type; }
		const std::string& file() const { return m_file; }
		const std::string& archive() const { return m_archive; }
		const std::string& archivePath() const { return m_archivePath; }

		// Display sentinel values only; never store them as archive identities.
		std::string bigFileLabel() const
		{
			if (m_type == SOURCE_BIG)
				return m_archive;
			return m_type == SOURCE_LOOSE ? "N/A" : "UNKNOWN";
		}

	private:
		SourceFile(SourceType type, const std::string& file,
			const std::string& archive, const std::string& archivePath)
			: m_type(type), m_file(file), m_archive(archive), m_archivePath(archivePath)
		{
		}

		SourceType m_type;
		std::string m_file;
		std::string m_archive;
		std::string m_archivePath;
	};

	enum SourceLayer
	{
		SOURCE_LAYER_UNKNOWN,
		SOURCE_LAYER_BASE,
		SOURCE_LAYER_MAP,
		SOURCE_LAYER_SOLO
	};

	struct SourceLocation
	{
		SourceLocation() : line(0), layer(SOURCE_LAYER_UNKNOWN) {}
		SourceLocation(const SourceFile& file, unsigned int line, SourceLayer layer)
			: file(file), line(line), layer(layer)
		{
		}

		SourceFile file;
		unsigned int line; // 0 = unavailable
		SourceLayer layer; // Load context, not inferred from the filename.
	};
}
