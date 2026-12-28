#ifndef FRONTEND_H
#define FRONTEND_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Overlay.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Front End/Menu Types.h"
#include "Game Code/Front End/Menu Items.h"
#include "Game Code/Front End/Name Entry.h"
#include "Engine/Core/Vec2.h"
#include "Engine/Render/BGRA.h"
#include "Game Code/Front End/League Tracks.h"     // cLeagueTracks (0x416b20)
#include "Game Code/Front End/Select Racer.h" // cMiniFigSelect (0x42c410)

// Unit 0x41c000 - 0x4239d0: the front-end menu manager (a cObject, vtable 0x5302fc, 0x2b4 bytes) = the
// Game Manager's 0xb0 "Menu Manager" (gTheGameManager.m_pMenuManager, Game Data.h). It keeps a stack of screens (each
// level a screen id and an item selection), 14 overlay texts, one overlay sprite and 18 menu pages (the
// cMenuItem widgets of Menu Items.h and others). The class name is a guess.
//
// The Game Manager members it reads: gTheGameManager.m_pSecondaryManager cSecondaryManager (Secondaries.h), gTheGameManager.m_pStoryManager cStoryManager,
// gTheGameManager.m_pOverlayTextureManager cOverlayTextureManager (Overlay Textures.h), gTheGameManager.m_pNetControl the network layer (cNetworkControl),
// gTheGameManager.m_pDemoManager cDemoManager, gTheGameManager.m_pFontManager cLegoFontManager; the settings gpGameData (sGameData,
// manager +0x130 = 0x554528) and the game state gpRaceData (sRaceData, manager +0x80ec = 0x55c4e4).

// The two page classes of other units that are not decompiled yet (padded to the sizes the original
// passes to operator new; stubs in stubs_ui.cpp).
// The on-screen keyboard (Name Entry.h), 0x1fc bytes, built by 0x4243b0.
typedef cNameEntry sPageFlag;
// Menu item 13 (0x18c bytes, built by 0x415760) is cControllerConfig (Controller Config.h).

// The input record the manager forwards is Secondary Controls.h sEdgeControlData (m_buttons, m_pressed
// (bit 0 accept, 0x202 back, 0x42 ...), AxesBits, EdgeAxesBits (bit 2 up, bit 3 down)); the input
// manager is cSecondaryControls; the mouse (cSecondaryManager + 0x7c) cMouseControl.

// The record used to start out zeroed (the w/g36 placeholder had a constructor storing 0 from the last field down).
// UNSURE-NAME: invented helper name.
inline void ClearEdgeControlData(sEdgeControlData* p_rect)
{
	p_rect->EdgeAxesBits = 0;
	p_rect->AxesBits = 0;
	p_rect->EdgeButtons = 0;
	p_rect->Buttons = 0;
}



// One level of the screen stack (the stack starts at 0x58, level 1; level 0 is unused).
// SIZE 0x14
struct sFrontEndLevel {
	eMenuType m_Screen;      // 0x00 screen id (PS2 sMenuInfo MenuID)
	eMenuControllers m_Item; // 0x04 PS2 ControllerID (the item that opened it)
	int m_Transient; // 0x08 popped together with the level above
	int m_Selected;  // 0x0c the selected item of this level (UNSURE-NAME; read through Selected())
	int m_Style;     // 0x10
};

// The network application layer (gTheGameManager.m_pNetControl, the Game Manager's pNetControl) is cNetworkControl
// (Network Control.h).
class cNetworkControl;
#define FE_NET gTheGameManager.pNetControl


// A pair of floats with a constructor (the original initialises these dynamically).
extern sPoint MenuTabOffset; // offset added to the positions of the menu texts
extern cBGRA NiceRedColour; // selected item colour (Menu Items.cpp g_menuSelectedColor)
extern cBGRA NiceBlueColour;

extern const float g_menuTabTextScale;

struct sLegoControllerMappings;
struct sBrickCreationWrapper;

// PS2 sInitMenuManager (cMenuManager::cMenuManager(sInitMenuManager*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitMenuManager : public sInitCObject {
	sInitMenuManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// Per-screen item indices for SelectMenuItem (UNSURE-NAME: no PS2 enum; named from what each item does).
