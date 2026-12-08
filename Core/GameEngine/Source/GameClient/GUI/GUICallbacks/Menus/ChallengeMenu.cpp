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

///////////////////////////////////////////////////////////////////////////////////////
// FILE: ChallengeMenu.cpp
// Author: Steve Copeland, May 2003
// Description: General's Challenge Mode Menu
///////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/FileSystem.h"
#include "Common/GameEngine.h"
//#include "Common/GameLOD.h"
#include "Common/GameState.h"
#include "Common/PlayerTemplate.h"
#include "Common/RandomValue.h"
#include "Common/Recorder.h"
#include "Common/version.h"
#include "GameClient/CampaignManager.h"
#include "GameClient/ChallengeGenerals.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetCheckBox.h"
#include "GameClient/GadgetListBox.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GameWindowTransitions.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MessageBox.h"
#include "GameClient/Shell.h"
#include "GameClient/WindowLayout.h"
#include "GameClient/WindowVideoManager.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/ScriptEngine.h"


SkirmishGameInfo *TheChallengeGameInfo = nullptr;

// defines
static const Int TELETYPE_SKIP = 2;

// window ids ------------------------------------------------------------------------------
static NameKeyType parentID = NAMEKEY_INVALID;
static NameKeyType buttonPlayID = NAMEKEY_INVALID;
static NameKeyType buttonBackID = NAMEKEY_INVALID;
static NameKeyType bioPortraitID = NAMEKEY_INVALID;
static NameKeyType bioNameEntryID = NAMEKEY_INVALID;
static NameKeyType bioDOBEntryID = NAMEKEY_INVALID;
static NameKeyType bioBirthplaceEntryID = NAMEKEY_INVALID;
static NameKeyType bioStrategyEntryID = NAMEKEY_INVALID;
static NameKeyType backdropID = NAMEKEY_INVALID;
static NameKeyType bioParentID = NAMEKEY_INVALID;

// window pointers --------------------------------------------------------------------------------
static GameWindow *parentMenu = nullptr;
static GameWindow *buttonPlay = nullptr;
static GameWindow *buttonBack = nullptr;
static GameWindow *bioPortrait = nullptr;
static GameWindow *bioLine1Entry = nullptr;
static GameWindow *bioLine2Entry = nullptr;
static GameWindow *bioLine3Entry = nullptr;
static GameWindow *bioLine4Entry = nullptr;
static GameWindow *backdrop = nullptr;
static GameWindow *bioParent = nullptr;

//static NameKeyType testWinID = NAMEKEY_INVALID;
//static GameWindow *testWin = nullptr;
static WindowVideoManager *wndVideoManager = nullptr;

//
static Int	initialGadgetDelay = 2;
static Bool justEntered = FALSE;
static Bool isShuttingDown = FALSE;

// TheSuperHackers @feature Bind controls to stable persona IDs, never vector element addresses.
struct ChallengeMarkerBinding
{
	GameWindow* window;
	AsciiString personaId;
	Bool owned;
};
static std::vector<ChallengeMarkerBinding> markerBindings;
static AsciiString selectedPersonaId;
static Bool isAutoSelecting = FALSE;

// for use by the teletype style bio text display
UnicodeString bioLine1;
UnicodeString bioLine2;
UnicodeString bioLine3;
UnicodeString bioLine4;
UnicodeString bioLine1Readout;
UnicodeString bioLine2Readout;
UnicodeString bioLine3Readout;
UnicodeString bioLine4Readout;
Int bioTextPosition = 0;
Int bioTotalLength = 0;

// audio
AudioHandle lastSelectionSound = 0;
AudioHandle lastPreviewSound = 0;
static Int introAudioMagicNumber = 0;
static Bool hasPlayedIntroAudio = FALSE;


