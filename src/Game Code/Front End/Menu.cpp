#include "Game Code/Game Control/Plus Settings.h" // PLUS
#include "gfx/Vr.h" // PLUS
#include "Game Code/Game Control/Save Slots.h" // PLUS
#include "port/input.h" // PLUS
#include "port/plus_text.h" // PLUS
#include "Engine/Windows/Window Setup.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "Game Code/Front End/Plus Cheats.h" // PLUS
#include "Game Code/Front End/Menu.h"
#include "Game Code/Overlay/Font.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Core/maths.h"
#include "Game Code/Load World.h"
#include <math.h>
#include <stdio.h>
#include "Game Code/Foyer/Hotspots.h"
#include "Game Code/Game Objects/CDF MiniFigs.h"
#include "Game Code/Game Control/Demo Mode.h"
#include "Game Code/Network/Network Helper.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Overlay/HUD Widget.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Engine/Objects/LapTimer.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Front End/Message Box.h"
#include "Game Code/Game Control/Game View.h"
#include "Engine/Objects/Pause.h"

// Static initialisers of this unit. 0x41c000/10 is the 2 pi pair from maths.h; 0x41c020 - 0x41c060 are the
// three pairs of Game Statics.h (noname, 1 / 0.5, 1 / 0.25); the rest follow in source order. Each
// pair is a jmp thunk plus the initialiser; the globals are at 0x561238 - 0x561758.
// GLOBAL: LEGORACERS2 0x530284
const float g_menuFadeTime = 0.5f; // menu fade out + fade in time (each half). UNSURE-NAME

#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Lego Racer.h"

// ci-ui merge: views forward inline to the real classes (Network Control.h cNetworkControl, Controller Config.h cControllerConfig).
#include "Game Code/Network/Network Control.h"
#include "Engine/Core/Net Play.h" // PLUS
#include "Game Code/Front End/Controller Config.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Front End/Select Car.h"
#include "Game Code/Front End/Menu Screens.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Front End/Menu Box.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "port/name_tags.h" // PLUS
#include "port/lobby.h"
#include "port/lobby.h"
#include "port/tour_shop.h" // PLUS
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Core/Vec2.h"

// match-only GUARD-PAD (rules D35, D37): 5 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04;
};



// sPoint (a pair of floats with a constructor): Menu.h.


// Name shown for an empty network session slot: a 0x20-byte buffer (the original keeps it in this unit's
// .data after the Game Statics.h float, before its strings) compared by address in SetUpNetworkSessionsMenu.
// PORT: the slider's notch for the resolution when the graphics menu opened.
static int s_shownResolution;

// PLUS: MULTIPLAYER leads to the original's page of that name, which it never opened: SPLIT SCREEN and ONLINE.
static int PlusOnline()
{
	return gpNetplay && !PlusSettings::Original();
}

// GLOBAL: LEGORACERS2 0x53ecd8
char g_emptySessionName[0x20] = "----------";

// GLOBAL: LEGORACERS2 0x561750
const sPoint StandardMenuPos(0.7f, 0.5f);

// GLOBAL: LEGORACERS2 0x561708
const sPoint PauseMenuPos(0.5f, 0.45f);

// GLOBAL: LEGORACERS2 0x530294
const float g_menuRowGap = 0.06f; // gap between menu rows. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x530298
const float g_menuTitleGap = 0.06f; // gap below the menu title. UNSURE-NAME

// 0x5302f8 (2.5f, shared constant pool): used as a literal.

// Layout values of CreateMenu (it copies them into locals).
// GLOBAL: LEGORACERS2 0x53029c
const float g_menuTailGap = 0.1f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5302a0
const float g_menuTitleScale = 0.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5302a4
const float g_menuHintScale = 0.7f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5302a8
const float g_menuHelpScale = 0.7f; // UNSURE-NAME

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x56123c
float g_menuTitleYOffset = -(g_menuTitleGap * 0.5f + g_menuRowGap * 2.5f);

// GLOBAL: LEGORACERS2 0x561728
const sPoint DefaultHelpTextOutMenuPos(0.5f, 0.95f);

// GLOBAL: LEGORACERS2 0x561758
sPoint MenuTabOffset(0.04f, 0.02f);

// GLOBAL: LEGORACERS2 0x561714
cBGRA NiceRedColour(0xff, 0x6a, 0x62, 0xff);

// GLOBAL: LEGORACERS2 0x561238
cBGRA NiceBlueColour(0x62, 0x6a, 0xc8, 0xff);

// GLOBAL: LEGORACERS2 0x561700
cBGRA GreyedOutColour(0xff, 0xff, 0xff, 0x80);

// GLOBAL: LEGORACERS2 0x561748
const cBGRA MenuTitleColours[2] = {cBGRA(0xff, 0xff, 0xff, 0xff), cBGRA(0x14, 0x78, 0xd2, 0xff)};

// GLOBAL: LEGORACERS2 0x561720
const sPoint SparkyFoyerMenuPos(0.3f, 0.5f);

// The page placeholders are allocated by the front-end with the sizes the original passes to operator new.
// PORT: the sizes are the 32-bit ones
#define FE_SIZE_CHECK(name, cls, size) typedef char name[(sizeof(void*) != 4 || sizeof(cls) == (size)) ? 1 : -1]
FE_SIZE_CHECK(chkVolume, cDial, 0x70);
FE_SIZE_CHECK(chkChoice, cYesNo, 0x6c);
FE_SIZE_CHECK(chkPostRaceInfo, cPostRaceInfo, 0x60);
FE_SIZE_CHECK(chkSlider, cSlider, 0x88);
FE_SIZE_CHECK(chkToggle, cOnOff, 0x50);
FE_SIZE_CHECK(chkNumber, cNumberSelect, 0x5c);
FE_SIZE_CHECK(chkList, cStringSelect, 0xac + 2 * 4 * (cStringSelect::c_max - 10));
FE_SIZE_CHECK(chkChoiceNumber, cMiniFigSelect, 0x12c);
FE_SIZE_CHECK(chkBlob, cCarSelect, 0x1c8 + (112 + 192 + 6) * 4); // PLUS: 112 more cars, whose each is, and the last of each
FE_SIZE_CHECK(chkFlag, sPageFlag, 0x1fc + 6 * (2 + 4 + 4) + 4); // PLUS: room for 6 letters more, and how many a name has
// PLUS: cControllerConfig is not the original's and has no size to keep.
FE_SIZE_CHECK(chkLobbyDetailsDisplay, cLobbyDetailsDisplay, 0x88);
FE_SIZE_CHECK(chkLeagueTracks, cLeagueTracks, 0xc4);
FE_SIZE_CHECK(chkSettings, sGameData, 0x7fbc);

// The Game Manager members this unit reads (0x554470 cSecondaryManager, 0x554488, 0x5544b0, 0x5544c4, 0x554484,
// 0x5544c0) and the settings / game state blocks at 0x554528 / 0x55c4e4 (manager +0x130 / +0x80ec, reached
// through gpGameData / gpRaceData): Game Data.h, Terrain.h.
// 0x53ed54 - 0x53ef13 (the sound / car file / car range tables): Secondaries.cpp (Secondaries.cpp .data, gtu1).

// GLOBAL: LEGORACERS2 0x5302ac
extern const float g_menuTabTextScale = 0.5f; // text scale of the menu tab strings. UNSURE-NAME

// 0x530380 (1 / 6) is a shared __real constant (hud.cpp uses it too): not annotated, a literal below.

// 0x530384 (0.18666667) is a literal in 0x41d360 (memory operand of fadd).