enum eMainMenuItem { eMainMenuItem_OnePlayer, eMainMenuItem_SplitScreen, eMainMenuItem_ChooseP1OrP2, eMainMenuItem_GameOptions, eMainMenuItem_LoadSave, eMainMenuItem_QuitGame };
enum eOnePlayerItem { eOnePlayerItem_Adventure, eOnePlayerItem_Arcade, eOnePlayerItem_NoRaceType, eOnePlayerItem_TimeAttack, eOnePlayerItem_BonusGame, eOnePlayerItem_Back };
enum eMultiPlayerItem { eMultiPlayerItem_SplitScreen, eMultiPlayerItem_Network, eMultiPlayerItem_Back = 5 };
enum eBuilderItem { eBuilderItem_CharacterBuilder, eBuilderItem_ChooseWorld, eBuilderItem_Back = 5 };
enum eGameOptionsItem { eGameOptionsItem_Sound, eGameOptionsItem_Controls, eGameOptionsItem_Graphics, eGameOptionsItem_Language, eGameOptionsItem_CatchUp, eGameOptionsItem_Back };
enum eLoadSaveItem { eLoadSaveItem_Load, eLoadSaveItem_Save, eLoadSaveItem_Back = 5 };
enum eSoundItem { eSoundItem_SFXAdjust, eSoundItem_MusicAdjust, eSoundItem_SoundQuality, eSoundItem_Back = 5 };
enum eControlsItem { eControlsItem_Player1, eControlsItem_Player2, eControlsItem_Symbols /* PLUS */, eControlsItem_Back = 5 };
enum eConfigureItem { eConfigureItem_ChooseButtons, eConfigureItem_Vibration, eConfigureItem_Back = 5 };
enum eSplitScreenItem { eSplitScreenItem_Arcade, eSplitScreenItem_League, eSplitScreenItem_Battle, eSplitScreenItem_Adventure, eSplitScreenItem_BonusGame, eSplitScreenItem_Back };
enum eNetworkItem { eNetworkItem_Host, eNetworkItem_Join, eNetworkItem_Back = 5 };
enum eHostItem { eHostItem_Arcade, eHostItem_League, eHostItem_Battle, eHostItem_Back = 5 };
enum eChooseP1OrP2Item { eChooseP1OrP2Item_Player1, eChooseP1OrP2Item_Player2, eChooseP1OrP2Item_Back = 5 };
enum eAdventureItem { eAdventureItem_NewGame, eAdventureItem_Continue, eAdventureItem_Back = 5 };
enum eLobbyItem { eLobbyItem_StartRace, eLobbyItem_Ready, eLobbyItem_Chat, eLobbyItem_Back = 5 };
enum eLeagueItem { eLeagueItem_Start, eLeagueItem_AddTrack, eLeagueItem_RemoveTrack, eLeagueItem_EditTrack, eLeagueItem_RandomTrack, eLeagueItem_Back };
enum eChooseWorldItem { eChooseWorldItem_SandyBay, eChooseWorldItem_Dino, eChooseWorldItem_Mars, eChooseWorldItem_Arctic, eChooseWorldItem_Xalax, eChooseWorldItem_Back };
enum eRacePauseItem { eRacePauseItem_Resume, eRacePauseItem_Restart, eRacePauseItem_MusicAdjust, eRacePauseItem_SFXAdjust, eRacePauseItem_Save, eRacePauseItem_Quit };
enum eFoyerPauseItem { eFoyerPauseItem_Resume, eFoyerPauseItem_MusicAdjust, eFoyerPauseItem_SFXAdjust, eFoyerPauseItem_Save, eFoyerPauseItem_Quit = 5 };
enum ePostRaceItem { ePostRaceItem_NextRace, ePostRaceItem_Restart, ePostRaceItem_Replay, ePostRaceItem_Explore, ePostRaceItem_Quit = 5 };
enum eSparkyFoyerItem { eSparkyFoyerItem_Resume, eSparkyFoyerItem_Save, eSparkyFoyerItem_Explore };