//-------------------------------------------------------------------------------------------------
// Resolve a live marker through its stable persona ID.
//-------------------------------------------------------------------------------------------------
static const GeneralPersona* getPersonaForWindow(GameWindow* window)
{
	if (!window || !TheChallengeGenerals)
		return nullptr;
	for (const auto& binding : markerBindings)
	{
		if (binding.window == window)
			return TheChallengeGenerals->getGeneralById(binding.personaId);
	}
	return nullptr;
}

static GameWindow* getWindowForPersona(const AsciiString& id)
{
	for (const auto& binding : markerBindings)
	{
		if (binding.personaId.compareNoCase(id.str()) == 0)
			return binding.window;
	}
	return nullptr;
}

static const PlayerTemplate* getPersonaTemplate(const GeneralPersona& persona)
{
	if (!ThePlayerTemplateStore || persona.getPlayerTemplateName().isEmpty())
		return nullptr;
	return ThePlayerTemplateStore->getNthPlayerTemplate(
		ThePlayerTemplateStore->getTemplateNumByName(persona.getPlayerTemplateName()));
}

static void bindMarker(GameWindow* window, const GeneralPersona& persona, Bool owned)
{
	ChallengeMarkerBinding binding;
	binding.window = window;
	binding.personaId = persona.getId();
	binding.owned = owned;
	markerBindings.push_back(binding);
	window->winSetOwner(parentMenu);
	window->winEnable(TRUE);
	window->winHide(FALSE);
}

static void clearMarkers()
{
	// Remove bindings before destroying windows: destruction/focus changes can send callbacks.
	std::vector<ChallengeMarkerBinding> old;
	old.swap(markerBindings);
	selectedPersonaId.clear();
	for (const auto& binding : old)
	{
		if (binding.owned)
			TheWindowManager->winDestroy(binding.window);
		else if (!(binding.window->winGetStatus() & WIN_STATUS_DESTROYED))
		{
			GadgetCheckBoxSetChecked(binding.window, FALSE);
			binding.window->winHide(TRUE);
			binding.window->winEnable(FALSE);
		}
	}
}

static void configureLegacyImages(GameWindow* window, const PlayerTemplate& playerTemplate)
{
	const Image* normal = TheMappedImageCollection->findImageByName(playerTemplate.getMedallionNormal());
	GadgetCheckBoxSetEnabledImage(window, normal);
	if (normal)
		window->winSetSize(normal->getImageWidth(), normal->getImageWidth());
	const Image* selected = TheMappedImageCollection->findImageByName(playerTemplate.getMedallionSelected());
	GadgetCheckBoxSetHiliteUncheckedBoxImage(window, selected);
	GadgetCheckBoxSetDisabledUncheckedBoxImage(window, selected);
	GadgetCheckBoxSetHiliteImage(window, TheMappedImageCollection->findImageByName(playerTemplate.getMedallionHilite()));
}

static void visitLegacyMarkers(GameWindow* parent, Bool useLegacyLayout)
{
	const char* prefix = "ChallengeMenu.wnd:GeneralPosition";
	const size_t prefixLength = strlen(prefix);
	for (GameWindow* child = parent->winGetChild(); child; child = child->winGetNext())
	{
		const char* name = child->winGetInstanceData()->m_decoratedNameString.str();
		if (strncmp(name, prefix, prefixLength) == 0 && name[prefixLength])
		{
			child->winHide(TRUE);
			child->winEnable(FALSE);
			if (useLegacyLayout && BitIsSet(child->winGetStyle(), GWS_CHECK_BOX))
			{
				AsciiString id;
				id.format("GeneralPersona%s", name + prefixLength);
				const GeneralPersona* persona = TheChallengeGenerals->getGeneralById(id);
				const PlayerTemplate* playerTemplate = persona ? getPersonaTemplate(*persona) : nullptr;
				if (persona && persona->isStartingEnabled() && playerTemplate && TheMappedImageCollection)
				{
					configureLegacyImages(child, *playerTemplate);
					bindMarker(child, *persona, FALSE);
				}
			}
		}
		visitLegacyMarkers(child, useLegacyLayout);
	}
}