// FUNCTION: LEGORACERS2 0x41c310
cMenuManager::cMenuManager(sInitMenuManager* p_desc)
	: cObject(tGeneral, p_desc, 0), MenuDepth(0), CurrMenuType(tMenuTypeInvalid), NextMenuType(tMenuTypeInvalid), MenuHasStarted(0), FadeMode(tMenuFadeModeNormal), MenuReturnVal(tMenuReturnNoAction),
	  MenuHasTab(0), MenuFlags(0), MenuCancellable(0), MenuTransparent(0), m_LoadSaveState(tMenuLoadSaveInactive), m_YesNoSubMenuActive(0), m_pYesNoSubItem(0),
	  m_LastYesNoMenuResult(0), m_YesNoSubMenuCurrTask(tYesNoSubMenuTaskNone), ActivePlayers(3), NextActivePlayers(0), MousePosition(-1.0f, -1.0f),
	  MouseActiveItem(-1), NumMenuOptions(0), pTabOverlay(0)
{
	int i;
	for (i = 0; i < 14; i++) {
		pStrings[i] = 0;
	}
	for (i = 0; i < c_items; i++) {
		pMenuItems[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x41c400
// cMenuManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x41c420
cMenuManager::~cMenuManager()
{
}

// FUNCTION: LEGORACERS2 0x41c430
void cMenuManager::InitialiseObject()
{
	cObject::InitialiseObject();

	sTextStringProps desc;
	sPoint corner;
	desc.Colour = 0xffffffff;
	desc.TextFlags = 0;
	corner.m_X = 0.0f;
	corner.m_Y = 0.0f;
	desc.ClipWindow[0] = corner;
	corner.m_X = 1.0f;
	corner.m_Y = 1.0f;
	desc.Scale = 1.0f;
	desc.WorkTime = 0;
	desc.OverlayCamera = tOverlayCameraFull;
	desc.ClipWindow[1] = corner;
	desc.m_font = 0;
	desc.Layer = 9;
	for (int i = 0; i < 14; i++) {
		pStrings[i] = gOverlayManager.GetTextString(desc, -1);
	}
}

// FUNCTION: LEGORACERS2 0x41c4d0
void cMenuManager::ShutDownObject()
{
	for (int i = 13; i >= 0; i--) {
		pStrings[i]->Free();
	}
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x41c500
void cMenuManager::ModeInitialise(eMenuMode p_flag)
{
	gTheGameManager.pOverlayTextureManager->LoadMenuTextures(p_flag);
	CreateMenuItems(p_flag);
	gTheGameManager.pSecondaryManager->pMenuBoxManager->Begin((eMBMMode) ((p_flag != 0) + 1)); // tMBMModeSecondaries / tMBMModeRace

	sOverlayProps desc;
	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] = sPoint(0.0f, 0.0f);
	desc.Texture = cTextureRect(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
	desc.OverlayFlags = tOverlayFlagCentred;
	desc.Layer = 8;
	pTabOverlay = gOverlayManager.GetOverlay(desc);
	pTabOverlay->SetVisibility(0);
}

// FUNCTION: LEGORACERS2 0x41c680
void cMenuManager::ModeShutDown(eMenuMode p_flag)
{
	if (pTabOverlay) {
		pTabOverlay->Free();
		pTabOverlay = 0;
	}
	gTheGameManager.pSecondaryManager->pMenuBoxManager->End();
	DestroyMenuItems(p_flag);
	gTheGameManager.pOverlayTextureManager->RemoveMenuTextures(p_flag);
}

// FUNCTION: LEGORACERS2 0x41c6d0
void cMenuManager::FixUpFonts()
{
	cLegoFontManager* fonts = gTheGameManager.pFontManager;
	cFont* largeFont = fonts->m_pFonts[FontHandleMenu];
	cFont* smallFont = fonts->m_pFonts[FontHandleMenuTitle];
	for (int i = 0; i < 14; i++) {
		cFont* font = (i == 6) ? smallFont : largeFont;
		if (pStrings[i]) {
			pStrings[i]->SetFont(*font);
		}
	}
}

// FUNCTION: LEGORACERS2 0x41c710
void cMenuManager::CreateMenuItems(eMenuMode p_flag)
{
	CreateUbiquitousMenuItems();
	if (p_flag == tMenuModeSecondaries) {
		CreateSecondaryOnlyMenuItems();
	}
}

// FUNCTION: LEGORACERS2 0x41c730
void cMenuManager::DestroyMenuItems(eMenuMode p_flag)
{
	if (p_flag == tMenuModeSecondaries) {
		DestroySecondaryOnlyMenuItems();
	}
	DestroyUbiquitousMenuItems();
}

static int s_slotShown = -1; // PLUS: the slot on the slots page; -1: the one in play
static const char* s_slotNote; // PLUS: what the slots page says when it comes back
static int s_slotTo;         // PLUS: the slot on the page behind it, where the save goes
static int s_slotMove;

// FUNCTION: LEGORACERS2 0x41c750
void cMenuManager::CreateUbiquitousMenuItems()
{
	cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenu];
	cMenuItem* page;

	page = new cDial;
	pMenuItems[0] = page;
	page->Initialise(font);

	page = new cYesNo;
	pMenuItems[1] = page;
	page->Initialise(font);

	page = new cPostRaceInfo;
	pMenuItems[2] = page;
	page->Initialise(font);

	m_pYesNoSubItem = new cYesNo;
	m_pYesNoSubItem->Initialise(font);
}

// FUNCTION: LEGORACERS2 0x41c810
void cMenuManager::DestroyUbiquitousMenuItems()
{
	if (m_pYesNoSubItem) {
		m_pYesNoSubItem->ShutDown();
		delete m_pYesNoSubItem;
		m_pYesNoSubItem = 0;
	}

	for (int i = 2; i >= 0; i--) {
		if (pMenuItems[i]) {
			pMenuItems[i]->ShutDown();
			delete pMenuItems[i];
			pMenuItems[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x41c890
void cMenuManager::CreateSecondaryOnlyMenuItems()
{
	cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenu];
	cMenuItem* page;
	int i;

	for (i = 3; i < 7; i++) {
		page = new cSlider;
		pMenuItems[i] = page;
		page->Initialise(font);
	}

	page = new cOnOff;
	pMenuItems[7] = page;
	page->Initialise(font);

	page = new cNumberSelect;
	pMenuItems[8] = page;
	page->Initialise(font);

	page = new cStringSelect;
	pMenuItems[9] = page;
	page->Initialise(font);

	page = new cMiniFigSelect;
	pMenuItems[10] = page;
	page->Initialise(font);

	page = new cCarSelect;
	pMenuItems[11] = page;
	page->Initialise(font);

	page = new sPageFlag;
	pMenuItems[12] = page;
	page->Initialise(font);

	page = new cControllerConfig;
	pMenuItems[13] = page;
	page->Initialise(font);

	for (i = 14; i < 17; i++) {
		page = new cLobbyDetailsDisplay;
		pMenuItems[i] = page;
		page->Initialise(font);
	}

	pMenuItems[17] = new cLeagueTracks;
	pMenuItems[17]->Initialise(font);

	for (i = 18; i < c_items; i++) { // PLUS
		page = new cStringSelect;
		pMenuItems[i] = page;
		page->Initialise(font);
	}
}

// FUNCTION: LEGORACERS2 0x41cab0
void cMenuManager::DestroySecondaryOnlyMenuItems()
{
	for (int i = c_items - 1; i >= 3; i--) {
		if (pMenuItems[i]) {
			pMenuItems[i]->ShutDown();
			delete pMenuItems[i];
			pMenuItems[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x41caf0
eMenuReturnType cMenuManager::UpdateMenu(float p_dt, eMenuControllers p_item, sEdgeControlData* p_extra, cSecondaryControls* p_input)
{
	int depth = MenuDepth;
	if (depth > 0 && p_item != Level(depth).m_Item) {
		return tMenuReturnNoAction;
	}
	MenuHasStarted = 1;
	eMenuReturnType result;
	int active = 1;
	if (depth == 0 && m_YesNoSubMenuActive == 0) {
		active = 0;
	}
	if ((MenuFlags & 1) != 0) {
		active = 0;
	}
	if (FadeMode != tMenuFadeModeNormal) {
		active = 0;
	}
	sEdgeControlData rect;
	ClearEdgeControlData(&rect);
	if (p_input != 0) {
		for (int i = 0; i <= 2; i++) {
			if (p_input->IsControllerActive(i)) {
				rect.MergeControlData(*p_input->GetEdgeControlData(i));
			}
		}
	}
	if (p_extra != 0) {
		rect.MergeControlData(*p_extra);
	}
	cMouseControl* mouse = gTheGameManager.pSecondaryManager->pMouseControl;
	if (mouse != 0) {
		mouse->SetCursorActive(0);
	}
	MouseActiveItem = -1;
	if ((MenuFlags & 2) != 0 && (rect.EdgeButtons != 0 || (mouse != 0 && mouse->m_Active != 0 && mouse->EdgeButtons != 0))) {
		SetWaitForKeyPress(0);
		gTheGameManager.pSecondaryManager->pMessageBox->End();
		return tMenuReturnNoAction;
	}
	if (DeBounce != 0) {
		if (rect.EdgeButtons == 0) {
			DeBounce = 0;
		} else {
			active = 0;
		}
	}
	if (m_YesNoSubMenuActive != 0 && active != 0) {
		// A pop-up choice page is open: it takes the input.
		int choice = -1;
		result = tMenuReturnNoAction;
		int r = m_pYesNoSubItem->Update(choice, rect);
		bool accept = (rect.EdgeButtons & 1) != 0 || r == eMenuItemResultSelect;
		if (accept || (rect.EdgeButtons & 0x202) != 0) {
			if (accept) {
				m_LastYesNoMenuResult = m_pYesNoSubItem->YesNoValue;
				choice = 0;
			} else {
				m_LastYesNoMenuResult = 0;
				choice = 1;
			}
			m_pYesNoSubItem->End();
			eYesNoSubMenuTasks mode = m_YesNoSubMenuCurrTask;
			m_YesNoSubMenuActive = 0;
			m_YesNoSubMenuCurrTask = tYesNoSubMenuTaskNone;
			switch (mode) {
			case tYesNoSubMenuTaskQuitGame:
				if (m_LastYesNoMenuResult != 0) {
					result = tMenuReturnExitGame;
				} else {
					result = tMenuReturnNoAction;
				}
				break;
			case tYesNoSubMenuTaskContinueAdventure:
				if (m_LastYesNoMenuResult != 0) {
					gTheGameManager.pStoryManager->StartLoadedAdventure();
					FinishMenu(1);
					MenuReturnVal = tMenuReturnAdventure;
				} else {
					result = tMenuReturnNoAction;
				}
				break;
			case tYesNoSubMenuTaskLeagueConfirm:
				if (m_LastYesNoMenuResult != 0) {
					gpRaceData->CurrLeagueRace = 0;
					gpRaceData->NumLeagueWins = 0;
					gpRaceData->WorldID = gpRaceData->LeagueWorldIDs[0];
					gpRaceData->TrackID = gpRaceData->LeagueTrackIDs[0];
					gpRaceData->NumberOfLaps = gpRaceData->LeagueNumLaps[0];
					FinishMenu(1);
					MenuReturnVal = tMenuReturnRace;
				} else {
					result = tMenuReturnNoAction;
				}
				break;
			case tYesNoSubMenuTaskDeleteSlot: // PLUS
				if (m_LastYesNoMenuResult != 0) {
					LayoutSlots(s_slotShown, SaveSlots::Delete(s_slotShown) ? "DELETED" : "COULD NOT DELETE IT");
				} else {
					LayoutSlots(s_slotShown, 0);
				}
				result = tMenuReturnNoAction;
				break;
			case tYesNoSubMenuTaskReplaceSlot: // PLUS
				if (m_LastYesNoMenuResult != 0) {
					PlaceSlot();
				} else {
					LayoutSlots(s_slotTo, 0);
				}
				result = tMenuReturnNoAction;
				break;
			case tYesNoSubMenuTaskUnlock: // PLUS
				if (m_LastYesNoMenuResult != 0) {
					Unlock();
				} else {
					LayoutCheats(0);
				}
				result = tMenuReturnNoAction;
				break;
			default:
				result = tMenuReturnFinished;
				break;
			}
		}
		if (choice != -1) {
			PlayMenuSound(choice);
		}
		return result;
	}
	if (NumMenuOptions == 0 && FadeMode == tMenuFadeModeNormal) {
		return tMenuReturnNoAction;
	}
	int clickLeft;
	int clickRight;
	if (active != 0) {
		int sel;
		if (MenuDepth == 0) {
			sel = -1;
		} else {
			sel = Selected(MenuDepth);
		}
		int cur = sel;
		int step = 0;
		if ((rect.EdgeAxesBits & 8) != 0) {
			step = 1;
		} else if ((rect.EdgeAxesBits & 4) != 0) {
			step = -1;
		}
		if (step != 0 && CurrMenuType == tMenuTourCard) { // PLUS: the shop's rows are not one under another
			step = TourShop::Vertical(cur, step, TourShop::c_rows) - cur;
		}
		else if (step != 0 && CurrMenuType == tMenuPlusLobby && gpNetplay) { // PLUS: nor the lobby's, while it is the shop
			const int to = gpNetplay->MenuVertical(cur, step);
			step = to >= 0 ? to - cur : step;
		}
		clickLeft = 0;
		clickRight = 0;
		// The original reads the cursor here without a null check.
		if (mouse->m_Active == 0) {
			mouse = 0;
		} else {
			if ((mouse->EdgeButtons & 1) != 0) {
				clickLeft = 1;
			}
			if ((mouse->EdgeButtons & 2) != 0) {
				clickRight = 1;
			}
			for (int i = 0; i <= LastOption(); i++) { // PLUS: 5
				if (IsOptionValid(i) != 0 && (mouse->IsCursorWithinStringBounds(pStrings[i]) != 0
					|| (i < 5 && (CurrMenuType == tMenuPlusSwitches || CurrMenuType == tMenuPlusUnlock) && mouse->IsCursorWithinStringBounds(pStrings[9 + i]) != 0))) { // PLUS
					MouseActiveItem = i;
					break;
				}
			}
			sPoint pos;
			mouse->GetCursorPosition(pos);
			bool mouseMoved = AbsBits(MousePosition.m_X - pos.m_X) > 0.0001f || AbsBits(MousePosition.m_Y - pos.m_Y) > 0.0001f;
			if (mouseMoved) {
				if (MouseActiveItem != -1) {
					step = MouseActiveItem - sel;
				}
				MousePosition.m_X = pos.m_X;
				MousePosition.m_Y = pos.m_Y;
			}
			if (clickLeft != 0 && MouseActiveItem != -1) {
				step = MouseActiveItem - sel;
			}
		}
		int moved = 0;
		if (step != 0) {
			do {
				cur += step;
				if (cur < 0) {
					cur = LastOption(); // PLUS: 5
				} else if (cur > LastOption()) {
					cur = 0;
				}
			} while (IsOptionValid(cur) == 0);
			if (cur != sel) {
				HighlightItem(sel, 0);
				HighlightItem(cur, 1);
				Selected(MenuDepth) = cur;
				PlayMenuSound(3);
				UpdateMenuTab(0);
				moved = 1;
			}
		}
		if (!moved) {
			int hit; // both written by UpdateLeftRightMenuItems first (the original has no initialisers)
			int item;
			int result = UpdateLeftRightMenuItems(rect, hit, item);
			if (hit != 0 && item != -1) {
				PlayMenuSound(item);
			}
			if (result != 0) {
				goto finish;
			}
		}
		if (CurrMenuType == tMenuChooseCar && cur == 1 && (rect.EdgeAxesBits & 3) != 0) { // PLUS
			ChooseCarsFrom((rect.EdgeAxesBits & 2) != 0 ? 1 : -1);
			PlayMenuSound(3);
			goto finish;
		}
		if ((CurrMenuType == tMenuPlusSwitches || CurrMenuType == tMenuPlusUnlock) && (rect.EdgeAxesBits & 3) != 0) { // PLUS
			if (ChangeCheat(cur, (rect.EdgeAxesBits & 2) != 0 ? 1 : -1)) {
				PlayMenuSound(3);
			}
			goto finish;
		}
		if (CurrMenuType == tMenuPlusTour && cur == 2 && (rect.EdgeAxesBits & 3) != 0) { // PLUS
			ChangeTourRaces((rect.EdgeAxesBits & 2) != 0 ? 1 : -1);
			PlayMenuSound(3);
			goto finish;
		}
		if (CurrMenuType == tMenuSplitScreen && cur == eSplitScreenItem_BonusGame && (rect.EdgeAxesBits & 3) != 0 && !PlusSettings::Original()) { // PLUS
			ChangeTags();
			PlayMenuSound(3);
			goto finish;
		}
		if (CurrMenuType == tMenuTourCard) { // PLUS: left and right move between the cards, back takes the last choice back
			int side = (rect.EdgeAxesBits & 2) != 0 ? 1 : (rect.EdgeAxesBits & 1) != 0 ? -1 : 0;
			if (side && cur < TourShop::c_newRow) {
				HighlightItem(cur, 0);
				Selected(MenuDepth) = TourShop::Side(TourShop::Local(), cur, side);
				HighlightItem(Selected(MenuDepth), 1);
				PlayMenuSound(3);
				goto finish;
			}
			if (((rect.EdgeButtons & 0x202) != 0 || clickRight != 0) && TourShop::Back(TourShop::Local())) {
				PlayMenuSound(1);
				goto finish;
			}
		}
		if (CurrMenuType == tMenuPlusLobby && gpNetplay) { // PLUS: left and right change a row's choice, back leaves a sub-page
			int side = (rect.EdgeAxesBits & 2) != 0 ? 1 : (rect.EdgeAxesBits & 1) != 0 ? -1 : 0;
			if ((side && gpNetplay->MenuSide(this, cur, side)) || (((rect.EdgeButtons & 0x202) != 0 || clickRight != 0) && gpNetplay->MenuBack(this))) {
				PlayMenuSound(side ? 3 : 1);
				goto finish;
			}
		}
		if ((rect.EdgeButtons & 1) != 0 || (clickLeft != 0 && MouseActiveItem == cur)) {
			if (SelectMenuItem() != 0) {
				PlayMenuSound(0);
				goto finish;
			}
		}
		if ((rect.EdgeButtons & 0x202) != 0 || clickRight != 0) {
			if (CanCancelMenu() != 0) {
				// PLUS: going back keeps what was chosen on the graphics pages
				PopMenu(CurrMenuType == tMenuPlusGraphics || (CurrMenuType == tMenuGraphics && !HasCommandLineSwitch("/stretch")), 1);
				PlayMenuSound(1);
				goto finish;
			}
		}
		if (CurrMenuType == tMenuRacePause || CurrMenuType == tMenuFoyerPause) {
			if ((rect.EdgeButtons & 0x42) != 0) {
				PopMenu(0, 1);
				PlayMenuSound(1);
				MenuReturnVal = tMenuReturnResume;
			}
		}
		else if (CurrMenuType == tMenuMainMenu) {
			if ((rect.EdgeButtons & 0x2) != 0) { // PLUS: 0x42; a pad's Start is no way out
				int old;
				if (MenuDepth == 0) {
					old = -1;
				} else {
					old = Selected(MenuDepth);
				}
				HighlightItem(old, 0);
				HighlightItem(5, 1);
				Selected(MenuDepth) = 5;
				if (SelectMenuItem() != 0) {
					PlayMenuSound(0);
				}
			}
		}
	}
finish:
	UpdateDynamicMenuOptions(rect);
	result = tMenuReturnNoAction;
	if (FadeMode != tMenuFadeModeNormal) {
		result = UpdateMenuFade(p_dt);
	}
	else if (mouse != 0 && MouseActiveItem != -1) {
		mouse->SetCursorActive(1);
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x41d100
eMenuReturnType cMenuManager::UpdateMenuFade(float p_dt)
{
	eMenuReturnType result = tMenuReturnNoAction;
	p_dt = p_dt + Timer;
	Timer = p_dt;
	if (FadeMode == tMenuFadeModeFadeOut && p_dt >= g_menuFadeTime * 0.5f) {
		RemoveMenu(0);
		if (MenuDepth > 0) {
			CurrMenuType = NextMenuType;
			if (NextMenuType != tMenuTypeInvalid) {
				CreateMenu(NextMenuType, Selected(MenuDepth));
			}
		}
		FadeMode = tMenuFadeModeFadeIn;
		Timer = Timer - g_menuFadeTime * 0.5f;
	}

	if (FadeMode == tMenuFadeModeFadeIn && g_menuFadeTime * 0.5f <= Timer) {
		result = MenuReturnVal;
		FadeMode = tMenuFadeModeNormal;
		Timer = 0;
		MenuReturnVal = tMenuReturnNoAction;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x41d1e0
void cMenuManager::UpdateMenuTab(int p_flag)
{
	if (MenuHasTab != 0) {
		sPoint size;
		sPoint max;
		sPoint pos;
		pos.m_X = MenuBoundMax.m_X;
		pos.m_Y = MenuBoundMin.m_Y;
		pos.m_X = MenuTabOffset.m_X + pos.m_X;
		pos.m_Y = MenuTabOffset.m_Y + pos.m_Y;
		if (p_flag != 0) {
			max.m_X = 0.0f;
			max.m_Y = 0.0f;
			for (int i = 0; i <= 5; i++) {
				if (pStrings[i]->Text[0] != 0) {
					SetUpMenuTab(0, CurrMenuType, i, pos, size);
					if (size.m_X > max.m_X) {
						max.m_X = size.m_X;
					}
					if (size.m_Y > max.m_Y) {
						max.m_Y = size.m_Y;
					}
				}
			}
			size = max;
			MenuTabBoundMin = pos;
			MenuTabBoundMax = pos;
			MenuTabBoundMax += max;
		} else {
			size = MenuTabBoundMax;
			size.m_X = size.m_X - MenuTabBoundMin.m_X;
			size.m_Y = size.m_Y - MenuTabBoundMin.m_Y;
		}
		SetUpMenuTab(1, CurrMenuType, Selected(MenuDepth), pos, size);
	}
}

// Lays out (p_a == 0: measures only) or places (p_a == 1) the texts and the sprite of the current
// screen at p_pos; p_size receives the extent.
/// FUNCTION: LEGORACERS2 0x41d360
void cMenuManager::SetUpMenuTab(int p_a, eMenuType p_b, int p_c, const sPoint& p_pos, sPoint& p_size)
{
	if (MenuHasTab == 0) {
		return;
	}
	cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
	if (p_a == 0) {
		p_size = sPoint(0.0f, 0.0f);
	}
	float top = 0.0f;
	sPoint ext;
	ext.m_X = 0.0f;
	ext.m_Y = 0.0f;
	int count = 9;
	cTextureRect tex;
	float yoff;
	int id;
	switch (CurrMenuType) {
	case tMenuChooseTrack: {
		sPoint at;
		at = p_pos;
		at.m_X = p_size.m_X * 0.5f + at.m_X;
		count = 10;
		cTextString* title = pStrings[9];
		switch (gpRaceData->RaceType) {
		case tRaceTypeInvalid:
			id = 0x69;
			break;
		case tRaceTypeArcade:
			id = 0x68;
			break;
		case tRaceTypeLeague:
			id = 0x78;
			break;
		case tRaceTypeTimeAttack:
			id = 0x6a;
			break;
		default:
			id = -1;
			break;
		}
		title->SetText(id, 9, 0);
		title->SetScale(g_menuTabTextScale);
		title->SetPosition(at, -1);
		sRaceData* state = gpRaceData;
		int index = state->WorldID;
		if (state->RaceType == tRaceTypeLeague) {
			index = state->LeagueWorldIDs[state->CurrLeagueRace];
		}
		tex = *table->GetTextureRect(0x106 + index);
		ext = sPoint(0.125f, 0.16666667f);
		yoff = 0.02f;
		if ((state->RaceType == tRaceTypeTimeAttack || state->RaceType == tRaceTypeInvalid) && p_c >= 0 && p_c <= 4) {
			at = p_pos;
			float ilm = at.m_X;
			at.m_X = p_size.m_X * 0.5f + ilm;
			at.m_Y += 0.18666667f;
			cTextString* label = pStrings[10];
			label->SetText(0xa6, 5, 0);
			label->SetScale(g_menuTabTextScale);
			label->SetPosition(at, -1);
			at.m_Y = at.m_Y + 0.02f;
			sBestTime name = *gpGameData->m_BestTimes.GetBestLapTime(
				gpRaceData->WorldID, p_c + 1);
			cTimerText timeText(name.Time, ':');
			cTextString* time = pStrings[11];
			time->SetText((unsigned char*) timeText.m_Text, 5, 0);
			time->SetScale(g_menuTabTextScale);
			time->SetPosition(at, -1);
			at.m_Y = at.m_Y + 0.03f;
			count = 0xd;
			cTextString* who = pStrings[12];
			who->SetText(name.PlayerName.Chars, 1, 0);
			who->SetScale(g_menuTabTextScale);
			who->SetPosition(at, -1);
		} else {
			pStrings[10]->SetText(-1, 0, 0);
			pStrings[11]->SetText(-1, 0, 0);
			pStrings[12]->SetText(-1, 0, 0);
			pStrings[13]->SetText(-1, 0, 0);
		}
		break;
	}
	case tMenuChooseBonusGame: {
		sRaceData* state = gpRaceData;
		tex = *table->GetTextureRect(0x106 + state->WorldID);
		ext = sPoint(0.125f, 0.16666667f);
		yoff = 0.0f;
		if (p_c >= 0 && p_c <= 4) {
			sPoint at;
			at = p_pos;
			at.m_X = p_size.m_X * 0.5f + at.m_X;
			at.m_Y = at.m_Y + 0.16666667f;
			sBestTime name = *gpGameData->m_BestTimes.GetBestBonusTime(gpRaceData->WorldID, p_c);
			cTimerText timeText(name.Time, ':');
			count = 10;
			cTextString* text = pStrings[9];
			text->SetText(0xaf, 5, 0);
			text->CatText((unsigned char*) timeText.m_Text, 1);
			text->SetScale(g_menuTabTextScale);
			text->SetPosition(at, -1);
		} else {
			pStrings[9]->SetText(-1, 0, 0);
		}
		break;
	}
	case tMenuLeague: {
		cLeagueTracks* page = (cLeagueTracks*) pMenuItems[17];
		sPoint min = page->BoundsMin;
		sPoint max = page->BoundsMax;
		p_size = max;
		p_size.m_X = p_size.m_X - min.m_X;
		p_size.m_Y = p_size.m_Y - min.m_Y;
		top = p_size.m_Y + p_pos.m_Y;
		sPoint at;
		at = p_pos;
		at.m_X = p_size.m_X * 0.5f + at.m_X;
		page->SetNewPosition(at);
		goto measure;
	}
	case tMenuConfirm: {
		sPoint at;
		at = p_pos;
		at.m_X = p_size.m_X * 0.5f + at.m_X;
		count = 10;
		cTextString* title = pStrings[9];
		switch (gpRaceData->RaceType) {
		case tRaceTypeInvalid:
			id = 0x69;
			break;
		case tRaceTypeArcade:
			id = 0x68;
			break;
		case tRaceTypeLeague:
			id = 0x78;
			break;
		case tRaceTypeTimeAttack:
			id = 0x6a;
			break;
		case tRaceTypeBonusGame:
			id = 0x141;
			break;
		case tRaceTypeBattle:
			id = 0x79;
			break;
		default:
			id = -1;
			break;
		}
		title->SetText(id, 9, 0);
		if (Tour::Active()) {
			title->SetText((unsigned char*) "TOUR", 9, 0); // PLUS
		}
		title->SetScale(g_menuTabTextScale);
		title->SetPosition(at, -1);
		tex = *table->GetTextureRect(0x106 + gpRaceData->WorldID);
		ext = sPoint(0.125f, 0.16666667f);
		yoff = 0.02f;
		at = p_pos;
		at.m_X = p_size.m_X * 0.5f + at.m_X;
		at.m_Y += 0.18666667f;
		if (gpRaceData->RaceType != tRaceTypeBattle) {
			char digits[4];
			digits[0] = 0;
			if (gpRaceData->RaceType == tRaceTypeBonusGame) {
				id = (gpRaceData->TrackID != 1) + 0xad;
			} else {
				switch (gpRaceData->WorldID) {
				case tWorldArctic:
					id = 0x8d;
					break;
				case tWorldDino:
					id = 0x97;
					break;
				case tWorldMars:
					id = 0x9c;
					break;
				case tWorldXalax:
					id = 0xa1;
					break;
				default:
					id = 0x92;
					break;
				}
				id += gpRaceData->TrackID - 1;
				if (gpRaceData->RaceType != tRaceTypeTimeAttack) {
					int value = gpGameData->m_NumberOfLapsPerTrack[gpRaceData->TrackID + gpRaceData->WorldID * 5 - 1];
					digits[0] = (char) (value / 10 % 10 + '0');
					digits[1] = (char) (value % 10 + '0');
					digits[2] = 0;
				}
			}
			count = 0xb;
			cTextString* detail = pStrings[10];
			detail->SetText(id, 5, 0);
			if (digits[0] != 0) {
				detail->CatText((unsigned char*) digits, 1);
			}
			detail->SetScale(g_menuTabTextScale);
			detail->SetPosition(at, -1);
		}
		break;
	}
	case tMenuSFXAdjust:
	case tMenuMusicAdjust:
		tex = *table->GetTextureRect(0xaa);
		ext = sPoint(0.125f, 0.16666667f);
		yoff = 0.0f;
		break;
	default:
		return;
	}
	if (tex.Page != -1) {
		sPoint at;
		at = p_pos;
		float y = at.m_Y + yoff;
		if (p_a != 0) {
			at.m_X = p_size.m_X * 0.5f + at.m_X;
			at.m_Y = ext.m_Y * 0.5f + y;
			pTabOverlay->SetPosition(at);
			pTabOverlay->SetSize(ext);
			pTabOverlay->SetTextureRect(tex);
			pTabOverlay->SetVisibility(1);
		} else {
			if (ext.m_X > p_size.m_X) {
				p_size.m_X = ext.m_X;
			}
			float bottom = y + ext.m_Y;
			if (bottom > 0.0f) {
				top = bottom;
			}
		}
	}
measure:
	for (int i = 9; i < count; i++) {
		cTextString* text = pStrings[i];
		if (text->Text[0] != 0) {
			sPoint lo;
			sPoint hi;
			text->GetStringBounds(lo, hi);
			float width = hi.m_X - lo.m_X;
			if (width > p_size.m_X) {
				p_size.m_X = width;
			}
			if (hi.m_Y > top) {
				top = hi.m_Y;
			}
		}
	}
	p_size.m_Y = top - p_pos.m_Y;
}

// FUNCTION: LEGORACERS2 0x41dbf0
void cMenuManager::PushMenu(eMenuType p_screen, eMenuControllers p_item, int p_transient)
{
	if (MenuDepth > 0) {
		SaveMenuData();
	}
	if (p_item == -1 && MenuDepth > 0) {
		p_item = Level(MenuDepth).m_Item;
	}
	Level(MenuDepth + 1).m_Screen = p_screen;
	Level(MenuDepth + 1).m_Item = p_item;
	Level(MenuDepth + 1).m_Transient = p_transient;
	Selected(MenuDepth + 1) = 0;
	if (NextActivePlayers) {
		Level(MenuDepth + 1).m_Style = NextActivePlayers;
	} else {
		Level(MenuDepth + 1).m_Style = ActivePlayers;
	}
	FadeMode = tMenuFadeModeFadeOut;
	Timer = 0;
	MenuDepth++;
	NextMenuType = p_screen;
	NextActivePlayers = 0;
}

// FUNCTION: LEGORACERS2 0x41dcc0
void cMenuManager::PopMenu(int p_flag, int p_count)
{
	if (MenuDepth >= p_count) {
		if (p_flag) {
			SaveMenuData();
		}
		FadeMode = tMenuFadeModeFadeOut;
		MenuDepth -= p_count;
		Timer = 0;
		if (MenuDepth > 0 && Level(MenuDepth + 1).m_Transient == 0) {
			NextMenuType = Level(MenuDepth).m_Screen;
		} else {
			NextMenuType = tMenuTypeInvalid;
		}
	}
}

// FUNCTION: LEGORACERS2 0x41dd30
void cMenuManager::ClearMenuStack()
{
	do {
		if (MenuDepth >= 1) {
			MenuDepth--;
		} else {
			return;
		}
	} while (Level(MenuDepth + 1).m_Transient == 0);
}

// FUNCTION: LEGORACERS2 0x41dd50
void cMenuManager::StartMenu(eMenuType p_screen, eMenuControllers p_item)
{
	CurrMenuType = tMenuTypeInvalid;
	MenuHasStarted = 0;
	PushMenu(p_screen, p_item, 1);
}

// FUNCTION: LEGORACERS2 0x41dd80
void cMenuManager::StartNewRootMenu(eMenuType p_screen)
{
	RemoveMenu(1);
	ClearMenuStack();
	StartMenu(p_screen, tMenuControlSecondaries);
}

// FUNCTION: LEGORACERS2 0x41ddb0
void cMenuManager::RestartMenu(eMenuControllers p_flag, eMenuType p_screen)
{
	if (p_screen != tMenuTypeInvalid) {
		int depth = MenuDepth;
		sFrontEndLevel* level = &Level(depth);
		while (level->m_Screen != p_screen) {
			depth--;
			level--;
			if (depth <= 0) {
				return;
			}
			if (level[1].m_Transient != 0) {
				return;
			}
		}
		MenuDepth = depth;
	}
	FadeMode = tMenuFadeModeFadeOut;
	Timer = 0;
	if (MenuDepth > 0) {
		eMenuType screen = Level(MenuDepth).m_Screen;
		NextMenuType = screen;
		MenuHasStarted = 0;
		return;
	}
	NextMenuType = tMenuTypeInvalid;
	MenuHasStarted = 0;
}

// FUNCTION: LEGORACERS2 0x41de40
int cMenuManager::CanCancelMenu()
{
	if (MenuCancellable == 0 || MenuDepth < 2 || Level(MenuDepth).m_Transient != 0) {
		return 0;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x41de70
void cMenuManager::FinishMenu(int p_flag)
{
	RemoveMenu(1);
	if (p_flag) {
		ClearMenuStack();
	}
	FadeMode = tMenuFadeModeFadeOut;
	Timer = 0;
	NextMenuType = tMenuTypeInvalid;
	gPauseMode.CleanupPossiblePauseLock();
}

// A language and the string that names it. A struct, not two ints: only an array of structs gives this unit's constants
// the 8-byte alignment they have in the original. UNSURE-NAME
struct sLanguageEntry {
	int m_Language;
	int m_StringId;
};

// GLOBAL: LEGORACERS2 0x5302b0
extern const sLanguageEntry LanguageTablePAL[8] = {
	{0, 576}, {1, 578}, {2, 574}, {4, 579}, {5, 581}, {6, 580}, {7, 582}, {8, 577}
};

// GLOBAL: LEGORACERS2 0x5302f0
extern const sLanguageEntry LanguageTableNTSC[1] = {{3, 574}};

// PLUS: the pages of cheats. Rows on the left, what each is set to on the right (pStrings[9] onwards).
static const struct {
	eLegoCheats cheat;
	const char* name;
	int later; // changed in a race or a world, it takes effect in the next one
} c_switches[5] = {
	{tLegoCheatBeMartian, "ALWAYS ALIEN", 1},
	{tLegoCheatWideAngleCam, "WIDE ANGLE", 0},
	{tLegoCheatTopDown, "VIEW FROM ABOVE", 0},
	{tLegoCheatMirrorMode, "MIRRORED", 0},
	{tLegoCheatSuperSpeed, "SUPER SPEED", 1},
};
enum { eUnlock_Everything, eUnlock_Tracks, eUnlock_Bonus, eUnlock_Upgrades, eUnlock_Bricks };
static const struct {
	const char* name;
	int adventure; // only there
} c_unlocks[5] = {
	{"EVERYTHING", 0},
	{"TRACKS", 0},
	{"BONUS GAMES", 0},
	{"CAR UPGRADES", 1},
	{"HIDDEN BRICKS", 1},
};
static const struct {
	eLegoCheats cheat;
	const char* name;
} c_unlockWorlds[5] = {{tLegoCheatUnlockAllTracks, "ALL"}, {tLegoCheatUnlockDino, "DINO ISLAND"}, {tLegoCheatUnlockMars, "MARS"},
	{tLegoCheatUnlockArctic, "ARCTIC"}, {tLegoCheatUnlockXalax, "XALAX"}};
static int s_unlockWorld;
static const char* s_cheatNote; // what the row has done; until another row is selected
static int s_cheatNoteRow;

// PLUS: the graphics page. The rows' lists are pMenuItems[9] and [18] onwards, by row.
enum { ePlusRow_Display, ePlusRow_Size, ePlusRow_Limit, ePlusRow_Distance, ePlusRow_More, ePlusRow_Back };
enum { ePlusRow_Renderer = 4 }; // on the page behind MORE
static const int c_frameLimits[] = {0, 30, 60, 90, 120, 144, 165, 240, PlusSettings::c_noLimit}; // in the order of PlusText::eScreenRate
enum { c_frameLimitCount = sizeof(c_frameLimits) / sizeof(c_frameLimits[0]) };
static sScreenResStore s_sizes[PlusText::eOwnCount];
static int s_sizeShown;
static int s_limitShown;
static int s_distanceShown;
static int s_windowShown;

// The sizes to choose from, with their names; -> how many. The first is the desktop's own (0 x 0) in full screen, and in a
// window its present size if that is not in the list.
static int ListSizes(int* p_shown)
{
	cSecondaryManager* flow = gTheGameManager.pSecondaryManager;
	flow->FindAndStoreAvailableScreenReses();
	int full = gpDisplayChars->m_Fullscreen;
	int chosen = !full || (PlusSettings::Get(PlusSettings::eWidth) > 0);
	int count = 0;
	*p_shown = -1;
	if (full) {
		s_sizes[count].m_Width = s_sizes[count].m_Height = 0;
		*p_shown = 0;
		count++;
	}
	for (int i = 0; i < flow->m_NumAvailableScreenReses && count < PlusText::eOwnCount - 1; i++) {
		sScreenResStore size = flow->m_AvailableScreenResTable[i];
		if (chosen && size.m_Width == gpDisplayChars->m_Width && size.m_Height == gpDisplayChars->m_Height) {
			*p_shown = count;
		}
		s_sizes[count++] = size;
	}
	if (*p_shown < 0) {
		for (int k = count++; k > 0; k--) {
			s_sizes[k] = s_sizes[k - 1];
		}
		s_sizes[0].m_Width = gpDisplayChars->m_Width;
		s_sizes[0].m_Height = gpDisplayChars->m_Height;
		*p_shown = 0;
	}
	for (int j = 0; j < count; j++) {
		char name[24] = "DESKTOP";
		if (s_sizes[j].m_Width) {
			snprintf(name, sizeof(name), "%d x %d", s_sizes[j].m_Width, s_sizes[j].m_Height);
		}
		PlusText::SetOwn(j, name);
	}
	return count;
}

// Whether the player can choose between renderers here: on 32-bit Windows, unless the environment has.
static int HasRenderers()
{
#if defined(_WIN32) && !defined(_WIN64)
	return !PlusSettings::Original() && getenv("LR2_GFX") == 0;
#else
	return 0;
#endif
}

void cMenuManager::PlusGraphicsPage(float p_rowGap, float p_firstRow, float p_titleScale)
{
	int sizeShown;
	int labels[PlusText::eOwnCount];
	int i;
	int count = ListSizes(&sizeShown);
	s_sizeShown = sizeShown;
	s_limitShown = 0;
	for (i = 0; i < c_frameLimitCount; i++) {
		if (c_frameLimits[i] == PlusSettings::Get(PlusSettings::eFrameLimit)) {
			s_limitShown = i;
		}
	}
	s_distanceShown = PlusSettings::NearestDistance((int) cRenderObject::DefaultFadeFront);
	sPoint at(MenuPos.m_X + FindMenuMaxStringWidth(p_titleScale, 1.0f) * 0.5f + 0.22f, p_firstRow);
	s_windowShown = !gpDisplayChars->m_Fullscreen;
	labels[0] = PlusText::eFullScreen;
	labels[1] = PlusText::eWindow;
	int displays = 2;
	if (Vr::Available()) {
		labels[displays++] = PlusText::eVrHeadset;
		if (Vr::Wanted()) {
			s_windowShown = 2;
		}
	}
#ifdef __EMSCRIPTEN__ // the browser's to change
	labels[0] = labels[s_windowShown];
	s_windowShown = 0;
	displays = 1;
#endif
	((cStringSelect*) pMenuItems[20])->Begin(ePlusRow_Display, at, labels, displays, s_windowShown, 0, 1, 1.0f, 0.28f, 1);
	at.m_Y += p_rowGap;
	for (i = 0; i < count; i++) {
		labels[i] = PlusText::eOwn + i;
	}
	((cStringSelect*) pMenuItems[9])->Begin(ePlusRow_Size, at, labels, count, sizeShown, 0, 1, 1.0f, 0.28f, 1);
	at.m_Y += p_rowGap;
	for (i = 0; i < c_frameLimitCount; i++) {
		labels[i] = PlusText::eScreenRate + i;
	}
	((cStringSelect*) pMenuItems[18])->Begin(ePlusRow_Limit, at, labels, c_frameLimitCount, s_limitShown, 0, 1, 1.0f, 0.28f, 1);
	at.m_Y += p_rowGap;
	for (i = 0; i < PlusSettings::eDistance_Count; i++) {
		labels[i] = PlusText::eNear + i;
	}
	((cStringSelect*) pMenuItems[19])
		->Begin(ePlusRow_Distance, at, labels, PlusSettings::eDistance_Count, s_distanceShown, 0, 1, 1.0f, 0.28f, 0);
}

void cMenuManager::SavePlusGraphics()
{
	int limit = ((cStringSelect*) pMenuItems[18])->m_Selected;
	int reset = 0;
	if (limit != s_limitShown) {
		s_limitShown = limit;
		PlusSettings::Set(PlusSettings::eFrameLimit, c_frameLimits[limit]);
		int before = gpDisplayChars->m_Vsync;
		PlusSettings::ApplyFrameLimit();
		reset = gpRenderer->FollowVerticalSync() && before != gpDisplayChars->m_Vsync;
	}
	int distance = ((cStringSelect*) pMenuItems[19])->m_Selected;
	if (distance != s_distanceShown) {
		s_distanceShown = distance;
		PlusSettings::Set(PlusSettings::eDrawDistance, distance);
		cRenderObject::ChangeDetailLevel(gpGameData->m_DetailLevel);
	}
	int size = ((cStringSelect*) pMenuItems[9])->m_Selected;
	int window = ((cStringSelect*) pMenuItems[20])->m_Selected;
	if (window != s_windowShown && (window == 2 || s_windowShown == 2)) {
		// PLUS: in or out of the headset: the other build of the game takes over
		s_windowShown = window;
		if (window != 2) {
			PlusSettings::Set(PlusSettings::eWindowed, window);
		}
		Vr::Switch(window == 2);
		cSecondaryManager::RequestExitGame();
	}
	else if (window != s_windowShown) {
		// The size of the one says nothing about the other, unless it was chosen with it.
		sScreenResStore mode = s_sizes[size];
		int own = size != s_sizeShown && mode.m_Width != 0;
		if (!own) {
			Platform::GetDesktopSize(&mode.m_Width, &mode.m_Height);
			if (window) {
				mode.m_Width = mode.m_Width / 4 * 3;
				mode.m_Height = mode.m_Height / 4 * 3;
			}
		}
		mode.m_Bpp = 32;
		if (gTheGameManager.pSecondaryManager->SetScreenResolution(mode, !window)) {
			PlusSettings::Set(PlusSettings::eWindowed, window);
			PlusSettings::Set(PlusSettings::eWidth, own ? mode.m_Width : 0);
			PlusSettings::Set(PlusSettings::eHeight, own ? mode.m_Height : 0);
			gpGameData->m_vRAMSchemeGame = tVRAMHighQuality;
			gpGameData->m_vRAMSchemeSecondaries = tVRAMHighQuality;
		}
		s_windowShown = window;
		s_sizeShown = size;
	}
	else if (size != s_sizeShown || reset) {
		sScreenResStore mode = s_sizes[size];
		int desktop = mode.m_Width == 0;
		if (desktop) {
			Platform::GetDesktopSize(&mode.m_Width, &mode.m_Height);
		}
		mode.m_Bpp = 32;
		int ok = gTheGameManager.pSecondaryManager->SetScreenResolution(mode);
		if (ok && size != s_sizeShown) {
			PlusSettings::Set(PlusSettings::eWidth, desktop ? 0 : mode.m_Width);
			PlusSettings::Set(PlusSettings::eHeight, desktop ? 0 : mode.m_Height);
			gpGameData->m_vRAMSchemeGame = tVRAMHighQuality;
			gpGameData->m_vRAMSchemeSecondaries = tVRAMHighQuality;
		}
		s_sizeShown = size;
	}
}

static const char* TourRacesRow() // PLUS
{
	static char s_Row[24];
	snprintf(s_Row, sizeof(s_Row), "TOUR RACES: %d", Tour::Races());
	return s_Row;
}

static const char* TagsRow() // PLUS
{
	return NameTags::On() ? "NAME TAGS: ON" : "NAME TAGS: OFF";
}

// Builds the screen p_screen: sets up the overlay texts, the menu pages and the layout, selects
// item p_selected (moving on to the next usable one).
// FUNCTION: LEGORACERS2 0x41dec0
void cMenuManager::CreateMenu(eMenuType p_screen, int p_selected)
{
	int style = -1;
	int i;
	if (p_screen == tMenuPostRace || p_screen == tMenuTourCard) {
		cMouseControl::InRace(1); // PLUS
	}

	ActivePlayers = Level(MenuDepth).m_Style;
	MenuPos = StandardMenuPos;
	if (p_screen >= tMenuRacePause && p_screen <= tMenuPauseQuitYesNo) {
		MenuPos = PauseMenuPos;
	}
	// The layout values are copied into locals (the screens below change some of them).
	float titleOffset = g_menuTitleYOffset;
	float titleScale = g_menuTitleScale;
	float titleGap = g_menuTitleGap;
	float rowGap = g_menuRowGap;
	float tail = g_menuTailGap;
	float hintScale = g_menuHintScale;
	float helpScale = g_menuHelpScale;
	sPoint helpPos = DefaultHelpTextOutMenuPos;
	MenuHasTab = 0;
	MenuCancellable = 1;
	MouseActiveItem = -1;
	MenuTransparent = 0;
	MenuFlags = 0;
	for (i = 0; i < 5; i++) {
		GreyedOutOptions[i] = 0;
	}
	DeBounce = 1;
	switch (p_screen) {
	case tMenuFirstMenu:
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(0x1de, 0, 0);
		pStrings[1]->SetText(0x1df, 0, 0);
		pStrings[2]->SetText(5, 0, 0);
		pStrings[3]->SetText(0x1e0, 0, 0);
		gpRaceData->AdventureMode = 0;
		gpRaceData->GameType = tGameTypeInvalid;
		gpRaceData->RaceType = tRaceTypeInvalid;
		SetActivePlayers(3);
		break;
	case tMenuMainMenu:
		SaveSlots::CancelNewGame(); // PLUS
		MenuTransparent = 1;
		style = 0;
		pStrings[6]->SetText(0x8c, 0, 0);
		pStrings[0]->SetText(0x64, 0, 0);
		pStrings[1]->SetText(0x65, 0, 0);
		if (PlusOnline()) {
			pStrings[1]->SetText((unsigned char*) "MULTIPLAYER", 0, 0); // PLUS: two on this screen, or online
		}
		pStrings[2]->SetText(0x11, 0, 0);
		pStrings[3]->SetText(0xf, 0, 0);
		pStrings[4]->SetText(0x66, 0, 0);
		pStrings[5]->SetText(0x34b, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		gpRaceData->AdventureMode = 0;
		gpRaceData->GameType = tGameTypeInvalid;
		gpRaceData->RaceType = tRaceTypeInvalid;
		SetActivePlayers(3);
		gTheGameManager.pDemoManager->StartTimer();
		break;
	case tMenuOnePlayer:
		MenuTransparent = 1;
		style = 0;
		pStrings[6]->SetText(0x64, 0, 0);
		pStrings[0]->SetText(0x67, 0, 0);
		pStrings[1]->SetText(0x68, 0, 0);
		pStrings[2]->SetText(0x69, 0, 0);
		pStrings[3]->SetText(0x6a, 0, 0);
		pStrings[4]->SetText(0x141, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		if (!PlusSettings::Original()) {
			// PLUS: in the place of eOnePlayerItem_NoRaceType, BEST TIMES, which is under TIME ATTACK
			pStrings[2]->SetText((unsigned char*) "TOUR", 0, 0);
		}
		gpRaceData->AdventureMode = 0;
		gpRaceData->GameType = tGameTypeOnePlayer;
		gpRaceData->RaceType = tRaceTypeInvalid;
		SetActivePlayers(1);
		break;
	case tMenuMultiPlayer:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0x65, 0, 0);
		pStrings[0]->SetText(0x75, 0, 0);
		pStrings[1]->SetText(0x77, 0, 0);
		if (PlusOnline()) {
			pStrings[6]->SetText((unsigned char*) "MULTIPLAYER", 0, 0); // PLUS
			pStrings[1]->SetText((unsigned char*) "ONLINE", 0, 0);
		}
		else if (FE_NET->m_State != 7) {
			GreyedOutOptions[1] = 1;
		}
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		gpRaceData->GameType = tGameTypeInvalid;
		gpRaceData->RaceType = tRaceTypeInvalid;
		SetActivePlayers(3);
		break;
	case tMenuBuilder:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0x11, 0, 0);
		pStrings[0]->SetText(0x12, 0, 0);
		pStrings[1]->SetText(0x13, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		break;
	case tMenuGameOptions:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0xf, 0, 0);
		pStrings[0]->SetText(0x7b, 0, 0);
		pStrings[1]->SetText(0x7c, 0, 0);
		pStrings[2]->SetText(0x7a, 0, 0);
		if (cApplication::GetApp()->IsNTSCBuild() == 0) {
			pStrings[3]->SetText(0x23d, 0, 0);
		}
		else if (!PlusSettings::Original()) {
			pStrings[3]->SetText((unsigned char*) "CHEATS", 0, 0); // PLUS: this version has no page of languages
		}
		pStrings[4]->SetText(10, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		break;
	case tMenuLoadSave:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0x66, 0, 0);
		pStrings[0]->SetText(0x83, 0, 0);
		pStrings[1]->SetText(0x19, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		break;
	case tMenuPlusSlots: // PLUS
		SaveSlots::CancelNewGame();
		SaveSlots::LoadNext(-1);
		gpRaceData->AdventureMode = 0;
		gpRaceData->GameType = tGameTypeInvalid;
		SetActivePlayers(3);
		style = 0;
		pStrings[6]->SetText(0x66, 0, 0);
		pStrings[0]->SetText(PlusText::eSlot, 0, 0);
		pStrings[1]->SetText(0x83, 0, 0);
		pStrings[2]->SetText(0x19, 0, 0);
		pStrings[3]->SetText(PlusText::eCopyMove, 0, 0);
		pStrings[4]->SetText(PlusText::eDelete, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		break;
	case tMenuPlusSlotTo: { // PLUS
		char title[32];
		snprintf(title, sizeof(title), "COPY / MOVE SLOT %d", s_slotShown + 1);
		style = 0;
		pStrings[6]->SetText((unsigned char*) title, 0, 0);
		pStrings[0]->SetText(PlusText::eTo, 0, 0);
		pStrings[1]->SetText(PlusText::eCopy, 0, 0);
		pStrings[2]->SetText(PlusText::eMove, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		break;
	}
	case tMenuChooseMCSlot: {
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText((m_LoadSaveState == tMenuLoadSaveLoadingOptions || m_LoadSaveState == tMenuLoadSaveLoadingAdventure) ? 0x83 : 0x19, 0, 0);
		pStrings[0]->SetText(0x31e, 0, 0);
		pStrings[0]->CatText((unsigned char*) "1", 1);
		pStrings[1]->SetText(0x31e, 0, 0);
		pStrings[1]->CatText((unsigned char*) "2", 1);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[(GetParentMenuType() == tMenuLoadSave || GetParentMenuType() == tMenuAdventure) ? 8 : 7]->SetText(0xa8, 0, 0);
		p_selected = gTheGameManager.pSecondaryManager->m_MemoryCardSlot == 2;
		break;
	}
	case tMenuSound:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0x7b, 0, 0);
		pStrings[0]->SetText(9, 0, 0);
		pStrings[1]->SetText(8, 0, 0);
		pStrings[2]->SetText(0x20c, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		break;
	case tMenuControls:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0x7c, 0, 0);
		pStrings[0]->SetText(0xa9, 0, 0);
		pStrings[0]->CatText((unsigned char*) "1", 1);
		pStrings[1]->SetText(0xa9, 0, 0);
		pStrings[1]->CatText((unsigned char*) "2", 1);
		if (!HasCommandLineSwitch("/stretch")) { // PLUS; not among the original's screens
			pStrings[2]->SetText(PlusText::eSymbols, 0, 0);
		}
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		SetActivePlayers(3);
		break;
	case tMenuGraphics: {
		MenuPos = sPoint(0.375f, HasRenderers() ? 0.37f : 0.4f); // PLUS: one row and a line more
		rowGap = HasRenderers() ? 0.105f : 0.12f;
		style = 0;
		pStrings[6]->SetText(0x7a, 0, 0);
		pStrings[0]->SetText(0x32c, 0, 0);
		pStrings[1]->SetText(0x32d, 0, 0);
		pStrings[2]->SetText(0x33f, 0, 0);
		pStrings[3]->SetText(0x80, 0, 0);
		// PLUS: not under /stretch, which gives the original's screens
		int plusRow = !HasCommandLineSwitch("/stretch");
		if (plusRow) {
			pStrings[3]->SetText(PlusText::eUiOffset, 0, 0); // the resolution is on the page before this one
			if (HasRenderers()) {
				pStrings[ePlusRow_Renderer]->SetText(PlusText::eRenderer, 0, 0);
			}
		}
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		sPoint at = MenuPos;
		at.m_X = FindMenuMaxStringWidth(titleScale, 1.0f) * 0.5f - 0.08f + at.m_X;
		at.m_Y = at.m_Y + titleGap + titleOffset + 0.06f;
		cSlider* slider = (cSlider*) GetMenuItem(3);
		if (slider != 0) {
			slider->Begin(0, &at, (float) (gpGameData->m_DetailLevel - 1) * 0.11111111f, 0.11111111f, 0, 0x398,
				0x399, 0.3f);
		}
		at.m_Y = at.m_Y + rowGap;
		slider = (cSlider*) GetMenuItem(3);
		if (slider != 0) {
			slider->Begin(1, &at, (float) (gpGameData->m_ImageQuality - 1) * 0.11111111f, 0.11111111f, 0, 0x20d,
				0x20f, 0.3f);
		}
		at.m_Y = at.m_Y + rowGap;
		slider = (cSlider*) GetMenuItem(3);
		if (slider != 0) {
			slider->Begin(2, &at, (float) (gpGameData->m_GraphicsCompression - 1) * 0.25f, 0.25f, 0, 0x20d, 0x20f, 0.3f);
		}
		at.m_Y = at.m_Y + rowGap;
		slider = plusRow ? 0 : (cSlider*) GetMenuItem(3);
		if (slider != 0) {
			// UNSURE-NAME (NAME-FIT)
			static String24 modeNames[50];
			cSecondaryManager* flow = gTheGameManager.pSecondaryManager;
			int count = flow->m_NumAvailableScreenReses;
			if (count > 1) {
				int modeIndex;
				for (modeIndex = 0; modeIndex < count; modeIndex++) {
					sprintf(modeNames[modeIndex].Name, "%d x %d x %d", flow->m_AvailableScreenResTable[modeIndex].m_Width,
						flow->m_AvailableScreenResTable[modeIndex].m_Height, flow->m_AvailableScreenResTable[modeIndex].m_Bpp);
				}
				int found;
				sScreenResStore cur;
				cur.m_Width = gpDisplayChars->m_Width;
				cur.m_Height = gpDisplayChars->m_Height;
				cur.m_Bpp = gpDisplayChars->m_Bpp;
				for (modeIndex = 0; modeIndex < count; modeIndex++) {
					sScreenResStore* entry = &flow->m_AvailableScreenResTable[modeIndex];
					if (entry->m_Width >= cur.m_Width) {
						if (entry->m_Width != cur.m_Width) {
							break;
						}
						if (entry->m_Height >= cur.m_Height) {
							if (entry->m_Height != cur.m_Height) {
								break;
							}
							if (entry->m_Bpp >= cur.m_Bpp) {
								break;
							}
						}
					}
				}
				found = modeIndex;
				if (found >= count) {
					found = count - 1;
				}
				float step = 1.0f / (float) (count - 1);
				slider->Begin(3, &at, (float) found * step, step, modeNames, 0x20d, 0x20f, 0.3f);
				s_shownResolution = FloatToInt(GetSliderValue(3) * (count - 1)); // PORT: see SaveMenuData
			} else {
				pStrings[3]->SetText(-1, 0, 0);
			}
		}
		// PLUS: in the resolution's place
		cNumberSelect* offset = plusRow ? (cNumberSelect*) GetMenuItem(8) : 0;
		if (offset != 0) {
			sPoint place(at.m_X + 0.15f, MenuPos.m_Y + titleOffset + titleGap + rowGap * 3.0f);
			offset->Begin(3, place, PlusSettings::UiOffset(), 0, PlusSettings::c_maxUiOffset, 0);
			if (HasRenderers()) {
				int labels[2] = {PlusText::eSdl, PlusText::eDirect3D8};
				place.m_X += 0.08f;
				place.m_Y += rowGap;
				((cStringSelect*) pMenuItems[20])->Begin(ePlusRow_Renderer, place, labels, 2,
					PlusSettings::Get(PlusSettings::eRenderer) == PlusSettings::eRenderer_D3D8, 0, 1, 1.0f, 0.28f, 1);
				pStrings[7]->SetText(PlusText::eNextStart, 0, 0); // after the columns were measured
			}
		}
		break;
	}
	case tMenuPlusGraphics: // PLUS
		MenuPos = sPoint(0.31f, 0.4f);
		rowGap = 0.09f;
		style = 0;
		pStrings[6]->SetText(0x7a, 0, 0);
		pStrings[ePlusRow_Display]->SetText(PlusText::eDisplay, 0, 0);
		pStrings[ePlusRow_Size]->SetText(0x80, 0, 0);
		pStrings[ePlusRow_Limit]->SetText(PlusText::eFrameLimit, 0, 0);
		pStrings[ePlusRow_Distance]->SetText(PlusText::eDrawDistance, 0, 0);
		pStrings[ePlusRow_More]->SetText(PlusText::eDetails, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		PlusGraphicsPage(rowGap, MenuPos.m_Y + titleOffset + titleGap, titleScale);
		break;
	case tMenuPlusPauseSound: // PLUS
		style = 1;
		pStrings[6]->SetText(0x16, 0, 0);
		pStrings[0]->SetText(8, 0, 0);
		pStrings[1]->SetText(9, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		break;
	case tMenuPlusCheats: // PLUS
		MenuPos = gPauseMode.m_Paused ? PauseMenuPos : sPoint(0.5f, 0.5f);
		style = gPauseMode.m_Paused ? 1 : 0;
		pStrings[6]->SetText((unsigned char*) "CHEATS", 0, 0);
		pStrings[0]->SetText((unsigned char*) "SWITCH ON OR OFF", 0, 0);
		pStrings[1]->SetText((unsigned char*) "UNLOCK AND AWARD", 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		if (!gPauseMode.m_Paused) {
			pStrings[8]->SetText(0xa8, 0, 0);
		}
		break;
	case tMenuPlusSwitches: // PLUS
	case tMenuPlusUnlock:
		MenuPos = sPoint(0.5f, 0.5f);
		style = gPauseMode.m_Paused ? 1 : 0;
		pStrings[6]->SetText((unsigned char*) (p_screen == tMenuPlusSwitches ? "CHEATS" : "UNLOCK AND AWARD"), 0, 0);
		for (i = 0; i < 5; i++) {
			pStrings[i]->SetText((unsigned char*) (p_screen == tMenuPlusSwitches ? c_switches[i].name : c_unlocks[i].name), 0, 0);
			GreyedOutOptions[i] = p_screen == tMenuPlusUnlock && c_unlocks[i].adventure && !gpRaceData->AdventureMode;
		}
		pStrings[5]->SetText(6, 0, 0);
		if (!gPauseMode.m_Paused) {
			pStrings[8]->SetText(0xa8, 0, 0);
		}
		s_cheatNote = 0;
		s_unlockWorld = 0;
		break;
	case tMenuLanguage: {
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(0x23d, 0, 0);
		int back;
		if (GetRootMenuType() != tMenuLanguage) {
			back = 0xb2;
		} else {
			back = 0xb7;
		}
		pStrings[8]->SetText(back, 0, 0);
		cStringSelect* list = (cStringSelect*) GetMenuItem(9);
		if (list != 0) {
			const sLanguageEntry* table = (cApplication::GetApp()->IsNTSCBuild() != 0) ? LanguageTableNTSC : LanguageTablePAL;
			int n = (cApplication::GetApp()->IsNTSCBuild() != 0) ? 1 : 8;
			int sel;
			int modeIndex;
			int ids[9];
			for (sel = 0; sel < n; sel++) {
				if (table[sel].m_Language == gpGameData->m_Language) {
					break;
				}
			}
			if (sel == n) {
				sel = 0;
			}
			for (modeIndex = 0; modeIndex < n; modeIndex++) {
				ids[modeIndex] = table[modeIndex].m_StringId;
			}
			list->Begin(0, sPoint(0.5f, 0.44f), ids, n, sel, 0, 1, 1.0f, -1.0f, 1);
		}
		break;
	}
	case tMenuCatchUp: {
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(10, 0, 0);
		pStrings[8]->SetText(0xb2, 0, 0);
		cOnOff* toggle = (cOnOff*) GetMenuItem(7);
		if (toggle != 0) {
			toggle->Begin(0, sPoint(0.5f, 0.44f), gpGameData->m_CatchUp, 1, 1);
		}
		break;
	}
	case tMenuSFXAdjust: {
		MenuPos = sPoint(0.5f, 0.44f);
		MenuHasTab = 1;
		pStrings[0]->SetText(9, 0, 0);
		pStrings[8]->SetText(0x1c, 0, 0);
		cDial* volume = (cDial*) GetMenuItem(0);
		if (volume != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + rowGap + titleGap + titleOffset;
			volume->Begin(0, at, gpGameData->m_SFXVolume, 2, 0);
		}
		break;
	}
	case tMenuMusicAdjust: {
		MenuPos = sPoint(0.5f, 0.44f);
		MenuHasTab = 1;
		pStrings[0]->SetText(8, 0, 0);
		pStrings[8]->SetText(0x1c, 0, 0);
		cDial* volume = (cDial*) GetMenuItem(0);
		if (volume != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + rowGap + titleGap + titleOffset;
			volume->Begin(0, at, gpGameData->m_MusicVolume, 1, 0);
		}
		break;
	}
	case tMenuSoundQuality: {
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(0x20c, 0, 0);
		pStrings[8]->SetText(0xb2, 0, 0);
		cStringSelect* list = (cStringSelect*) GetMenuItem(9);
		if (list != 0) {
			int ids[3];
			ids[0] = 0x20d;
			ids[1] = 0x20e;
			ids[2] = 0x20f;
			list->Begin(0, sPoint(0.5f, 0.44f), ids, 3, gpGameData->m_SoundQuality, 0, 1, 1.0f, -1.0f, 1);
		}
		break;
	}
	case tMenuButtonSymbols: { // PLUS
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(PlusText::eSymbols, 0, 0);
		pStrings[8]->SetText(0xb2, 0, 0);
		int ids[Input::eSymbols_Count];
		for (int k = 0; k < Input::eSymbols_Count; k++) {
			ids[k] = PlusText::eSymbolsAuto + k;
		}
		((cStringSelect*) GetMenuItem(9))->Begin(0, sPoint(0.5f, 0.44f), ids, Input::eSymbols_Count, Input::Symbols(), 0, 1, 1.0f, -1.0f, 1);
		break;
	}
	case tMenuConfigure:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0xaa, 0, 0);
		pStrings[0]->SetText(0x7d, 0, 0);
		pStrings[1]->SetText(0xab, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		break;
	case tMenuChooseButtons: {
		MenuCancellable = 0;
		MenuPos = sPoint(0.5f, 0.37f);
		pStrings[0]->SetText(0x7d, 0, 0);
		cControllerConfig* mode = (cControllerConfig*) GetMenuItem(0xd);
		if (mode != 0) {
			sPoint at = MenuPos;
			unsigned int player = ~(unsigned int) ActivePlayers & 1;
			at.m_Y = at.m_Y - 0.11f;
			mode->Begin(0, at, player, 1); // PLUS: the bindings are port/input.cpp's
		}
		break;
	}
	case tMenuVibration: {
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(0xab, 0, 0);
		pStrings[8]->SetText(0xb2, 0, 0);
		cOnOff* toggle = (cOnOff*) GetMenuItem(7);
		if (toggle != 0) {
			toggle->Begin(0, sPoint(0.5f, 0.44f), gpGameData->m_RumbleOn[~(unsigned int) ActivePlayers & 1], 1, 1);
		}
		break;
	}
	case tMenuSplitScreen:
		MenuTransparent = 1;
		style = 0;
		pStrings[6]->SetText(0x75, 0, 0);
		pStrings[0]->SetText(0x68, 0, 0);
		pStrings[1]->SetText(0x78, 0, 0);
		pStrings[2]->SetText(0x79, 0, 0);
		if (!PlusSettings::Original()) {
			// PLUS: in the places of eSplitScreenItem_Adventure and _BonusGame, which this version has not
			pStrings[3]->SetText((unsigned char*) "TOUR", 0, 0);
			pStrings[4]->SetText((unsigned char*) TagsRow(), 0, 0);
		}
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		gpRaceData->AdventureMode = 0;
		gpRaceData->GameType = tGameTypeSplitScreen;
		gpRaceData->RaceType = tRaceTypeInvalid;
		SetActivePlayers(3);
		break;
	case tMenuPlusTour: { // PLUS
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		const int couch = gpRaceData->GameType == tGameTypeSplitScreen;
		gpRaceData->RaceType = tRaceTypeInvalid;
		if (couch) {
			pStrings[6]->SetText((unsigned char*) "TOUR", 0, 0);
			pStrings[1]->SetText((unsigned char*) "START TOUR", 0, 0);
			pStrings[2]->SetText((unsigned char*) TourRacesRow(), 0, 0);
		}
		else { // one player: TIME ATTACK and BEST TIMES
			pStrings[6]->SetText(0x6a, 0, 0);
			pStrings[0]->SetText(0x6a, 0, 0);
			pStrings[1]->SetText(0x69, 0, 0);
		}
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		SetActivePlayers(couch ? 3 : 1);
		break;
	}
	case tMenuNetwork:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0x77, 0, 0);
		pStrings[0]->SetText(0xb4, 0, 0);
		pStrings[1]->SetText(0xb3, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		gpRaceData->GameType = tGameTypeNetwork;
		gpRaceData->RaceType = tRaceTypeInvalid;
		SetActivePlayers(1);
		FE_NET->NeitherServerNorClient();
		break;
	case tMenuHost:
		MenuTransparent = 1;
		style = 0;
		pStrings[6]->SetText(0xb4, 0, 0);
		pStrings[0]->SetText(0x68, 0, 0);
		pStrings[1]->SetText(0x78, 0, 0);
		pStrings[2]->SetText(0x79, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		gpRaceData->GameType = tGameTypeNetwork;
		gpRaceData->RaceType = tRaceTypeInvalid;
		break;
	case tMenuChooseSession:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0xf0, 0, 0);
		pStrings[0]->SetText((unsigned char*) "SESSION1", 0, 0);
		pStrings[1]->SetText((unsigned char*) "SESSION2", 0, 0);
		pStrings[2]->SetText((unsigned char*) "SESSION3", 0, 0);
		pStrings[3]->SetText((unsigned char*) "SESSION4", 0, 0);
		pStrings[4]->SetText((unsigned char*) "SESSION5", 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		SetUpNetworkSessionsMenu();
		FE_NET->StartClient();
		break;
	case tMenuLobby: {
		MenuPos = sPoint(0.8f, 0.78f);
		MenuCancellable = 0;
		style = 0;
		pStrings[6]->SetText(0xf1, 0, 0);
		if (FE_NET->m_Mode == eNetControlModeServer) {
			pStrings[0]->SetText(0xf2, 0, 0);
			pStrings[1]->SetText(0xf3, 0, 0);
		}
		pStrings[2]->SetText(0xf4, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		cLobbyDetailsDisplay* page = (cLobbyDetailsDisplay*) GetMenuItem(0xe);
		if (page != 0) {
			page->Begin(-1, sPoint(0.68f, 0.07f), eLobbyDetailsRace);
			page->NeedsMenuBox = 1;
			page->NeedsTab = 1;
			page->SeparateFromMenu = 1;
		}
		page = (cLobbyDetailsDisplay*) GetMenuItem(0xe);
		if (page != 0) {
			page->Begin(-1, sPoint(0.07f, 0.84f), eLobbyDetailsChatEntry);
			page->NeedsMenuBox = 1;
			page->SeparateFromMenu = 1;
		}
		page = (cLobbyDetailsDisplay*) GetMenuItem(0xe);
		if (page != 0) {
			page->Begin(-1, sPoint(0.07f, 0.22f), eLobbyDetailsChatLog);
			page->NeedsMenuBox = 1;
			page->SeparateFromMenu = 1;
		}
		break;
	}
	case tMenuChooseP1OrP2:
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[6]->SetText(0x11, 0, 0);
		pStrings[0]->SetText(0xa9, 0, 0);
		pStrings[0]->CatText((unsigned char*) "1", 1);
		pStrings[1]->SetText(0xa9, 0, 0);
		pStrings[1]->CatText((unsigned char*) "2", 1);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		SetActivePlayers(3);
		break;
	case tMenuAdventure:
		SaveSlots::CancelNewGame(); // PLUS
		MenuPos = sPoint(0.5f, 0.5f);
		style = 0;
		pStrings[6]->SetText(0x67, 0, 0);
		pStrings[0]->SetText(0xac, 0, 0);
		pStrings[1]->SetText(0x340, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		if (gTheGameManager.pStoryManager->m_Backup.m_Valid != 1) {
			GreyedOutOptions[1] = 1;
		}
		if (!SaveSlots::CanStartNew()) { // PLUS
			GreyedOutOptions[0] = 1;
			pStrings[7]->SetText((unsigned char*) "ALL SLOTS ARE IN USE", 0, 0);
		}
		else if (SaveSlots::Active() && !GreyedOutOptions[1]) {
			char line[16];
			snprintf(line, sizeof(line), "SLOT %d", SaveSlots::InPlay() + 1);
			pStrings[7]->SetText((unsigned char*) line, 0, 0);
		}
		break;
	case tMenuLeague: {
		MenuPos = sPoint(0.32f, 0.5f);
		MenuHasTab = 1;
		style = 0;
		pStrings[6]->SetText(0x78, 0, 0);
		pStrings[0]->SetText(0xf2, 0, 0);
		pStrings[1]->SetText(0x11a, 0, 0);
		pStrings[2]->SetText(0x11b, 0, 0);
		pStrings[3]->SetText(0x72, 0, 0);
		pStrings[4]->SetText(0x11c, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		if (gpRaceData->NumLeagueRaces == 0) {
			GreyedOutOptions[0] = 1;
			GreyedOutOptions[2] = 1;
			GreyedOutOptions[3] = 1;
			p_selected = 1;
		} else if (gpRaceData->NumLeagueRaces >= 10) {
			GreyedOutOptions[1] = 1;
			GreyedOutOptions[4] = 1;
			p_selected = 0;
		}
		cLeagueTracks* page = (cLeagueTracks*) GetMenuItem(0x11);
		if (page != 0) {
			page->Begin(-1, sPoint(0.73f, 0.35f), eLobbyDetailsChatEntry);
			page->SeparateFromMenu = 1;
		}
		break;
	}
	case tMenuChooseWorld: {
		MenuTransparent = 1;
		style = 0;
		pStrings[6]->SetText(0x6b, 0, 0);
		pStrings[0]->SetText(0x84, 0, 0);
		pStrings[1]->SetText(0x86, 0, 0);
		pStrings[2]->SetText(0x87, 0, 0);
		pStrings[3]->SetText(0x85, 0, 0);
		pStrings[4]->SetText(0x88, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		for (i = 0; i < 5; i++) {
			if (gpGameData->m_TrackLockData.IsWorldUnlocked(i) == 0 && GetParentMenuType() != tMenuPlusLobby) { // PLUS: online, any world's cars
				int slot;
				switch (i) {
				case tWorldArctic:
					slot = 3;
					break;
				case tWorldDino:
					slot = 1;
					break;
				case tWorldMars:
					slot = 2;
					break;
				default:
					slot = i;
					break;
				}
				GreyedOutOptions[slot] = 1;
			}
		}
		unsigned int choice;
		switch (gpGameData->m_LastSelectedWorld) {
		case tWorldArctic:
			choice = 3;
			break;
		case tWorldDino:
			choice = 1;
			break;
		case tWorldMars:
			choice = 2;
			break;
		case tWorldXalax:
			choice = 4;
			break;
		default:
			choice = 0;
			break;
		}
		if (GetParentMenuType() == tMenuPlusLobby) { // PLUS: whose cars; the lobby's page is behind it (ESC, a pad's B, right click)
			static const int Rows[6] = {0, 3, 1, 2, 4, 5};
			choice = 0;
			pStrings[6]->SetText((unsigned char*) "CARS FROM", 0, 0);
			if (PlusSpecial::Kinds()) {
				pStrings[5]->SetText((unsigned char*) "PLUS", 0, 0);
			}
			if (CarsFrom >= 0 && CarsFrom < (PlusSpecial::Kinds() ? 6 : 5)) {
				p_selected = Rows[CarsFrom];
				break;
			}
		}
		if (GreyedOutOptions[choice] == 0) {
			p_selected = choice;
		}
		break;
	}
	case tMenuChooseTrack: {
		MenuPos = sPoint(0.42f, 0.5f);
		MenuHasTab = 1;
		int car = gpRaceData->WorldID;
		if (gpRaceData->RaceType == tRaceTypeLeague) {
			car = gpRaceData->LeagueWorldIDs[gpRaceData->CurrLeagueRace];
		}
		int count = 5;
		int base;
		switch (car) {
		case tWorldArctic:
			base = 0x8d;
			break;
		case tWorldDino:
			base = 0x97;
			break;
		case tWorldMars:
			base = 0x9c;
			break;
		case tWorldXalax:
			base = 0xa1;
			break;
		default:
			base = 0x92;
			count = 4;
			break;
		}
		int title = 0x6c;
		if (gpRaceData->RaceType == tRaceTypeInvalid) {
			title = 0x69;
		}
		style = 0;
		pStrings[6]->SetText(title, 0, 0);
		for (i = 0; i < count; i++) {
			pStrings[i]->SetText(base + i, 0, 0);
		}
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		for (i = 0; i < count; i++) {
			if (gpGameData->m_TrackLockData.IsTrackUnlocked(car, i + 1) == 0) {
				GreyedOutOptions[i] = 1;
			}
		}
		int chosen = gpGameData->m_LastSelectedTrack[car] - 1;
		if (GreyedOutOptions[chosen] == 0) {
			p_selected = chosen;
		}
		break;
	}
	case tMenuChooseNumberOfLaps: {
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(0xb, 0, 0);
		pStrings[8]->SetText(0xb2, 0, 0);
		cNumberSelect* number = (cNumberSelect*) GetMenuItem(8);
		if (number != 0) {
			int car;
			int level;
			sRaceData* state = gpRaceData;
			if (state->RaceType == tRaceTypeLeague) {
				car = state->LeagueWorldIDs[state->CurrLeagueRace];
				level = state->LeagueTrackIDs[state->CurrLeagueRace];
			} else {
				car = state->WorldID;
				level = state->TrackID;
			}
			int laps = gpGameData->m_NumberOfLapsPerTrack[level + car * 5 - 1];
			number->Begin(0, sPoint(0.5f, 0.44f), laps, 1, 5, 1);
		}
		break;
	}
	case tMenuChooseBonusGame:
		MenuPos = sPoint(0.5f, 0.5f);
		MenuHasTab = 1;
		style = 0;
		pStrings[6]->SetText(0xb0, 0, 0);
		pStrings[0]->SetText(0xad, 0, 0);
		pStrings[1]->SetText(0xae, 0, 0);
		pStrings[5]->SetText(6, 0, 0);
		pStrings[8]->SetText(0xa8, 0, 0);
		for (i = 0; i < 2; i++) {
			if (gpGameData->m_TrackLockData.IsBonusUnlocked(gpRaceData->WorldID, i) == 0) {
				GreyedOutOptions[i] = 1;
			}
		}
		break;
	case tMenuEnterName: {
		MenuCancellable = 0;
		MenuPos = sPoint(0.5f, 0.36f);
		pStrings[0]->SetText(0xb6, 0, 0);
		pStrings[8]->SetText(0xb1, 0, 0);
		sPageFlag* flag = (sPageFlag*) GetMenuItem(0xc);
		if (flag != 0 && gpNetplay && gpNetplay->NameToEnter()) { // PLUS
			flag->Begin(0, sPoint(0.5f, 0.25f), gpNetplay->NameToEnter(), 1, sPageFlag::c_most);
		}
		else if (flag != 0) {
			flag->Begin(0, sPoint(0.5f, 0.25f),
				gpGameData->m_PlayerName[~(unsigned int) ActivePlayers & 1].Chars, 1);
		}
		break;
	}
	case tMenuChooseRacer: {
		MenuPos = sPoint(0.5f, 0.36f);
		pStrings[0]->SetText(0x6e, 0, 0);
		pStrings[8]->SetText(0xb2, 0, 0);
		cMiniFigSelect* choice = (cMiniFigSelect*) GetMenuItem(10);
		if (choice != 0) {
			choice->Begin(0, sPoint(0.5f, 0.3f), 1.0f, 0, 1, 1);
			choice->NeedsMenuBox = 1;
			cBodypartManager* db = gTheGameManager.pBodypartManager;
			int windowStart0 = db->m_HeadCount - 8;
			int windowStart1 = db->m_FaceGroupCount - 8;
			int windowStart2 = db->m_TorsoCount - 8;
			int windowStart3 = db->m_LegCount - 8;
			for (int j = 0; j < 8; j++) {
				choice->AddMiniFig(sCharacterInfo(windowStart0 + j, windowStart1 + j, windowStart2 + j, windowStart3 + j));
			}
			for (int k = 0; k < 2; k++) {
				choice->AddMiniFig(gpGameData->m_StoredCharacters[k]);
			}
			choice->SetCurrMiniFig(gpGameData->m_LastSelectedCharacter[~ActivePlayers & 1]);
		}
		break;
	}
	case tMenuChooseCar: {
		MenuPos = sPoint(0.5f, 0.36f);
		pStrings[0]->SetText(0x6d, 0, 0);
		pStrings[8]->SetText(0xb2, 0, 0);
		cCarSelect* blob = (cCarSelect*) GetMenuItem(0xb);
		if (blob != 0) {
			int first = 0;
			int total = 0;
			int withExtras = 1;
			int ids[5];
			int counts[5];
			ids[1] = 0;
			ids[2] = 0;
			ids[3] = 0;
			ids[4] = 0;
			counts[1] = 0;
			counts[2] = 0;
			counts[3] = 0;
			counts[4] = 0;
			if (gpRaceData->RaceType == tRaceTypeBonusGame && gpRaceData->WorldID == tWorldSandyBay) {
				ids[0] = 0x2d;
				counts[0] = 1;
				withExtras = 0;
				first = 1;
			} else {
				ids[0] = FirstCarsPerWorld[0];
				counts[0] = NumCarsPerWorld[0];
				ids[1] = FirstCarsPerWorld[2];
				counts[1] = NumCarsPerWorld[2];
				ids[2] = FirstCarsPerWorld[3];
				counts[2] = NumCarsPerWorld[3];
				ids[3] = FirstCarsPerWorld[1];
				counts[3] = NumCarsPerWorld[1];
				ids[4] = FirstCarsPerWorld[4];
				counts[4] = NumCarsPerWorld[4];
			}
			blob->Begin(0, sPoint(0.5f, 0.3f), 1.0f, first, 1, 1);
			blob->NeedsMenuBox = 1;
			for (i = 0; i < 5; i++) {
				sBrickCreationWrapper** model = gTheGameManager.pSecondaryManager->pCarCreationData + ids[i];
				int n = counts[i];
				static const int Worlds[5] = {tWorldSandyBay, tWorldDino, tWorldMars, tWorldArctic, tWorldXalax}; // PLUS
				if (n > 0) {
					total += n;
					do {
						blob->AddCar(*model, Worlds[i]); // PLUS: the world
						model++;
						n--;
					} while (n != 0);
				}
			}
			if (withExtras != 0) {
				sBrickCreationWrapper* rec = gpGameData->m_GarageCars;
				total += 0x28;
				for (int n = 0x28; n != 0; n--) {
					blob->AddCar(rec, (0x28 - n) / 8); // PLUS: the world
					rec++;
				}
				cCarLockData* flags = &gpGameData->m_CarLockData;
				sBrickCreationWrapper** table = gTheGameManager.pSecondaryManager->pCarCreationData;
				for (i = 0; i < NumUnlockableCars; i++) {
					int id = UnlockableCars[i];
					if (flags->IsCarUnlocked(id) != 0) {
						blob->AddCar(table[id], id == 15 ? tWorldArctic : tWorldXalax); // PLUS: the world
						total++;
					}
				}
				for (i = 0; i < PlusSpecial::Listed(); i++) { // PLUS
					blob->AddCar(PlusSpecial::Set(i), PlusSpecial::Category);
					total++;
				}
			}
			int sel = gpGameData->m_LastSelectedCar[~ActivePlayers & 1];
			if (sel >= total) {
				sel = 0;
			}
			blob->SetCurrCar(sel);
			if (withExtras && PlusSpecial::Kinds()) {
				ChooseCarsFrom(0); // PLUS
			}
		}
		break;
	}
	case tMenuConfirm: {
		MenuPos = sPoint(0.4f, 0.36f);
		if (gpRaceData->GameType != tGameTypeNetwork || FE_NET->m_Mode != eNetControlModeClient) {
			MenuHasTab = 1;
		}
		unsigned int who = ~ActivePlayers & 1;
		pStrings[0]->SetText(gpGameData->m_PlayerName[who].Chars, 0, 0);
		pStrings[8]->SetText(0xb7, 0, 0);
		sInitRacerData* player = &gpRaceData->RacerData[who];
		cMiniFigSelect* choice = (cMiniFigSelect*) GetMenuItem(10);
		if (choice != 0) {
			sPoint at = MenuPos;
			at.m_X = at.m_X + 0.125f;
			at.m_Y = at.m_Y + 0.09f;
			choice->Begin(-1, at, 0.5f, 1, 0, 1);
			choice->AddMiniFig(PlusCheats::AlienInMenus() ? PlusCheats::AlienCharacter() : player->Character); // PLUS: player->Character
			choice->SetCurrMiniFig(0);
			choice->NeedsMenuBox = 1;
		}
		cCarSelect* blob = (cCarSelect*) GetMenuItem(0xb);
		if (blob != 0) {
			sPoint at = MenuPos;
			at.m_X = at.m_X - 0.1f;
			at.m_Y = at.m_Y - 0.06f;
			blob->Begin(-1, at, 0.5f, 1, 1, 1);
			blob->AddCar(&player->Bricks);
			blob->SetCurrCar(0);
			blob->NeedsMenuBox = 1;
		}
		cYesNo* ch = (cYesNo*) GetMenuItem(1);
		if (ch != 0) {
			sPoint at(0.5f, MenuPos.m_Y + 0.44f);
			ch->Begin(0, at, 1, -1, -1, 0xb8, -1, 0.8f, 0, 1);
			ch->NeedsMenuBox = 1;
			ch->SeparateFromMenu = 1;
		}
		break;
	}
	case tMenuRacePause: {
		style = 1;
		pStrings[6]->SetText(0x16, 0, 0);
		pStrings[0]->SetText(0x17, 0, 0);
		pStrings[1]->SetText(0x18, 0, 0);
		pStrings[2]->SetText(8, 0, 0);
		pStrings[3]->SetText(9, 0, 0);
		if (gpRaceData->AdventureMode != 0 && gpRaceData->RaceType == tRaceTypeFoyer) {
			pStrings[4]->SetText(0x19, 0, 0);
		}
		else if (CheatsInPause()) {
			pStrings[4]->SetText((unsigned char*) "CHEATS", 0, 0); // PLUS
		}
		int id = 0x239;
		if (gpRaceData->RaceType == tRaceTypeBattle) {
			id = 0x33c;
		} else if (gpRaceData->RaceType == tRaceTypeBonusGame) {
			id = 0x33b;
		} else if (gpRaceData->RaceType == tRaceTypeLeague) {
			id = 0x3a3;
		}
		pStrings[5]->SetText(id, 0, 0);
		break;
	}
	case tMenuFoyerPause: {
		style = 1;
		pStrings[6]->SetText(0x16, 0, 0);
		pStrings[0]->SetText(0x17, 0, 0);
		pStrings[1]->SetText(8, 0, 0);
		pStrings[2]->SetText(9, 0, 0);
		pStrings[3]->SetText(0x19, 0, 0);
		if (CheatsInPause()) {
			pStrings[4]->SetText((unsigned char*) "CHEATS", 0, 0); // PLUS
		}
		if (CarInPause()) { // PLUS: the two volumes have a page of their own then
			pStrings[1]->SetText((unsigned char*) "SOUND", 0, 0);
			pStrings[2]->SetText((unsigned char*) "CHANGE CAR", 0, 0);
		}
		int id;
		if (gTheGameManager.pFoyerManager->m_ExploreMode != 0) {
			id = 0x247;
		} else {
			id = 0x23a;
		}
		pStrings[5]->SetText(id, 0, 0);
		break;
	}
	case tMenuPauseRestartYesNo: {
		style = 1;
		pStrings[6]->SetText(0x16, 0, 0);
		pStrings[0]->SetText(0x18, 0, 0);
		pStrings[7]->SetText(0x1c, 0, 0);
		cYesNo* ch = (cYesNo*) GetMenuItem(1);
		if (ch != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + rowGap + titleGap + titleOffset + 0.04f;
			ch->Begin(0, at, 0, -1, -1, 0x1b, -1, 0.8f, 0, 1);
			sPoint lo = ch->BoundsMin;
			sPoint hi = ch->BoundsMax;
			tail = hi.m_Y - lo.m_Y + 0.08f;
		}
		break;
	}
	case tMenuPauseMusicAdjust: {
		style = 1;
		pStrings[6]->SetText(0x16, 0, 0);
		pStrings[0]->SetText(8, 0, 0);
		pStrings[7]->SetText(0x1c, 0, 0);
		cDial* volume = (cDial*) GetMenuItem(0);
		if (volume != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + rowGap + titleGap + titleOffset;
			volume->Begin(0, at, gpGameData->m_MusicVolume, 1, 0);
			sPoint lo = volume->BoundsMin;
			sPoint hi = volume->BoundsMax;
			tail = hi.m_Y - lo.m_Y + 0.03f;
		}
		break;
	}
	case tMenuPauseSFXAdjust: {
		style = 1;
		pStrings[6]->SetText(0x16, 0, 0);
		pStrings[0]->SetText(9, 0, 0);
		pStrings[7]->SetText(0x1c, 0, 0);
		cDial* volume = (cDial*) GetMenuItem(0);
		if (volume != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + rowGap + titleGap + titleOffset;
			volume->Begin(0, at, gpGameData->m_SFXVolume, 2, 0);
			sPoint lo = volume->BoundsMin;
			sPoint hi = volume->BoundsMax;
			tail = hi.m_Y - lo.m_Y + 0.03f;
		}
		break;
	}
	case tMenuPauseQuitYesNo: {
		int id = 0x239;
		if (gPauseMode.m_Paused != 0) {
			style = 1;
			pStrings[6]->SetText(0x16, 0, 0);
			switch (gpRaceData->RaceType) {
			case tRaceTypeFoyer:
				id = gTheGameManager.pFoyerManager->m_ExploreMode != 0 ? 0x247 : 0x23a;
				break;
			case tRaceTypeBattle:
				id = 0x33c;
				break;
			case tRaceTypeBonusGame:
				id = 0x33b;
				break;
			case tRaceTypeLeague:
				id = 0x3a3;
				break;
			}
		} else if (gpRaceData->AdventureMode != 0) {
			id = 0x23a;
		}
		pStrings[0]->SetText(id, 0, 0);
		pStrings[7]->SetText(0x1c, 0, 0);
		cYesNo* ch = (cYesNo*) GetMenuItem(1);
		if (ch != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + rowGap + titleGap + titleOffset + 0.04f;
			int entry;
			int noEntry;
			if (id == 0x23a) {
				entry = 0x348;
				noEntry = 0x1b;
			} else {
				entry = 0x1b;
				noEntry = -1;
			}
			ch->Begin(0, at, 0, -1, -1, entry, noEntry, 0.8f, 0, 1);
			sPoint lo = ch->BoundsMin;
			sPoint hi = ch->BoundsMax;
			tail = hi.m_Y - lo.m_Y + 0.08f;
		}
		break;
	}
	case tMenuLoadSaveYesNo: {
		if (GetRootMenuType() == tMenuSparkyFoyer) {
			MenuPos = SparkyFoyerMenuPos;
		} else {
			MenuPos = sPoint(0.5f, 0.45f);
		}
		int id;
		if (m_LoadSaveState == tMenuLoadSaveLoadingAdventure) {
			id = 0x340;
		} else {
			id = m_LoadSaveState != tMenuLoadSaveLoadingOptions ? 0x19 : 0x83;
		}
		pStrings[0]->SetText(id, 0, 0);
		int row;
		if (gTheGameManager.GetGameState() != tGSSecondaries) {
			row = 7;
		} else {
			row = 8;
		}
		pStrings[row]->SetText(0x1c, 0, 0);
		cYesNo* ch = (cYesNo*) GetMenuItem(1);
		if (ch != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + rowGap + titleGap + titleOffset + 0.06f;
			ch->Begin(0, at, 0, -1, -1, 0x1b, -1, 0.8f, 0, 1);
			sPoint lo = ch->BoundsMin;
			sPoint hi = ch->BoundsMax;
			tail = hi.m_Y - lo.m_Y + 0.08f;
		}
		break;
	}
	case tMenuBootLoadGame: {
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(0x83, 0, 0);
		cYesNo* ch = (cYesNo*) GetMenuItem(1);
		if (ch != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + titleGap + titleOffset + 0.08f;
			ch->Begin(0, at, 0, -1, -1, -1, -1, 0.8f, 0, 1);
		}
		break;
	}
	case tMenuPostRace: {
		MenuPos = sPoint(0.5f, 0.5f);
		style = 1;
		int title = 99;
		if (gpRaceData->RaceType == tRaceTypeBonusGame) {
			title = 0x39a;
		} else if (gpRaceData->RaceType == tRaceTypeBattle) {
			title = 0x39b;
		}
		pStrings[6]->SetText(title, 0, 0);
		if (Tour::Active() && !Tour::Net() && gpRaceData->CurrLeagueRace >= gpRaceData->NumLeagueRaces) {
			// PLUS: won by points
			static char s_Winner[40];
			if (Tour::Couch()) {
				snprintf(s_Winner, sizeof(s_Winner), "PLAYER %d WINS THE TOUR", Tour::Winner() + 1);
			}
			else if (Tour::Winner() == 0) {
				snprintf(s_Winner, sizeof(s_Winner), "TOUR WON!");
			}
			else {
				snprintf(s_Winner, sizeof(s_Winner), "TOUR OVER: YOU ARE %d OF 8", Tour::Standing(0));
			}
			pStrings[6]->SetText((unsigned char*) s_Winner, 0, 0);
		}
		if (gpRaceData->AdventureMode != 0) {
			pStrings[0]->SetText(0x14c, 0, 0);
			if (gpRaceData->WorldID != tWorldSandyBay) {
				pStrings[3]->SetText(0x23b, 0, 0);
			}
		}
		if (gpRaceData->RaceType == tRaceTypeLeague) {
			if (gpRaceData->CurrLeagueRace < gpRaceData->NumLeagueRaces) {
				pStrings[0]->SetText(0x13f, 0, 0);
				if (Tour::Active() && !Tour::Net()) { // PLUS: the shop first; the next race is its way out
					pStrings[0]->SetText((unsigned char*) "UPGRADE YOUR CAR", 0, 0);
				}
			}
			cPostRaceInfo* page = (cPostRaceInfo*) GetMenuItem(2);
			if (page != 0 && !Tour::Active()) { // PLUS: a tour has its standings there (port/tour_shop.cpp)
				sPoint at = MenuPos;
				at.m_Y = rowGap * 3.0f + at.m_Y + titleGap + titleOffset + 0.1f;
				page->Begin(-1, at);
				page->NeedsMenuBox = 1;
				page->SeparateFromMenu = 1;
			}
		} else {
			// cmp 2 / jne, then a sub 3 / je / dec chain whose three arms are identical (orig 0x420643).
			switch (gpRaceData->RaceType) {
			case tRaceTypeBattle:
				pStrings[1]->SetText(0x238, 0, 0);
				break;
			case tRaceTypeBonusGame:
				pStrings[1]->SetText(0x238, 0, 0);
				break;
			default:
				pStrings[1]->SetText(0x238, 0, 0);
				break;
			}
		}
		if (gpRaceData->RaceType != tRaceTypeBattle && gpRaceData->RaceType != tRaceTypeBonusGame && gpRaceData->GameType != tGameTypeNetwork &&
			gpControlInterface->ReplayAllowed() != 0) {
			pStrings[2]->SetText(0x62, 0, 0);
		}
		int id = 7;
		if (gpRaceData->AdventureMode != 0) {
			id = 0x23a;
		} else if (gpRaceData->RaceType == tRaceTypeBonusGame) {
			id = 0x33b;
		}
		pStrings[5]->SetText(id, 0, 0);
		if (gpNetplay && gpNetplay->InLobbyRace()) {
			// PLUS: both go back to the lobby
			for (i = 0; i < 5; i++) {
				pStrings[i]->SetText(-1, 0, 0);
			}
			// The tour's shop comes first, over the race.
			pStrings[5]->SetText((unsigned char*) (TourShop::Due() ? "UPGRADE YOUR CAR" : "BACK TO THE LOBBY"), 0, 0);
		}
		break;
	}
	case tMenuSparkyFoyer:
		MenuPos = SparkyFoyerMenuPos;
		pStrings[0]->SetText(0x17, 0, 0);
		pStrings[1]->SetText(0x19, 0, 0);
		pStrings[2]->SetText(0x23b, 0, 0);
		break;
	case tMenuSparkySaveGame: {
		MenuPos = sPoint(0.5f, 0.5f);
		pStrings[0]->SetText(0x19, 0, 0);
		cYesNo* ch = (cYesNo*) GetMenuItem(1);
		if (ch != 0) {
			sPoint at = MenuPos;
			at.m_Y = at.m_Y + titleGap + titleOffset + 0.06f;
			ch->Begin(0, at, 0, -1, -1, -1, -1, 0.8f, 0, 1);
		}
		break;
	}
	case tMenuJumpPoint:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 1;
		pStrings[6]->SetText(0x14e, 0, 0);
		pStrings[0]->SetText(0x86, 0, 0);
		pStrings[1]->SetText(0x87, 0, 0);
		pStrings[2]->SetText(0x85, 0, 0);
		pStrings[3]->SetText(0x88, 0, 0);
		break;
	case tMenuTourCard: {
		// PLUS: a tour's shop, drawn over the menu (port/tour_shop.cpp); these rows are what can be chosen
		MenuPos = sPoint(0.5f, 0.5f);
		MenuTransparent = 1;
		style = 0;
		MenuCancellable = 0;
		const TourShop::sShop shop = TourShop::Local();
		SetActivePlayers(1 << (Tour::Net() ? 0 : Tour::Shopper())); // with their own controls
		for (i = 0; i < TourShop::c_rows; i++) {
			pStrings[i]->SetText((unsigned char*) TourShop::Row(shop, i), 0, 0);
		}
		break;
	}
	case tMenuPlusLobby: // PLUS
		MenuPos = sPoint(0.5f, 0.5f);
		MenuTransparent = 1;
		style = 0;
		MenuCancellable = 0;
		gpRaceData->AdventureMode = 0;
		gpRaceData->GameType = tGameTypeOnePlayer; // the builders are one player's
		SetActivePlayers(1);
		if (gpNetplay) {
			gpNetplay->MenuText(this);
		}
		break;
	case tMenuBonusAward:
		MenuPos = sPoint(0.5f, 0.5f);
		style = 1;
		pStrings[6]->SetText(0x1da, 0, 0);
		pStrings[0]->SetText(0x1db, 0, 0);
		pStrings[1]->SetText(0x1dc, 0, 0);
		pStrings[2]->SetText(0x1dd, 0, 0);
		break;
	}
	FindNumMenuOptions();
	for (i = 0; i < 5; i++) {
		if (GreyedOutOptions[i] != 0) {
			pStrings[i]->SetColour(GreyedOutColour);
		} else {
			cBGRA white(0xffffffffu);
			pStrings[i]->SetColour(white);
		}
	}
	int sel;
	if (NumMenuOptions != 0) {
		sel = p_selected;
		int ok = IsOptionValid(p_selected);
		while (ok == 0) {
			sel++;
			if (sel > 5) {
				sel = 0;
			}
			if (sel == p_selected) {
				break;
			}
			ok = IsOptionValid(sel);
		}
	} else {
		sel = p_selected;
	}
	Selected(MenuDepth) = sel;
	HighlightItem(Selected(MenuDepth), 1);
	sPoint pos = MenuPos;
	pos.m_Y = pos.m_Y + titleOffset;
	pStrings[6]->SetScale(titleScale);
	pStrings[6]->SetPosition(pos, 1);
	if (style >= 0) {
		pStrings[6]->SetColour(MenuTitleColours[style]);
	}
	pos.m_Y = pos.m_Y + titleGap;
	for (i = 0; i < 5; i++) {
		if (pStrings[i]->Text[0] != 0) {
			pStrings[i]->SetPosition(pos, 1);
			pos.m_Y = pos.m_Y + rowGap;
		}
	}
	pStrings[5]->SetPosition(pos, 1);
	pos.m_Y = pos.m_Y + tail;
	pStrings[7]->SetScale(hintScale);
	pStrings[7]->SetPosition(pos, 1);
	pStrings[8]->SetScale(helpScale);
	pStrings[8]->SetPosition(helpPos, 1);
	if (p_screen == tMenuTourCard) {
		LayoutTourCards(); // PLUS
		return;
	}
	if (p_screen == tMenuPlusSlots) {
		LayoutSlots(s_slotShown >= 0 ? s_slotShown : SaveSlots::InPlay(), s_slotNote); // PLUS
		s_slotNote = 0;
		return;
	}
	if (p_screen == tMenuPlusSlotTo) {
		LayoutSlots(s_slotTo, 0); // PLUS
		return;
	}
	if (p_screen == tMenuPlusSwitches || p_screen == tMenuPlusUnlock) {
		LayoutCheats(0); // PLUS
		return;
	}
	if (p_screen == tMenuPlusLobby) {
		if (gpNetplay) {
			gpNetplay->MenuLayout(this); // PLUS
		}
		return;
	}
	if (p_screen == tMenuChooseCar && pStrings[1]->Text[0]) {
		pStrings[1]->SetPosition(sPoint(MenuPos.m_X, 0.825f), 1); // PLUS: under the car
	}
	FindMenuBounds();
	UpdateMenuTab(1);
}

int cMenuManager::CarsFrom; // PLUS: static, as the gate compares the object

// PLUS: the second row of CHOOSE CAR: only one world's cars, or the special vehicles, are gone through.
int cMenuManager::ChooseCarsFrom(int p_step)
{
	static const char* const Names[6] = {"SANDY BAY", "DINO", "MARS", "ARCTIC", "XALAX", "PLUS"};
	static const int Order[6] = {tWorldSandyBay, tWorldDino, tWorldMars, tWorldArctic, tWorldXalax, PlusSpecial::Category};
	cCarSelect* cars = (cCarSelect*) pMenuItems[0xb]; // GetMenuItem finds only free ones
	if (!cars->Active) {
		return 0;
	}
	int at = 0;
	while (at < 5 && Order[at] != cars->Category()) {
		at++;
	}
	at = (at + p_step + 6) % 6;
	if (p_step) {
		cars->SetCategory(Order[at]);
	}
	char text[32];
	snprintf(text, sizeof(text), "CARS: %s", Names[at]);
	pStrings[1]->SetText((unsigned char*) text, 0, 0);
	if (p_step) { // the text is set anew: its size and place too
		pStrings[1]->SetPosition(sPoint(MenuPos.m_X, 0.825f), 1);
	}
	return 1;
}

// PLUS: the tour's shop page: its rows where the drawing has them, for the mouse. Every frame: what they say changes.
void cMenuManager::LayoutTourCards()
{
	const int to = TourShop::Bumper(Selected(MenuDepth));
	if (to != Selected(MenuDepth)) {
		HighlightItem(Selected(MenuDepth), 0);
		Selected(MenuDepth) = to;
		HighlightItem(to, 1);
		PlayMenuSound(3);
	}
	const TourShop::sShop shop = TourShop::Local();
	for (int i = 0; i < TourShop::c_rows; i++) {
		float x, y;
		TourShop::RowPlace(shop, i, x, y);
		pStrings[i]->SetText((unsigned char*) TourShop::Row(shop, i), 0, 0);
		pStrings[i]->SetScale(0.55f);
		pStrings[i]->SetPosition(sPoint(x, y), 1);
		pStrings[i]->SetColour(cBGRA(0x00000000u)); // the page shows them
	}
	FindMenuBounds();
}

int cMenuManager::CarInPause()
{
	return PlusSpecial::Kinds() && gpRaceData->AdventureMode && gpRaceData->GameType == tGameTypeOnePlayer
		&& gTheGameManager.pFoyerManager->m_State == tFoyerStateIdle;
}

int cMenuManager::CheatsInPause()
{
	return !PlusSettings::Original() && !NetRacers() && !(gpNetplay && gpNetplay->InLobbyRace());
}

// PLUS: every frame the page is up. The game keeps the texts' pointers, so they are all literals.
void cMenuManager::LayoutCheats(const char* p_note)
{
	int i;
	int unlock = Screen() == tMenuPlusUnlock;
	int row = Selected(MenuDepth);
	const float left = 0.2f;
	const float right = 0.64f;
	s_cheatNote = p_note && row == s_cheatNoteRow ? p_note : 0;
	pStrings[6]->SetPosition(sPoint(0.5f, 0.23f), 1);
	for (i = 0; i < 6; i++) {
		pStrings[i]->SetPosition(sPoint(left, 0.33f + 0.065f * (float) i), 0);
	}
	for (i = 0; i < 5; i++) {
		const char* value = "";
		if (!unlock) {
			value = PlusCheats::On(c_switches[i].cheat) ? "ON" : "OFF";
		}
		else if (i == eUnlock_Tracks) {
			value = c_unlockWorlds[s_unlockWorld].name;
		}
		else if (GreyedOutOptions[i]) {
			value = "IN ADVENTURE";
		}
		cTextString* text = pStrings[9 + i];
		text->SetText((unsigned char*) value, 0, 0);
		text->SetScale(GreyedOutOptions[i] ? 0.6f : 1.0f);
		text->SetColour(GreyedOutOptions[i] ? GreyedOutColour : cBGRA(0xffffffffu));
		text->SetPosition(sPoint(right, 0.33f + 0.065f * (float) i), 0);
	}
	int inRace = !unlock && gPauseMode.m_Paused;
	const char* note = s_cheatNote ? s_cheatNote : inRace && row >= 0 && row < 5 && c_switches[row].later ? "FROM THE NEXT RACE" : "";
	pStrings[7]->SetText((unsigned char*) note, 0, 0);
	pStrings[7]->SetScale(0.6f);
	pStrings[7]->SetPosition(sPoint(0.5f, 0.74f), 1);
	MenuBoundMin = sPoint(0.14f, 0.21f);
	MenuBoundMax = sPoint(0.86f, inRace || note[0] ? 0.78f : 0.73f);
}

void cMenuManager::ChangeTags() // PLUS
{
	NameTags::Set(!NameTags::On());
	cTextString* row = pStrings[eSplitScreenItem_BonusGame];
	sPoint at = row->Desc.Position;
	at.m_X += row->StringWidth * 0.5f;
	row->SetText((unsigned char*) TagsRow(), 0, 0);
	row->SetPosition(at, 1);
	row->SetClipWindow(sPoint(0.0f, 0.0f), sPoint(1.0f, 1.0f)); // the page's is as wide as its rows were
}

void cMenuManager::ChangeTourRaces(int p_step) // PLUS
{
	Tour::ChangeRaces(p_step);
	cTextString* row = pStrings[2];
	sPoint at = row->Desc.Position;
	at.m_X += row->StringWidth * 0.5f;
	row->SetText((unsigned char*) TourRacesRow(), 0, 0);
	row->SetPosition(at, 1);
	row->SetClipWindow(sPoint(0.0f, 0.0f), sPoint(1.0f, 1.0f));
}

int cMenuManager::ChangeCheat(int p_row, int p_step)
{
	if (p_row < 0 || p_row > 4) {
		return 0;
	}
	if (Screen() == tMenuPlusUnlock) {
		if (p_row != eUnlock_Tracks) {
			return 0;
		}
		s_unlockWorld = (s_unlockWorld + p_step + 5) % 5;
	}
	else {
		PlusCheats::Set(c_switches[p_row].cheat, !PlusCheats::On(c_switches[p_row].cheat));
	}
	LayoutCheats(0);
	return 1;
}

// PLUS: the button code's own way (cLegoCheatDetector::ActivateCheat): in an adventure its story, else what the menus offer.
void cMenuManager::Unlock()
{
	static const eLegoCheats c_cheats[5] = {tLegoCheatAwardEverything, tLegoCheatUnlockAllTracks, tLegoCheatUnlockBonusGames,
		tLegoCheatAwardCarUpgrades, tLegoCheatFindAllHiddenGoldenBricks};
	cLegoCheatDetector* cheats = gTheGameManager.pSecondaryManager->m_pCheatDetector;
	int row = Selected(MenuDepth);
	if (row < 0 || row > 4) {
		return;
	}
	cheats->ActivateCheat(row == eUnlock_Tracks ? c_unlockWorlds[s_unlockWorld].cheat : c_cheats[row]);
	if (row == eUnlock_Everything && !gpRaceData->AdventureMode) {
		cheats->ActivateCheat(tLegoCheatUnlockBonusGames); // outside the adventure the code leaves them out
	}
	s_cheatNoteRow = row;
	LayoutCheats(gpRaceData->AdventureMode ? "DONE" : "DONE. NOT SAVED YET");
}

// PLUS: the slots page, and the one behind it that asks for the slot to copy or move to, which has no row for the slot it comes from:
// rows on the left, on the right who drives in the slot shown and how far he has come. Called again when another slot is chosen or
// its file has changed.
void cMenuManager::LayoutSlots(int p_slot, const char* p_note)
{
	int i;
	static SaveSlots::sInfo s_info; // of the slot shown
	int target = Screen() == tMenuPlusSlotTo;
	(target ? s_slotTo : s_slotShown) = p_slot;
	SaveSlots::GetInfo(p_slot, s_info);
	int empty = s_info.m_State == SaveSlots::eEmpty;
	int inPlay = p_slot == SaveSlots::InPlay();

	if (!target) {
		pStrings[1]->SetText(empty ? 0xac : 0x83, 0, 0);
		GreyedOutOptions[1] = s_info.m_State == SaveSlots::eDamaged;
		GreyedOutOptions[2] = !inPlay;
		GreyedOutOptions[3] = s_info.m_State != SaveSlots::eGood;
		GreyedOutOptions[4] = empty;
	}
	for (i = 0; i < 5; i++) {
		pStrings[i]->SetColour(GreyedOutOptions[i] ? GreyedOutColour : cBGRA(0xffffffffu));
	}
	if (!IsOptionValid(Selected(MenuDepth))) {
		HighlightItem(Selected(MenuDepth), 0);
		pStrings[Selected(MenuDepth)]->SetColour(GreyedOutColour);
		Selected(MenuDepth) = 0;
	}
	HighlightItem(Selected(MenuDepth), 1);

	const float left = 0.3f;
	const float right = 0.68f;
	pStrings[6]->SetPosition(sPoint(0.5f, 0.2f), 1);
	for (i = 0; i < 6; i++) {
		pStrings[i]->SetPosition(sPoint(i ? left : left - 0.09f, 0.31f + 0.075f * (float) (target && i == 5 ? 3 : i)), 1);
	}
	cStringSelect* list = (cStringSelect*) pMenuItems[9];
	if (!list->Active) {
		int labels[SaveSlots::c_count];
		int count = 0;
		for (i = 0; i < SaveSlots::c_count; i++) {
			if (target && i == s_slotShown) {
				continue;
			}
			char number[8];
			snprintf(number, sizeof(number), "%d / %d", i + 1, SaveSlots::c_count);
			PlusText::SetOwn(i, number);
			labels[count++] = PlusText::eOwn + i;
		}
		list->Begin(0, sPoint(left + 0.07f, 0.31f), labels, count, target && p_slot > s_slotShown ? p_slot - 1 : p_slot, 0, 1, 1.0f, 0.12f, 1);
	}
	else if (!target && list->m_Selected != p_slot) {
		list->m_Selected = p_slot;
		list->SetText(p_slot);
	}

	cMiniFigSelect* driver = (cMiniFigSelect*) pMenuItems[10];
	driver->End();
	if (s_info.m_HasDriver) {
		driver->Begin(-1, sPoint(right, 0.26f), 0.7f, 1, 1, 0);
		driver->AddMiniFig(s_info.m_Driver);
		driver->SetCurrMiniFig(0);
	}

	static const int c_worlds[5] = {0x84, 0x85, 0x86, 0x87, 0x88}; // by eWorldType
	char line[64] = "";
	pStrings[9]->SetText(s_info.m_Name, 0, 0);
	if (empty) {
		snprintf(line, sizeof(line), "EMPTY");
	}
	else if (s_info.m_State == SaveSlots::eDamaged) {
		snprintf(line, sizeof(line), "THIS FILE IS DAMAGED");
	}
	else if (!s_info.m_Adventure) {
		snprintf(line, sizeof(line), "NO ADVENTURE YET");
	}
	else {
		snprintf(line, sizeof(line), "%d OF 35 GOLDEN BRICKS", s_info.m_Bricks);
	}
	pStrings[10]->SetText((unsigned char*) line, 0, 0);
	pStrings[11]->SetText(s_info.m_Adventure && s_info.m_World >= 0 && s_info.m_World < 5 ? c_worlds[s_info.m_World] : -1, 0, 0);
	snprintf(line, sizeof(line), "%s%s", s_info.m_Date, inPlay ? (empty ? "IN PLAY" : "  IN PLAY") : "");
	pStrings[12]->SetText((unsigned char*) line, 0, 0);
	pStrings[7]->SetText((unsigned char*) (p_note ? p_note : ""), 0, 0);
	pStrings[7]->SetScale(0.6f);
	pStrings[7]->SetPosition(sPoint(0.5f, 0.79f), 1);
	for (i = 9; i <= 12; i++) {
		pStrings[i]->SetScale(i == 9 ? 0.8f : 0.6f);
		pStrings[i]->SetPosition(sPoint(right, i == 9 ? 0.6f : 0.62f + 0.04f * (float) (i - 9)), 1);
	}
	MenuBoundMin = sPoint(0.1f, 0.18f); // the same box for every slot
	MenuBoundMax = sPoint(0.9f, 0.82f);
	pStrings[8]->SetPosition(DefaultHelpTextOutMenuPos, 1);
}

// PLUS
void cMenuManager::PlaceSlot()
{
	static char s_note[32];
	if (!(s_slotMove ? SaveSlots::Move(s_slotShown, s_slotTo) : SaveSlots::Copy(s_slotShown, s_slotTo))) {
		LayoutSlots(s_slotTo, s_slotMove ? "COULD NOT MOVE IT" : "COULD NOT COPY IT");
		return;
	}
	snprintf(s_note, sizeof(s_note), "%s FROM SLOT %d", s_slotMove ? "MOVED" : "COPIED", s_slotShown + 1);
	s_slotNote = s_note;
	s_slotShown = s_slotTo;
	PopMenu(1, 1);
}

// FUNCTION: LEGORACERS2 0x420be0
void cMenuManager::RemoveMenu(int p_flag)
{
	if (p_flag) {
		SaveMenuData();
	} else {
		int screen = CurrMenuType;
		if (screen == tMenuSFXAdjust || screen == tMenuMusicAdjust || screen == tMenuPauseSFXAdjust || screen == tMenuPauseMusicAdjust) {
			gTheGameManager.pSecondaryManager->SetSoundSettings();
		}
	}

	int i;
	cMouseControl::InRace(0); // PLUS
	if (gpNetplay) {
		gpNetplay->MenuRemove(this); // PLUS
	}
	for (i = 0; i < 14; i++) {
		HighlightItem(i, 0);
	}
	for (i = 0; i < 14; i++) {
		pStrings[i]->SetText(-1, 0, 0);
	}
	if (pTabOverlay) {
		pTabOverlay->SetVisibility(0);
	}
	for (i = 0; i < c_items; i++) {
		if (pMenuItems[i]) {
			pMenuItems[i]->End();
		}
	}
}

// FUNCTION: LEGORACERS2 0x420c80
cMenuItem* cMenuManager::GetMenuItem(int p_screen)
{
	int count;
	switch (p_screen) {
	case tMenuMultiPlayer:
		count = 4;
		break;
	case tMenuMusicAdjust:
		count = 3;
		break;
	// original: one case per screen. The direct jump table proves it: VC6 builds the two-level byte table when
	// 4 x (case ranges) + ~13 <= 3 x (table size); 18 entries need >= 11 ranges.
	case tMenuFirstMenu:
		count = 1;
		break;
	case tMenuMainMenu:
		count = 1;
		break;
	case tMenuOnePlayer:
		count = 1;
		break;
	case tMenuChooseMCSlot:
		count = 1;
		break;
	case tMenuSound:
		count = 1;
		break;
	case tMenuControls:
		count = 1;
		break;
	case tMenuGraphics:
		count = 1;
		break;
	case tMenuLanguage:
		count = 1;
		break;
	case tMenuCatchUp:
		count = 1;
		break;
	case tMenuSFXAdjust:
		count = 1;
		break;
	case tMenuChooseButtons:
		count = 1;
		break;
	default:
		return 0;
	}

	int last = count - 1 + p_screen;
	int i;
	for (i = p_screen; i <= last; i++) {
		if (pMenuItems[i]->Active == 0) {
			break;
		}
	}
	if (i > last) {
		return 0;
	}
	return pMenuItems[i];
}

// A text colour built in the argument list (each call site has its own 4-byte temporary in the original).
struct sFeColourArg {
	sFeColourArg(unsigned int p_value) : m_value(p_value) {}
	unsigned int m_value;
};

// A cleared input record built in the argument list.
struct sFeInputClear : public sEdgeControlData {
	sFeInputClear()
	{
		EdgeAxesBits = 0;
		AxesBits = 0;
		EdgeButtons = 0;
		Buttons = 0;
	}
};

// The "accept" action of the front-end menus: switches on the current screen and the selected item.
// Returns 1 when something happened (the menus then swallow the click).
// FUNCTION: LEGORACERS2 0x420d30
int cMenuManager::SelectMenuItem()
{
	if (MenuDepth == 0) {
		return 0;
	}
	int result = 1;
	// 0x406cd0 is the folded `return 1`; the original calls it as the attract mode's own method (cDemoManager, Demo Mode.cpp).
	cDemoManager* demos = (cDemoManager*) gTheGameManager.pSecondaryManager->pControls;
	int item = Selected(MenuDepth);
	cNetworkControl* net;
	switch (Screen()) {
	case tMenuFirstMenu:
		switch (item) {
		case 0:
			break;
		case 1:
			break;
		case 2:
			break;
		case 3:
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuMainMenu:
		switch (item) {
		case eMainMenuItem_OnePlayer:
			if (demos->StateMenu(1) != 0) {
				PushMenu(tMenuOnePlayer, tMenuControlSameAsParent, 0);
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eMainMenuItem_SplitScreen:
			if (demos->StateMenu(3) != 0) {
				PushMenu(PlusOnline() ? tMenuMultiPlayer : tMenuSplitScreen, tMenuControlSameAsParent, 0);
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eMainMenuItem_ChooseP1OrP2:
			PushMenu(tMenuChooseP1OrP2, tMenuControlSameAsParent, 0);
			break;
		case eMainMenuItem_GameOptions:
			PushMenu(tMenuGameOptions, tMenuControlSameAsParent, 0);
			break;
		case eMainMenuItem_LoadSave:
			s_slotShown = -1; // PLUS
			PushMenu(SaveSlots::Active() ? tMenuPlusSlots : tMenuLoadSave, tMenuControlSameAsParent, 0); // PLUS
			break;
		case eMainMenuItem_QuitGame:
			m_YesNoSubMenuCurrTask = tYesNoSubMenuTaskQuitGame;
			StartYesNoSubMenu(sPoint(0.5f, 0.5f), 0, -1, -1, 0x348, 0x1b);
			break;
		default:
			result = 0;
			break;
		}
		gTheGameManager.pDemoManager->Sleep();
		break;
	case tMenuOnePlayer:
		switch (item) {
		case eOnePlayerItem_Adventure:
			gpRaceData->AdventureMode = 1;
			PushMenu(tMenuAdventure, tMenuControlSameAsParent, 0);
			break;
		case eOnePlayerItem_Arcade:
			gpRaceData->RaceType = tRaceTypeArcade;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eOnePlayerItem_NoRaceType:
			if (!PlusSettings::Original()) {
				Lobby::OpenSolo(); // PLUS: a tour's setup
				PushMenu(tMenuPlusLobby, tMenuControlSameAsParent, 0);
				break;
			}
			gpRaceData->RaceType = tRaceTypeInvalid;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eOnePlayerItem_TimeAttack:
			if (!PlusSettings::Original()) {
				PushMenu(tMenuPlusTour, tMenuControlSameAsParent, 0); // PLUS: or the best times
				break;
			}
			gpRaceData->RaceType = tRaceTypeTimeAttack;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eOnePlayerItem_BonusGame:
			gpRaceData->RaceType = tRaceTypeBonusGame;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eOnePlayerItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuPlusTour: // PLUS
		if (gpRaceData->GameType != tGameTypeSplitScreen && item <= 1) { // TIME ATTACK, BEST TIMES
			gpRaceData->RaceType = item ? tRaceTypeInvalid : tRaceTypeTimeAttack;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		}
		switch (item) {
		case 1:
			if (demos->StateMenu(1) == 0) {
				result = 0;
				PlayMenuSound(2);
				break;
			}
			Tour::Start(1); // the tracks are drawn; next the names, drivers and cars
			NextActivePlayers = 1;
			PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
			break;
		case 2:
			ChangeTourRaces(1);
			break;
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuMultiPlayer:
		switch (item) {
		case eMultiPlayerItem_SplitScreen:
			PushMenu(tMenuSplitScreen, tMenuControlSameAsParent, 0);
			break;
		case eMultiPlayerItem_Network:
			if (PlusOnline()) { // PLUS
				result = gpNetplay->GoOnline();
				break;
			}
			PushMenu(tMenuNetwork, tMenuControlSameAsParent, 0);
			break;
		case eMultiPlayerItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuBuilder:
		switch (item) {
		case eBuilderItem_CharacterBuilder:
			FinishMenu(0);
			MenuReturnVal = tMenuReturnCharacterBuilder;
			break;
		case eBuilderItem_ChooseWorld:
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eBuilderItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuGameOptions:
		switch (item) {
		case eGameOptionsItem_Sound:
			PushMenu(tMenuSound, tMenuControlSameAsParent, 0);
			break;
		case eGameOptionsItem_Controls:
			PushMenu(tMenuControls, tMenuControlSameAsParent, 0);
			break;
		case eGameOptionsItem_Graphics:
			PushMenu(HasCommandLineSwitch("/stretch") ? tMenuGraphics : tMenuPlusGraphics, tMenuControlSameAsParent, 0); // PLUS
			break;
		case eGameOptionsItem_Language:
			PushMenu(cApplication::GetApp()->IsNTSCBuild() ? tMenuPlusCheats : tMenuLanguage, tMenuControlSameAsParent, 0); // PLUS
			break;
		case eGameOptionsItem_CatchUp:
			PushMenu(tMenuCatchUp, tMenuControlSameAsParent, 0);
			break;
		case eGameOptionsItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuLoadSave:
		switch (item) {
		case eLoadSaveItem_Load:
			m_LoadSaveState = tMenuLoadSaveLoadingOptions;
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case eLoadSaveItem_Save:
			m_LoadSaveState = tMenuLoadSaveSavingOptions;
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case eLoadSaveItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuPlusSlots: { // PLUS
		int slot = ((cStringSelect*) pMenuItems[9])->m_Selected;
		switch (item) {
		case 1:
			if (GreyedOutOptions[4]) { // empty: a new adventure in it
				if (!SaveSlots::NewGame(slot)) {
					result = 0;
					break;
				}
				gpRaceData->AdventureMode = 1;
				gpRaceData->GameType = tGameTypeOnePlayer;
				gpRaceData->RaceType = tRaceTypeInvalid;
				gTheGameManager.pStoryManager->ResetStoryData();
				NextActivePlayers = 1;
				PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
				break;
			}
			SaveSlots::LoadNext(slot);
			m_LoadSaveState = tMenuLoadSaveLoadingOptions;
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case 2:
			m_LoadSaveState = tMenuLoadSaveSavingOptions;
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case 3:
			s_slotTo = SaveSlots::FirstEmpty();
			if (s_slotTo < 0) {
				s_slotTo = (slot + 1) % SaveSlots::c_count;
			}
			PushMenu(tMenuPlusSlotTo, tMenuControlSameAsParent, 0);
			break;
		case 4:
			pMenuItems[10]->End(); // the driver would stand in front of the question
			m_YesNoSubMenuCurrTask = tYesNoSubMenuTaskDeleteSlot;
			StartYesNoSubMenu(sPoint(0.5f, 0.5f), 0, -1, -1, PlusText::eDeleteSure, 0x1b);
			break;
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	}
	case tMenuPlusSlotTo: // PLUS
		switch (item) {
		case 1:
		case 2: {
			s_slotMove = item == 2;
			SaveSlots::sInfo info; // what would be lost
			SaveSlots::GetInfo(s_slotTo, info);
			if (info.m_State == SaveSlots::eEmpty && !SaveSlots::Unsaved(s_slotTo)) {
				PlaceSlot();
				break;
			}
			char name[12];
			char line[40];
			int i;
			for (i = 0; i < 11 && info.m_Name[i]; i++) {
				name[i] = (char) info.m_Name[i];
			}
			name[i] = 0;
			if (info.m_State != SaveSlots::eGood) {
				snprintf(line, sizeof(line), "%s", info.m_State == SaveSlots::eEmpty ? "NOT SAVED YET" : "THIS FILE IS DAMAGED");
			}
			else if (!info.m_Adventure) {
				snprintf(line, sizeof(line), "%s: NO ADVENTURE YET", name);
			}
			else {
				snprintf(line, sizeof(line), "%s: %d OF 35 BRICKS", name, info.m_Bricks);
			}
			PlusText::SetOwn(SaveSlots::c_count + 1, line);
			snprintf(line, sizeof(line), "REPLACE SLOT %d?", s_slotTo + 1);
			PlusText::SetOwn(SaveSlots::c_count, line);
			pMenuItems[10]->End(); // the driver would stand in front of the question
			m_YesNoSubMenuCurrTask = tYesNoSubMenuTaskReplaceSlot;
			StartYesNoSubMenu(sPoint(0.5f, 0.5f), 0, -1, -1, PlusText::eOwn + SaveSlots::c_count, PlusText::eOwn + SaveSlots::c_count + 1);
			break;
		}
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuChooseMCSlot:
		switch (item) {
		case 0:
		case 1:
			gTheGameManager.pSecondaryManager->SetMemoryCardSlot(item + 1);
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuSound:
		switch (item) {
		case eSoundItem_SFXAdjust:
			PushMenu(tMenuSFXAdjust, tMenuControlSameAsParent, 0);
			break;
		case eSoundItem_MusicAdjust:
			PushMenu(tMenuMusicAdjust, tMenuControlSameAsParent, 0);
			break;
		case eSoundItem_SoundQuality:
			PushMenu(tMenuSoundQuality, tMenuControlSameAsParent, 0);
			break;
		case eSoundItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuControls:
		switch (item) {
		case eControlsItem_Player1:
		case eControlsItem_Player2:
			if (demos->StateMenu(item + 1) != 0) {
				NextActivePlayers = item + 1;
				PushMenu(tMenuConfigure, tMenuControlSameAsParent, 0); // PLUS: the buttons at once; the PC had no vibration
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eControlsItem_Symbols: // PLUS
			PushMenu(tMenuButtonSymbols, tMenuControlSameAsParent, 0);
			break;
		case eControlsItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuPlusPauseSound: // PLUS
		if (item == 5) {
			PopMenu(1, 1);
		}
		else {
			PushMenu(item ? tMenuPauseSFXAdjust : tMenuPauseMusicAdjust, tMenuControlSameAsParent, 0);
		}
		break;
	case tMenuPlusCheats: // PLUS
		switch (item) {
		case 0:
		case 1:
			PushMenu(item ? tMenuPlusUnlock : tMenuPlusSwitches, tMenuControlSameAsParent, 0);
			break;
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuPlusSwitches: // PLUS
	case tMenuPlusUnlock:
		if (item == 5) {
			PopMenu(1, 1);
		}
		else if (Screen() == tMenuPlusUnlock) {
			m_YesNoSubMenuCurrTask = tYesNoSubMenuTaskUnlock;
			StartYesNoSubMenu(sPoint(0.5f, 0.5f), 0, -1, -1,
				gpRaceData->AdventureMode ? PlusText::eUnlockAdventureSure : PlusText::eUnlockSure, 0x1b);
		}
		else {
			result = ChangeCheat(item, 1);
		}
		break;
	case tMenuPlusGraphics: // PLUS
		switch (item) {
		case ePlusRow_More:
			PushMenu(tMenuGraphics, tMenuControlSameAsParent, 0);
			break;
		case ePlusRow_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuGraphics:
		switch (item) {
		case 0:
		case 1:
		case 2:
		case 3:
			result = 0;
			break;
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuLanguage:
		if (item == 0) {
			if (GetRootMenuType() == tMenuLanguage) {
				StartNewRootMenu(tMenuMainMenu);
			} else {
				PopMenu(1, 1);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuConfigure:
		switch (item) {
		case eConfigureItem_ChooseButtons:
			PushMenu(tMenuChooseButtons, tMenuControlSameAsParent, 0);
			break;
		case eConfigureItem_Vibration:
			PushMenu(tMenuVibration, tMenuControlSameAsParent, 0);
			break;
		case eConfigureItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuChooseButtons:
		if (item == 0 && ControllerConfigDone(0)) { // PLUS
			PopMenu(1, 1);
		} else {
			result = 0;
		}
		break;
	case tMenuSplitScreen:
		switch (item) {
		case eSplitScreenItem_Adventure:
			if (!PlusSettings::Original()) { // PLUS
				PushMenu(tMenuPlusTour, tMenuControlSameAsParent, 0);
				break;
			}
			gpRaceData->AdventureMode = 1;
			PushMenu(tMenuAdventure, tMenuControlSameAsParent, 0);
			break;
		case eSplitScreenItem_Arcade:
			gpRaceData->RaceType = tRaceTypeArcade;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eSplitScreenItem_League:
			if (demos->StateMenu(1) != 0) {
				gpRaceData->RaceType = tRaceTypeLeague;
				NextActivePlayers = 1;
				PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
				gpRaceData->NumLeagueRaces = 0;
				gpRaceData->CurrLeagueRace = 0;
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eSplitScreenItem_BonusGame:
			if (!PlusSettings::Original()) { // PLUS
				ChangeTags();
				break;
			}
			gpRaceData->RaceType = tRaceTypeBonusGame;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eSplitScreenItem_Battle:
			gpRaceData->RaceType = tRaceTypeBattle;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eSplitScreenItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuNetwork:
		switch (item) {
		case eNetworkItem_Host:
			PushMenu(tMenuHost, tMenuControlSameAsParent, 0);
			net = FE_NET;
			net->m_Mode = 1;
			net->m_ServerState = eNetServerStateIdle;
			break;
		case eNetworkItem_Join:
			PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
			net = FE_NET;
			net->m_Mode = 2;
			net->m_ClientState = eNetClientStateIdle;
			break;
		case eNetworkItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuHost:
		switch (item) {
		case eHostItem_Arcade:
			gpRaceData->RaceType = tRaceTypeArcade;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eHostItem_League:
			gpRaceData->RaceType = tRaceTypeLeague;
			NextActivePlayers = 1;
			PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
			break;
		case eHostItem_Battle:
			gpRaceData->RaceType = tRaceTypeBattle;
			PushMenu(tMenuChooseWorld, tMenuControlSameAsParent, 0);
			break;
		case eHostItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuChooseSession:
		switch (item) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
			if (FE_NET->ConnectToServer(item) != 0) {
				PushMenu(tMenuLobby, tMenuControlSameAsParent, 0);
			}
			break;
		case 5:
			FE_NET->StopClient();
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuChooseP1OrP2:
		switch (item) {
		case eChooseP1OrP2Item_Player1:
		case eChooseP1OrP2Item_Player2:
			if (demos->StateMenu(item + 1) != 0) {
				NextActivePlayers = item + 1;
				PushMenu(tMenuBuilder, tMenuControlSameAsParent, 0);
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eChooseP1OrP2Item_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuLobby:
		if ((FE_NET->m_ServerState == eNetServerStateLobby || FE_NET->m_ClientState == eNetClientStateLobby) && FE_NET->m_IsChatEntryOpen != 0) {
			break;
		}
		switch (item) {
		case eLobbyItem_StartRace:
			FE_NET->ServerStartingPreRace();
			break;
		case eLobbyItem_Ready: {
			int off = gpNetworkManager->IsServerReady() == 0;
			gpNetworkManager->ServerIsReady(off);
			if (off != 0) {
				pStrings[1]->SetText(0xf3, 0x41, 0);
			} else {
				pStrings[1]->SetText(0x10b, 0x41, 0);
			}
			break;
		}
		case eLobbyItem_Chat:
			FE_NET->m_IsChatEntryOpen = 1;
			SetControlsActive(0);
			break;
		case eLobbyItem_Back:
			if (FE_NET->m_Mode == eNetControlModeServer) {
				FE_NET->StopServer();
			} else {
				FE_NET->StopClient();
			}
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuAdventure:
		switch (item) {
		case eAdventureItem_NewGame:
			if (!SaveSlots::NewGame(-1)) { // PLUS
				result = 0;
				break;
			}
			gTheGameManager.pStoryManager->ResetStoryData();
			PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
			break;
		case eAdventureItem_Continue:
			m_YesNoSubMenuCurrTask = tYesNoSubMenuTaskContinueAdventure;
			StartYesNoSubMenu(sPoint(0.5f, 0.55f), 0, -1, -1, 0x1b, -1);
			break;
		case eAdventureItem_Back:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuLeague:
		switch (item) {
		case eLeagueItem_Start:
			if (demos->StateMenu(3) != 0) {
				m_YesNoSubMenuCurrTask = tYesNoSubMenuTaskLeagueConfirm;
				StartYesNoSubMenu(sPoint(0.5f, 0.5f), 1, -1, -1, 0x1b, -1);
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eLeagueItem_AddTrack:
			if (gpRaceData->NumLeagueRaces < 10) {
				gpRaceData->CurrLeagueRace = gpRaceData->NumLeagueRaces;
				PushMenu(tMenuChooseWorld, tMenuControlSecondaries, 0);
			}
			break;
		case eLeagueItem_RemoveTrack:
			if (gpRaceData->NumLeagueRaces > 0) {
				cLeagueTracks* list = (cLeagueTracks*) pMenuItems[17];
				if ((MenuFlags & 1) != 0) {
					int slot = list->m_Selected;
					gpRaceData->NumLeagueRaces = gpRaceData->NumLeagueRaces - 1;
					while (slot < gpRaceData->NumLeagueRaces) {
						gpRaceData->LeagueWorldIDs[slot] = gpRaceData->LeagueWorldIDs[slot + 1];
						gpRaceData->LeagueTrackIDs[slot] = gpRaceData->LeagueTrackIDs[slot + 1];
						gpRaceData->LeagueNumLaps[slot] = gpRaceData->LeagueNumLaps[slot + 1];
						slot++;
					}
					int changed;
					((cLeagueTracks*) pMenuItems[17])->Update(changed, sFeInputClear());
				} else {
					list->SetControlsActive(1);
					SetControlsActive(0);
				}
			}
			if (gpRaceData->NumLeagueRaces == 0) {
				Selected(MenuDepth) = 1;
				HighlightItem(2, 0);
				HighlightItem(1, 1);
				GreyedOutOptions[0] = 1;
				pStrings[0]->SetColour(GreyedOutColour);
				GreyedOutOptions[2] = 1;
				pStrings[2]->SetColour(GreyedOutColour);
				GreyedOutOptions[3] = 1;
				pStrings[3]->SetColour(GreyedOutColour);
			} else {
				GreyedOutOptions[1] = 0;
				pStrings[1]->SetColour(cBGRA(0xffffffffu));
				GreyedOutOptions[4] = 0;
				pStrings[4]->SetColour(cBGRA(0xffffffffu));
			}
			break;
		case eLeagueItem_EditTrack:
			if (gpRaceData->NumLeagueRaces > 0) {
				cLeagueTracks* list = (cLeagueTracks*) pMenuItems[17];
				if ((MenuFlags & 1) != 0) {
					gpRaceData->CurrLeagueRace = list->m_Selected;
					PushMenu(tMenuChooseWorld, tMenuControlSecondaries, 0);
				} else {
					list->SetControlsActive(1);
					SetControlsActive(0);
				}
				break;
			}
			// falls through (as in the original)
		case eLeagueItem_RandomTrack:
			if (gpRaceData->NumLeagueRaces < 10) {
				int roll[2] = {0, 0};
				int devices[5] = {0, 0, 0, 0, 0};
				int i;
				for (i = 0; i < 2; i++) {
					int n = 0;
					if (i == 0) {
						int found = 0;
						int* out = devices;
						for (n = 0; n < 5; n++) {
							if (gpGameData->m_TrackLockData.IsWorldUnlocked(n) != 0) {
								*out = n;
								found++;
								out++;
							}
						}
						n = found;
					} else {
						n = (roll[0] != 0) + 4;
					}
					cRandomInt* rng = &cRandom::GetRandomWrapper()->m_Int1;
					rng->m_Seed = rng->m_Seed * rng->m_Mul + rng->m_Add;
					roll[i] = ((int) ((((int) rng->m_Seed >> 8) & 0xffffff) * n)) >> 24;
				}
				gpRaceData->LeagueWorldIDs[gpRaceData->NumLeagueRaces] = devices[roll[0]];
				gpRaceData->LeagueTrackIDs[gpRaceData->NumLeagueRaces] = roll[1] + 1;
				gpRaceData->LeagueNumLaps[gpRaceData->NumLeagueRaces] =
					DefaultNumberOfLapsPerTrack[gpRaceData->LeagueWorldIDs[gpRaceData->NumLeagueRaces] * 5 + gpRaceData->LeagueTrackIDs[gpRaceData->NumLeagueRaces] - 1];
				gpRaceData->NumLeagueRaces = gpRaceData->NumLeagueRaces + 1;
				int changed2;
				((cLeagueTracks*) pMenuItems[17])->Update(changed2, sFeInputClear());
			}
			if (gpRaceData->NumLeagueRaces >= 10) {
				Selected(MenuDepth) = 0;
				HighlightItem(4, 0);
				HighlightItem(0, 1);
				GreyedOutOptions[4] = 1;
				pStrings[4]->SetColour(GreyedOutColour);
				GreyedOutOptions[1] = 1;
				pStrings[1]->SetColour(GreyedOutColour);
			} else {
				GreyedOutOptions[0] = 0;
				pStrings[0]->SetColour(cBGRA(0xffffffffu));
				GreyedOutOptions[2] = 0;
				pStrings[2]->SetColour(cBGRA(0xffffffffu));
				GreyedOutOptions[3] = 0;
				pStrings[3]->SetColour(cBGRA(0xffffffffu));
			}
			break;
		case eLeagueItem_Back:
			if (gpRaceData->GameType == tGameTypeNetwork) {
				RestartMenu(tMenuControlSecondaries, tMenuHost);
			} else {
				RestartMenu(tMenuControlSecondaries, tMenuSplitScreen);
			}
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuChooseWorld:
		switch (item) {
		case eChooseWorldItem_SandyBay:
		case eChooseWorldItem_Dino:
		case eChooseWorldItem_Mars:
		case eChooseWorldItem_Arctic:
		case eChooseWorldItem_Xalax: {
			int kind;
			switch (item) {
			case eChooseWorldItem_Dino:
				kind = tWorldDino;
				break;
			case eChooseWorldItem_Mars:
				kind = tWorldMars;
				break;
			case eChooseWorldItem_Arctic:
				kind = tWorldArctic;
				break;
			case eChooseWorldItem_Xalax:
				kind = tWorldXalax;
				break;
			default:
				kind = tWorldSandyBay;
				break;
			}
			if (GetParentMenuType() == tMenuPlusLobby) { // PLUS
				CarsFrom = kind;
				FinishMenu(0);
				MenuReturnVal = tMenuReturnCarBuilder;
				break;
			}
			if (gpRaceData->RaceType == tRaceTypeLeague) {
				gpRaceData->LeagueWorldIDs[gpRaceData->CurrLeagueRace] = kind;
			} else {
				gpRaceData->WorldID = kind;
			}
			gpGameData->m_LastSelectedWorld = kind;
			if (gpRaceData->RaceType == tRaceTypeBattle) {
				if (demos->StateMenu(1) != 0) {
					NextActivePlayers = 1;
					PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
				} else {
					result = 0;
					PlayMenuSound(2);
				}
			} else if (gpRaceData->RaceType == tRaceTypeBonusGame) {
				PushMenu(tMenuChooseBonusGame, tMenuControlSameAsParent, 0);
			} else if (GetParentMenuType() == tMenuBuilder) {
				FinishMenu(0);
				MenuReturnVal = tMenuReturnCarBuilder;
			} else {
				PushMenu(tMenuChooseTrack, tMenuControlSameAsParent, 0);
			}
			break;
		}
		case eChooseWorldItem_Back:
			if (GetParentMenuType() == tMenuPlusLobby && PlusSpecial::Kinds()) { // PLUS: the row is PLUS there
				CarsFrom = PlusSpecial::Category;
				FinishMenu(0);
				MenuReturnVal = tMenuReturnCarBuilder;
				break;
			}
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuChooseTrack:
		switch (item) {
		case 0:
		case 1:
		case 2:
		case 3:
		case 4: {
			int kind;
			if (gpRaceData->RaceType == tRaceTypeInvalid) {
				break;
			}
			item = item + 1;
			if (gpRaceData->RaceType == tRaceTypeLeague) {
				kind = gpRaceData->LeagueWorldIDs[gpRaceData->CurrLeagueRace];
				gpRaceData->LeagueTrackIDs[gpRaceData->CurrLeagueRace] = item;
			} else {
				kind = gpRaceData->WorldID;
				gpRaceData->TrackID = item;
			}
			gpGameData->m_LastSelectedTrack[kind] = item;
			if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
				PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
			} else {
				PushMenu(tMenuChooseNumberOfLaps, tMenuControlSameAsParent, 0);
			}
			break;
		}
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuChooseNumberOfLaps:
		if (item == 0) {
			if (gpRaceData->RaceType == tRaceTypeLeague) {
				SaveMenuData();
				gpRaceData->CurrLeagueRace = gpRaceData->CurrLeagueRace + 1;
				if (gpRaceData->CurrLeagueRace > gpRaceData->NumLeagueRaces) {
					gpRaceData->NumLeagueRaces = gpRaceData->CurrLeagueRace;
				}
				RestartMenu(tMenuControlSecondaries, tMenuLeague);
			} else if (demos->StateMenu(1) != 0) {
				NextActivePlayers = 1;
				PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
			} else {
				result = 0;
				PlayMenuSound(2);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuChooseBonusGame:
		switch (item) {
		case 0:
		case 1:
			gpRaceData->TrackID = item + 1;
			if (demos->StateMenu(1) != 0) {
				NextActivePlayers = 1;
				PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case 5:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuEnterName:
		result = 0;
		if (item == 0) {
			wchar_t* name;
			if (gpNetplay && gpNetplay->NameToEnter()) { // PLUS
				if (GetNameEntryString(0, name) != 0) {
					gpNetplay->NameEntered(name);
					PopMenu(1, 1);
				}
			}
			else if (GetNameEntryString(0, name) != 0) {
				gpGameData->SetPlayerName(
					sPlayerName(name),
					~(unsigned int) ActivePlayers & 1
				);
				if (gpRaceData->AdventureMode != 0) {
					FinishMenu(0);
					MenuReturnVal = tMenuReturnCharacterBuilder;
				} else {
					PushMenu(tMenuChooseRacer, tMenuControlSameAsParent, 0);
				}
			}
		}
		break;
	case tMenuChooseRacer:
		if (item == 0) {
			if (gpRaceData->RaceType == tRaceTypeBonusGame && gpRaceData->WorldID == tWorldSandyBay) {
				gpRaceData->RacerData[~(unsigned int) ActivePlayers & 1].Bricks =
					*gTheGameManager.pSecondaryManager->pCarCreationData[0x2d]; // 0x234
				PushMenu(tMenuConfirm, tMenuControlSameAsParent, 0);
			} else {
				PushMenu(tMenuChooseCar, tMenuControlSameAsParent, 0);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuChooseCar:
		if (item == 1) { // PLUS
			result = ChooseCarsFrom(1);
		} else if (item == 0) {
			if (gpRaceData->RaceType == tRaceTypeLeague && !Tour::Active()) { // PLUS: a tour has no track list
				if (gpRaceData->GameType == tGameTypeSplitScreen && ActivePlayers == 1) {
					if (demos->StateMenu(2) != 0) {
						NextActivePlayers = 2;
						PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
					} else {
						result = 0;
						PlayMenuSound(2);
					}
				} else {
					NextActivePlayers = ActivePlayers | 1;
					PushMenu(tMenuLeague, tMenuControlSameAsParent, 0);
				}
			} else {
				PushMenu(tMenuConfirm, tMenuControlSameAsParent, 0);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuConfirm:
		if (item == 0) {
			if (GetYesNoValue(0) != 0) {
				int flag = 1;
				if (gpRaceData->GameType == tGameTypeSplitScreen && ActivePlayers == 1) {
					flag = 0;
					if (demos->StateMenu(2) != 0) {
						NextActivePlayers = 2;
						PushMenu(tMenuEnterName, tMenuControlSameAsParent, 0);
					} else {
						result = 0;
						PlayMenuSound(2);
					}
				}
				if (gpRaceData->GameType == tGameTypeNetwork) {
					if (FE_NET->m_Mode == eNetControlModeServer) {
						if (FE_NET->StartServer() != 0) {
							PushMenu(tMenuLobby, tMenuControlSameAsParent, 0);
						}
					} else {
						PushMenu(tMenuChooseSession, tMenuControlSameAsParent, 0);
					}
				} else if (flag != 0) {
					if (demos->StateMenu(ActivePlayers | 1) != 0) {
						ActivePlayers = ActivePlayers | 1;
						FinishMenu(1);
						MenuReturnVal = tMenuReturnRace;
					} else {
						result = 0;
						PlayMenuSound(2);
					}
				}
			} else if (gpRaceData->RaceType != tRaceTypeLeague && (gpRaceData->GameType != tGameTypeNetwork || FE_NET->m_Mode != eNetControlModeClient)) {
				RestartMenu(tMenuControlSecondaries, tMenuChooseWorld);
			} else {
				RestartMenu(tMenuControlSecondaries, tMenuEnterName);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuRacePause:
		switch (item) {
		case eRacePauseItem_Resume:
			if (demos->StateMenu(ActivePlayers) != 0) {
				PopMenu(1, 1);
				MenuReturnVal = tMenuReturnResume;
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eRacePauseItem_Restart:
			PushMenu(tMenuPauseRestartYesNo, tMenuControlSameAsParent, 0);
			break;
		case eRacePauseItem_MusicAdjust:
			PushMenu(tMenuPauseMusicAdjust, tMenuControlSameAsParent, 0);
			break;
		case eRacePauseItem_SFXAdjust:
			PushMenu(tMenuPauseSFXAdjust, tMenuControlSameAsParent, 0);
			break;
		case eRacePauseItem_Save:
			if (CheatsInPause() && gpRaceData->RaceType != tRaceTypeFoyer) { // PLUS
				PushMenu(gpRaceData->AdventureMode ? tMenuPlusCheats : tMenuPlusSwitches, tMenuControlSameAsParent, 0);
				break;
			}
			if (gpRaceData->AdventureMode != 0) {
				m_LoadSaveState = tMenuLoadSaveSavingAdventure;
			} else {
				m_LoadSaveState = tMenuLoadSaveSavingOptions;
			}
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case eRacePauseItem_Quit:
			PushMenu(tMenuPauseQuitYesNo, tMenuControlSameAsParent, 0);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuFoyerPause:
		switch (item) {
		case eFoyerPauseItem_Resume:
			if (demos->StateMenu(ActivePlayers) != 0) {
				PopMenu(1, 1);
				MenuReturnVal = tMenuReturnResume;
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case eFoyerPauseItem_MusicAdjust:
			PushMenu(CarInPause() ? tMenuPlusPauseSound : tMenuPauseMusicAdjust, tMenuControlSameAsParent, 0);
			break;
		case eFoyerPauseItem_SFXAdjust:
			if (CarInPause()) { // PLUS
				PopMenu(1, 1);
				MenuReturnVal = tMenuReturnChangeCar;
				break;
			}
			PushMenu(tMenuPauseSFXAdjust, tMenuControlSameAsParent, 0);
			break;
		case eFoyerPauseItem_Save:
			if (gpRaceData->AdventureMode != 0) {
				m_LoadSaveState = tMenuLoadSaveSavingAdventure;
			} else {
				m_LoadSaveState = tMenuLoadSaveSavingOptions;
			}
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case 4: // PLUS
			PushMenu(tMenuPlusCheats, tMenuControlSameAsParent, 0);
			break;
		case eFoyerPauseItem_Quit:
			PushMenu(tMenuPauseQuitYesNo, tMenuControlSameAsParent, 0);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuPauseRestartYesNo:
		if (item == 0) {
			if (GetYesNoValue(0) != 0) {
				if (demos->StateMenu(ActivePlayers) != 0) {
					FinishMenu(1);
					MenuReturnVal = tMenuReturnRestart;
				} else {
					result = 0;
					PlayMenuSound(2);
				}
			} else {
				PopMenu(1, 1);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuCatchUp:
	case tMenuSFXAdjust:
	case tMenuMusicAdjust:
	case tMenuSoundQuality:
	case tMenuButtonSymbols: // PLUS
	case tMenuVibration:
	case tMenuPauseMusicAdjust:
	case tMenuPauseSFXAdjust:
		switch (item) {
		case 0:
			PopMenu(1, 1);
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuPauseQuitYesNo:
		if (item == 0) {
			if (GetYesNoValue(0) != 0) {
				FinishMenu(1);
				MenuReturnVal = tMenuReturnQuit;
			} else {
				PopMenu(1, 1);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuLoadSaveYesNo:
		if (item == 0) {
			if (GetYesNoValue(0) != 0) {
				if (m_LoadSaveState != tMenuLoadSaveLoadingOptions && m_LoadSaveState != tMenuLoadSaveLoadingAdventure) {
					gTheGameManager.pSecondaryManager->SaveGame();
				} else {
					gTheGameManager.pSecondaryManager->LoadGame();
				}
			} else {
				PopMenu(1, 1);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuBootLoadGame:
		if (item == 0) {
			if (GetYesNoValue(0) != 0) {
				m_LoadSaveState = tMenuLoadSaveLoadingOptions;
				gTheGameManager.pSecondaryManager->LoadGame();
			} else {
				StartNewRootMenu(tMenuMainMenu);
			}
		} else {
			result = 0;
		}
		break;
	case tMenuPostRace:
		switch (item) {
		case ePostRaceItem_Restart:
			if (demos->StateMenu(ActivePlayers) != 0) {
				PopMenu(1, 1);
				MenuReturnVal = tMenuReturnRestart;
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case ePostRaceItem_NextRace:
			if (demos->StateMenu(ActivePlayers) != 0) {
				if (Tour::Active()) {
					Tour::OpenShop(); // PLUS: points to spend first
					PushMenu(tMenuTourCard, tMenuControlSameAsParent, 0);
					break;
				}
				PopMenu(1, 1);
				MenuReturnVal = tMenuReturnNextRace;
			} else {
				result = 0;
				PlayMenuSound(2);
			}
			break;
		case ePostRaceItem_Replay:
			PopMenu(1, 1);
			MenuReturnVal = tMenuReturnReplay;
			break;
		case ePostRaceItem_Explore:
			PopMenu(1, 1);
			MenuReturnVal = tMenuReturnExplore;
			break;
		case ePostRaceItem_Quit:
			if (TourShop::Due()) { // PLUS
				PushMenu(tMenuTourCard, tMenuControlSameAsParent, 0);
			} else if (gpRaceData->AdventureMode != 0) {
				PushMenu(tMenuPauseQuitYesNo, tMenuControlSameAsParent, 0);
			} else {
				FinishMenu(1);
				MenuReturnVal = tMenuReturnQuit;
			}
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuBootCheckSpace:
		result = 0;
		break;
	case tMenuSparkyFoyer:
		switch (item) {
		case eSparkyFoyerItem_Resume:
			PopMenu(1, 1);
			MenuReturnVal = tMenuReturnResume;
			break;
		case eSparkyFoyerItem_Save:
			m_LoadSaveState = tMenuLoadSaveSavingAdventure;
			PushMenu(tMenuLoadSaveYesNo, tMenuControlSameAsParent, 0);
			break;
		case eSparkyFoyerItem_Explore:
			PopMenu(1, 1);
			MenuReturnVal = tMenuReturnExplore;
			break;
		default:
			result = 0;
			break;
		}
		break;
	case tMenuSparkySaveGame:
		if (item == 0) {
			if (GetYesNoValue(0) != 0) {
				m_LoadSaveState = tMenuLoadSaveSavingAdventure;
				gTheGameManager.pSecondaryManager->SaveGame();
			} else {
				FinishMenu(1);
				MenuReturnVal = tMenuReturnAdventure;
			}
		} else {
			result = 0;
		}
		break;
	case tMenuJumpPoint:
		if (item >= 0 && item <= 3) {
			int kind;
			switch (item) {
			case 1:
				kind = 0xb;
				break;
			case 2:
				kind = 9;
				break;
			case 3:
				kind = 0xc;
				break;
			default:
				kind = 10;
				break;
			}
			gTheGameManager.pStoryManager->SetTargetJumpPoint(kind);
			FinishMenu(1);
			MenuReturnVal = tMenuReturnAdventure;
		} else {
			result = 0;
		}
		break;
	case tMenuPlusLobby: // PLUS
		result = gpNetplay ? gpNetplay->MenuSelect(this, item) : 0;
		break;
	case tMenuTourCard: // PLUS
		if (item >= 0 && item < TourShop::c_rows) {
			if (TourShop::Choose(TourShop::Local(), item)) {
				if (Tour::Net()) {
					Lobby::Shopped();
					FinishMenu(1);
					MenuReturnVal = tMenuReturnQuit; // back to the lobby
					break;
				}
				if (Tour::NextShopper()) {
					RestartMenu(tMenuControlSecondaries, tMenuTypeInvalid); // the next one's turn
					break;
				}
				FinishMenu(1);
				MenuReturnVal = tMenuReturnNextRace;
				break;
			}
		} else {
			result = 0;
		}
		break;
	case tMenuBonusAward:
		if (item >= 0 && item <= 2) {
			gTheGameManager.pStoryManager->AwardCarBonus(item);
			if (gpRaceData->m_pRacer[0] != 0) {
				gpRaceData->m_pRacer[0]->PlaySound(cLegoRacer::tSoundCarBonus);
			}
			result = 0;
			FinishMenu(1);
			MenuReturnVal = tMenuReturnBonusAwarded;
		} else {
			result = 0;
		}
		break;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x422620
void cMenuManager::NotifyLoadSaveHasFinished(int p_flag)
{
	switch (Screen()) {
	case tMenuLoadSaveYesNo:
		switch (m_LoadSaveState) {
		case tMenuLoadSaveLoadingOptions:
		case tMenuLoadSaveSavingOptions:
		case tMenuLoadSaveSavingAdventure:
			if (GetGrannyMenuType() == tMenuSparkySaveGame && p_flag) {
				FinishMenu(1);
				MenuReturnVal = tMenuReturnAdventure;
			} else if (GetRootMenuType() == tMenuBootLoadGame && p_flag) {
				StartNewRootMenu(tMenuMainMenu);
			} else {
				PopMenu(1, 1);
			}
			break;
		case tMenuLoadSaveLoadingAdventure:
			if (p_flag != 0) {
				FinishMenu(1);
				MenuReturnVal = tMenuReturnAdventure;
			} else {
				RestartMenu(tMenuControlSecondaries, tMenuAdventure);
			}
		}
		break;
	case tMenuBootLoadGame:
		StartNewRootMenu(tMenuMainMenu);
		break;
	case tMenuSparkySaveGame:
		FinishMenu(1);
		MenuReturnVal = tMenuReturnAdventure;
		break;
	}
	m_LoadSaveState = tMenuLoadSaveInactive;
}

// FUNCTION: LEGORACERS2 0x422710
void cMenuManager::SaveMenuData()
{
	switch (Screen()) {
	case tMenuLanguage: {
		const sLanguageEntry* table = cApplication::GetApp()->IsNTSCBuild() != 0 ? LanguageTableNTSC : LanguageTablePAL;
		int value = table[GetStringValue(0)].m_Language;
		if (value != gpGameData->m_Language) {
			gpGameData->m_Language = (eLanguageType) value;
			gTheGameManager.pSecondaryManager->SetNewLanguage(value);
		}
		break;
	}
	case tMenuCatchUp:
		gpGameData->m_CatchUp = GetOnOffValue(0);
		break;
	case tMenuPlusGraphics: // PLUS
		SavePlusGraphics();
		break;
	case tMenuGraphics: {
		int a = FloatToInt(GetSliderValue(0) * 9.0f) + 1;
		int b = FloatToInt(GetSliderValue(1) * 9.0f) + 1;
		int c = FloatToInt(GetSliderValue(2) * 4.0f) + 1;
		if (!HasCommandLineSwitch("/stretch")) {
			PlusSettings::SetUiOffset(GetNumberValue(3)); // PLUS
			if (HasRenderers() && pMenuItems[20]->Active) {
				int renderer = ((cStringSelect*) pMenuItems[20])->m_Selected;
				if (renderer != (PlusSettings::Get(PlusSettings::eRenderer) == PlusSettings::eRenderer_D3D8)) {
					PlusSettings::Set(PlusSettings::eRenderer, renderer ? PlusSettings::eRenderer_D3D8 : PlusSettings::eRenderer_SDL);
				}
			}
		}
		int changed = 0;
		if (a != gpGameData->m_DetailLevel || b != gpGameData->m_ImageQuality || c != gpGameData->m_GraphicsCompression) {
			gpGameData->m_DetailLevel = a;
			changed = 1;
			gpGameData->m_ImageQuality = b;
			gpGameData->m_GraphicsCompression = c;
			gpRenderer->SetOptions(gpGameData->m_DetailLevel, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);
			PlusSettings::Set(PlusSettings::eDetail, a); // PLUS
			PlusSettings::Set(PlusSettings::eQuality, b);
			PlusSettings::Set(PlusSettings::eCompression, c);
		}
		int count = !HasCommandLineSwitch("/stretch") ? 0 : gTheGameManager.pSecondaryManager->m_NumAvailableScreenReses;
		if (count > 1) {
			int index = FloatToInt(GetSliderValue(3) * (count - 1));
			sScreenResStore* entry = &gTheGameManager.pSecondaryManager->m_AvailableScreenResTable[index];
			sScreenResStore cur;
			cur.m_Width = gpDisplayChars->m_Width;
			cur.m_Height = gpDisplayChars->m_Height;
			cur.m_Bpp = gpDisplayChars->m_Bpp;
			int differs = entry->m_Width != cur.m_Width || entry->m_Height != cur.m_Height || entry->m_Bpp != cur.m_Bpp;
			// PORT: a window's size may be none of the list's, so only a moved slider changes it; and not for the
			// depth alone, which in a window is the desktop's.
			if (gpDisplayChars->m_Fullscreen == 0) {
				differs = index != s_shownResolution && (entry->m_Width != cur.m_Width || entry->m_Height != cur.m_Height);
			}
			else if (index == s_shownResolution) {
				differs = 0; // PLUS: the desktop's size (cDisplay::Init) need not be in the list, and leaving the page must keep it
			}
			if (differs) {
				if (gTheGameManager.pSecondaryManager->SetScreenResolution(*entry) != 0) {
					changed = 1;
				}
			}
		}
		if (changed) {
			gpGameData->m_vRAMSchemeGame = tVRAMHighQuality;
			gpGameData->m_vRAMSchemeSecondaries = tVRAMHighQuality;
		}
		break;
	}
	case tMenuSFXAdjust:
		gpGameData->m_SFXVolume = GetDialValue(0);
		PlusSettings::Set(PlusSettings::eSfxVolume, (int) (GetDialValue(0) * 1000.0f + 0.5f)); // PLUS
		break;
	case tMenuMusicAdjust: {
		gpGameData->m_MusicVolume = GetDialValue(0);
		PlusSettings::Set(PlusSettings::eMusicVolume, (int) (GetDialValue(0) * 1000.0f + 0.5f)); // PLUS
		break;
	}
	case tMenuSoundQuality: {
		int value = GetStringValue(0);
		if (value != gpGameData->m_SoundQuality) {
			gpGameData->m_SoundQuality = value;
			gTheGameManager.pSecondaryManager->SetSoundQuality();
			gTheGameManager.PlayMusic(tMusicMenu, 1);
		}
		break;
	}
	case tMenuButtonSymbols: // PLUS
		Input::SetSymbols(GetStringValue(0));
		break;
	case tMenuVibration: {
		unsigned int player = ~(unsigned int) ActivePlayers & 1;
		gpGameData->m_RumbleOn[player] = GetOnOffValue(0);
		break;
	}
	case tMenuChooseNumberOfLaps: {
		int value = GetNumberValue(0);
		if (gpRaceData->RaceType == tRaceTypeLeague) {
			gpRaceData->LeagueNumLaps[gpRaceData->CurrLeagueRace] = value;
		} else {
			gpGameData->m_NumberOfLapsPerTrack[gpRaceData->WorldID * 5 + gpRaceData->TrackID - 1] = value;
		}
		break;
	}
	case tMenuChooseRacer: {
		unsigned int player = ~(unsigned int) ActivePlayers & 1;
		sInitRacerData* rec = &gpRaceData->RacerData[player];
		gpGameData->m_LastSelectedCharacter[player] = GetMiniFigInfo(0, rec->Character);
		if (rec->Character.FaceID < 5) {
			rec->bMale = 1;
		} else {
			rec->bMale = 0;
		}
		break;
	}
	case tMenuChooseCar: {
		unsigned int player = ~(unsigned int) ActivePlayers & 1;
		sInitRacerData* rec = &gpRaceData->RacerData[player];
		int value = GetCCData(0, rec->Bricks);
		if (gpRaceData->RaceType != tRaceTypeBonusGame || gpRaceData->WorldID != tWorldSandyBay) {
			gpGameData->m_LastSelectedCar[player] = value;
		}
		break;
	}
	case tMenuPauseMusicAdjust:
		gpGameData->m_MusicVolume = GetDialValue(0);
		PlusSettings::Set(PlusSettings::eMusicVolume, (int) (GetDialValue(0) * 1000.0f + 0.5f)); // PLUS
		break;
	case tMenuPauseSFXAdjust:
		gpGameData->m_SFXVolume = GetDialValue(0);
		PlusSettings::Set(PlusSettings::eSfxVolume, (int) (GetDialValue(0) * 1000.0f + 0.5f)); // PLUS
		break;
	}
}

// FUNCTION: LEGORACERS2 0x422b30
int cMenuManager::UpdateLeftRightMenuItems(const sEdgeControlData& p_rect, int& p_hit, int& p_item)
{
	int changed;
	int result = 0;
	cMenuItem** page = pMenuItems;
	int count = c_items;
	int selected = Selected(MenuDepth);
	sEdgeControlData rect;
	ClearEdgeControlData(&rect);
	p_hit = 0;
	p_item = -1;
	do {
		cMenuItem* item = *page;
		if (item && item->Active) {
			if (item->Id == selected) {
				rect = p_rect;
			} else {
				rect.EdgeAxesBits = 0;
				rect.AxesBits = 0;
				rect.EdgeButtons = 0;
				rect.Buttons = 0;
			}
			changed = -1;
			switch (item->Update(changed, rect)) {
			case eMenuItemResultBack:
				if (Level(MenuDepth).m_Transient == 0) {
					PopMenu(1, 1);
					result = 1;
				} else {
					changed = 2;
				}
				break;
			case eMenuItemResultSelect:
				SelectMenuItem();
				result = 1;
				break;
			}
			p_hit = 1;
			if (changed != -1) {
				p_item = changed;
			}
		}
		page++;
		count--;
	} while (count != 0);
	return result;
}

// FUNCTION: LEGORACERS2 0x422c60
void cMenuManager::UpdateDynamicMenuOptions(const sEdgeControlData& p_input)
{
	if (CurrMenuType == tMenuTourCard) { // PLUS
		LayoutTourCards();
	}
	if (MenuDepth != 0 && FadeMode == tMenuFadeModeNormal) {
		switch (CurrMenuType) {
		case tMenuLeague: {
			cMenuItem* item = pMenuItems[17];
			int selected;
			if (item->Update(selected, p_input) == eMenuItemResultSelect) {
				SelectMenuItem();
			}
			if (selected != -1) {
				PlayMenuSound(selected);
			}
			if ((MenuFlags & 1) && ((cLeagueTracks*) item)->m_Active == 0) {
				SetControlsActive(1);
				return;
			}
			break;
		}
		case tMenuLobby: {
			int selected;
			const sEdgeControlData* input = &p_input;
			cMenuItem** page = &pMenuItems[14];
			for (int i = 3; i != 0; i--, page++) {
				if ((*page)->Active) {
					(*page)->Update(selected, *input);
				}
			}
			if ((MenuFlags & 1) &&
				((FE_NET->m_ServerState != eNetServerStateLobby && FE_NET->m_ClientState != eNetClientStateLobby) || FE_NET->m_IsChatEntryOpen == 0)) {
				SetControlsActive(1);
				return;
			}
			break;
		}
		case tMenuPlusSlots: { // PLUS
			int slot = ((cStringSelect*) pMenuItems[9])->m_Selected;
			if (slot != s_slotShown) {
				LayoutSlots(slot, 0);
			}
			break;
		}
		case tMenuPlusSlotTo: { // PLUS
			int slot = ((cStringSelect*) pMenuItems[9])->m_Selected;
			slot += slot >= s_slotShown;
			if (slot != s_slotTo) {
				LayoutSlots(slot, 0);
			}
			break;
		}
		case tMenuPlusSwitches: // PLUS: a button code may have changed one
		case tMenuPlusUnlock:
			LayoutCheats(s_cheatNote);
			break;
		case tMenuChooseSession:
			SetUpNetworkSessionsMenu();
			break;
		}
	}
}

// A name of up to 23 wide characters, as 0x422d60 uses it (the same inline members as Game Data.h sPlayerName: the
// stores go through `this`, so the byte source is read again after each store).
struct sFeWideName {
	// UNSURE-NAME: invented helper name.
	void Clear() { m_chars[0] = 0; }
	// UNSURE-NAME: invented helper name.
	void Set(const wchar_t* p_text)
	{
		wchar_t* dst = m_chars;
		do {
			*dst++ = *p_text;
		} while (*p_text++ != 0);
	}
	// UNSURE-NAME: invented helper name.
	void Set(const char* p_text)
	{
		wchar_t* dst = m_chars;
		do {
			*dst++ = (unsigned char) *p_text;
		} while (*p_text++ != 0);
	}
	// UNSURE-NAME: invented helper name.
	int Equals(const sFeWideName& p_other) const
	{
		const wchar_t* a = p_other.m_chars;
		const wchar_t* b = m_chars;
		while (*b++ == *a) {
			if (*a++ == 0) {
				return 1;
			}
		}
		return 0;
	}

	wchar_t m_chars[24]; // 0x00
};

// FUNCTION: LEGORACERS2 0x422d60
void cMenuManager::SetUpNetworkSessionsMenu()
{
	int sel;
	if (MenuDepth == 0) {
		sel = -1;
	} else {
		sel = Selected(MenuDepth);
	}
	int found = -1;
	sFeWideName current;
	sFeWideName wide;
	if (sel < 0 || sel > 4) {
		current.Clear();
		found = sel;
	} else {
		current.Set(pStrings[sel]->Text);
	}
	int matched = 0;
	cNetworkControl* state = FE_NET;
	for (int i = 0; i < 5; i++) {
		const char* name = i < state->m_maxSessions ? state->m_Sessions[i].m_Name : 0;
		if (name == 0) {
			name = g_emptySessionName;
		}
		wide.Set(name);
		int keep = 1;
		if (!matched && name != g_emptySessionName) {
			if (!wide.Equals(current)) {
				keep = 0;
			} else {
				found = i;
				matched = 1;
			}
		}
		cBGRA color;
		if (name != g_emptySessionName) {
			GreyedOutOptions[i] = 0;
			color = cBGRA(0xff, 0xff, 0xff, 0xff);
		} else {
			GreyedOutOptions[i] = 1;
			color = GreyedOutColour;
		}
		if (!keep || sel != i) {
			pStrings[i]->SetText(wide.m_chars, 1, 0);
			pStrings[i]->SetColour(color);
		}
	}
	if (found == -1) {
		for (int k = 0; k <= 5; k++) {
			if (IsOptionValid(k) != 0) {
				found = k;
				break;
			}
		}
	}
	Selected(MenuDepth) = found;
	HighlightItem(sel, 0);
	HighlightItem(found, 1);
}

// FUNCTION: LEGORACERS2 0x422f50
void cMenuManager::SetControlsActive(int p_flag)
{
	if (p_flag) {
		MenuFlags = MenuFlags & ~1;
	} else {
		MenuFlags = MenuFlags | 1;
	}
	HighlightItem(MenuDepth == 0 ? -1 : Selected(MenuDepth), 1);
}

// FUNCTION: LEGORACERS2 0x422fa0
void cMenuManager::SetWaitForKeyPress(int p_flag)
{
	if (p_flag) {
		MenuFlags = MenuFlags | 2;
	} else {
		MenuFlags = MenuFlags & ~2;
	}
	SetControlsActive(p_flag == 0);
}

// FUNCTION: LEGORACERS2 0x422fd0
void cMenuManager::SetActivePlayers(int p_style)
{
	Level(MenuDepth).m_Style = p_style;
	ActivePlayers = p_style;
}

// FUNCTION: LEGORACERS2 0x422ff0
void cMenuManager::SetNextActivePlayers(int p_style)
{
	NextActivePlayers = p_style;
}

// FUNCTION: LEGORACERS2 0x423000
void cMenuManager::PlayMenuSound(int p_index)
{
	gTheGameManager.pSecondaryManager->pSounds[p_index]->StartSound();
}

// FUNCTION: LEGORACERS2 0x423020
int cMenuManager::IsOptionValid(int p_index)
{
	if (p_index < 0 || p_index > LastOption() || pStrings[p_index]->Text[0] == 0 || (p_index <= 4 && GreyedOutOptions[p_index] != 0)) {
		return 0;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x423060
void cMenuManager::FindNumMenuOptions()
{
	NumMenuOptions = 0;
	cTextString** text = pStrings;
	for (int i = 6; i != 0; i--, text++) {
		if ((*text)->Text[0] != 0) {
			NumMenuOptions++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x423090
int cMenuManager::GetMenuBounds(sPoint& p_pos, sPoint& p_size)
{
	if (FadeMode == tMenuFadeModeFadeOut) {
		return 0;
	}
	p_pos.m_X = MenuBoundMin.m_X;
	p_pos.m_Y = MenuBoundMin.m_Y;
	p_size.m_X = MenuBoundMax.m_X;
	p_size.m_Y = MenuBoundMax.m_Y;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4230d0
void cMenuManager::GetMenuTabBounds(sPoint& p_pos, sPoint& p_size)
{
	p_pos.m_X = MenuTabBoundMin.m_X;
	p_pos.m_Y = MenuTabBoundMin.m_Y;
	p_size.m_X = MenuTabBoundMax.m_X;
	p_size.m_Y = MenuTabBoundMax.m_Y;
}

// FUNCTION: LEGORACERS2 0x423100
float cMenuManager::GetMaxTrackNameWidth(int p_group, cTextString* p_text)
{
	float widest = 0;
	for (int group = 0; group < 5; group++) {
		if (p_group == -1 || p_group == group) {
			int count = 5;
			int base;
			switch (group) {
			case tWorldArctic:
				base = 0x8d;
				break;
			case tWorldDino:
				base = 0x97;
				break;
			case tWorldMars:
				base = 0x9c;
				break;
			case tWorldXalax:
				base = 0xa1;
				break;
			default:
				base = 0x92;
				count = 4;
			}
			for (int i = 0; i < count; i++) {
				p_text->SetText(i + base, 0, 0);
				float width = p_text->StringWidth;
				if (width > widest) {
					widest = width;
				}
			}
		}
	}
	return widest;
}

// FUNCTION: LEGORACERS2 0x4231d0
int cMenuManager::GetParentMenuType()
{
	int depth = MenuDepth;
	if (depth < 2) {
		return -1;
	}
	if (Level(depth).m_Item != Level(depth - 1).m_Item) {
		return -1;
	}
	return Level(depth - 1).m_Screen;
}

// FUNCTION: LEGORACERS2 0x423200
int cMenuManager::GetGrannyMenuType()
{
	int depth = MenuDepth;
	if (depth < 3) {
		return -1;
	}
	if (Level(depth - 1).m_Item != Level(depth - 2).m_Item) {
		return -1;
	}
	return Level(depth - 2).m_Screen;
}

// STAND-IN, size fitted: PS2 cMenuManager::GetMenuPos is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
int cMenuManager::GetMenuPos()
{
	return MouseActiveItem;
}

// FUNCTION: LEGORACERS2 0x423230
int cMenuManager::GetRootMenuType()
{
	int depth = MenuDepth;
	while (depth > 0) {
		depth--;
		if (Level(depth + 1).m_Transient != 0) {
			goto found;
		}
	}
	return -1;
found:
	return Level(depth + 1).m_Screen;
}

// FUNCTION: LEGORACERS2 0x423260
void cMenuManager::FindMenuBounds()
{
	MenuBoundMin = sPoint(1.0f, 1.0f);
	MenuBoundMax = sPoint(0.0f, 0.0f);
	sPoint& mn = MenuBoundMin; // UNSURE-REF: reference local reproduces original order; author intent unverified
	sPoint& mx = MenuBoundMax; // UNSURE-REF: reference local reproduces original order; author intent unverified
	cTextString** text = pStrings;
	int i;
	for (i = 8; i != 0; i--, text++) {
		if ((*text)->Text[0] != 0) {
			sPoint topLeft;
			sPoint bottomRight;
			(*text)->GetStringBounds(topLeft, bottomRight);
			if (topLeft.m_X < mn.m_X) {
				mn.m_X = topLeft.m_X;
			}
			if (topLeft.m_Y < mn.m_Y) {
				mn.m_Y = topLeft.m_Y;
			}
			if (bottomRight.m_X > mx.m_X) {
				mx.m_X = bottomRight.m_X;
			}
			if (bottomRight.m_Y > mx.m_Y) {
				mx.m_Y = bottomRight.m_Y;
			}
		}
	}
	cMenuItem** page = pMenuItems;
	for (i = c_items; i != 0; i--, page++) {
		cMenuItem* item = *page;
		if (item != 0 && item->Active != 0 && item->SeparateFromMenu == 0) {
			sPoint lo = item->BoundsMin;
			sPoint hi = item->BoundsMax;
			if (lo.m_X < mn.m_X) {
				mn.m_X = lo.m_X;
			}
			if (lo.m_Y < mn.m_Y) {
				mn.m_Y = lo.m_Y;
			}
			if (hi.m_X > mx.m_X) {
				mx.m_X = hi.m_X;
			}
			if (hi.m_Y > mx.m_Y) {
				mx.m_Y = hi.m_Y;
			}
		}
	}
	switch (CurrMenuType) {
	case tMenuChooseSession: {
		sPoint lo;
		sPoint hi;
		lo.m_X = MenuPos.m_X - 0.25f;
		hi.m_X = MenuPos.m_X + 0.25f;
		if (lo.m_X >= 0.0f) {
			MenuBoundMin.m_X = lo.m_X;
		}
		if (hi.m_X >= 0.0f) {
			MenuBoundMax.m_X = hi.m_X;
		}
		break;
	}
	case tMenuLobby:
		if (FE_NET->m_Mode == eNetControlModeServer) {
			sPoint topLeft;
			sPoint bottomRight;
			pStrings[1]->SetText(0x10b, 1, 0);
			pStrings[1]->GetStringBounds(topLeft, bottomRight);
			if (topLeft.m_X < mn.m_X) {
				mn.m_X = topLeft.m_X;
			}
			if (topLeft.m_Y < mn.m_Y) {
				mn.m_Y = topLeft.m_Y;
			}
			if (bottomRight.m_X > mx.m_X) {
				mx.m_X = bottomRight.m_X;
			}
			if (bottomRight.m_Y > mx.m_Y) {
				mx.m_Y = bottomRight.m_Y;
			}
			pStrings[1]->SetText(0xf3, 1, 0);
		}
		break;
	}
}

// FUNCTION: LEGORACERS2 0x423540
float cMenuManager::FindMenuMaxStringWidth(float p_scaleX, float p_scaleY)
{
	float widest = 0;
	for (int i = 0; i <= 7; i++) {
		cTextString* text = pStrings[i];
		if (text->Text[0] != 0) {
			float width = text->StringWidth;
			if (i == 6) {
				width = width * p_scaleX;
			} else if (i == 7) {
				width = width * p_scaleY;
			}
			if (width > widest) {
				widest = width;
			}
		}
	}
	return widest;
}

// FUNCTION: LEGORACERS2 0x4235a0
void cMenuManager::HighlightItem(int p_index, int p_selected)
{
	cTextString* text = pStrings[p_index];
	if (p_selected) {
		cBGRA colour;
		if ((~ActivePlayers & 1) == 0) {
			colour = NiceRedColour;
		} else {
			colour = NiceBlueColour;
		}
		text->SetColour(colour);
		if (NumMenuOptions > 1 && (MenuFlags & 1) == 0) {
			text->Desc.TextFlags |= 0x40;
			return;
		}
	} else {
		text->SetColour(cBGRA(0xffffffffu));
	}
	text->Desc.TextFlags &= ~0x40;
}

// FUNCTION: LEGORACERS2 0x423640
void cMenuManager::StartYesNoSubMenu(const sPoint& p_a, int p_b, int p_c, int p_d, int p_e, int p_f)
{
	if (m_YesNoSubMenuActive == 0) {
		m_pYesNoSubItem->Begin(-1, p_a, p_b, p_c, p_d, p_e, p_f, 0.8f, 1, 1);
		m_YesNoSubMenuActive = 1;
		DeBounce = 1;
	}
}

// FUNCTION: LEGORACERS2 0x4236a0
void cMenuManager::SetMenuClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	int i;
	for (i = 0; i < (CurrMenuType == tMenuPlusSwitches || CurrMenuType == tMenuPlusUnlock ? 14 : CurrMenuType == tMenuPlusSlots || CurrMenuType == tMenuPlusSlotTo ? 13 : 8); i++) { // PLUS: 8
		if (i == 8) {
			continue; // the help text outside the box
		}
		pStrings[i]->SetClipWindow(p_min, p_max);
	}
	for (i = 0; i < c_items; i++) {
		cMenuItem* page = pMenuItems[i];
		if (page && page->Active && page->SeparateFromMenu == 0 && page->NeedsMenuBox == 0 && page->NeedsTab == 0) {
			page->SetClipWindow(p_min, p_max);
		}
	}
}

// FUNCTION: LEGORACERS2 0x423710
void cMenuManager::SetTabClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	int i;
	for (i = 9; i < 14; i++) {
		pStrings[i]->SetClipWindow(p_min, p_max);
	}
	pTabOverlay->SetClipWindow(p_min, p_max);
	cMenuItem* page = pMenuItems[17];
	if (page && page->Active) {
		page->SetClipWindow(p_min, p_max);
	}
}

// FUNCTION: LEGORACERS2 0x423770
float cMenuManager::GetDialValue(int p_id)
{
	for (int i = 0; i < 1; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			return ((cDial*) item)->m_Value;
		}
	}
	return 0.0f;
}

// FUNCTION: LEGORACERS2 0x4237a0
float cMenuManager::GetSliderValue(int p_id)
{
	for (int i = 3; i < 7; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			return ((cSlider*) item)->m_Value;
		}
	}
	return 0.0f;
}

// FUNCTION: LEGORACERS2 0x4237e0
int cMenuManager::GetOnOffValue(int p_id)
{
	for (int i = 7; i < 8; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			return ((cOnOff*) item)->m_State;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x423810
int cMenuManager::GetYesNoValue(int p_id)
{
	for (int i = 1; i < 2; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			return ((cOnOff*) item)->m_State;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x423840
int cMenuManager::GetNumberValue(int p_id)
{
	for (int i = 8; i < 9; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			return ((cNumberSelect*) item)->m_Value;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x423870
int cMenuManager::GetStringValue(int p_id)
{
	for (int i = 9; i < 10; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			return ((cStringSelect*) item)->m_Selected;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4238a0
int cMenuManager::GetMiniFigInfo(int p_id, sCharacterInfo& p_value)
{
	int result = -1;
	for (int i = 10; i < 11; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			result = ((cMiniFigSelect*) item)->GetMiniFigInfo(p_value);
			break;
		}
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x4238e0
int cMenuManager::GetCCData(int p_id, sBrickCreationWrapper& p_out)
{
	for (int i = 11; i < 12; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			sBrickCreationWrapper* blob = 0;
			int result = ((cCarSelect*) item)->GetCCData(blob);
			if (blob == 0) {
				return result;
			}
			p_out = *blob;
			return result;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x423940
int cMenuManager::GetNameEntryString(int p_id, wchar_t*& p_out)
{
	for (int i = 12; i < 13; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			wchar_t* value = (wchar_t*) ((sPageFlag*) item)->GetName();
			p_out = value;
			return value != 0;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x423980
int cMenuManager::ControllerConfigDone(int p_id) // PLUS: the mapping went out here
{
	for (int i = 13; i < 14; i++) {
		cMenuItem* item = pMenuItems[i];
		if (item->Id == p_id) {
			cControllerConfig* mode = (cControllerConfig*) item;
			if (mode->m_Selected == tControllerConfigRowDone) {
				return 1;
			}
			return 0;
		}
	}
	return 1;
}
