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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: ChallengeGenerals.h //////////////////////////////////////////////////////////////////////
// Author: Steve Copeland, 6/24/2003
// Desc:   This is a manager for data pertaining to the Generals' Challenge personas and related GUI.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/ChallengeGenerals.h"


ChallengeGenerals *TheChallengeGenerals = nullptr;

ChallengeGenerals *createChallengeGenerals()
{
	return MSGNEW("ChallengeGenerals") ChallengeGenerals;
}


ChallengeGenerals::ChallengeGenerals() :
	m_hasMapLayout(FALSE), m_PlayerTemplateNum(-1), m_currentDifficulty(DIFFICULTY_NORMAL)
{
	//ctor
}


ChallengeGenerals::~ChallengeGenerals()
{
	//dtor
}


void ChallengeGenerals::init()
{
	m_personas.clear();
	m_markers.clear();
	m_hasMapLayout = FALSE;
	INI ini;
	ini.loadFileDirectory( "Data\\INI\\ChallengeMode", INI_LOAD_OVERWRITE, nullptr );
}


void ChallengeGenerals::parseGeneralPersona(INI *ini, void *instance, void *store, const void *userData)
{
	static const FieldParse dataFieldParse[] =
	{
		{ "StartsEnabled",			INI::parseBool, nullptr, offsetof( GeneralPersona, m_bStartsEnabled ) },
		{ "BioNameString",			INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strBioName ) },
		{ "BioDOBString",			INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strBioDOB ) },
		{ "BioBirthplaceString",	INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strBioBirthplace ) },
		{ "BioStrategyString",		INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strBioStrategy ) },
		{ "BioRankString",			INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strBioRank ) },
		{ "BioBranchString",		INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strBioBranch ) },
		{ "BioClassNumberString",	INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strBioClassNumber ) },
		{ "BioPortraitSmall",		INI::parseMappedImage, nullptr, offsetof( GeneralPersona, m_imageBioPortraitSmall ) },
		{ "BioPortraitLarge",		INI::parseMappedImage, nullptr, offsetof( GeneralPersona, m_imageBioPortraitLarge ) },
		{ "Campaign",				INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strCampaign ) },
		{ "PlayerTemplate",			INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strPlayerTemplateName ) },
		{ "PortraitMovieLeftName",		INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strPortraitMovieLeftName ) },
		{ "PortraitMovieRightName",		INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strPortraitMovieRightName ) },
		{ "DefeatedImage",			INI::parseMappedImage, nullptr, offsetof( GeneralPersona, m_imageDefeated ) },
		{ "VictoriousImage",		INI::parseMappedImage, nullptr, offsetof( GeneralPersona, m_imageVictorious ) },
		{ "DefeatedString",			INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strDefeated ) },
		{ "VictoriousString",		INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strVictorious ) },
		{ "SelectionSound",			INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strSelectionSound ) },
		{ "TauntSound1",				INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strTauntSound1 ) },
		{ "TauntSound2",				INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strTauntSound2 ) },
		{ "TauntSound3",				INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strTauntSound3 ) },
		{ "WinSound",						INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strWinSound ) },
		{ "LossSound",					INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strLossSound ) },
		{ "PreviewSound",					INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strPreviewSound ) },
		{ "NameSound",					INI::parseAsciiString, nullptr, offsetof( GeneralPersona, m_strNameSound ) },

		{ nullptr, nullptr, nullptr, 0 }
	};
	ini->initFromINI(store, dataFieldParse);
}


// TheSuperHackers @feature Load arbitrary named personas and legacy numbered definitions by stable ID.
GeneralPersona& ChallengeGenerals::upsertPersona(const AsciiString& id)
{
	for (auto& persona : m_personas)
	{
		if (persona.getId().compareNoCase(id.str()) == 0)
			return persona;
	}
	m_personas.emplace_back();
	m_personas.back().m_id = id;
	return m_personas.back();
}

const GeneralPersona* ChallengeGenerals::getGeneralById(const AsciiString& id) const
{
	if (id.isEmpty())
		return nullptr;
	for (const auto& persona : m_personas)
	{
		if (persona.getId().compareNoCase(id.str()) == 0)
			return &persona;
	}
	return nullptr;
}

void ChallengeGenerals::parseNamedPersona(INI* ini, void *instance, void *, const void *)
{
	const AsciiString id = ini->getNextToken();
	ChallengeGenerals *owner = static_cast<ChallengeGenerals*>(instance);
	parseGeneralPersona(ini, instance, &owner->upsertPersona(id), nullptr);
}

