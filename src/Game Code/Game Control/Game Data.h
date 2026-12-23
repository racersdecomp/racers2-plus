#ifndef GAMEMANAGER_H
#define GAMEMANAGER_H

#include "Engine/Input/Control Generic.h"

#include "Engine/Objects/Object Control.h"
#include "Game Code/Car Builder/Car Builder Entry.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Game Objects/Character Info.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Render/Renderer.h" // eVideoRAMScheme

// The Game Manager (0x5543f8, size 0x9be0). The original has no separate variables inside it: what reads as a
// global at 0x554450 - 0x55dfd4 is a member of gTheGameManager (same code: mov reg, [abs]). Never put a
// // GLOBAL: annotation on an address inside 0x5543f8 - 0x55dfd8.
// PS2 eGameStateType: what the Game Manager is doing (its member at +0x58).
enum eGameStateType {
	tGSSecondaries = 0,
	tGSLoadWorld = 1,
	tGSDestroyWorld = 2,
	tGSFoyer = 3,
	tGSRace = 4,
	tGSBattle = 5,
	tGSBonus = 6
};

// PS2 enums of the race set-up (sRaceData) and the saved game (sGameData).
enum eGameType {
	tGameTypeInvalid = -1,
	tGameTypeOnePlayer = 0,
	tGameTypeSplitScreen = 1,
	tGameTypeNetwork = 2
};

enum eRaceType {
	tRaceTypeInvalid = -1,
	tRaceTypeArcade = 0,
	tRaceTypeQuickRace = 1,
	tRaceTypeLeague = 2,
	tRaceTypeBattle = 3,
	tRaceTypeBonusGame = 4,
	tRaceTypeTimeAttack = 5,
	tRaceTypeAdventureRace = 6,
	tRaceTypeFoyer = 7,
	tRaceTypeDemo = 8
};

enum eViewportSetup {
	tViewportSingle = 0,
	tViewportHorizontal = 1,
	tViewportVertical = 2
};

enum eLanguageType {
	tLanguageDanish = 0,
	tLanguageDutch = 1,
	tLanguageEnglish = 2,
	tLanguageAmerican = 3,
	tLanguageFrench = 4,
	tLanguageGerman = 5,
	tLanguageItalian = 6,
	tLanguageSpanish = 7,
	tLanguageSwedish = 8,
	NumLanguages = 9
};

class cGameManager;
extern cGameManager gTheGameManager;

class cLocalisationStringsManager;     // 0x74 the localisation object
class cSecondaryManager;         // 0x78 the front-end / game flow manager (ctor 0x426f20; Secondaries.h)
struct cRaceManager;     // 0x7c "Race Manager" (ctor 0x40b9c0)
class cBattleManager;    // 0x80 "Battle Manager" (ctor 0x406040; Battle Control.h)
class cFoyerManager;      // 0x84 "Foyer Manager" (ctor 0x43a2f0; foyer.h)
class cStoryManager;         // 0x8c game progress / save data (ctor 0x410fc0; Story Control.h)
class cHUDManager;       // 0x88 "HUD Manager" (ctor 0x432e40; hud.h)
class cOverlayTextureManager; // 0x90 PS2 pOverlayTextureManager (ctor 0x434240; Overlay Textures.h)
class cNPCTextManager;      // 0x98 "NPC Text Manager" (ctor 0x45f9e0; NPC Text.h)
class cTextBoxManager;   // 0x94 "Text Box Manager" (ctor 0x438e50; Text Box.h)
class cBodypartManager;      // 0x9c "Bodypart Manager"
class cEffectsManager;   // 0xa4 "Effects Manager" (ctor 0x470c80)
class cSecondaryEffectsManager; // 0xa8 "SecondaryFX Manager" (ctor 0x478f30; Secondary Effects Manager.h)
class cWeaponsManager;    // 0xac "Weapons Manager" (ctor 0x48fdd0; Weapons Manager.h)
class cMenuManager;         // 0xb0 "Menu Manager" (ctor 0x41c310; Menu.h)
class cNetworkControl;    // 0xb8 "Network App Layer" (ctor 0x4935b0; Network Control.h, PS2 pNetControl)
class cBonusGameManager;        // 0xbc the current bonus game
class cLegoSpecialCharManager; // 0xb4 (Special Chars.h)
class cDemoManager;      // 0xc8 the attract mode (Demo Mode.h)
class cReverbAreaManager;    // 0xc4 "ReverbManager" (ctor 0x43d720)
class cLegoFontManager;  // 0xcc PS2 pFontManager (ctor 0x42ce60; Font.h)
class cLoadingScreensManager;      // 0xd4 loading progress display (ctor 0x4338c0; Loading Screens.h)
class cLegoUniqueBlocks; // 0xa0 PS2 pUniqueBlocksManager (Unique Blocks.h)
class cAIWorld;          // 0xc0 (AI Common.h view)
class cCollisionSFXManager;     // 0xd0 (Lego Car.h)
struct sObjectDesc;
class cScreenPrint;    // 0x9bdc "ScreenPrinter" (ctor 0x45f770; screenprint.h)