// TheSuperHackers @feature Allow map layouts to override marker art independently of PlayerTemplate.
struct ChallengeMarkerImages
{
	const Image* normal;
	const Image* hilite;
	const Image* selected;
	const Image* disabled;
	const Image* hiliteSelected;
	const Image* disabledSelected;
};

static const Image* findMarkerImage(const AsciiString& name, const ChallengeMapMarker& marker, const char* field)
{
	const Image* image = name.isEmpty() ? nullptr : TheMappedImageCollection->findImageByName(name);
	if (!image)
		DEBUG_LOG(("Challenge: missing MappedImage '%s' (%s) for %s\n",
			name.str(), field, marker.personaId.str()));
	return image;
}

static const Image* resolveOptionalMarkerImage(const AsciiString& name, const Image* fallback,
	const ChallengeMapMarker& marker, const char* field)
{
	return name.isEmpty() ? fallback : findMarkerImage(name, marker, field);
}

static Bool resolveMarkerImages(const ChallengeMapMarker& marker, const PlayerTemplate& playerTemplate,
	ChallengeMarkerImages& images)
{
	const Bool customBase = !marker.image.isEmpty();
	images.normal = findMarkerImage(customBase ? marker.image : playerTemplate.getMedallionNormal(),
		marker, "Image");
	if (!images.normal)
		return FALSE;

	// An explicit base image is a self-contained skin: omitted variants reuse it.
	// Without a custom base, retain the original PlayerTemplate medallion defaults.
	images.hilite = !marker.imageHilite.isEmpty() || customBase
		? resolveOptionalMarkerImage(marker.imageHilite, images.normal, marker, "ImageHilite")
		: findMarkerImage(playerTemplate.getMedallionHilite(), marker, "MedallionHilite");
	images.selected = !marker.imageSelected.isEmpty() || customBase
		? resolveOptionalMarkerImage(marker.imageSelected, images.normal, marker, "ImageSelected")
		: findMarkerImage(playerTemplate.getMedallionSelected(), marker, "MedallionSelect");
	images.disabled = resolveOptionalMarkerImage(marker.imageDisabled, images.normal, marker, "ImageDisabled");
	images.hiliteSelected = resolveOptionalMarkerImage(marker.imageHiliteSelected, images.selected, marker, "ImageHiliteSelected");
	images.disabledSelected = resolveOptionalMarkerImage(marker.imageDisabledSelected, images.selected, marker, "ImageDisabledSelected");

	// Explicit invalid references never silently fall back to another persona's art.
	return images.hilite && images.selected && images.disabled && images.hiliteSelected && images.disabledSelected;
}

