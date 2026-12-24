#ifndef MENUTYPE_H
#define MENUTYPE_H

// The front-end menu ids (PS2 Menus.h enums; enumerators as the PS2 symbols give them). The PC values
// agree: CreateMenu's pause range 0x23 - 0x28 is FirstPauseMenu - LastPauseMenu, menu 7 shows the slots
// "1" / "2" (ChooseMCSlot), PushMenu's item -1 takes the parent's (SameAsParent).
enum eMenuControllers {
	tMenuControlSameAsParent = -1,
	tMenuControlSecondaries = 0,
	tMenuControlAnimationScripting = 1
};

enum eMenuType {
	tMenuTypeInvalid = -1,
	tMenuFirstMenu = 0,
	FirstSecondariesMenu = 1,
	tMenuMainMenu = 1,
	tMenuOnePlayer = 2,
	tMenuMultiPlayer = 3,
	tMenuBuilder = 4,
	tMenuGameOptions = 5,
	tMenuLoadSave = 6,
	tMenuChooseMCSlot = 7,
	tMenuSound = 8,
	tMenuControls = 9,
	tMenuGraphics = 10,
	tMenuLanguage = 11,
	tMenuCatchUp = 12,
	tMenuSFXAdjust = 13,
	tMenuMusicAdjust = 14,
	tMenuSoundQuality = 15,
	tMenuConfigure = 16,
	tMenuChooseButtons = 17,
	tMenuVibration = 18,
	tMenuSplitScreen = 19,
	tMenuNetwork = 20,
	tMenuHost = 21,
	tMenuChooseSession = 22,
	tMenuLobby = 23,
	tMenuChooseP1OrP2 = 24,
	tMenuAdventure = 25,
	tMenuLeague = 26,
	tMenuChooseWorld = 27,
	tMenuChooseTrack = 28,
	tMenuChooseNumberOfLaps = 29,
	tMenuChooseBonusGame = 30,
	tMenuEnterName = 31,
	tMenuChooseRacer = 32,
	tMenuChooseCar = 33,
	tMenuConfirm = 34,
	LastSecondariesMenu = 34,
	FirstPauseMenu = 35,
	tMenuRacePause = 35,
	tMenuFoyerPause = 36,
	tMenuPauseRestartYesNo = 37,
	tMenuPauseMusicAdjust = 38,
	tMenuPauseSFXAdjust = 39,
	tMenuPauseQuitYesNo = 40,
	LastPauseMenu = 40,
	tMenuPostRace = 41,
	tMenuLoadSaveYesNo = 42,
	tMenuBootLoadGame = 43,
	tMenuBootCheckSpace = 44,
	tMenuSparkyFoyer = 45,
	tMenuSparkySaveGame = 46,
	tMenuJumpPoint = 47,
	tMenuBonusAward = 48,
	tMenuTourCard = 49, // PLUS: the tour's choice of an upgrade card
	tMenuPlusLobby = 50, // PLUS: the multiplayer lobby
	tMenuButtonSymbols = 51, // PLUS: under tMenuControls
	tMenuPlusGraphics = 52, // PLUS: size, frame limit, draw distance, renderer; tMenuGraphics is under it
	tMenuPlusSlots = 53, // PLUS: the save slots; in the place of tMenuLoadSave
	tMenuPlusCheats = 54, // PLUS: leads to the next two; from the game options and the pause menus
	tMenuPlusSwitches = 55, // PLUS: the lasting cheats
	tMenuPlusUnlock = 56, // PLUS: the one-time ones
	tMenuPlusPauseSound = 57, // PLUS: music and effects, from the pause menu that has CHANGE CAR in their place
	tMenuPlusSlotTo = 58, // PLUS: from the slots page: where to copy or move a save
	tMenuPlusTour = 59, // PLUS: under 1 Player's ARCADE and the split screen's TOUR
	MaxMenus = 59
};

// PS2 enums of cMenuManager.
// PS2 names the type; UNSURE-NAME: the enumerators are ours (0 loads the front-end set, 1 the in-race pause set).
enum eMenuMode { tMenuModeSecondaries = 0, tMenuModeRace = 1 };

enum eMenuFadeMode {
	tMenuFadeModeNormal = 0,
	tMenuFadeModeFadeOut = 1,
	tMenuFadeModeFadeIn = 2
};

enum eMenuReturnType {
	tMenuReturnNoAction = 0,
	tMenuReturnRace = 1,
	tMenuReturnCharacterBuilder = 2,
	tMenuReturnCarBuilder = 3,
	tMenuReturnAdventure = 4,
	tMenuReturnExitGame = 5,
	tMenuReturnChosenLanguage = 6,
	tMenuReturnResume = 7,
	tMenuReturnRestart = 8,
	tMenuReturnNextRace = 9,
	tMenuReturnExplore = 10,
	tMenuReturnBonusAwarded = 11,
	tMenuReturnReplay = 12,
	tMenuReturnQuit = 13,
	tMenuReturnFinished = 14,
	tMenuReturnYes = 15,
	tMenuReturnNo = 16,
	tMenuReturnChangeCar = 40, // PLUS
	NumMenuReturnTypes = 17
};

enum eMenuLoadSaveState {
	tMenuLoadSaveInactive = 0,
	tMenuLoadSaveLoadingOptions = 1,
	tMenuLoadSaveLoadingAdventure = 2,
	tMenuLoadSaveSavingOptions = 3,
	tMenuLoadSaveSavingAdventure = 4
};

enum eYesNoSubMenuTasks {
	tYesNoSubMenuTaskNone = -1,
	tYesNoSubMenuTaskQuitGame = 0,
	tYesNoSubMenuTaskContinueAdventure = 1,
	tYesNoSubMenuTaskLeagueConfirm = 2,
	tYesNoSubMenuTaskDeleteSlot = 3, // PLUS
	tYesNoSubMenuTaskUnlock = 4, // PLUS
	tYesNoSubMenuTaskReplaceSlot = 5 // PLUS
};

#endif // MENUTYPE_H