// Parts of the "Game Manager" object (gTheGameManager, a cObject built at 0x406fa0 in the unit
// before this one) and of the structures it contains that the unit at 0x40a870 - 0x40b3e0
// implements. None of the names are known; this header only holds what these functions touch.

// A name of up to eight wide characters ("--------" when empty; the default player names are
// "1UP" and "2UP").
// SIZE 0x14
struct sPlayerName {
	sPlayerName();                          // 0x40aef0: fill with eight '-'
	sPlayerName(const char* p_name);        // 0x40af10: widen p_name into this
	sPlayerName(const wchar_t* p_name);     // 0x40af30
	int operator==(const sPlayerName& p_other) const; // PS2 name; absent from PS2 function list and no PC body (return type assumed)

	wchar_t Chars[10]; // 0x00 (PS2 String)
};

// One best time (PS2 sBestTime).
// SIZE 0x18
struct sBestTime {
	// FUNCTION: LEGORACERS2 0x4071a0
	sBestTime() : Time(-1.0f) {}
	sBestTime(const sPlayerName& p_playerName, float p_time) : PlayerName(p_playerName), Time(p_time) {}

	sPlayerName PlayerName; // 0x00
	float Time;             // 0x14
};

// Values of sMapping::m_kind (PS2 sMapping::SourceAxisDir, an int). UNSURE-NAME: ours, from the source control
// type MapController picks and the direction cControllerConfig reads from a pushed axis.
enum eMappingKind { tMappingButton = 0, tMappingAxisPositive = 1, tMappingAxisNegative = 2 };

// One player's controller configuration (PS2 sLegoControllerMappings), 0xac bytes; sGameData has two.
// No declared constructor: the implicit one constructs the sMapping arrays (PS2 weak symbol; gamemgr emits it
// after cGameManager's scalar deleting destructor, where the compiler generates it).
// SYNTHETIC: LEGORACERS2 0x4071f0
// sLegoControllerMappings::sLegoControllerMappings
// SIZE 0xac
struct sLegoControllerMappings {
	// { kind, value } of one binding (PS2 sLegoControllerMappings::sMapping): value is the button number, or the
	// axis for an axis kind.
	// SIZE 0x08
	struct sMapping {
		sMapping() : Kind(0), Value(0) {}

		int Kind;  // 0x00
		int Value; // 0x04
	};

	void MapController(cController* p_controller); // send the configuration to the controller

	int m_JoystickDeviceIndex;                // 0x00
	eDeviceType m_ChosenDevice;               // 0x04 keyboard or joystick
	int m_Analog;                             // 0x08
	sMapping m_KeyboardAxisMappings[2];       // 0x0c
	sMapping m_KeyboardButtonMappings[9];     // 0x1c used when m_chosenDevice is tKeyboard
	sMapping m_JoystickButtonMappings[9];     // 0x64 used otherwise
};

typedef sLegoControllerMappings::sMapping sMapping; // file-scope spelling for the many readers

