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

#include "Common/INIValidationSource.h"
#include "Common/INIValidationReferencePolicy.h"
#include <vector>

namespace INIValidation
{
	// Diagnostic categories, not engine IDs or serialized enum values.
	enum ReferenceTarget
	{
		TARGET_UNKNOWN,
		TARGET_OBJECT,
		TARGET_UPGRADE,
		TARGET_SCIENCE,
		TARGET_COMMAND_BUTTON,
		TARGET_COMMAND_SET,
		TARGET_WEAPON,
		TARGET_ARMOR,
		TARGET_LOCOMOTOR,
		TARGET_OBJECT_CREATION_LIST,
		TARGET_SPECIAL_POWER,
		TARGET_FX_LIST,
		TARGET_DAMAGE_FX,
		TARGET_PARTICLE_SYSTEM,
		TARGET_MAPPED_IMAGE,
		TARGET_AUDIO_EVENT,
		TARGET_MODULE_TYPE,
		TARGET_MODULE_TAG,
		TARGET_PLAYER_TEMPLATE
	};

	enum ReferenceToken
	{
		TOKEN_UNCLASSIFIED,
		TOKEN_OMITTED,
		TOKEN_EMPTY,
		TOKEN_EXPLICIT_NONE,
		TOKEN_NAME
	};

	enum ReferenceRequirement
	{
		REQUIREMENT_UNKNOWN,
		REQUIREMENT_OPTIONAL,
		REQUIREMENT_REQUIRED,
		REQUIREMENT_CONDITIONAL
	};

	enum ReferenceTiming
	{
		TIMING_UNKNOWN,
		TIMING_PARSE,
		TIMING_POST_PROCESS,
		TIMING_BEFORE_MAP,
		TIMING_MAP_LOAD,
		TIMING_FIRST_USE
	};

	enum ReferenceBinding
	{
		BINDING_UNKNOWN,
		BINDING_NOT_ATTEMPTED,
		BINDING_RESOLVED,
		BINDING_MISSING,
		BINDING_EXPLICIT_NONE
	};

	// One observed occurrence. No engine object, module, archive, or parser
	// pointers survive here. Keep original spelling; token semantics are
	// supplied by the field rule, not inferred from the string "None".
	struct ReferenceRecord
	{
		ReferenceRecord()
			: target(TARGET_UNKNOWN), token(TOKEN_UNCLASSIFIED),
			requirement(REQUIREMENT_UNKNOWN), timing(TIMING_UNKNOWN),
			binding(BINDING_UNKNOWN), repairability(REFERENCE_REPAIRABILITY_UNKNOWN),
			hasElementIndex(false), elementIndex(0)
		{
		}

		SourceLocation source;
		std::string ownerType;
		std::string ownerName;
		std::string moduleType;
		std::string moduleTag;
		std::string field;
		std::string rawValue;

		ReferenceTarget target;
		ReferenceToken token;
		ReferenceRequirement requirement;
		ReferenceTiming timing;
		ReferenceBinding binding;
		MapRepairability repairability;

		// Optional zero-based index of a token in a repeated/list field.
		bool hasElementIndex;
		unsigned int elementIndex;
	};

	// Append-only observations within one caller-owned loading context.
	// 04b will determine effective/shadowed/inherited fields; no guessed
	// deduplication by name/path, no target lookup or validation here.
	class ReferenceRegistry
	{
	public:
		typedef std::vector<ReferenceRecord> Records;

		void add(const ReferenceRecord& record)
		{
			m_records.push_back(record);
		}

		std::size_t size() const { return m_records.size(); }

		// References/iterators into this vector are invalidated by mutation.
		const Records& records() const { return m_records; }

		void clear() { m_records.clear(); }

	private:
		Records m_records;
	};
}
