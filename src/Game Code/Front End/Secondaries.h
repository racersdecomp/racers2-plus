#ifndef GAMEFLOW_H
#define GAMEFLOW_H

class cTextString;
#include "Game Code/Load World.h"

#include "Game Code/Car Builder/Car Display.h"
#include "Engine/Objects/Object Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Front End/Menu Box.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Render/Lighting.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Front End/Secondary Controls.h"

#include "Engine/Core/Random.h"
#include "Engine/Objects/Object Control.h"

class cCamera;
class cCircularThing;
class cSoundVoice;

// Unit 0x426d40 - 0x42af50: the object that runs the game's top level flow (front end screens,
// loading and saving the game, track / race hand-over). Created on the stack of the main function
// (0x4262.. region, via 0x426f20). Its state field at 0x58 selects what cSecondaryManager::UpdateObject (the per frame
// update) does: 0 start up, 1 wait for the disc, 2 front end menus, 3 / 4 / 5 save game load /
// save / settings, 6 and 7 car builder / race set-up screens, 8 restart, 9 idle. Neither the
// class name nor the screens' real names are known; "cGameFlow" is a guess.

// Placeholder declarations for the classes the flow object points at. Only the members the
// decompiled functions use are listed; the bodies are in gameflow_stubs.cpp.


// gpGameData: sGameData, Game Data.h.

// The character table at 0x543734 (name, model, ...) and the model choice tables.
struct sTextBoxSpeaker;
extern int NumCarsPerWorld[5];
extern int FirstCarsPerWorld[5];
extern int NumUnlockableCars; // Secondaries.cpp, 0x53ee64
extern int DefaultNumberOfLapsPerTrack[25]; // Secondaries.cpp, 0x53ee68
// 0x5537e8 / 0x553140 are Brick Builder.cpp UniqueBrickNamesGeneric / UniqueBrickNamesWorldSpecific (read as file names).
struct sBrickFileList;
// gTheGameManager.m_pControllers: Game Data.h.

// gTheGameManager.m_bootVideosPlayed: Game Data.h.
extern int pNVRResource;

// The 0x9df0-byte GameSave file image (PS2 Secondaries.cpp LoadSaveDataBuffer, 40432 bytes .bss): the settings
// block (sGameData, 0x7fbc: MagicNumber 0xf00cf00c at 0x7fb4, CheckSum at 0x7fb8) then the story block (sSaveData,
// 0x1e34, its checksum in the last dword). Untyped storage, read through sGameData / sSaveData views (PS2 copies
// them with sGameData / sStoryData assignment): neither build has a static initialiser for it, and both block types
// have constructors (sPlayerName 0x40aef0). Defined in Secondaries.cpp; no other unit uses it.
extern unsigned int LoadSaveDataBuffer[0x277c];
// gTheGameManager.m_pOverlayTextureManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG554488 is a view.
extern const char* g_savedGamesDir; // UNSURE-NAME: "Saved Games", the save folder
extern const char* g_saveFileName;  // UNSURE-NAME: "GameSave", the save file in it

// gTheGameManager.m_pStoryManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfProfile is a view.


// Objects of other units that the flow's menu handler calls into (placeholders).
struct cRaceManager;
typedef cRaceManager cGfG554474; // the Race Manager (Race Control.h)
// The battle manager (0x554478) is Battle Control.h cBattleManager.
// The foyer controller (0x55447c) is foyer.h cFoyerManager.

// gTheGameManager.m_pRaceManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG554474 is a view.
// gTheGameManager.m_pBattleManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG554478 is a view.
inline cFoyerManager* GfFoyer()
{
	return gTheGameManager.pFoyerManager;
}
// gTheGameManager.m_pNetControl: the Game Manager's cNetworkControl (Network Control.h; m_mode 3 = no network game).
// gTheGameManager.m_pBonusGameManager: the cBonusGameManager (Game Data.h); slot 0x58 Restart, 0x5c QuitBonus.

void IQuiteEnjoyedThatSoLetsDoItAgain();
void LetsGoNextRaceDriverTypePeople();
void ThatsItManGameOverManGameOver();