// The best times at +0x244 of sGameData (PS2 cBestTimes), indexed [world * 5 + track - 1] and, for the bonus
// games, [world * 2 + difficulty].
// SIZE 0x708
class cBestTimes {
public:
	void SetBestLapTime(int p_world, int p_track, const sBestTime& p_entry, int p_apart = 0); // PLUS: p_apart
	void SetBestRaceTime(int p_world, int p_track, const sBestTime& p_entry); // PS2, dead-stripped; STAND-IN body
	void SetBestBonusTime(int p_world, int p_difficulty, const sBestTime& p_entry, int p_apart = 0);
	sBestTime* GetBestLapTime(int p_world, int p_track, int p_apart = 0);
	sBestTime* GetBestBonusTime(int p_world, int p_difficulty, int p_apart = 0);

	sBestTime BestLapTimes[25];   // 0x000
	sBestTime BestRaceTimes[25];  // 0x258
	sBestTime BestBonusTimes[25]; // 0x4b0
public: // PS2-DECL block: PS2 method names; return types unknown (void placeholder)
	static int Apart(); // PLUS: the first player's car has records of its own
	void GetBestRaceTime(int, int); // cBestTimes::GetBestRaceTime(int,int): absent from PS2 function list, no PC body
};

// Set of unlocked things, 0x20 bytes, at 0x350 of the Game Manager: two bit masks and a list of
// up to five ids.
// SIZE 0x20
struct cTrackLockData {
	void UnlockAll(); // every track and bonus, every world in the list; PS2 name, UNSURE-NAME pairing
	cTrackLockData() { LockAll(); } // no PS2 counterpart (only LockAll is in the map)
	void LockAll(); // reset; PS2 cTrackLockData::LockAll (Game Data.cpp)
	void UnlockAllBonuses();
	int GetWorldUnlockOrder(int p_id) const;          // index of p_id in the list, or -1
	void UnlockWorld(int p_id);
	int IsWorldUnlocked(int p_id) const; // folded with cSecondaryControls::IsControllerActive (0x42b200)
	void UnlockTrack(int p_a, int p_b);
	int IsTrackUnlocked(int p_a, int p_b) const;
	void SetWorldVisited(unsigned int p_bit);
	int HasWorldBeenVisited(int p_bit) const;
	void UnlockBonus(int p_a, int p_b, int p_c);
	int IsBonusUnlocked(int p_a, int p_b) const;
	int GetBonusUnlockOrder(int p_a) const;
	void SetBonusCompleted(int p_a, int p_b);
	int IsBonusCompleted(int p_a, int p_b) const;
	void Merge(const cTrackLockData& p_other); // merge
	void UnlockAllTracksForUnlockedWorlds(int p_a, int p_b);

	unsigned int TrackLockData; // 0x00
	unsigned int BonusLockData; // 0x04
	int WorldUnlockOrder[5];           // 0x08 -1 terminated
	unsigned int VisitedWorlds; // 0x1c
};

// The cars that start locked, by their index in DefaultCarNames. UNSURE-NAME: from the .ccd file names.
enum eLockableCar { tCarBugatti = 0xf, tCarRocketRacer = 0x25 };

// A set of unlock flags, one for each eLockableCar.
// SIZE 0x04
struct cCarLockData {
	cCarLockData() { LockAll(); }
	void LockAll(); // reset
	void UnlockAll();
	void UnlockCar(int p_id);
	int IsCarUnlocked(int p_id) const;
	void Merge(const cCarLockData& p_other);

	unsigned int Flags; // 0x00
};


// Values of sInitRacerData::m_controlType (UNSURE-NAME: invented; named from behaviour in ChooseCars / SetRaceData:
// human player, computer racer, copy of another racer's car = time-attack ghost).
// tRacerControlNetwork (UNSURE-NAME): a racer driven by network packets; gamenet hands every racer in this
// state to the computer when the host stops answering, and UpdateObject reads the controller for it like a human.
enum eRacerControl { tRacerControlHuman = 1, tRacerControlComputer = 2, tRacerControlNetwork = 3, tRacerControlCopy = 4 };