void ChallengeGenerals::parseLegacyPersona(INI* ini, void *instance, void *, const void *userData)
{
	// Copy the fallback token before parsing its nested block (INI reuses its line buffer).
	const AsciiString id = static_cast<const char*>(userData);
	const char* prefix = "GeneralPersona";
	const char* token = id.str();
	const size_t prefixLength = strlen(prefix);
	if (strncmp(token, prefix, prefixLength) != 0 || !token[prefixLength])
		throw INI_UNKNOWN_TOKEN;
	for (const char* digit = token + prefixLength; *digit; ++digit)
	{
		if (*digit < '0' || *digit > '9')
			throw INI_UNKNOWN_TOKEN;
	}
	if (token[prefixLength] == '0' && token[prefixLength + 1])
		throw INI_INVALID_DATA;
	ChallengeGenerals *owner = static_cast<ChallengeGenerals*>(instance);
	parseGeneralPersona(ini, instance, &owner->upsertPersona(id), nullptr);
}

const FieldParse ChallengeGenerals::s_fieldParseTable[] =
{
	{ "GeneralPersona", ChallengeGenerals::parseNamedPersona, nullptr, 0 },
	{ nullptr, ChallengeGenerals::parseLegacyPersona, nullptr, 0 }
};

void ChallengeGenerals::parseMapMarker(INI* ini, void *instance, void *, const void *)
{
	const AsciiString id = ini->getNextToken();
	ChallengeGenerals *owner = static_cast<ChallengeGenerals*>(instance);
	static const FieldParse fields[] =
	{
		{ "X", INI::parseReal, nullptr, offsetof(ChallengeMapMarker, x) },
		{ "Y", INI::parseReal, nullptr, offsetof(ChallengeMapMarker, y) },
		{ "Width", INI::parseReal, nullptr, offsetof(ChallengeMapMarker, width) },
		{ "Image", INI::parseAsciiString, nullptr, offsetof(ChallengeMapMarker, image) },
		{ "ImageHilite", INI::parseAsciiString, nullptr, offsetof(ChallengeMapMarker, imageHilite) },
		{ "ImageSelected", INI::parseAsciiString, nullptr, offsetof(ChallengeMapMarker, imageSelected) },
		{ "ImageDisabled", INI::parseAsciiString, nullptr, offsetof(ChallengeMapMarker, imageDisabled) },
		{ "ImageHiliteSelected", INI::parseAsciiString, nullptr, offsetof(ChallengeMapMarker, imageHiliteSelected) },
		{ "ImageDisabledSelected", INI::parseAsciiString, nullptr, offsetof(ChallengeMapMarker, imageDisabledSelected) },
		{ nullptr, nullptr, nullptr, 0 }
	};
	ChallengeMapMarker marker;
	marker.personaId = id;
	for (auto& existing : owner->m_markers)
	{
		if (existing.personaId.compareNoCase(id.str()) == 0)
		{
			ini->initFromINI(&existing, fields);
			return;
		}
	}
	ini->initFromINI(&marker, fields);
	owner->m_markers.push_back(marker);
}

void ChallengeGenerals::parseMapLayout(INI* ini)
{
	static const FieldParse fields[] =
	{
		{ "Marker", ChallengeGenerals::parseMapMarker, nullptr, 0 },
		{ nullptr, nullptr, nullptr, 0 }
	};
	m_hasMapLayout = TRUE;
	ini->initFromINI(this, fields);
}

void INI::parseChallengeMapLayoutDefinition(INI* ini)
{
	if (TheChallengeGenerals)
		TheChallengeGenerals->parseMapLayout(ini);
}

//-------------------------------------------------------------------------------------------------
/** Parse Gen Challenge entries */
//-------------------------------------------------------------------------------------------------
void INI::parseChallengeModeDefinition( INI* ini )
{
	if( TheChallengeGenerals )
	{
		ini->initFromINI( TheChallengeGenerals, TheChallengeGenerals->getFieldParse() );
	}
}

const GeneralPersona* ChallengeGenerals::getPlayerGeneralByCampaignName( AsciiString name ) const
{
	if (!name.isEmpty())
	{
		for (const auto& persona : m_personas)
		{
			if (persona.getCampaign().compareNoCase(name.str()) == 0)
				return &persona;
		}
	}
	DEBUG_CRASH(("Can't find General by Campaign Name"));
	return nullptr;
}

const GeneralPersona* ChallengeGenerals::getGeneralByGeneralName( AsciiString name ) const
{
	if (!name.isEmpty())
	{
		for (const auto& persona : m_personas)
		{
			if (persona.getBioName().compareNoCase(name.str()) == 0)
				return &persona;
		}
	}
	return nullptr;
}

const GeneralPersona* ChallengeGenerals::getGeneralByTemplateName( AsciiString name ) const
{
	if (!name.isEmpty())
	{
		for (const auto& persona : m_personas)
		{
			if (persona.getPlayerTemplateName().compareNoCase(name.str()) == 0)
				return &persona;
		}
	}
	return nullptr;
}
