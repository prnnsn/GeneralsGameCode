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

namespace INIValidation
{
	// Policy inputs are facts established by the field audit and the loader.
	// This helper must not infer facts from a parser or a target name.
	enum ReferenceBoundary
	{
		REFERENCE_INITIAL_BOUNDARY,
		REFERENCE_MAP_BOUNDARY
	};

	enum ReferenceEvidence
	{
		REFERENCE_NO_ACTIVE_DEFECT, // Valid, repaired, or no longer effective.
		REFERENCE_CONFIRMED_DEFECT, // Actual effective binding/field is invalid.
		REFERENCE_EVIDENCE_UNKNOWN
	};

	enum MapRepairability
	{
		REFERENCE_REQUIRED_BEFORE_MAP,
		REFERENCE_NOT_MAP_REPAIRABLE,
		REFERENCE_MAP_REPAIRABLE,
		REFERENCE_REPAIRABILITY_UNKNOWN
	};

	enum ReferenceDisposition
	{
		REFERENCE_NO_DIAGNOSTIC,
		REFERENCE_REPORT_ERROR,
		REFERENCE_DEFERRED,
		REFERENCE_UNCLASSIFIED
	};

	// Call at the relevant deadline (including a fatal parse boundary), not
	// during an intermediate override when the field may still change.
	// UNCLASSIFIED is a coverage gap, not a confirmed error or a valid result.
	inline ReferenceDisposition classifyReference(
		ReferenceBoundary boundary, ReferenceEvidence evidence, MapRepairability repairability)
	{
		if (evidence == REFERENCE_NO_ACTIVE_DEFECT)
			return REFERENCE_NO_DIAGNOSTIC;
		if (evidence != REFERENCE_CONFIRMED_DEFECT)
			return REFERENCE_UNCLASSIFIED;

		switch (boundary)
		{
		case REFERENCE_MAP_BOUNDARY:
			return REFERENCE_REPORT_ERROR;
		case REFERENCE_INITIAL_BOUNDARY:
			switch (repairability)
			{
			case REFERENCE_REQUIRED_BEFORE_MAP:
			case REFERENCE_NOT_MAP_REPAIRABLE:
				return REFERENCE_REPORT_ERROR;
			case REFERENCE_MAP_REPAIRABLE:
				return REFERENCE_DEFERRED;
			case REFERENCE_REPAIRABILITY_UNKNOWN:
				return REFERENCE_UNCLASSIFIED;
			}
			break;
		}
		return REFERENCE_UNCLASSIFIED;
	}
}