// Values of sInitRacerData::m_racerType (= cLegoRacer::m_racerType). UNSURE-NAME: invented, named from SetRaceData's
// choice by race type and boss world and the class cLegoRacer::CreateARacer builds for each.
enum eRacerType {
	tRacerTypeNormal = 1,
	tRacerTypeMarsBoss = 2,
	tRacerTypeBonusGame = 3,
	tRacerTypeArcticBoss = 4,
	tRacerTypeDinoBoss = 5,
	tRacerTypeXalaxBoss = 6
};

// sRaceData::RacerData, PS2 sInitRacerData[8] (ps2_types: same layout and member names).
// SIZE 0x344
struct sInitRacerData {
	int RacerID;                   // 0x00
	int NetworkID;                 // 0x04
	int RacerType;                 // 0x08 kind of opponent (1..6)
	int ControlType;               // 0x0c 1 = human, 2 = computer, 4 = copy of another racer
	int Camera;                    // 0x10
	int StartGridPos;              // 0x14
	int GhostMode;                 // 0x18
	int ForceFeedback;             // 0x1c
	sBrickCreationWrapper Bricks;  // 0x20
	Vector SeatPos;                // 0x314
	sCarBuilderEntry* pWheelData;  // 0x320 PS2 sLegoWheelData*
	sCharacterInfo Character;      // 0x324
	int bMale;                      // 0x334
	float WheelUpgrade;            // 0x338
	float ShieldUpgrade;           // 0x33c
	float EngineUpgrade;           // 0x340
};

// The description a racer is made from (PS2 sInitLegoRacer): one per player, at cGameManager + 0x110. The
// racer values are copies of that player's sInitRacerData.
// SIZE 0x5c
struct sInitLegoRacer : public sInitCObject {
	sInitLegoRacer(const sInitCObject& p_head, const sInitRacerData& p_racer) : sInitCObject(p_head)
	{
		m_RacerID = p_racer.RacerID;
		m_RacerType = p_racer.RacerType;
		m_ControlType = p_racer.ControlType;
		m_GhostMode = p_racer.GhostMode;
		m_pCamera = 0;
		m_ForceFeedback = p_racer.ForceFeedback;
		m_WheelUpgrade = p_racer.WheelUpgrade;
		m_ShieldUpgrade = p_racer.ShieldUpgrade;
		m_EngineUpgrade = p_racer.EngineUpgrade;
	}

	int m_RacerID;         // 0x34
	int m_NetworkID;       // 0x38 (not set by the constructor)
	int m_RacerType;       // 0x3c
	int m_ControlType;     // 0x40
	int m_GhostMode;       // 0x44
	void* m_pCamera;       // 0x48
	int m_ForceFeedback;   // 0x4c
	float m_WheelUpgrade;  // 0x50
	float m_ShieldUpgrade; // 0x54
	float m_EngineUpgrade; // 0x58
};

// Pointer members typed with the names of branch w/g46's Game Control.h (the superset of this header,
// to be merged into it): forward declarations only.
class cPauseDetector;
class cLegoPauseController;
class cEffectsManager;
class cSecondaryEffectsManager;
class cDemoManager;
class cLocalisationStringsManager;
struct cRaceManager;
class cBattleManager;
class cFoyerManager;
class cWeaponsManager;
class cStoryManager;
class cOverlayTextureManager;
class cTextBoxManager;
class cNPCTextManager;
class cKillSphereSupervisor;
class cMenuManager;
class cNetworkControl; // Network Control.h
class cGmObj0xc8;
class cLegoFontManager;
class cLoadingScreensManager;
class cCredits;
class cLegoWorld;
struct sInitLegoRacer;
class cScreenPrint;
class cCamera;
class cLegoRacer;
struct cRect;

// UNSURE-NAME: values of sRaceData::m_worldID (an int in PS2), from the track directory names "sandybay", "arctic", "dino", "mars", "xalax".
enum eWorldID { tWorldSandyBay = 0, tWorldArctic = 1, tWorldDino = 2, tWorldMars = 3, tWorldXalax = 4 };