// SIZE 0x2b4
// VTABLE: LEGORACERS2 0x5302fc
class cMenuManager : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cMenuManager(sInitMenuManager* p_desc);
	virtual ~cMenuManager();
	void InitialiseObject();
	void ShutDownObject();
	// FUNCTION: LEGORACERS2 0x41c3f0 FOLDED
	virtual int GetObjectSize() { return sizeof(cMenuManager); }

	sFrontEndLevel& Level(int p_i) { return MenuStack[p_i - 1]; }

	// The open screen. PORT: with no menu open the original reads the word before the stack's first member, a pointer of
	// cObject's (pDesc) that matches no screen; 64-bit builds found another member there.
	eMenuType Screen() { return MenuDepth ? Level(MenuDepth).m_Screen : tMenuTypeInvalid; }

	// The selected item of level p_i.
	// PORT: with no menu open (level 0) the original reads and writes 8 bytes before the stack, which is Radius of the
	// cObject below. Named, so that 64-bit builds touch the same member.
	int& Selected(int p_i) { return p_i ? Level(p_i).m_Selected : *(int*) &Radius; }

	void ModeInitialise(eMenuMode p_flag);
	void ModeShutDown(eMenuMode p_flag);
	void FixUpFonts();
	void CreateMenuItems(eMenuMode p_flag);
	void DestroyMenuItems(eMenuMode p_flag);
	void CreateUbiquitousMenuItems();
	void DestroyUbiquitousMenuItems();
	void CreateSecondaryOnlyMenuItems();
	void DestroySecondaryOnlyMenuItems();
	eMenuReturnType UpdateMenu(float p_dt, eMenuControllers p_item, sEdgeControlData* p_extra, cSecondaryControls* p_input);
	eMenuReturnType UpdateMenuFade(float p_dt);
	void UpdateMenuTab(int p_flag);
	void SetUpMenuTab(int p_a, eMenuType p_b, int p_c, const sPoint& p_pos, sPoint& p_size);
	void PushMenu(eMenuType p_screen, eMenuControllers p_item, int p_transient);
	void PopMenu(int p_flag, int p_count);
	void ClearMenuStack();
	void StartMenu(eMenuType p_screen, eMenuControllers p_item);
	void StartNewRootMenu(eMenuType p_screen);
	void RestartMenu(eMenuControllers p_flag, eMenuType p_screen);
	int CanCancelMenu();
	void FinishMenu(int p_flag);
	void CreateMenu(eMenuType p_screen, int p_selected);
	void LayoutTourCards(); // PLUS
	void ChangeTourRaces(int p_step); // tMenuPlusTour's row for the length
	void PlusGraphicsPage(float p_rowGap, float p_firstRow, float p_titleScale); // PLUS
	void SavePlusGraphics();
	void LayoutSlots(int p_slot, const char* p_note); // tMenuPlusSlots and tMenuPlusSlotTo
	void PlaceSlot(); // copies or moves the save as chosen on tMenuPlusSlotTo
	int CarInPause(); // PLUS: the pause menu of an adventure's world has CHANGE CAR
	int CheatsInPause(); // PLUS: the pause menu has a row for them
	void ChangeTags(); // the split screen's page has the row for the names above the cars
	void LayoutCheats(const char* p_note); // tMenuPlusSwitches and tMenuPlusUnlock
	int ChangeCheat(int p_row, int p_step); // left, right or select on a row. 1: it was one of these
	void Unlock();
	void RemoveMenu(int p_flag);
	cMenuItem* GetMenuItem(int p_screen);
	int SelectMenuItem();
	void NotifyLoadSaveHasFinished(int p_flag);
	void SaveMenuData();
	int UpdateLeftRightMenuItems(const sEdgeControlData& p_rect, int& p_hit, int& p_item);
	void UpdateDynamicMenuOptions(const sEdgeControlData& p_input);
	void SetUpNetworkSessionsMenu();
	void SetControlsActive(int p_flag);
	void SetWaitForKeyPress(int p_flag);
	void SetActivePlayers(int p_style);
	void SetNextActivePlayers(int p_style);
	void PlayMenuSound(int p_index); // calls slot 0x34 of the sound voice at 0x554470 + 0x154 + 4 * p_index
	int LastOption() const { return CurrMenuType == tMenuPlusLobby ? 8 : CurrMenuType == tMenuTourCard ? 7 : 5; } // PLUS: a tour's shop has more rows
	int IsOptionValid(int p_index);
	void FindNumMenuOptions();
	int GetMenuBounds(sPoint& p_pos, sPoint& p_size); // menu bounds, 0 while fading out. UNSURE-NAME
	void GetMenuTabBounds(sPoint& p_pos, sPoint& p_size); // PS2 name
	float GetMaxTrackNameWidth(int p_group, cTextString* p_text);
	int GetParentMenuType();
	int GetGrannyMenuType();
	int GetRootMenuType();
	void FindMenuBounds(); // 721 bytes, not attempted (parameters unknown)
	float FindMenuMaxStringWidth(float p_a, float p_b); // PS2 name: widest menu text (texts 6 and 7 scaled)
	void HighlightItem(int p_index, int p_selected);
	void StartYesNoSubMenu(const sPoint& p_a, int p_b, int p_c, int p_d, int p_e, int p_f);
	void SetMenuClipWindow(const sPoint& p_min, const sPoint& p_max);
	void SetTabClipWindow(const sPoint& p_min, const sPoint& p_max);
	float GetDialValue(int p_id);
	float GetSliderValue(int p_id);
	int GetOnOffValue(int p_id);
	int GetYesNoValue(int p_id);
	int GetNumberValue(int p_id);
	int GetStringValue(int p_id);
	int GetMiniFigInfo(int p_id, sCharacterInfo& p_value);
	int GetCCData(int p_id, sBrickCreationWrapper& p_out);
	int GetNameEntryString(int p_id, wchar_t*& p_out);
	int ControllerConfigDone(int p_id); // PLUS

	sFrontEndLevel MenuStack[16];   // 0x58 screen stack, see Level()
	int MenuDepth;                  // 0x198 number of levels
	eMenuType CurrMenuType;           // 0x19c current screen (PS2 CurrMenuType)
	eMenuType NextMenuType;           // 0x1a0 screen being faded in, -1 none (PS2 NextMenuType)
	int MenuHasStarted;               // 0x1a4
	eMenuFadeMode FadeMode;     // 0x1a8 PS2 FadeMode
	float Timer;                // 0x1ac
	sPoint MenuPos;             // 0x1b0 centre of the screen's text column (x, y)
	sPoint MenuBoundMin;         // 0x1b8
	sPoint MenuBoundMax;         // 0x1c0
	sPoint MenuTabBoundMin;      // 0x1c8
	sPoint MenuTabBoundMax;      // 0x1d0
	eMenuReturnType MenuReturnVal;   // 0x1d8 result handed back once the fade ends
	int MenuHasTab;               // 0x1dc
	unsigned int MenuFlags;      // 0x1e0 flags (named m_flags in w/g36; renamed: it hid cObject::m_flags)
	int DeBounce;               // 0x1e4
	int MenuCancellable;               // 0x1e8
	int MenuTransparent;               // 0x1ec
	int GreyedOutOptions[5];            // 0x1f0
	eMenuLoadSaveState m_LoadSaveState; // 0x204
	int m_YesNoSubMenuActive;               // 0x208
	cYesNo* m_pYesNoSubItem;     // 0x20c
	int m_LastYesNoMenuResult;               // 0x210
	eYesNoSubMenuTasks m_YesNoSubMenuCurrTask; // 0x214
	int ActivePlayers;               // 0x218 flags (bit 0: the second player; Menu Items.cpp)
	int NextActivePlayers;               // 0x21c
	sPoint MousePosition;             // 0x220 mouse position (PS2 DWARF: an sPoint member)
	int MouseActiveItem;               // 0x228
	int NumMenuOptions;               // 0x22c number of texts that hold something
	cTextString* pStrings[14];    // 0x230
	cOverlay* pTabOverlay;     // 0x268
	static int CarsFrom;          // PLUS: in the lobby: whose cars are looked at, a world or PlusSpecial::Category
	int ChooseCarsFrom(int p_step); // PLUS: the page CHOOSE CAR
	enum { c_items = 21 };
	cMenuItem* pMenuItems[c_items];  // 0x26c; PLUS: 18, and three more lists for the graphics page
	int GetMenuPos(); // PS2, dead-stripped; STAND-IN body
};

#endif // FRONTEND_H