// The movie player returned by GetVideoPlayer: slot 0 plays a file.
// The movie player returned by GetVideoPlayer: slot 0 plays a file (w/g46 called it cGmMoviePlayer).
// VTABLE: LEGORACERS2 0x53496c
class cGmMoviePlayer {
public:

	virtual void PlayVideo(const char* p_name, int p_loop); // 0x49a3e0
	virtual void StopVideo();                               // 0x479030
	virtual int IsVideoPlaying();                   // 0x473140
};
cGmMoviePlayer* GetVideoPlayer();


// Objects the flow object owns.
// The input set (0x78; 0x48 bytes) is Secondary Controls.h cSecondaryControls.

class cLegoMiniFig; // Minifigs.h




// The brick list and its init block: Unique Blocks.h.

// The pointer at 0x7c is Mouse Control.h cMouseControl.
class cMouseControl;
typedef cBodypartManager cGfG554494; // the object at 0x554494 (Minifig Bodyparts.h)
// gTheGameManager.m_pNPCTextManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG554490 is a view.
// gTheGameManager.m_pDemoManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG5544c0 is a view.

// 0x80 is Secondaries Background.h cSecondaryBackGroundManager.
class cSecondaryBackGroundManager;
// 0x84 is Menu Box.h cMenuBoxManager.
// 0x88 is Circular Thing.h cCircularThing (0xac bytes).
// 0x8c is Message Box.h cMessageBox.
class cMessageBox;
// 0x6c is Car Builder.h cCarBuilderManager (0x27e4 bytes).
class cCarBuilderManager;
// cNVRInterface::GetNVRSystem (NVR system.h) returns the NVR interface.
// 0x17c is Lego Cheats.h cLegoCheatDetector.
class cLegoCheatDetector;
// 0x5544a8 is Menu.h cMenuManager (the Menu Manager, 0x2b4 bytes).
class cMenuManager;
typedef cMenuManager cGfMenuF;
// The object at 0x5543f8 is the Game Manager (Game Data.h).
typedef cGameManager cGfSaveSystem;
// gTheGameManager.m_pMenuManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfMenuF is a view.

// gTheGameManager.m_pLoadingScreensManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG5544cc is a view.
// gTheGameManager.m_pReverbAreaManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG5544bc is a view.
// g_patchDesc: Patches.h (an sInitCObject).

// gTheGameManager.m_pSpecialCharManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG5544ac is a view.
// gTheGameManager.m_pFontManager: a Game Manager member / pointer (Game Data.h, Terrain.h); cGfG5544c4 is a view.
// 0x67a500 is Window Setup.h g_appState.m_destroyRequested.
// gTheGameManager.m_gameState: Game Data.h.
// gTheGameManager.m_waiting: Game Data.h.
// 10 front end sound files (0x53ed54), then 0x2e car builder model files (0x53ed7c; 0x4270a0).
extern const char* g_frontEndSoundFiles[10]; // UNSURE-NAME: LoadSounds' front-end sound file names // followed in memory by DefaultCarNames (Game Data.h): the original indexes past 10
inline cGfSaveSystem* GfSave()
{
	return &gTheGameManager;
}


struct sLegoControllerMappings; // PS2 type

// The Game Manager's 0x78 (gTheGameManager.m_pSecondaryManager, ctor 0x426f20); HUD Widget.h and the other users
// reach it through gTheGameManager.m_pSecondaryManager.
// SIZE 0x4f8
// PS2 enums of cSecondaryManager.
enum eSecStateType {
	tSSInit = 0,
	tSSBoot = 1,
	tSSMenu = 2,
	tSSLoad = 3,
	tSSSave = 4,
	tSSCheckSpace = 5,
	tSSCharacterBuilder = 6,
	tSSCarBuilder = 7,
	tSSVideo = 8,
	tSSSleep = 9
};

enum eSecBootState {
	tSecBSInactive = -1,
	tSecBSPS2Init = 0,
	tSecBSFinished = 1
};

enum eSecLoadSaveState {
	tSecLSInactive = 0,
	tSecLSBegin = 1,
	tSecLSInterrogating = 2,
	tSecLSAskToStartGame = 3,
	tSecLSAskToOverwriteGame = 4,
	tSecLSAskToFormat = 5,
	tSecLSFormatting = 6,
	tSecLSOpening = 7,
	tSecLSAccessing = 8,
	tSecLSClosing = 9,
	tSecLSFinish = 10
};