// The race set-up and the league state (PS2 sRaceData; member names from PS2, the PC copy is the PS2 one + 0x18).
// cGameManager + 0x80ec; gpRaceData (0x53e3c0) points at it.
// SIZE 0x1af0
struct sRaceData {
	eGameType GameType;          // 0x0000
	int AdventureMode;           // 0x0004
	eRaceType RaceType;          // 0x0008
	int WorldID;                 // 0x000c
	int TrackID;                 // 0x0010
	int NumberOfLaps;            // 0x0014
	int NumberOfRacers;          // 0x0018
	eViewportSetup ViewportSetup; // 0x001c
	float CurrentDifficulty;     // 0x0020
	int CatchUp;                 // 0x0024
	class cLegoRacer* m_pRacer[8]; // 0x0028 the players: AI / driver objects (Lego Racer.h)
	class cTerrain2* m_pBaseTerrain; // 0x0048 PS2 cLegoTerrain (registers itself)
	sInitRacerData RacerData[8]; // 0x004c
	int NumLeagueRaces;          // 0x1a6c
	int CurrLeagueRace;          // 0x1a70
	int NumLeagueWins;           // 0x1a74
	int LeagueWorldIDs[10];      // 0x1a78
	int LeagueTrackIDs[10];      // 0x1aa0
	int LeagueNumLaps[10];       // 0x1ac8

	class cLegoRacer* GetRacer(int p_index) { return m_pRacer[p_index]; }
};

// The initialised pointer at 0x53e3c0 = &gTheGameManager.m_raceData (defined in Game Control.cpp).
extern sRaceData* gpRaceData;

// The saved game / settings block (PS2 sGameData, 0x7fbc bytes; cGameManager + 0x130, the pointer at 0x53e3bc).
// SIZE 0x7fbc
struct sGameData {
	void SetPlayerName(const sPlayerName& p_name, int p_index); // 0x40ad30

	float m_Version;                                   // 0x0000
	sPlayerName m_PlayerName[2];                       // 0x0004
	int m_NumberOfLapsPerTrack[25];                    // 0x002c [world * 5 + track - 1]
	int m_NumberOfRacers;                              // 0x0090
	eViewportSetup m_ViewportSetup;                    // 0x0094
	float m_MusicVolume;                               // 0x0098
	float m_SFXVolume;                                 // 0x009c
	int m_SoundQuality;                                // 0x00a0
	int m_CatchUp;                                     // 0x00a4
	int m_RumbleOn[2];                                 // 0x00a8
	eLanguageType m_Language;                          // 0x00b0
	sLegoControllerMappings m_ControllerMappings[2];         // 0x00b4
	int m_DetailLevel;                                 // 0x020c
	int m_ImageQuality;                                // 0x0210
	int m_GraphicsCompression;                         // 0x0214
	eVideoRAMScheme m_vRAMSchemeGame;                  // 0x0218
	eVideoRAMScheme m_vRAMSchemeSecondaries;           // 0x021c
	cTrackLockData m_TrackLockData;                    // 0x0220
	cCarLockData m_CarLockData;                        // 0x0240
	cBestTimes m_BestTimes;                            // 0x0244
	sBrickCreationWrapper m_GarageCars[40];            // 0x094c 8 saved cars per world
	sCharacterInfo m_StoredCharacters[2];              // 0x7f6c
	int m_LastSelectedCharacter[2];                    // 0x7f8c
	int m_LastSelectedCar[2];                          // 0x7f94
	int m_LastSelectedWorld;                           // 0x7f9c
	enum { c_flagCount0x80d0 = 5 };
	int m_LastSelectedTrack[c_flagCount0x80d0];        // 0x7fa0 flags, all set to 1 by InitialiseGameData (one loop)
	unsigned int m_MagicNumber;                        // 0x7fb4
	int m_CheckSum;                                    // 0x7fb8
};