static void createMarkers()
{
	if (!TheChallengeGenerals || !parentMenu || TheWindowManager->isDummy())
		return;
	const Bool dynamicLayout = TheChallengeGenerals->hasMapLayout();
	visitLegacyMarkers(parentMenu, !dynamicLayout);
	if (!dynamicLayout)
		return;

	// WND provides only the map area. The layout INI controls all marker positions.
	GameWindow* area = TheWindowManager->winGetWindowFromId(parentMenu,
		TheNameKeyGenerator->nameToKey("ChallengeMenu.wnd:ChallengeMapArea"));
	if (!area || !parentMenu->winIsChild(area) || !TheMappedImageCollection)
	{
		DEBUG_LOG(("Challenge: missing ChallengeMapArea or mapped images\n"));
		return;
	}
	Int areaX, areaY, areaWidth, areaHeight, parentX, parentY;
	area->winGetScreenPosition(&areaX, &areaY);
	area->winGetSize(&areaWidth, &areaHeight);
	parentMenu->winGetScreenPosition(&parentX, &parentY);
	if (areaWidth <= 0 || areaHeight <= 0)
		return;

	// Local negative window IDs avoid allocating new NameKeys in the simulation's shared namespace.
	Int nextWindowId = -2;
	for (const auto& marker : TheChallengeGenerals->getMapMarkers())
	{
		const GeneralPersona* persona = TheChallengeGenerals->getGeneralById(marker.personaId);
		if (!persona)
		{
			DEBUG_LOG(("Challenge: unknown persona %s\n", marker.personaId.str()));
			continue;
		}
		if (!persona->isStartingEnabled())
			continue;
		const PlayerTemplate* playerTemplate = getPersonaTemplate(*persona);
		if (!playerTemplate || persona->getCampaign().isEmpty())
		{
			DEBUG_LOG(("Challenge: missing template or campaign for %s\n", marker.personaId.str()));
			continue;
		}
		ChallengeMarkerImages images;
		if (!resolveMarkerImages(marker, *playerTemplate, images))
			continue;
		// Ordered comparisons also reject NaN. X/Y are normalized marker centers.
		if (!(marker.x >= 0.0f && marker.x <= 1.0f && marker.y >= 0.0f && marker.y <= 1.0f &&
			marker.width > 0.0f && marker.width <= 1.0f))
		{
			DEBUG_LOG(("Challenge: invalid marker geometry for %s\n", marker.personaId.str()));
			continue;
		}
		const Int size = static_cast<Int>(marker.width * areaWidth + 0.5f);
		const Int x = static_cast<Int>(marker.x * areaWidth + 0.5f) - size / 2;
		const Int y = static_cast<Int>(marker.y * areaHeight + 0.5f) - size / 2;
		if (size < 7 || x < 0 || y < 0 || x + size > areaWidth || y + size > areaHeight)
		{
			DEBUG_LOG(("Challenge: marker outside map area for %s\n", marker.personaId.str()));
			continue;
		}
		while (nextWindowId == NAMEKEY_INVALID || TheWindowManager->winGetWindowFromId(nullptr, nextWindowId))
			--nextWindowId;
		WinInstanceData data;
		data.m_id = nextWindowId--;
		data.m_style = GWS_CHECK_BOX | GWS_MOUSE_TRACK;
		data.m_status = WIN_STATUS_ENABLED | WIN_STATUS_ACTIVE | WIN_STATUS_IMAGE;
		GameWindow* window = TheWindowManager->gogoGadgetCheckbox(parentMenu, data.m_status,
			areaX - parentX + x, areaY - parentY + y, size, size, &data, nullptr, FALSE);
		if (!window)
		{
			DEBUG_LOG(("Challenge: cannot create marker for %s\n", marker.personaId.str()));
			continue;
		}
		// The standard W3D image checkbox draws checked/unchecked slots, not the background.
		GadgetCheckBoxSetEnabledUncheckedBoxImage(window, images.normal);
		GadgetCheckBoxSetEnabledCheckedBoxImage(window, images.selected);
		GadgetCheckBoxSetHiliteUncheckedBoxImage(window, images.hilite);
		GadgetCheckBoxSetHiliteCheckedBoxImage(window, images.hiliteSelected);
		GadgetCheckBoxSetDisabledUncheckedBoxImage(window, images.disabled);
		GadgetCheckBoxSetDisabledCheckedBoxImage(window, images.disabledSelected);
		bindMarker(window, *persona, TRUE);
	}
}