// PS2 sInitSecondaryManager (cSecondaryManager::cSecondaryManager(sInitSecondaryManager*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitSecondaryManager : public sInitCObject {
	sInitSecondaryManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// One screen resolution the device offers (PS2 name).
// SIZE 0x0c
struct sScreenResStore {
	int m_Width;  // 0x00
	int m_Height; // 0x04
	int m_Bpp;    // 0x08
};

// VTABLE: LEGORACERS2 0x5304e0
class cSecondaryManager : public cObject {
public:
	static void RequestExitGame(); // 0x42a860 (PS2 cSecondaryManager::RequestExitGame)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cSecondaryManager(sInitSecondaryManager* p_desc);
	static int CheckGameIsNotRunningStraightOffCDCosThatWouldBeVeryNaughtyAccordingToLego(); // 0x42af30 (PS2 returns 0 = not on CD; the PC exits and returns 1 when the exe runs from a CD drive; called without this)
	int IsYesNoSubMenuActive();
	int GetLastYesNoSubMenuResult();
	int GetNumberOfRacersForANormalRace(); // PS2 name (PS2 returns int 6; PC 4/6/8 by detail level and /cars)
	class cLegoRacer* InformRaceHasFinished(); // ignores this
	~cSecondaryManager();

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18: slot 6: the per frame update
	void ShutDownObject();
	// FUNCTION: LEGORACERS2 0x427060
	virtual int GetObjectSize() { return sizeof(*this); }

	void LoadSounds(int p_a);
	void RemoveSounds();
	void SetSoundSettings();
	void SetSoundQuality();
	void Begin();
	void StartMenu(eMenuType p_a);
	void RestartMenu();
	void StartYesNoSubMenu(const sPoint& p_a, int p_b, int p_c, int p_d, int p_e, int p_f);
	void CopyDataToSaveToBuffer(); // PS2 name (PS2 body copies sGameData + story data into the save buffer)
	int CalculateCheckSum(const void* p_data, int p_size); // PS2 signature

	int CopyLoadedDataFromBuffer(); // PS2 name (PS2 body tests the 0xf00cf00c magic + checksums, returns 0 on failure)
	int ReadSaveGameFile(); // UNSURE-NAME: reads the save file into the buffer, CopyLoadedDataFromBuffer, SetUpStuffAfterLoadingGameData
	void SetUpStuffAfterLoadingGameData();
	int SetScreenResolution(const sScreenResStore& p_mode, int p_full = -1 /* PLUS: 0, 1: also change to a window, to full screen */); // PS2 SetScreenResolution(const sScreenResStore&)
	int GetButtonPressed(int p_mask);
	int GetCamera3D(cCamera*& p_out);
	void ReturnCamera3D(cCamera*& p_out, int p_id);
	int GetMiniFig(cLegoMiniFig*& p_out);
	void ReturnMiniFig(cLegoMiniFig*& p_out, int p_unused);
	int GetAmbientLight(cAmbientLight*& p_out);
	void ReturnAmbientLight(cAmbientLight*& p_out, int p_unused);
	int GetDirectionalLight(cDirectionalLight*& p_out);
	void ReturnDirectionalLight(cDirectionalLight*& p_out, int p_id);
	void SaveGame(); // PS2 SaveGame (PS2 body = save state, SaveStoryData, buffer clear, message box)
	void LoadGame(); // PS2 LoadGame (PS2 body = load state, buffer clear, message box)
	void CheckMemCardSpace();
	void SetMemoryCardSlot(int p_slot); // PS2 SetMemoryCardSlot(int) (same one store)
	void StartCharacterBuilder(int p_a);
	void StartCarBuilder(int p_a, int p_b, int p_choose = 0); // PLUS: p_choose: only a car that is there is taken, none built
	void SetVideoToPlay(const char* p_name);

	void UpdateMenu(sEdgeControlData* p_a, float p_time);
	void UpdateLoadSave(float p_time);
	void SetRaceData();
	void ChooseCars();
	int ChooseAIPlayers(sCharacterInfo* p_characters, int* p_models);
	void StartFrontEnd(int p_a);
	void FinishFrontEnd(int p_a);
	void LoadLanguageStrings();
	void DestroyLanguageStrings();
	void SetNewLanguage(int p_index);
	void DestroyStuffNeededForCDCheck();
	void StartTheRace(int p_a);
	void StartSwitchRace(); // PLUS: /race
	void FindAndStoreAvailableScreenReses();
	void ResetCameraViewport();
	void FindKeyboardLayoutType();

