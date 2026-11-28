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
#include "Common/INIValidationReferenceRegistry.h"

using namespace INIValidation;

TEST(INIValidationReferenceRegistry, SourcePreservesActualArchiveIdentity)
{
	const SourceFile a = SourceFile::big("Data/INI/Object/Test.ini", "Patch.BIG", "Data/Patch.BIG");
	const SourceFile b = SourceFile::big("Data/INI/Object/Test.ini", "Patch.BIG", "Mods/Patch.BIG");
	EXPECT_EQ(a.type(), SOURCE_BIG);
	EXPECT_STREQ(sourceTypeName(a.type()), "BIG");
	EXPECT_EQ(a.file(), b.file());
	EXPECT_EQ(a.archive(), "Patch.BIG");
	EXPECT_EQ(a.bigFileLabel(), "Patch.BIG");
	EXPECT_NE(a.archivePath(), b.archivePath());
}

TEST(INIValidationReferenceRegistry, LooseAndUnknownHaveNoInventedArchive)
{
	const SourceFile loose = SourceFile::loose("Data/INI/Test.ini");
	const SourceFile unknown = SourceFile::big("Data/INI/Test.ini", "");
	EXPECT_EQ(loose.type(), SOURCE_LOOSE);
	EXPECT_TRUE(loose.archive().empty());
	EXPECT_EQ(loose.bigFileLabel(), "N/A");
	EXPECT_EQ(unknown.type(), SOURCE_UNKNOWN);
	EXPECT_TRUE(unknown.archive().empty());
	EXPECT_EQ(unknown.bigFileLabel(), "UNKNOWN");
	EXPECT_EQ(SourceLocation().line, 0u);
	EXPECT_EQ(SourceLocation().layer, SOURCE_LAYER_UNKNOWN);
}

TEST(INIValidationReferenceRegistry, OwnsParserTokensAndProvenance)
{
	ReferenceRegistry registry;
	{
		std::string token = "Upgrade_Missing";
		ReferenceRecord record;
		record.source = SourceLocation(SourceFile::big("Data/INI/Object/Test.ini", "Mod.big"), 192, SOURCE_LAYER_BASE);
		record.ownerType = "Object";
		record.ownerName = "TestTank";
		record.moduleType = "GrantUpgradeCreate";
		record.moduleTag = "ModuleTag_Upgrade";
		record.field = "UpgradeToGrant";
		record.rawValue = token;
		record.target = TARGET_UPGRADE;
		record.token = TOKEN_NAME;
		record.binding = BINDING_NOT_ATTEMPTED;
		registry.add(record);
		token.clear();
		record.rawValue.clear();
	}
	ASSERT_EQ(registry.size(), 1u);
	const ReferenceRecord& saved = registry.records()[0];
	EXPECT_EQ(saved.rawValue, "Upgrade_Missing");
	EXPECT_EQ(saved.source.file.archive(), "Mod.big");
	EXPECT_EQ(saved.source.line, 192u);
	EXPECT_EQ(saved.moduleTag, "ModuleTag_Upgrade");
	EXPECT_EQ(saved.target, TARGET_UPGRADE);
	EXPECT_EQ(saved.binding, BINDING_NOT_ATTEMPTED);
}

TEST(INIValidationReferenceRegistry, KeepsRepeatedAndOverriddenObservationsSeparate)
{
	ReferenceRegistry registry;
	ReferenceRecord record;
	record.source = SourceLocation(SourceFile::big("Data/INI/Object/Test.ini", "Base.big"), 10, SOURCE_LAYER_BASE);
	record.field = "TriggeredBy";
	record.rawValue = "Upgrade_A";
	record.hasElementIndex = true;
	record.elementIndex = 0;
	registry.add(record);
	record.elementIndex = 1;
	registry.add(record);
	record.source = SourceLocation(SourceFile::loose("Maps/A/map.ini"), 7, SOURCE_LAYER_MAP);
	record.rawValue = "Upgrade_B";
	record.elementIndex = 0;
	registry.add(record);
	ASSERT_EQ(registry.size(), 3u);
	EXPECT_EQ(registry.records()[1].elementIndex, 1u);
	EXPECT_EQ(registry.records()[2].source.layer, SOURCE_LAYER_MAP);
	EXPECT_EQ(registry.records()[0].source.file.archive(), "Base.big");
}

TEST(INIValidationReferenceRegistry, NoneEmptyMissingAndUnknownAreDistinct)
{
	ReferenceRegistry registry;
	ReferenceRecord record;
	EXPECT_EQ(record.requirement, REQUIREMENT_UNKNOWN);
	EXPECT_EQ(record.repairability, REFERENCE_REPAIRABILITY_UNKNOWN);
	EXPECT_EQ(record.token, TOKEN_UNCLASSIFIED);
	record.token = TOKEN_EXPLICIT_NONE;
	record.rawValue = "None";
	record.binding = BINDING_EXPLICIT_NONE;
	registry.add(record);
	record.token = TOKEN_NAME; // the same literal can have different field semantics
	record.binding = BINDING_MISSING;
	registry.add(record);
	record.token = TOKEN_EMPTY;
	record.rawValue.clear();
	record.binding = BINDING_UNKNOWN;
	registry.add(record);
	record.token = TOKEN_OMITTED;
	registry.add(record);
	ASSERT_EQ(registry.size(), 4u);
	EXPECT_EQ(registry.records()[0].token, TOKEN_EXPLICIT_NONE);
	EXPECT_EQ(registry.records()[1].binding, BINDING_MISSING);
	EXPECT_EQ(registry.records()[2].token, TOKEN_EMPTY);
	EXPECT_EQ(registry.records()[3].token, TOKEN_OMITTED);
}

TEST(INIValidationReferenceRegistry, CallerOwnedContextsDoNotShareRecords)
{
	ReferenceRegistry base;
	ReferenceRegistry mapA;
	ReferenceRecord record;
	base.add(record);
	record.source.layer = SOURCE_LAYER_MAP;
	mapA.add(record);
	ReferenceRegistry mapB;
	EXPECT_EQ(mapB.size(), 0u);
	mapA.clear();
	EXPECT_EQ(mapA.size(), 0u);
	EXPECT_EQ(base.size(), 1u);
}