static Bool setGeneralCampaign(const GeneralPersona& persona)
{
	const PlayerTemplate* playerTemplate = getPersonaTemplate(persona);
	if (!playerTemplate || !persona.isStartingEnabled() || !TheChallengeGameInfo ||
		persona.getCampaign().isEmpty())
		return FALSE;
	TheCampaignManager->setCampaign(persona.getCampaign());
	if (TheCampaignManager->getCurrentMap().isEmpty())
	{
		DEBUG_LOG(("Challenge: invalid campaign for %s\n", persona.getId().str()));
		return FALSE;
	}
	const Int templateNum = ThePlayerTemplateStore->getTemplateNumByName(persona.getPlayerTemplateName());
	TheChallengeGenerals->setCurrentPlayerTemplateNum(templateNum);
	GameSlot slot;
	slot.setState(SLOT_PLAYER, playerTemplate->getDisplayName());
	slot.setPlayerTemplate(templateNum);
	TheChallengeGameInfo->setSlot(0, slot);
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
// set the appropriate bio for the given general and initialize the bio windows
//-------------------------------------------------------------------------------------------------
static void setGeneralBio(const GeneralPersona* persona)
{
	if (!persona)
	{
		bioTextPosition = bioTotalLength = 0;
		bioParent->winHide(TRUE);
		return;
	}

	// this is hidden until the a bio is set
	// @todo: use a fancy transition
	bioParent->winHide(FALSE);

	const Image *image = persona->getBioPortraitSmall();
	bioPortrait->winSetEnabledImage( 0, image );
	bioPortrait->winSetStatus( WIN_STATUS_IMAGE );

	bioTextPosition = 0;
	bioLine1 = TheGameText->fetch(persona->getBioName());
	bioLine2 = TheGameText->fetch(persona->getBioRank());
	bioLine3 = TheGameText->fetch(persona->getBioBranch());
	bioLine4 = TheGameText->fetch(persona->getBioStrategy());
	bioTotalLength = bioLine1.getLength() + bioLine2.getLength() + bioLine3.getLength() + bioLine4.getLength();

	// clear the bio readout text, because updateBio likes it that way
	GadgetStaticTextSetText(bioLine1Entry, UnicodeString::TheEmptyString);
	GadgetStaticTextSetText(bioLine2Entry, UnicodeString::TheEmptyString);
	GadgetStaticTextSetText(bioLine3Entry, UnicodeString::TheEmptyString);
	GadgetStaticTextSetText(bioLine4Entry, UnicodeString::TheEmptyString);
}

//-------------------------------------------------------------------------------------------------
// update the general's bio, teletype style, call this as often as you want frames advanced
// NOTE: static text windows must be initialized to empty before calling
// accepts the number of frames to advance
// returns TRUE if an update occurred (the update was necessary)
//-------------------------------------------------------------------------------------------------
Bool updateBio(Int frames)
{
	Bool ret = FALSE;

	for (Int i = 0; i < frames; i++)
	{
		if (bioTextPosition < bioTotalLength)
		{
			UnicodeString text;
			WideChar wChar;
			GameWindow *window;
			if (bioTextPosition < bioLine1.getLength())
			{
				text = GadgetStaticTextGetText(bioLine1Entry);
				wChar = bioLine1.getCharAt(bioTextPosition);
				window = bioLine1Entry;
			}
			else if (bioTextPosition < bioLine1.getLength() + bioLine2.getLength())
			{
				text = GadgetStaticTextGetText(bioLine2Entry);
				wChar = bioLine2.getCharAt(bioTextPosition - bioLine1.getLength());
				window = bioLine2Entry;
			}
			else if (bioTextPosition < bioLine1.getLength() + bioLine2.getLength() + bioLine3.getLength())
			{
				text = GadgetStaticTextGetText(bioLine3Entry);
				wChar = bioLine3.getCharAt(bioTextPosition - bioLine1.getLength() - bioLine2.getLength());
				window = bioLine3Entry;
			}
			else
			{
				text = GadgetStaticTextGetText(bioLine4Entry);
				wChar = bioLine4.getCharAt(bioTextPosition - bioLine1.getLength() - bioLine2.getLength() - bioLine3.getLength());
				window = bioLine4Entry;
			}

			text.concat(wChar);
			GadgetStaticTextSetText(window, text);
			bioTextPosition++;
			ret = TRUE;
		}
	}

	return ret;
}


//-------------------------------------------------------------------------------------------------
/** init the challenge mode menu */
//-------------------------------------------------------------------------------------------------
void ChallengeMenuInit( WindowLayout *layout, void *userData )
{
	if( !TheChallengeGameInfo )
		TheChallengeGameInfo = NEW SkirmishGameInfo;

	TheChallengeGameInfo->init();
	TheChallengeGameInfo->clearSlotList();
	TheChallengeGameInfo->reset();
	TheChallengeGameInfo->enterGame();


	TheShell->showShellMap(TRUE);

	// init window ids and pointers
	parentID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:ParentChallengeMenu" );
	GameWindow* newParent = TheWindowManager->winGetWindowFromId(nullptr, parentID);
	isShuttingDown = TRUE;
	if (newParent && newParent == parentMenu)
		clearMarkers();
	else
		markerBindings.clear(); // A different layout owns its old windows.
	parentMenu = newParent;
	buttonPlayID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:ButtonPlay" );
	buttonPlay = TheWindowManager->winGetWindowFromId( parentMenu, buttonPlayID );
	buttonBackID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:ButtonBack" );
	buttonBack = TheWindowManager->winGetWindowFromId( parentMenu, buttonBackID );
	bioPortraitID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:BioPortrait" );
	bioPortrait = TheWindowManager->winGetWindowFromId( parentMenu, bioPortraitID );
	bioNameEntryID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:BioNameEntry" );
	bioLine1Entry = TheWindowManager->winGetWindowFromId( parentMenu, bioNameEntryID ); // this window has been repurposed
	bioDOBEntryID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:BioDOBEntry" );
	bioLine2Entry = TheWindowManager->winGetWindowFromId( parentMenu, bioDOBEntryID ); // this window has been repurposed
	bioBirthplaceEntryID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:BioBirthplaceEntry" );
	bioLine3Entry = TheWindowManager->winGetWindowFromId( parentMenu, bioBirthplaceEntryID ); // this window has been repurposed
	bioStrategyEntryID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:BioStrategyEntry" );
	bioLine4Entry = TheWindowManager->winGetWindowFromId( parentMenu, bioStrategyEntryID ); // this window has been repurposed
	backdropID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:MainBackdrop" );
	backdrop = TheWindowManager->winGetWindowFromId( parentMenu, backdropID);
	bioParentID = TheNameKeyGenerator->nameToKey( "ChallengeMenu.wnd:GeneralsBioParent" );
	bioParent = TheWindowManager->winGetWindowFromId( parentMenu, bioParentID);

	// The layout owns its children; the controller owns only its current bindings.
	selectedPersonaId.clear();
	bioTextPosition = bioTotalLength = 0;
	isShuttingDown = FALSE;
	createMarkers();

	// set defaults
	bioParent->winHide(TRUE);
	buttonPlay->winHide(TRUE);
	isAutoSelecting = FALSE;

	// show menu
	layout->hide( FALSE );

	// set keyboard focus to main parent
	TheWindowManager->winSetFocus( parentMenu );
	justEntered = TRUE;
	initialGadgetDelay = 2;
	GameWindow *winGadgetParent = TheWindowManager->winGetWindowFromId(nullptr, TheNameKeyGenerator->nameToKey("ChallengeMenu.wnd:GadgetParent"));
	if(winGadgetParent)
		winGadgetParent->winHide(TRUE);
	isShuttingDown = FALSE;

	if(!wndVideoManager)
		wndVideoManager = NEW WindowVideoManager;
	wndVideoManager->init();

	lastSelectionSound = 0;
	lastPreviewSound = 0;
	hasPlayedIntroAudio = FALSE;

}


//-------------------------------------------------------------------------------------------------
/** update the challenge mode menu */
//-------------------------------------------------------------------------------------------------
void ChallengeMenuUpdate( WindowLayout *layout, void *userData )
{
	if(justEntered)
	{
		if(initialGadgetDelay == 1)
		{
			TheTransitionHandler->setGroup("ChallengeMenuFade");
//			TheTransitionHandler->setGroup("ChallengeButtonsIntro");


			initialGadgetDelay = 2;
			justEntered = FALSE;
		}
		else
			initialGadgetDelay--;
	}


	// delay the voice for N updates after the transition is done
	if (!hasPlayedIntroAudio && TheTransitionHandler->isFinished())
	{
		introAudioMagicNumber++;
		if (introAudioMagicNumber == 10)
		{
			// "Choose your general."
			AudioEventRTS event( "Taunts_GCAnnouncer01" );
			TheAudio->addAudioEvent( &event );
			hasPlayedIntroAudio = TRUE;
		}
	}

	updateBio( TELETYPE_SKIP );

	if(isShuttingDown && TheShell->isAnimFinished() && TheTransitionHandler->isFinished())
	{
		TheShell->shutdownComplete( layout );
		return;
	}

	if(wndVideoManager)
		wndVideoManager->update();
}


//-------------------------------------------------------------------------------------------------
/** shutdown the challenge mode menu */
//-------------------------------------------------------------------------------------------------
void ChallengeMenuShutdown( WindowLayout *layout, void *userData )
{
	delete wndVideoManager;
	wndVideoManager = nullptr;

	isShuttingDown = TRUE;
	clearMarkers();


	const Bool popImmediate = userData && *(Bool *)userData;

	delete TheChallengeGameInfo;
	TheChallengeGameInfo = nullptr;

	TheAudio->removeAudioEvent( lastSelectionSound );
	TheAudio->removeAudioEvent( lastPreviewSound );
	lastSelectionSound = 0;
	lastPreviewSound = 0;
	introAudioMagicNumber = 0;
	bioTextPosition = bioTotalLength = 0;
	if (popImmediate)
	{
		layout->hide(TRUE);
		TheShell->shutdownComplete(layout);
		return;
	}
	TheTransitionHandler->reverse("ChallengeMenuFade");
}


//-------------------------------------------------------------------------------------------------
/** challenge mode menu input callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType ChallengeMenuInput( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	switch( msg )
	{

		// --------------------------------------------------------------------------------------------
		case GWM_CHAR:
		{
			UnsignedByte key = mData1;
			UnsignedByte state = mData2;

			switch( key )
			{

				// ----------------------------------------------------------------------------------------
				case KEY_ESC:
				{

					//
					// send a simulated selected event to the parent window of the
					// back/exit button
					//
					if( BitIsSet( state, KEY_STATE_UP ) )
					{

						TheWindowManager->winSendSystemMsg( window, GBM_SELECTED, (WindowMsgData)buttonBack, buttonBackID );

					}

					// don't let key fall through anywhere else
					return MSG_HANDLED;

				}

			}

		}

	}

	return MSG_IGNORED;

}


//-------------------------------------------------------------------------------------------------
/** challenge mode menu window system callback */
//-------------------------------------------------------------------------------------------------
WindowMsgHandledType ChallengeMenuSystem( GameWindow *window, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
{
	switch( msg )
	{
		case GWM_CREATE: break;

		case GWM_DESTROY:
			if (window == parentMenu)
			{
				markerBindings.clear();
				selectedPersonaId.clear();
				parentMenu = nullptr;
				isShuttingDown = TRUE;
			}
			break;

		case GWM_INPUT_FOCUS:
		{
			// if we're givin the opportunity to take the keyboard focus we must say we want it
			if( mData1 == TRUE )
				*(Bool *)mData2 = TRUE;

			return MSG_HANDLED;
		}

		case GBM_MOUSE_ENTERING:
		{
			if (isShuttingDown)
				break;
			const GeneralPersona* persona = getPersonaForWindow((GameWindow*)mData1);
			if (persona && persona->getId().compareNoCase(selectedPersonaId.str()) != 0)
			{
				setGeneralBio(persona);
				AudioEventRTS event("GUILogoMouseOver");
				TheAudio->addAudioEvent(&event);
			}
			break;
		}
		case GBM_MOUSE_LEAVING:
		{
			if (!isShuttingDown && getPersonaForWindow((GameWindow*)mData1))
				setGeneralBio(TheChallengeGenerals->getGeneralById(selectedPersonaId));
			break;
		}
		case GBM_SELECTED:
		{
			if (isAutoSelecting || isShuttingDown)
				break;
			GameWindow* control = (GameWindow*)mData1;
			const GeneralPersona* persona = getPersonaForWindow(control);
			if (persona && persona->isStartingEnabled())
			{
				GameWindow* previous = getWindowForPersona(selectedPersonaId);
				isAutoSelecting = TRUE;
				if (previous && previous != control)
					GadgetCheckBoxSetChecked(previous, FALSE);
				GadgetCheckBoxSetChecked(control, TRUE);
				isAutoSelecting = FALSE;
				selectedPersonaId = persona->getId();
				setGeneralBio(persona);
				TheAudio->removeAudioEvent(lastSelectionSound);
				TheAudio->removeAudioEvent(lastPreviewSound);
				AudioEventRTS event(persona->getPreviewSound());
				lastPreviewSound = TheAudio->addAudioEvent(&event);
				buttonPlay->winHide(FALSE);
			}
			else if (control && control == buttonPlay)
 			{
				if (!TheChallengeGameInfo || !TheChallengeGenerals)
				{
					// If this is null, then we must be on the way back out of this menu.
					// Don't crash, just eat the button click message.
					return MSG_HANDLED;
				}

				const GeneralPersona* selected = TheChallengeGenerals->getGeneralById(selectedPersonaId);
				if (!selected || !setGeneralCampaign(*selected))
					return MSG_HANDLED;
				TheWritableGlobalData->m_pendingFile = TheCampaignManager->getCurrentMap();
				TheChallengeGameInfo->setMap(TheCampaignManager->getCurrentMap());

				// Reset selection before the game transition.
				isAutoSelecting = TRUE;
				GameWindow* lastControl = getWindowForPersona(selectedPersonaId);
				if (lastControl)
					GadgetCheckBoxSetChecked(lastControl, FALSE);
				selectedPersonaId.clear();
				isAutoSelecting = FALSE;
				buttonPlay->winHide(TRUE);

				if (TheGameLogic->isInGame())
					TheGameLogic->clearGameData();

				// If the campaign has been reset, so has the campaign difficulty.  Restore it, just in case.
				DEBUG_ASSERTCRASH(TheChallengeGenerals, ("TheChallengeGenerals are not initialized."));
				if (TheChallengeGenerals)
				{
	        TheCampaignManager->setGameDifficulty(TheChallengeGenerals->getCurrentDifficulty());
					TheScriptEngine->setGlobalDifficulty(TheChallengeGenerals->getCurrentDifficulty());
				}

				// put a request in the message stream for a new game
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_NEW_GAME );
				msg->appendIntegerArgument(GAME_SINGLE_PLAYER);
				msg->appendIntegerArgument(TheCampaignManager->getGameDifficulty());
				msg->appendIntegerArgument(TheCampaignManager->getRankPoints());


        // Added so that, even though a ChallengeGame is really a SkirmishGame in SinglePlayerGame's clothing,
        // GameEngine will still apply the default "FRAME CAP" as it does during "Solo Missions."
        msg->appendIntegerArgument(LOGICFRAMES_PER_SECOND);	// FPS limit

				InitRandom(0);
			}
			else if (control && control == buttonBack)
			{
				TheShell->pop();
			}
			break;
		}

		default: return MSG_IGNORED;
	}

	return MSG_HANDLED;
}