// The Game Manager object (0x5543f8, Game Data.h): a cObject (name "Game Manager", built from its
// own description at 0x5542c0 by 0x406f40). Several units read its sub-object pointers 0x78 - 0xd4
// as globals 0x554470 - 0x5544cc (Game Data.h); 0x53e3bc / 0x53e3c0 point at +0x130 / +0x80ec.
// Unit 0x406dd0 - 0x40a870 (Game Control.cpp) and 0x40a870 - 0x40b3e0 (Game Data.cpp).

// PS2 sGameToolsRemovable.
// SIZE 0x04
struct sGameToolsRemovable {
	cScreenPrint* pScreenPrinter; // 0x00
};

// PS2 sInitGameManager (cGameManager::cGameManager(sInitGameManager*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitGameManager : public sInitCObject {
	sInitGameManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// PS2 names the type; UNSURE-NAME: the enumerators are ours, from the music directory PlayMusic picks and its callers
// (2 and 0 both give "menu"; 1 and 4 the current world's).
enum eMusicType { tMusicMenu = 0, tMusicWorld = 1, tMusicFoyer = 2, tMusicBonus = 3, tMusicWorld2 = 4 };

// SIZE 0x9be0
// VTABLE: LEGORACERS2 0x52f528
class cGameManager : public cObject {
public:
	cGameManager(sInitGameManager* p_desc); // 0x406fa0
	virtual ~cGameManager();                 // 0x4071d0 (deleting), 0x407240
	virtual void InitialiseObject();             // slot 4: 0x407250
	virtual int UpdateObject(float p_time);    // VTable0x18: slot 6: 0x4082a0
	virtual void ShutDownObject();             // slot 7: 0x407f40
	// FUNCTION: LEGORACERS2 0x4071c0
	virtual int GetObjectSize() { return 0x9be0; } // slot 20

	cEffectsManager* GetEffectsManager(); // returns m_pEffectsManager. UNSURE-NAME

	void InitialiseGameData();  // reset the whole manager
	void InitialiseRaceData();  // reset the race state
	void InitialiseInitRaceData();  // set up the eight default players in the data at 0x53e3c0 (ignores this)
	void RegisterMaterialAnimators();  // register the animated material callbacks (Material Animators.cpp; ignores this)
	void UnregisterMaterialAnimators();  // unregister them
	int CheckCD(); // the language export file is on a CD-ROM drive. UNSURE-NAME
	void ReinitialiseObjectsAndManagers();
	void DestroyCameras();
	void SetCamerasActive();
	void AssignController(cLegoRacer* p_racer);   // PS2 AssignController(cLegoRacer*)
	void UnassignController(cLegoRacer* p_racer); // PS2 UnassignController(cLegoRacer*)
	void SetHumanInputRecorded(cLegoRacer* p_racer, int p_value);
	void LoadEverPresentThings(int p_a);
	void DestroyEverPresentThings(int p_a);
	void FixUpFonts();
	void CachePlayerExpressions(int p_a);
	void SetDefaultPlayerNames();
	void ResetInGameManagers();
	void DestroyInGameManagers();
	void LoadWorld();
	void DestroyWorld();
private: // only this class calls it; the access letter puts its guard in the original .bss place (weak fit: 1 of 3 letters, window 30%)
	sFileName& GetWorldName(int p_level);
public:
	void SetDefaultControllerMappings(sLegoControllerMappings* p_config, eDeviceType p_mode, int p_index);
	void PlayMusic(eMusicType p_track, int p_fade);
	void PlayBootVideos();
	int LanguageSetting(int p_set, int* p_language); // read (p_set 0) or store the language in the registry. UNSURE-NAME
	int GetLR2DirectoryPath(char** p_path, int p_cd);
	void SetUpLR2Path(); // PS2 name (empty there): screenshots go to <user data>\Photos
	void GetUserDataPath(char* p_path, int p_create, int p_size); // My Documents\Games\LEGO Racers 2, created when p_create. UNSURE-NAME
	void LoadFoyer();
	void LoadTrack();
	void CreateInGameManagers(float p_a, float p_b);
	void CreateCameras();
	void CreateCamera(int p_index, const cRect& p_viewport, int p_a, int p_flag);
	void ResetCameraViewports();
	void DestroyFoyer();
	void StopMusic(); // does not use this
	void DestroyTrack();
	// Unit 0x45e930 (not decompiled; the car / AI code calls them on the manager).
	void RemoveFromShieldAnimator(class cRenderObject* p_model);
	void AddToTankTrackAnimator(cRenderObject* p_a, class cMobilePhysics* p_b, int p_c);
	void RemoveFromTankTrackAnimator(cRenderObject* p_a);
	void SetShieldAnimator(class cRenderObject* p_model, float p_a);
	void AddToShieldAnimator(class cRenderObject* p_model, float p_a);