	int DoCDCheck(int p_a);
	void LoadStuffNeededForCDCheck();

	eSecStateType SecState;          // 0x58 PS2 SecState
	eSecLoadSaveState LoadSaveState;      // 0x5c
	eSecBootState BootState;          // 0x60
	int m_FrontEndStarted;                    // 0x64
	int m_MinimalFrontEndWorldID;                    // 0x68
	cCarBuilderManager* pCarBuilder;          // 0x6c
	class cCharacterBuilderManager* m_pCharacterBuilder; // 0x70 PS2 pCharacterBuilder (Character Builder.h)
	cLegoUniqueBlocks* pUniqueBlocksManager;     // 0x74 the brick table
	cSecondaryControls* pControls;   // 0x78
	cMouseControl* pMouseControl;     // 0x7c
	cSecondaryBackGroundManager* pBackGroundManager;              // 0x80
	cMenuBoxManager* pMenuBoxManager;              // 0x84
	cCircularThing* pCircularThing;              // 0x88
	cMessageBox* pMessageBox;              // 0x8c
	sFileName m_VideoName;              // 0x90
	cCamera* pCamera;              // 0x110
	cCamera* pCamera3D[3];         // 0x114
	int Camera3DKey[3];                // 0x120
	cLegoMiniFig* pMiniFig;         // 0x12c PS2 pMiniFig
	int MiniFigKey;                   // 0x130
	cAmbientLight* pAmbLight;        // 0x134
	int AmbLightKey;                   // 0x138
	cDirectionalLight* pDirLight[3]; // 0x13c
	int DirLightKey[3];                // 0x148
	cSoundVoice* pSounds[10];      // 0x154
	cLegoCheatDetector* m_pCheatDetector;             // 0x17c
	sBrickCreationWrapper* pCarCreationData[0x2e]; // 0x180 "Secondaries CCD Store": the saved cars
	int m_LoadSaveSuccess;                   // 0x238
	int m_LoadSaveAborted;                   // 0x23c
	int m_MemoryCardSlot;                   // 0x240
	int m_FormatAskCounter;                   // 0x244
	int m_InterrogateCounter;                   // 0x248
	int m_NewFileCreated;                   // 0x24c
	int m_MemCard1NotPresent;                   // 0x250
	int m_MemCardFull;                   // 0x254
	cTextString* m_MCWarnString[3];     // 0x258 PS2 has m_MemCardCheckOK / m_MemCardFoundSave before it (0x258 / 0x25c); the PC has neither (GetObjectSize 0x4f8, PS2 size 0x500)
	sScreenResStore m_AvailableScreenResTable[0x32];    // 0x264 PS2 m_AvailableScreenResTable (sScreenResStore[50])
	int m_NumAvailableScreenReses;                   // 0x4bc
	int m_CDCheckActive;                   // 0x4c0
	cTextString* m_pCDCheckStrings[2];                // 0x4c4
	eLanguageType m_KeyboardLayoutLanguage; // 0x4cc PS2 m_KeyboardLayoutLanguage
	void* m_pLanguageStringsBuffer;   // 0x4d0
	void* m_pLanguageStrings[9];      // 0x4d4
	const wchar_t* GetButtonString(const sLegoControllerMappings& p_mappings, int p_button); // 0x415570 (Controller Config.cpp): text of a button in the chosen device's mapping
public: // PS2 method with no PC body
	void BeginLoadGame(); // PS2 map name only (dead-stripped): absent from PS2 function list and from the PC; return type unknown, void kept
};

// cCarDisplay's default constructor takes the unique-brick table at 0x74 of this object.
inline cCarDisplay::cCarDisplay() : m_pUniqueBricks((char*) gTheGameManager.pSecondaryManager->pUniqueBlocksManager), m_Count(0), m_pNewCar(0) {}

extern int UnlockableCars[2];
extern const char* DefaultCarNames[46];

#endif // GAMEFLOW_H
