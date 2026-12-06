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

#include <gtest/gtest.h>
#include "Common/INIValidationReferencePolicy.h"

using namespace INIValidation;

TEST(INIValidationReferencePolicy, InitialReportsOnlyProvenUnrepairableOrEarlyDefects)
{
	EXPECT_EQ(classifyReference(REFERENCE_INITIAL_BOUNDARY, REFERENCE_CONFIRMED_DEFECT,
		REFERENCE_REQUIRED_BEFORE_MAP), REFERENCE_REPORT_ERROR);
	EXPECT_EQ(classifyReference(REFERENCE_INITIAL_BOUNDARY, REFERENCE_CONFIRMED_DEFECT,
		REFERENCE_NOT_MAP_REPAIRABLE), REFERENCE_REPORT_ERROR);
	EXPECT_EQ(classifyReference(REFERENCE_INITIAL_BOUNDARY, REFERENCE_CONFIRMED_DEFECT,
		REFERENCE_MAP_REPAIRABLE), REFERENCE_DEFERRED);
	EXPECT_EQ(classifyReference(REFERENCE_INITIAL_BOUNDARY, REFERENCE_CONFIRMED_DEFECT,
		REFERENCE_REPAIRABILITY_UNKNOWN), REFERENCE_UNCLASSIFIED);
}

TEST(INIValidationReferencePolicy, MapReportsConfirmedEffectiveDefectsRegardlessOfStartupRepairability)
{
	const MapRepairability cases[] = {
		REFERENCE_REQUIRED_BEFORE_MAP, REFERENCE_NOT_MAP_REPAIRABLE,
		REFERENCE_MAP_REPAIRABLE, REFERENCE_REPAIRABILITY_UNKNOWN
	};
	for (unsigned int i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
	{
		EXPECT_EQ(classifyReference(REFERENCE_MAP_BOUNDARY, REFERENCE_CONFIRMED_DEFECT,
			cases[i]), REFERENCE_REPORT_ERROR);
	}
}

TEST(INIValidationReferencePolicy, RepairedShadowedOrRemovedDefectsDoNotReportErrors)
{
	EXPECT_EQ(classifyReference(REFERENCE_INITIAL_BOUNDARY, REFERENCE_NO_ACTIVE_DEFECT,
		REFERENCE_REPAIRABILITY_UNKNOWN), REFERENCE_NO_DIAGNOSTIC);
	EXPECT_EQ(classifyReference(REFERENCE_MAP_BOUNDARY, REFERENCE_NO_ACTIVE_DEFECT,
		REFERENCE_MAP_REPAIRABLE), REFERENCE_NO_DIAGNOSTIC);
}

TEST(INIValidationReferencePolicy, UnknownEvidenceDoesNotBecomeAConfirmedError)
{
	EXPECT_EQ(classifyReference(REFERENCE_INITIAL_BOUNDARY, REFERENCE_EVIDENCE_UNKNOWN,
		REFERENCE_REQUIRED_BEFORE_MAP), REFERENCE_UNCLASSIFIED);
	EXPECT_EQ(classifyReference(REFERENCE_MAP_BOUNDARY, REFERENCE_EVIDENCE_UNKNOWN,
		REFERENCE_MAP_REPAIRABLE), REFERENCE_UNCLASSIFIED);
}