	// The state the game is in, for code outside the manager. UNSURE-NAME
	eGameStateType GetGameState() const { return GameState; }

	eGameStateType GameState;    // 0x58 PS2 GameState
	int Waiting;               // 0x5c
	int m_NextWorld;               // 0x60
	int m_InitialisedOK;               // 0x64
	int m_BootVideosPlayed;               // 0x68
	cPauseDetector* pPauseDetector;   // 0x6c
	cLegoPauseController* pPauseController;     // 0x70
	cLocalisationStringsManager* pLocalisationStringsManager;    // 0x74
	cSecondaryManager* pSecondaryManager;    // 0x78 (0x554470)
	cRaceManager* pRaceManager;       // 0x7c
	cBattleManager* pBattleManager;       // 0x80
	cFoyerManager* pFoyerManager;       // 0x84
	cHUDManager* pHUDManager;      // 0x88 PS2 pHUDManager
	cStoryManager* pStoryManager;       // 0x8c
	cOverlayTextureManager* pOverlayTextureManager; // 0x90 PS2 pOverlayTextureManager
	cTextBoxManager* pTextBoxManager;       // 0x94
	cNPCTextManager* pNPCTextManager;       // 0x98
	cBodypartManager* pBodypartManager; // 0x9c PS2 pBodypartManager
	cLegoUniqueBlocks* pUniqueBlocksManager; // 0xa0 PS2 pUniqueBlocksManager
	cEffectsManager* pEffectsManager;  // 0xa4
	cSecondaryEffectsManager* pSecondaryEffectsManager; // 0xa8
	cWeaponsManager* pWeaponsManager;   // 0xac
	cMenuManager* pMenuManager;        // 0xb0 "Menu Manager" (Menu.h)
	cLegoSpecialCharManager* pSpecialCharManager; // 0xb4
	cNetworkControl* pNetControl;  // 0xb8 PS2 pNetControl
	cBonusGameManager* pBonusGameManager; // 0xbc PS2 cBonusGameManager*
	cKillSphereSupervisor* pKillSphereSupervisor; // 0xc0 PS2 pKillSphereSupervisor
	cReverbAreaManager* pReverbAreaManager; // 0xc4 PS2 pReverbAreaManager
	cDemoManager* pDemoManager;     // 0xc8
	cLegoFontManager* pFontManager; // 0xcc
	cCollisionSFXManager* pCollSFXManager; // 0xd0 PS2 pCollSFXManager
	cLoadingScreensManager* pLoadingScreensManager;   // 0xd4
	cCredits* pEndCredits;      // 0xd8
	cLegoWorld* pWorld;         // 0xdc
	int LoadedWorldID;               // 0xe0
	cCamera* pCameras[3];       // 0xe4
	cController* pControllers[8];   // 0xf0 PS2 pControllers is cController*[2]; the PC keeps one per racer (InitialiseObject fills 8)
	sInitLegoRacer* pRacerInitData[8]; // 0x110
	sGameData GameData;                   // 0x130 (the pointer at 0x53e3bc)
	sRaceData RaceData;                   // 0x80ec (the pointer at 0x53e3c0)
	sGameToolsRemovable Tools;              // 0x9bdc PS2 Tools
};

extern sGameData* gpGameData;





#endif // GAMEMANAGER_H
