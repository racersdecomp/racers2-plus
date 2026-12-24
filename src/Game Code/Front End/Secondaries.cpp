#include "Engine/Render/Screen Shape.h"
#include "platform/Platform.h"
#include "port/setup.h"
#include "Engine/Core/Text Case.h" // PLUS
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Game Objects/Plus Walker.h" // PLUS
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "Game Code/Game Control/Auto Save.h" // PLUS
#include "Game Code/Game Control/Save Slots.h" // PLUS
#include "Engine/Render/Display Options.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Front End/Menu.h"
#include "Engine/Core/NVR system.h"
#include "Game Code/Game Control/Demo Mode.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Front End/Secondaries Background.h"
#include "Game Code/Front End/Message Box.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Car Builder/Car Builder.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Render/Special Chars.h"
#include "Game Code/Overlay/Text Box.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Overlay/Font.h"
#include "Game Code/Game Control/Battle Control.h"
#include "Engine/Core/Net Play.h" // PLUS

#include <stdio.h>
#include "Engine/Core/File Support Generic.h"
#include <string.h>
#include "Engine/Core/Memory.h"
#include <new>

// ci-ui merge: Secondaries.h views of other units' objects forward inline to the real classes.
#include "Engine/Splines/Patches.h"
#include "Game Code/Character Builder/Character Builder.h"
#include "Game Code/Network/Network Control.h"
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/Description Init.h"
#include "Game Code/Bricks/Brick Builder.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Game Objects/cReverbArea.h"
#include "Engine/Core/Localisation Strings.h"
#include "Game Code/Front End/Circular Thing.h"
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Core/Speed Conversion.h" // before Game Statics.h: the order of their constants in .rdata (0x5304c4)
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Front End/Plus Cheats.h" // PLUS

inline void IQuiteEnjoyedThatSoLetsDoItAgain() { gTheGameManager.pNetControl->IQuiteEnjoyedThatSoLetsDoItAgain(); }
inline void LetsGoNextRaceDriverTypePeople() { gTheGameManager.pNetControl->LetsGoNextRaceDriverTypePeople(); }
inline void ThatsItManGameOverManGameOver() { gTheGameManager.pNetControl->ThatsItManGameOverManGameOver(); }


// Compiler-generated static initialisers of this unit: 0x426d40/0x426d50 (2 pi, maths.h),
// 0x426d60/0x426d70 (NoName), 0x426d80/0x426d90 and 0x426db0/0x426dc0 (Game Statics.h),
// 0x426de0/0x426df0, 0x426e10/0x426e20, 0x426e40/0x426e50 (the sound names) and 0x426ef0/0x426f00.

// Secondaries.cpp .data (PS2 map + PC layout: the block follows Menu.cpp's strings and precedes this unit's
// initialiser strings; gtu1): first in this unit's .data, so defined before every function here.
// GLOBAL: LEGORACERS2 0x53ed54
const char* g_frontEndSoundFiles[10] = {
	"Game Data\\sounds\\front end\\Select.vag",
	"Game Data\\sounds\\front end\\Cancel.vag",
	"Game Data\\sounds\\front end\\Invalid.vag",
	"Game Data\\sounds\\front end\\Horizont.vag",
	"Game Data\\sounds\\voices\\special\\1LAUGH1.vag",
	"Game Data\\sounds\\front end\\Updown.vag",
	"Game Data\\sounds\\front end\\Rotate.vag",
	"Game Data\\sounds\\front end\\Newbrick.vag",
	"Game Data\\sounds\\front end\\Delete.vag",
	"Game Data\\sounds\\front end\\Cycle.vag",
};

// The car file table: 46 entries (Sandy 7, Arctic 8, Adventure 8, Mars 8, CarCraze 14 and the bonus car); the
// first eight are the default players' cars. A table of eight read past its end for the other cars.
// GLOBAL: LEGORACERS2 0x53ed7c
const char* DefaultCarNames[46] = {
	"Game Data\\Car Builder\\Sandy\\Police car.ccd",
	"Game Data\\Car Builder\\Sandy\\Beach Buggy.ccd",
	"Game Data\\Car Builder\\Sandy\\CG4x4.ccd",
	"Game Data\\Car Builder\\Sandy\\Dump Truck.ccd",
	"Game Data\\Car Builder\\Sandy\\Fire Truck.ccd",
	"Game Data\\Car Builder\\Sandy\\Post Van.ccd",
	"Game Data\\Car Builder\\Sandy\\Digger.ccd",
	"Game Data\\Car Builder\\Arctic\\Snow buggy.ccd",
	"Game Data\\Car Builder\\Arctic\\Polar Scout.ccd",
	"Game Data\\Car Builder\\Arctic\\Small skidoo.ccd",
	"Game Data\\Car Builder\\Arctic\\Mid skidoo.ccd",
	"Game Data\\Car Builder\\Arctic\\Outpost Vehicle.ccd",
	"Game Data\\Car Builder\\Arctic\\Snow Plough.ccd",
	"Game Data\\Car Builder\\Arctic\\Arm Vehicle.ccd",
	"Game Data\\Car Builder\\Arctic\\Arctic surfer.ccd",
	"Game Data\\Car Builder\\Adventure\\Bugatti.ccd",
	"Game Data\\Car Builder\\Adventure\\Brown Pickup.ccd",
	"Game Data\\Car Builder\\Adventure\\Dino Catcher.ccd",
	"Game Data\\Car Builder\\Adventure\\Jeep.ccd",
	"Game Data\\Car Builder\\Adventure\\Cat Truck.ccd",
	"Game Data\\Car Builder\\Adventure\\Dino Chase Car.ccd",
	"Game Data\\Car Builder\\Adventure\\Truck.ccd",
	"Game Data\\Car Builder\\Adventure\\TriTruck.ccd",
	"Game Data\\Car Builder\\Mars\\ATV.ccd",
	"Game Data\\Car Builder\\Mars\\Buggy1.ccd",
	"Game Data\\Car Builder\\Mars\\Buggy2.ccd",
	"Game Data\\Car Builder\\Mars\\Hover1.ccd",
	"Game Data\\Car Builder\\Mars\\Hover2.ccd",
	"Game Data\\Car Builder\\Mars\\Hover3.ccd",
	"Game Data\\Car Builder\\Mars\\Moon Rover.ccd",
	"Game Data\\Car Builder\\Mars\\Moon Rover2.ccd",
	"Game Data\\Car Builder\\CarCraze\\Xalax1.ccd",
	"Game Data\\Car Builder\\CarCraze\\Xalax2.ccd",
	"Game Data\\Car Builder\\CarCraze\\Xalax3.ccd",
	"Game Data\\Car Builder\\CarCraze\\Xalax4.ccd",
	"Game Data\\Car Builder\\CarCraze\\Xalax5.ccd",
	"Game Data\\Car Builder\\CarCraze\\Xalax6.ccd",
	"Game Data\\Car Builder\\CarCraze\\Rocket Racer.ccd",
	"Game Data\\Car Builder\\CarCraze\\Chill.ccd",
	"Game Data\\Car Builder\\CarCraze\\Duster.ccd",
	"Game Data\\Car Builder\\CarCraze\\Freeze.ccd",
	"Game Data\\Car Builder\\CarCraze\\Ghost.ccd",
	"Game Data\\Car Builder\\CarCraze\\Lightor.ccd",
	"Game Data\\Car Builder\\CarCraze\\Snake.ccd",
	"Game Data\\Car Builder\\CarCraze\\Warrior.ccd",
	"Game Data\\Car Builder\\Sandy\\Bonus Car.ccd"
};

// 0x53ee34 / 0x53ee48 follow the 0x53ed54 / 0x53ed7c string tables in .data (gameflow's loop ends at 0x53ee34).
// GLOBAL: LEGORACERS2 0x53ee34
int NumCarsPerWorld[5] = { 7, 8, 7, 8, 6 };

// GLOBAL: LEGORACERS2 0x53ee48
int FirstCarsPerWorld[5] = { 0, 7, 16, 23, 31 };


// GLOBAL: LEGORACERS2 0x53ee5c
int UnlockableCars[2] = {15, 37};

// PS2: NumUnlockableCars (4 B, Secondaries.cpp) at 0x53ee64, then DefaultNumberOfLapsPerTrack (100 B, Secondaries.cpp)
// at 0x53ee68 (ps2db objs; the 100 bytes match the PS2 object uniquely).
// GLOBAL: LEGORACERS2 0x53ee64
int NumUnlockableCars = 2;

// GLOBAL: LEGORACERS2 0x53ee68
int DefaultNumberOfLapsPerTrack[25] = { 2, 3, 3, 3, 0, 2, 3, 3, 3, 2, 3, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 4, 3, 4, 3 };

// GLOBAL: LEGORACERS2 0x53eecc
const char* g_savedGamesDir = "Saved Games";

// GLOBAL: LEGORACERS2 0x53eed0
const char* g_saveFileName = "GameSave";

// The names of the front end sounds (0x561a40 - 0x561b2f): "SecSoundSelect" ...
// GLOBAL: LEGORACERS2 0x561a40
static String24 SecSoundNames[10] = {
	String24("SecSoundSelect"), String24("SecSoundCancel"), String24("SecSoundInvalid"),
	String24("SecSoundLeftRight"), String24("SecSoundCheatActivated"), String24("SecSoundUpDown"),
	String24("SecSoundRotate"), String24("SecSoundNewBrick"), String24("SecSoundDelete"),
	String24("SecSoundCycle")
};

// The language string buffer: bytes per language and for all eight. External constants (their uses fold to immediates,
// yet the original has both in .rdata). UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5304d8
extern const int g_languageStringsSize = 120000;
// GLOBAL: LEGORACERS2 0x5304dc
extern const int g_languageStringsTotal = g_languageStringsSize * 8;

// PS2 Secondaries.cpp: MemCardMessageBoxPos, an 8-byte const sPoint (.rodata); the PC copy is built by the
// 0x426ef0 initialiser (sPoint has a constructor). Passed to cMessageBox::Begin(int, const sPoint&, float).
// GLOBAL: LEGORACERS2 0x561b30
const sPoint MemCardMessageBoxPos = sPoint(0.5f, 0.5f);

// GLOBAL: LEGORACERS2 0x561b60
unsigned int LoadSaveDataBuffer[0x277c];

// GLOBAL: LEGORACERS2 0x56b950
int pNVRResource = 0;

// FUNCTION: LEGORACERS2 0x426f20
cSecondaryManager::cSecondaryManager(sInitSecondaryManager* p_desc)
	: cObject(tGeneral, p_desc, 0), SecState(tSSSleep), LoadSaveState(tSecLSInactive), BootState(tSecBSInactive), m_FrontEndStarted(0), pUniqueBlocksManager(0),
	  pControls(0), pMouseControl(0), MiniFigKey(-1), AmbLightKey(-1), pMiniFig(0), pAmbLight(0),
	  m_pCheatDetector(0), m_LoadSaveAborted(0), m_MemoryCardSlot(1), m_FormatAskCounter(0), m_InterrogateCounter(0), m_NewFileCreated(0),
	  m_MemCard1NotPresent(0), m_NumAvailableScreenReses(0), m_CDCheckActive(0), m_KeyboardLayoutLanguage(tLanguageEnglish), m_pLanguageStringsBuffer(0)
{
	int i;
	for (i = 0; i < 0x2e; i++) {
		pCarCreationData[i] = 0;
	}

	for (i = 0; i < 3; i++) {
		pCamera3D[i] = 0;
		Camera3DKey[i] = -1;
	}

	for (i = 0; i < 3; i++) {
		pDirLight[i] = 0;
		DirLightKey[i] = -1;
	}

	for (i = 0; i < 10; i++) {
		pSounds[i] = 0;
	}

	m_VideoName.Name[0] = 0;
	for (i = 0; i < 3; i++) {
		m_MCWarnString[i] = 0;
	}

	for (i = 0; i < 2; i++) {
		m_pCDCheckStrings[i] = 0;
	}

	for (i = 0; i < 9; i++) {
		m_pLanguageStrings[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x427070
// cSecondaryManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x427090
cSecondaryManager::~cSecondaryManager()
{
}

// FUNCTION: LEGORACERS2 0x4270a0
void cSecondaryManager::InitialiseObject()
{
	cObject::InitialiseObject();
	FindKeyboardLayoutType();
	FindAndStoreAvailableScreenReses();
	PlusSettings::ApplyToGame(); // PLUS
	if (!HasCommandLineSwitch("/stretch")) {
		SetSoundSettings(); // PLUS: the kept volumes from the first sound on, not only once a save is loaded
		// PLUS: the original draws at detail level 8 until a save is loaded or a slider is moved, whatever its page shows
		gpRenderer->SetOptions(gpGameData->m_DetailLevel, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);
	}

	if (cApplication::GetApp()->IsNTSCBuild()) {
		if (pNVRResource == 0) {
			pNVRResource = cNVRInterface::GetNVRSystem()->CreateResource("BASLUS-", "20042", "LEGO_RC2", 0x9df0, 0xc, "LEGO RACERS 2");
		}
	}
	else if (pNVRResource == 0) {
		pNVRResource = cNVRInterface::GetNVRSystem()->CreateResource("BESLES-", "50443", "LEGO_RC2", 0x9df0, 0xc, "LEGO RACERS 2");
	}

	pControls = new cSecondaryControls;
	pControls->Initialise();

	pMouseControl = new cMouseControl;
	pMouseControl->Initialise();

	sInitCObject camHead(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
	sInitCamera desc(camHead, cRect(0, 0, 0, 0), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f), Vector(0.0f, 0.0f, 0.0f), 0, 0, 0, 0, 1, 0.01f);
	pCamera = new cCamera(&desc);
	pCamera->InitialiseObject();
	cObjectControl* flags = &pCamera->GetControl();
	flags->NoAutoDelete = 1; // direct bitfield write (PS2 byte RMW)
	pCamera->bViewObjects = 0;

	for (int i = 0; i < 0x2e; i++) {
		pCarCreationData[i] = (sBrickCreationWrapper*) cMemorySystem::GetMemorySys()->GetMemory(sizeof(sBrickCreationWrapper), "Secondaries CCD Store");
		// PORT: was g_frontEndSoundFiles[i + 10], the array that the original's linker put before this one
		cBrickManager::LoadInCarCreationData(sFileName(DefaultCarNames[i]), pCarCreationData[i]);
	}

	m_pCharacterBuilder = new cCharacterBuilderManager;
	pCarBuilder = new cCarBuilderManager;

	pBackGroundManager = new cSecondaryBackGroundManager;
	pBackGroundManager->Initialise();

	pMenuBoxManager = new cMenuBoxManager;
	pMenuBoxManager->Initialise();

	pCircularThing = new cCircularThing;
	pCircularThing->Initialise();

	pMessageBox = new cMessageBox;
	pMessageBox->Initialise();

	m_pCheatDetector = new cLegoCheatDetector;
	m_pCheatDetector->Initialise();
	SaveSlots::Start(); // PLUS
	ReadSaveGameFile();
}

// FUNCTION: LEGORACERS2 0x427480
void cSecondaryManager::ShutDownObject()
{
	int i;

	if (pUniqueBlocksManager) {
		pUniqueBlocksManager->ShutDownObject();
		delete pUniqueBlocksManager;
		pUniqueBlocksManager = 0;
	}

	for (i = 2; i >= 0; i--) {
		if (pDirLight[i]) {
			pDirLight[i]->ShutDownObject();
			delete pDirLight[i];
			pDirLight[i] = 0;
		}
	}

	if (pAmbLight) {
		pAmbLight->ShutDownObject();
		delete pAmbLight;
		pAmbLight = 0;
	}

	PlusCheats::DropFigure(); // PLUS
	if (pMiniFig) {
		pMiniFig->ShutDownObject();
		delete pMiniFig;
		pMiniFig = 0;
	}

	for (i = 2; i >= 0; i--) {
		if (pCamera3D[i]) {
			pCamera3D[i]->ShutDownObject();
			delete pCamera3D[i];
			pCamera3D[i] = 0;
		}
	}

	if (m_pCheatDetector) {
		delete m_pCheatDetector;
		m_pCheatDetector = 0;
	}

	pMessageBox->ShutDown();
	delete pMessageBox;
	pMessageBox = 0;

	pCircularThing->ShutDown();
	if (pCircularThing) {
		delete pCircularThing;
	}
	pCircularThing = 0;

	pMenuBoxManager->ShutDown();
	delete pMenuBoxManager;
	pMenuBoxManager = 0;

	pBackGroundManager->ShutDown();
	if (pBackGroundManager) {
		delete pBackGroundManager;
	}
	cCarBuilderManager* screen6c = pCarBuilder;
	pBackGroundManager = 0;
	if (screen6c) {
		delete screen6c; // ~cCarBuilderManager (0x467b80)
	}

	delete m_pCharacterBuilder;

	for (i = 0x2d; i >= 0; i--) {
		if (pCarCreationData[i]) {
			cMemorySystem* mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(pCarCreationData[i]);
			pCarCreationData[i] = 0;
		}
	}

	pCamera->ShutDownObject();
	if (pCamera) {
		delete pCamera;
	}

	if (pMouseControl) {
		pMouseControl->ShutDown();
		if (pMouseControl) {
			delete pMouseControl;
		}
		pMouseControl = 0;
	}

	if (pControls) {
		pControls->ShutDown();
		if (pControls) {
			delete pControls;
		}
		pControls = 0;
	}

	if (pNVRResource) {
		cNVRInterface::GetNVRSystem()->DestroyResource(pNVRResource);
		pNVRResource = 0;
	}

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4276e0
void cSecondaryManager::LoadSounds(int p_loadAll)
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = 0; i < 10; i++) {
		if (p_loadAll == 0 && i >= 5 && i <= 9) {
			pSounds[i] = 0;
		}
		else {
			sFileName file(g_frontEndSoundFiles[i]);
			sInitSoundEffect desc(SecSoundNames[i], file, Name, 0);
			desc.m_PlayWhenPaused = 1;
			sound->SfxAddSound(&desc, this, 0);
			pSounds[i] = sound->SfxGetSound(this, &SecSoundNames[i]);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4278d0
void cSecondaryManager::RemoveSounds()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = 9; i >= 0; i--) {
		if (pSounds[i]) {
			sound->SfxRemoveSound(pSounds[i]);
			pSounds[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x427910
void cSecondaryManager::SetSoundSettings()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	float volume = gpGameData->m_SFXVolume;
	sound->MasterSetVolume(volume, volume);

	sound = cSoundInterface::GetSoundSystem(1);
	float cdVolume = gpGameData->m_MusicVolume;
	sound->CdSetVol(cdVolume, cdVolume);
}

// FUNCTION: LEGORACERS2 0x427970
void cSecondaryManager::SetSoundQuality()
{
	int mode = gpGameData->m_SoundQuality;
	if (HasCommandLineSwitch("/nosfx")) {
		mode = cSoundInterface::eSoundQuality_Off;
	}

	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sound->SetQuality(mode);
}

// FUNCTION: LEGORACERS2 0x4279b0
void cSecondaryManager::Begin()
{
	if (gTheGameManager.m_BootVideosPlayed == 0) {
		if (DoCDCheck(0)) {
			GfSave()->PlayBootVideos();
		}
		else {
			SecState = tSSBoot;
			LoadStuffNeededForCDCheck();
			return;
		}
	}

	SecState = tSSInit;
	if (BootState == tSecBSInactive) {
		BootState = tSecBSPS2Init;
	}
}

// FUNCTION: LEGORACERS2 0x427a00
int cSecondaryManager::UpdateObject(float p_time)
{
	if (SecState == tSSSleep) {
		return 0;
	}

	int result = 1;
	pControls->ReadSecondaryControllerData(-1);
	pMouseControl->Update(pControls->MouseControlData);
	if (pControls->AnyControllerActivity()) {
		gTheGameManager.pDemoManager->ResetTimer();
	}

	switch (SecState) {
	case tSSInit:
		if (m_VideoName.Name[0] != 0) {
			SecState = tSSVideo;
		}
		else if (gTheGameManager.pStoryManager->ChangingCar()) { // PLUS
			StartFrontEnd(gpRaceData->WorldID);
			StartCarBuilder(0, gpRaceData->WorldID);
		}
		else {
			StartFrontEnd(-1);
			SaveSlots::LeaveNewGame(); // PLUS
			if (gTheGameManager.pNetControl->m_Mode != eNetControlModeNone) {
				RestartMenu();
			}
			else {
				eMenuType message = tMenuMainMenu;
				if (BootState == tSecBSPS2Init) {
					int unused;
					if (cApplication::GetApp()->IsNTSCBuild() == 0 && GfSave()->LanguageSetting(0, &unused) == 0) {
						message = tMenuLanguage;
					}

					BootState = tSecBSFinished;
				}

				if (gpNetplay && gpNetplay->BackToLobby()) { // PLUS: after a race; the main menu was there for a second
					message = tMenuPlusLobby;
				}
				StartMenu(message);
				if (message == tMenuBootCheckSpace) {
					CheckMemCardSpace();
				}
			}
		}
		break;
	case tSSBoot:
		if (DoCDCheck(1)) {
			GfSave()->PlayBootVideos();
			DestroyStuffNeededForCDCheck();
			SecState = tSSSleep;
			Begin();
		}
		break;
	case tSSMenu:
		UpdateMenu(0, p_time);
		break;
	case tSSLoad:
	case tSSSave:
	case tSSCheckSpace:
		UpdateLoadSave(p_time);
		break;
	case tSSCharacterBuilder: {
		int answer = m_pCharacterBuilder->Update(p_time, pControls);
		if (answer) {
			m_pCharacterBuilder->End();
			if (gpRaceData->AdventureMode) {
				if (answer == -1) {
					RestartMenu();
				}
				else {
					StartCarBuilder(~gTheGameManager.pMenuManager->ActivePlayers & 1, gpRaceData->WorldID);
				}
			}
			else {
				if (answer == -1 && gTheGameManager.pMenuManager->GetParentMenuType() == tMenuPlusLobby) {
					gTheGameManager.pMenuManager->MenuDepth--; // PLUS: not on to the cars, back to the lobby
				}
				RestartMenu();
			}
		}
		break;
	}
	case tSSCarBuilder: {
		cCarBuilderManager* screen = pCarBuilder;
		int answer = screen->Update(p_time, pControls);
		if (answer == CBRes_Back && gTheGameManager.pStoryManager->ChangingCar()) { // PLUS
			gTheGameManager.pStoryManager->KeepOldCar();
			answer = CBRes_Finished;
		}
		if (answer == CBRes_Finished) {
			pCarBuilder->End();
			if (gpRaceData->AdventureMode) {
				cGfMenuF* menu = gTheGameManager.pMenuManager;
				if (gpRaceData->GameType == tGameTypeSplitScreen && (~menu->ActivePlayers & 1) == 0) {
					if (gpRaceData->WorldID == tWorldSandyBay) {
						menu->SetNextActivePlayers(2);
						StartMenu(tMenuEnterName);
					}
					else {
						StartCarBuilder(1, gpRaceData->WorldID);
					}
				}
				else {
					SaveSlots::BeginNewGame(); // PLUS
					gTheGameManager.pStoryManager->NotifySecondariesHaveFinished();
					menu->ClearMenuStack();
					FinishFrontEnd(1);
					SecState = tSSSleep;
				}
			}
			else {
				if (gTheGameManager.pMenuManager->GetParentMenuType() == tMenuPlusLobby) {
					gTheGameManager.pMenuManager->MenuDepth--; // PLUS: from the worlds to the lobby; "back" leads to the worlds
				}
				RestartMenu();
			}
		}
		else if (answer == CBRes_Back) {
			pCarBuilder->End();
			if (gpRaceData->AdventureMode) {
				StartCharacterBuilder(~gTheGameManager.pMenuManager->ActivePlayers & 1);
			}
			else {
				RestartMenu();
			}
		}
		break;
	}
	case tSSVideo: {
		cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
		if (sound->IsSuspended() == 0) {
			sound->Suspend();
		}

		GetVideoPlayer()->PlayVideo(m_VideoName.Name, 1);
		sound->Restore();
		GetLoopTimeController()->ResetTimer(0);
		if (gpRaceData->AdventureMode) {
			m_VideoName.Name[0] = 0;
			int slot = gpRaceData->WorldID;
			if (gTheGameManager.pStoryManager->GetCarCreationData(0, slot)->ActiveBricks == 0) {
				StartFrontEnd(gpRaceData->WorldID);
				StartCarBuilder(0, gpRaceData->WorldID);
			}
			else {
				gTheGameManager.pStoryManager->NotifySecondariesHaveFinished();
				SecState = tSSSleep;
			}
		}
		break;
	}
	case tSSSleep:
		result = 0;
		break;
	default:
		result = 0;
	}

	pBackGroundManager->Update(p_time);
	return result;
}

// FUNCTION: LEGORACERS2 0x427d90
void cSecondaryManager::StartMenu(eMenuType p_menu)
{
	SecState = tSSMenu;
	gTheGameManager.pMenuManager->StartMenu(p_menu, tMenuControlSecondaries);
	pBackGroundManager->SetMode(tBackGroundModeFollowState);
	pMenuBoxManager->SwitchOnOff(1);
	pCircularThing->SwitchOnOff(1);
	m_pCheatDetector->Clear();
}

// FUNCTION: LEGORACERS2 0x427df0
void cSecondaryManager::RestartMenu()
{
	SecState = tSSMenu;
	gTheGameManager.pMenuManager->RestartMenu(tMenuControlSecondaries, tMenuTypeInvalid);
	pBackGroundManager->SetMode(tBackGroundModeFollowState);
	pMenuBoxManager->SwitchOnOff(1);
	pCircularThing->SwitchOnOff(1);
}

// FUNCTION: LEGORACERS2 0x427e40
void cSecondaryManager::StartYesNoSubMenu(const sPoint& p_a, int p_b, int p_c, int p_d, int p_e, int p_f)
{
	SecState = tSSMenu;
	gTheGameManager.pMenuManager->StartYesNoSubMenu(p_a, p_b, p_c, p_d, p_e, p_f);
	pMenuBoxManager->SwitchOnOff(1);
}

// FUNCTION: LEGORACERS2 0x427e90
int cSecondaryManager::IsYesNoSubMenuActive()
{
	return gTheGameManager.pMenuManager->m_YesNoSubMenuActive;
}

// FUNCTION: LEGORACERS2 0x427ea0
int cSecondaryManager::GetLastYesNoSubMenuResult()
{
	return gTheGameManager.pMenuManager->m_LastYesNoMenuResult;
}

// FUNCTION: LEGORACERS2 0x427eb0
void cSecondaryManager::UpdateMenu(sEdgeControlData* p_a, float p_time)
{
	cSecondaryControls* input = 0;
	if (p_a == 0) {
		if (gPauseMode.m_Paused) {
			pControls->ReadSecondaryControllerData(-1);
		}

		input = pControls;
		if (input) {
			m_pCheatDetector->Update(input);
		}
	}

	int idle = 0;
	cGfMenuF* menu = gTheGameManager.pMenuManager;
	switch (menu->UpdateMenu(p_time, tMenuControlSecondaries, p_a, input)) {
	case tMenuReturnRace:
		StartTheRace(0);
		break;
	case tMenuReturnCharacterBuilder:
		StartCharacterBuilder(~gTheGameManager.pMenuManager->ActivePlayers & 1);
		break;
	case tMenuReturnCarBuilder:
		if (menu->GetParentMenuType() == tMenuPlusLobby) { // PLUS
			StartCarBuilder(~menu->ActivePlayers & 1, menu->CarsFrom, 1);
			break;
		}
		StartCarBuilder(~gTheGameManager.pMenuManager->ActivePlayers & 1, gpRaceData->WorldID);
		break;
	case tMenuReturnAdventure:
		if (m_FrontEndStarted) {
			FinishFrontEnd(1);
		}

		SecState = tSSSleep;
		gTheGameManager.pStoryManager->NotifySecondariesHaveFinished();
		break;
	case tMenuReturnExitGame:
		cSecondaryManager::RequestExitGame();
		break;
	case tMenuReturnChosenLanguage:
		CheckMemCardSpace();
		break;
	case tMenuReturnResume:
		if (gPauseMode.m_Paused) {
			gPauseMode.UnpauseGame(1);
		}

		idle = 1;
		break;
	case tMenuReturnRestart:
		if (gPauseMode.m_Paused) {
			gPauseMode.UnpauseGame(0);
		}

		if (gTheGameManager.pNetControl->m_Mode != eNetControlModeNone) {
			IQuiteEnjoyedThatSoLetsDoItAgain();
		}
		else if (gpRaceData->RaceType == tRaceTypeBattle) {
			gTheGameManager.pBattleManager->RestartBattle();
		}
		else if (gpRaceData->RaceType == tRaceTypeBonusGame) {
			gTheGameManager.pBonusGameManager->Restart();
		}
		else {
			gTheGameManager.pRaceManager->RestartRace(0);
		}

		idle = 1;
		break;
	case tMenuReturnNextRace:
		if (gPauseMode.m_Paused) {
			gPauseMode.UnpauseGame(0);
		}

		if (gpRaceData->AdventureMode != 0) {
			if (gTheGameManager.GetGameState() == tGSRace) {
				gTheGameManager.pRaceManager->QuitRace(0);
			}
			else if (gTheGameManager.GetGameState() == tGSBonus) {
				gTheGameManager.pBonusGameManager->QuitBonus(0);
			}
		}
		else if (gpRaceData->RaceType == tRaceTypeLeague) {
			if (gTheGameManager.pNetControl->m_Mode != eNetControlModeNone) {
				LetsGoNextRaceDriverTypePeople();
			}
			else {
				sRaceData* race = gpRaceData;
				int index = race->CurrLeagueRace;
				gTheGameManager.pRaceManager->NextRace(race->LeagueWorldIDs[index], race->LeagueTrackIDs[index],
									race->LeagueNumLaps[index]);
			}
		}

		idle = 1;
		break;
	case tMenuReturnExplore:
		GfFoyer()->m_ExploreRequested = 1;
		if (gTheGameManager.GetGameState() == tGSFoyer) {
			GfFoyer()->QuitFoyer();
		}
		else if (gTheGameManager.GetGameState() == tGSRace) {
			gTheGameManager.pRaceManager->QuitRace(0);
		}
		else if (gTheGameManager.GetGameState() == tGSBonus) {
			gTheGameManager.pBonusGameManager->QuitBonus(0);
		}

		idle = 1;
		break;
	case tMenuReturnChangeCar: // PLUS
		if (gPauseMode.m_Paused) {
			gPauseMode.UnpauseGame(0);
		}

		gTheGameManager.pStoryManager->ChangeCar();
		idle = 1;
		break;
	case tMenuReturnBonusAwarded:
		gTheGameManager.pBonusGameManager->NotifyBonusHasBeenAwarded();
		idle = 1;
		break;
	case tMenuReturnReplay:
		if (gPauseMode.m_Paused) {
			gPauseMode.UnpauseGame(0);
		}

		gTheGameManager.pRaceManager->RestartRace(1);
		idle = 1;
		break;
	case tMenuReturnQuit: {
		if (gPauseMode.m_Paused) {
			gPauseMode.UnpauseGame(0);
		}

		eGameStateType mode = gTheGameManager.GetGameState();
		if (gTheGameManager.pNetControl->m_Mode != eNetControlModeNone) {
			ThatsItManGameOverManGameOver();
		}
		else if (mode == tGSBattle) {
			gTheGameManager.pBattleManager->QuitBattle();
		}
		else if (mode == tGSRace) {
			gTheGameManager.pRaceManager->QuitRace(1);
		}
		else if (mode == tGSFoyer) {
			GfFoyer()->QuitFoyer();
		}
		else if (mode == tGSBonus) {
			gTheGameManager.pBonusGameManager->QuitBonus(1);
		}

		idle = 1;
		break;
	}
	case tMenuReturnFinished:
		idle = 1;
		break;
	}

	if (idle) {
		SecState = tSSSleep;
	}

	if (SecState != tSSMenu && SecState != tSSLoad && SecState != tSSSave && SecState != tSSCheckSpace) {
		pBackGroundManager->SetMode(tBackGroundModeOff);
		pMenuBoxManager->SwitchOnOff(0);
		pCircularThing->SwitchOnOff(0);
	}

	pMenuBoxManager->Update(p_time);
	pCircularThing->Update(p_time);
}

// FUNCTION: LEGORACERS2 0x428270
void cSecondaryManager::UpdateLoadSave(float p_time)
{
	switch (LoadSaveState) {
	case tSecLSFinish: {
		for (int i = 0; i < 3; i++) {
			cTextString* text = m_MCWarnString[i];
			if (text) {
				text->Free();
				m_MCWarnString[i] = 0;
			}
		}

		if (SecState == tSSCheckSpace) {
			pMessageBox->End();
			StartMenu(tMenuMainMenu);
		}
		else {
			if (gPauseMode.m_Paused) {
				pControls->ReadSecondaryControllerData(-1);
			}

			if (m_LoadSaveAborted != 0 || pControls->AnyControllerActivity()) {
				if (m_LoadSaveSuccess != 0) {
					if (SecState == tSSLoad) {
						if (gpRaceData->AdventureMode != 0) {
							gTheGameManager.pStoryManager->StartLoadedAdventure();
						}
						else {
							SetUpStuffAfterLoadingGameData();
						}
					}
					else {
						int value = gpGameData->m_Language;
						GfSave()->LanguageSetting(1, &value);
					}
				}

				gTheGameManager.pMenuManager->NotifyLoadSaveHasFinished(m_LoadSaveSuccess);
				pMessageBox->End();
				SecState = tSSMenu;
			}
		}
		break;
	}
	case tSecLSBegin: {
		int message;
		if (SecState == tSSLoad) {
			m_LoadSaveSuccess = ReadSaveGameFile();
			LoadSaveState = tSecLSFinish;
			message = m_LoadSaveSuccess ? 0x115 : 0x116;
		}
		else {
			CopyDataToSaveToBuffer();
			// PORT: was written over the old save, which a crash or a full disk then lost too.
			m_LoadSaveSuccess = SaveSlots::Write(0); // PLUS: to the slot in play
			cApplication::GetApp()->SetGraphicsSettings(cApplication::GetApp()->GetGraphicsSettings(), 1);
			LoadSaveState = tSecLSFinish;
			message = m_LoadSaveSuccess ? 0x118 : 0x119;
		}

		pMessageBox->Begin(message, MemCardMessageBoxPos, 0.8f);
		break;
	}
	}

	pMenuBoxManager->Update(p_time);
}

// The save image is read through sGameData / sSaveData casts directly (PS2 CopyDataToSaveToBuffer /
// CopyLoadedDataFromBuffer assign those types; casting per use also sets SetRaceData's symbol band without a pad).
// PORT: the next two clear what no one reads from the save image: memory left over from whatever used it before,
// also as carried over from a loaded save.
static void ClearNameTail(sPlayerName& p_name)
{
	int i = 0;
	while (i < 10 && p_name.Chars[i] != 0) {
		i++;
	}

	if (i < 10) {
		memset(&p_name.Chars[i], 0, (10 - i) * sizeof(p_name.Chars[0]));
	}
}

static void ClearUnusedBricks(sBrickCreationWrapper& p_car)
{
	if (p_car.ActiveBricks <= 0 || p_car.ActiveBricks > 0x24) {
		memset((void*) &p_car, 0, sizeof(p_car));
	}
	else {
		memset((void*) &p_car.BrickData[p_car.ActiveBricks], 0, (0x24 - p_car.ActiveBricks) * sizeof(p_car.BrickData[0]));
	}
}

// FUNCTION: LEGORACERS2 0x428540
void cSecondaryManager::CopyDataToSaveToBuffer()
{
	*((sGameData*) LoadSaveDataBuffer) = *gpGameData;
	*((sSaveData*) ((sGameData*) LoadSaveDataBuffer + 1)) = gTheGameManager.pStoryManager->m_Backup;

	// PORT: before the checksums (ClearNameTail above).
	sGameData* settings = (sGameData*) LoadSaveDataBuffer;
	sSaveData* story = (sSaveData*) (settings + 1);
	int i;
	for (i = 0; i < 2; i++) {
		ClearNameTail(settings->m_PlayerName[i]);
		ClearNameTail(story->m_Names[i]);
	}
	for (i = 0; i < 25; i++) {
		ClearNameTail(settings->m_BestTimes.BestLapTimes[i].PlayerName);
		ClearNameTail(settings->m_BestTimes.BestRaceTimes[i].PlayerName);
		ClearNameTail(settings->m_BestTimes.BestBonusTimes[i].PlayerName);
	}
	for (i = 0; i < 40; i++) {
		ClearUnusedBricks(settings->m_GarageCars[i]);
	}
	for (i = 0; i < 10; i++) {
		ClearUnusedBricks(story->m_Records[i]);
	}

	((sGameData*) LoadSaveDataBuffer)->m_CheckSum = CalculateCheckSum(LoadSaveDataBuffer, 0x7fb8);
	((sSaveData*) ((sGameData*) LoadSaveDataBuffer + 1))->m_CheckSum =
		CalculateCheckSum((sGameData*) LoadSaveDataBuffer + 1, 0x1e30);
}

// FUNCTION: LEGORACERS2 0x4285a0
int cSecondaryManager::CopyLoadedDataFromBuffer()
{
	if (((sGameData*) LoadSaveDataBuffer)->m_MagicNumber != 0xf00cf00c) {
		return 0;
	}

	if (((sGameData*) LoadSaveDataBuffer)->m_CheckSum != CalculateCheckSum(LoadSaveDataBuffer, 0x7fb8)) {
		return 0;
	}

	*gpGameData = *((sGameData*) LoadSaveDataBuffer);
	if (((sSaveData*) ((sGameData*) LoadSaveDataBuffer + 1))->m_CheckSum !=
		CalculateCheckSum((sGameData*) LoadSaveDataBuffer + 1, 0x1e30)) {
		return 0;
	}

	return gTheGameManager.pStoryManager->SetLoadedStoryData((sSaveData*) ((sGameData*) LoadSaveDataBuffer + 1));
}

// FUNCTION: LEGORACERS2 0x428620
int cSecondaryManager::CalculateCheckSum(const void* p_data, int p_size)
{
	int sum = 0;
	const unsigned char* cursor = (const unsigned char*) p_data;
	for (int i = p_size - 1; i > 0; i--) {
		sum += cursor[0] * cursor[1];
		cursor++;
	}

	return sum;
}

// Picks the driver type of a computer racer from the race type (boss tracks use their boss).
static inline void SetComputerRacerType(int racer) // HELPER-FIT
{
	switch (gpRaceData->RaceType) {
	case tRaceTypeBonusGame:
		gpRaceData->RacerData[racer].RacerType = tRacerTypeBonusGame;
		break;
	case tRaceTypeAdventureRace: {
		int kind = tRacerTypeNormal;
		if (gpRaceData->TrackID == 5) {
			switch (gpRaceData->WorldID) {
			case tWorldArctic:
				kind = tRacerTypeArcticBoss;
				break;
			case tWorldDino:
				kind = tRacerTypeDinoBoss;
				break;
			case tWorldMars:
				kind = tRacerTypeMarsBoss;
				break;
			case tWorldXalax:
				kind = tRacerTypeXalaxBoss;
				break;
			}
		}
		gpRaceData->RacerData[racer].RacerType = kind;
		break;
	}
	default:
		gpRaceData->RacerData[racer].RacerType = tRacerTypeNormal;
	}
	if (Tour::Finale()) {
		gpRaceData->RacerData[racer].RacerType = tRacerTypeXalaxBoss; // PLUS: the tour ends against Rocket Racer
	}
}

// FUNCTION: LEGORACERS2 0x428650
void cSecondaryManager::SetRaceData()
{
	int humans;
	int i;
	// Cached manager pointer (used at foyer, controllers and story) keeps pControllers[i] in strength-reduction round 3.
	cGameManager* gm = &gTheGameManager;
	if (HasCommandLineSwitch("/foyer")) {
		gpRaceData->RaceType = tRaceTypeFoyer;
		gm->pFoyerManager->m_ExploreRequested = 0;
	}

	if (HasCommandLineSwitch("/explore")) {
		gpRaceData->RaceType = tRaceTypeFoyer;
		gm->pFoyerManager->m_ExploreRequested = 1;
	}

	if (gpRaceData->GameType == tGameTypeSplitScreen) {
		// PLUS: a race of netplay is of this type, with up to eight players
		gpRaceData->NumberOfRacers = NetRacers() ? NetRacers() : 2;
		humans = gpRaceData->NumberOfRacers;
	}
	else {
		switch (gpRaceData->RaceType) {
		case tRaceTypeBonusGame:
			humans = 1;
			gpRaceData->NumberOfRacers = cBonusGameManager::GetNumberOfRacers(gpRaceData->WorldID);
			break;
		case tRaceTypeFoyer:
			gpRaceData->NumberOfRacers = 1;
			humans = 1;
			break;
		case tRaceTypeAdventureRace:
			if (gpRaceData->WorldID != tWorldSandyBay && gpRaceData->TrackID != 5) {
				gpRaceData->NumberOfRacers = GetNumberOfRacersForANormalRace();
				humans = 1;
				break;
			}
			// fall through
		case tRaceTypeTimeAttack:
			gpRaceData->NumberOfRacers = 2;
			humans = 1;
			break;
		case tRaceTypeDemo:
			gpRaceData->NumberOfRacers = 8;
			humans = 0;
			break;
		default:
			if (gpRaceData->GameType != tGameTypeNetwork) {
				gpRaceData->NumberOfRacers = GetNumberOfRacersForANormalRace();
			}

			humans = 1;
			if (HasCommandLineSwitch("/racers")) {
				gpRaceData->NumberOfRacers = GetCommandLineSwitchInt("/racers");
				if (gpRaceData->NumberOfRacers < 1 || gpRaceData->NumberOfRacers > 8) { // PLUS: the tracks' start places
					gpRaceData->NumberOfRacers = 8;
				}
			}
			if (Tour::Finale()) {
				gpRaceData->NumberOfRacers = 2; // PLUS: one against one, as in the adventure
			}
		}
	}

	if (gpRaceData->GameType != tGameTypeNetwork) {
		switch (gpRaceData->RaceType) {
		case tRaceTypeTimeAttack:
			gpRaceData->NumberOfLaps = 999;
			break;
		case tRaceTypeDemo:
			gpRaceData->NumberOfLaps = 1;
			break;
		case tRaceTypeAdventureRace:
			gpRaceData->NumberOfLaps = DefaultNumberOfLapsPerTrack[gpRaceData->WorldID * 5 + gpRaceData->TrackID - 1];
			break;
		case tRaceTypeArcade:
		case tRaceTypeQuickRace:
			gpRaceData->NumberOfLaps =
				gpGameData->m_NumberOfLapsPerTrack[gpRaceData->WorldID * 5 + gpRaceData->TrackID - 1];
			break;
		case tRaceTypeLeague:
			gpRaceData->NumberOfLaps = gpRaceData->LeagueNumLaps[gpRaceData->CurrLeagueRace];
			break;
		}
	}

	if (gpRaceData->GameType != tGameTypeNetwork) {
		switch (gpRaceData->RaceType) {
		case tRaceTypeBattle:
		case tRaceTypeBonusGame:
		case tRaceTypeTimeAttack:
		case tRaceTypeFoyer:
			gpRaceData->CatchUp = 0;
			break;
		default:
			gpRaceData->CatchUp = gpGameData->m_CatchUp;
		}
		if (Tour::Active()) {
			gpRaceData->CatchUp = 0; // PLUS: it would hide what the cards do
		}
	}

	if (gpRaceData->GameType != tGameTypeNetwork) {
		for (i = 0; i < humans; i++) {
			gpRaceData->RacerData[i].ControlType = tRacerControlHuman;
			gpRaceData->RacerData[i].RacerType = tRacerTypeNormal;
			gpRaceData->RacerData[i].GhostMode = 0;
			if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
				gpRaceData->RacerData[i].GhostMode = 9;
			}
		}

		for (; i < gpRaceData->NumberOfRacers; i++) {
			if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
				gpRaceData->RacerData[i].ControlType = tRacerControlCopy;
				gpRaceData->RacerData[i].GhostMode = 0x10;
			}
			else {
				gpRaceData->RacerData[i].ControlType = tRacerControlComputer;
				gpRaceData->RacerData[i].GhostMode = 0;
			}

			SetComputerRacerType(i);
		}

		// PLUS: /playas mech, hopper or beast: the first player drives that walker in a one-player
		// arcade, quick or league race. A menu comes later.
		PlusWalker::Select(0);
		if (gpRaceData->GameType != tGameTypeSplitScreen && HasCommandLineSwitch("/playas")
			&& (gpRaceData->RaceType == tRaceTypeArcade || gpRaceData->RaceType == tRaceTypeQuickRace
				|| gpRaceData->RaceType == tRaceTypeLeague)) {
			char name[8];
			if (GetCommandLineSwitchString("/playas", name, sizeof(name))) {
				if (StrCompareNoCase(name, "mech") == 0) {
					gpRaceData->RacerData[0].RacerType = tRacerTypeMarsBoss;
				}
				else {
					PlusWalker::Select(name);
					if (PlusWalker::Selected) {
						gpRaceData->RacerData[0].RacerType = tRacerTypeMarsBoss;
					}
				}
			}
		}
	}

	int pad = 0;
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		sInitRacerData* racer = &gpRaceData->RacerData[i];
		if (NetLocalRacer() >= 0) { // PLUS: netplay gives the racers their controls itself
			racer->ForceFeedback = i == NetLocalRacer() ? gpGameData->m_RumbleOn[0] : 0;
			if (pad < 2 && racer->ControlType == tRacerControlHuman) {
				gpGameData->m_ControllerMappings[pad].MapController(gm->pControllers[i]);
				pad++;
			}
		}
		else if (racer->ControlType == tRacerControlHuman && pad < 2) {
			racer->ForceFeedback = gpGameData->m_RumbleOn[pad];
			gpGameData->m_ControllerMappings[pad].MapController(gm->pControllers[i]);
			pad++;
		}
		else {
			racer->ForceFeedback = 0;
		}
	}

	if (gpRaceData->GameType == tGameTypeSplitScreen && NetLocalRacer() < 0) { // PLUS: online each has the whole screen
		gpRaceData->ViewportSetup = gpGameData->m_ViewportSetup;
	}
	else {
		gpRaceData->ViewportSetup = tViewportSingle;
	}

	ChooseCars();
	if (gpRaceData->GameType == tGameTypeOnePlayer && PlusSpecial::Switch() >= 0
		&& (gpRaceData->RaceType == tRaceTypeArcade || gpRaceData->RaceType == tRaceTypeQuickRace
			|| gpRaceData->RaceType == tRaceTypeLeague)) {
		gpRaceData->RacerData[0].Bricks = *PlusSpecial::Set(PlusSpecial::Switch()); // PLUS
	}
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		int index = gpRaceData->RacerData[i].Bricks.ChassisIndex;
		if (gpRaceData->RacerData[i].Bricks.VersionNumber < 3) {
			index = 0;
		}

		gpRaceData->RacerData[i].pWheelData = &WheelData[index];
	}

	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		sInitRacerData* player = &gpRaceData->RacerData[i];
		if (player->ControlType == tRacerControlHuman) {
			if (gpRaceData->AdventureMode != 0) {
				cCarUpgradeAwards* sub = &gm->pStoryManager->m_Medals;
				player->WheelUpgrade = sub->GetUpgradeValue(tCarUpgradeWheels);
				player->ShieldUpgrade = sub->GetUpgradeValue(tCarUpgradeShield);
				player->EngineUpgrade = sub->GetUpgradeValue(tCarUpgradeEngine);
			}
			else if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
				player->WheelUpgrade = 0.4f;
				player->ShieldUpgrade = 0.0f;
				player->EngineUpgrade = 0.4f;
			}
			else {
				player->WheelUpgrade = 0.0f;
				player->ShieldUpgrade = 0.0f;
				player->EngineUpgrade = 0.0f;
			}

			if (Tour::Active()) {
				// PLUS: the tour's cards
				int owner = Tour::Net() ? i : 0;
				player->EngineUpgrade = Tour::EngineUpgrade(owner);
				player->WheelUpgrade = Tour::WheelUpgrade(owner);
				player->ShieldUpgrade = 0.0f; // ARMOUR is applied where damage is (Tour::CrashDamage)
			}

			if (m_pCheatDetector->m_CheatsActivated & (1 << tLegoCheatSuperSpeed)) {
				player->EngineUpgrade = 1.0f;
				player->WheelUpgrade = 1.0f;
			}
		}
		else {
			switch (player->RacerType) {
			case tRacerTypeDinoBoss:
				player->WheelUpgrade = 1.0f;
				player->ShieldUpgrade = 0.0f;
				player->EngineUpgrade = 0.1f;
				break;
			case tRacerTypeXalaxBoss:
				player->WheelUpgrade = 1.0f;
				player->ShieldUpgrade = 0.5f;
				player->EngineUpgrade = 0.6f;
				break;
			default:
				player->WheelUpgrade = 0.0f;
				player->ShieldUpgrade = 0.0f;
				player->EngineUpgrade = 0.0f;
			}
		}
	}

	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->RacerData[i].RacerType == tRacerTypeMarsBoss && gpRaceData->RacerData[i].ControlType != tRacerControlHuman) {
			gpRaceData->RacerData[i].StartGridPos = 6;
		}
		else {
			gpRaceData->RacerData[i].StartGridPos = NetRacers() ? NetGridPlace(i) : i + 1; // PLUS
		}
	}
}

// FUNCTION: LEGORACERS2 0x428bf0
int cSecondaryManager::GetNumberOfRacersForANormalRace()
{
	int result = 8;
	if (gpGameData->m_DetailLevel <= 2) {
		result = 4;
	}
	else if (gpGameData->m_DetailLevel <= 4) {
		result = 6;
	}

	if (HasCommandLineSwitch("/cars")) {
		int count = GetCommandLineSwitchInt("/cars");
		if (count == 4 || count == 6 || count == 8) {
			return count;
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x428c50
void cSecondaryManager::ChooseCars()
{
	sCharacterInfo colors[8];
	int models[8];
	int i;
	int forced = ChooseAIPlayers(colors, models);
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		sInitRacerData* player = &gpRaceData->RacerData[i];
		int type = player->ControlType;
		if (type == tRacerControlHuman) {
			if (forced) {
				player->Bricks = *pCarCreationData[models[i]];
				player->Character = colors[i];
			}
			else {
				if (gpRaceData->AdventureMode) {
					cStoryManager* save = gTheGameManager.pStoryManager;
					player->Character = *save->GetCharacter(i != 0, player->bMale);
					if (gpRaceData->RaceType == tRaceTypeBonusGame && gpRaceData->WorldID == tWorldSandyBay) {
						player->Bricks = *pCarCreationData[0x2d];
					}
					else {
						player->Bricks = *gTheGameManager.pStoryManager->DrivenCar(i != 0, gpRaceData->WorldID); // PLUS: was GetCarCreationData
					}
				}
			}
		}
		else if (type == tRacerControlComputer) {
			player->Bricks = *pCarCreationData[models[i]];
			player->Character = colors[i];
		}
		else if (type == tRacerControlCopy) {
			int src = player->GhostMode & 3;
			player->Bricks = gpRaceData->RacerData[src].Bricks;
			player->Character = gpRaceData->RacerData[src].Character;
		}
	}
}

// FUNCTION: LEGORACERS2 0x428e40
int cSecondaryManager::ChooseAIPlayers(sCharacterInfo* p_characters, int* p_models)
{
	// 0x53eed4 (PS2 GenericRacerNPCs$, Secondaries.cpp); paired by tools/staticpairs.py
	static int GenericRacerNPCs[8] = { 0, 5, 2, 1, 3, 7, 6, 4 };
	// 0x53eef4 (PS2 XalaxRacerNPCs$)
	static int XalaxRacerNPCs[8] = { 53, 54, 55, 56, 57, 58, 59, 60 };

	cGfG554494* characters = (cGfG554494*) gTheGameManager.pBodypartManager;
	int base = FirstCarsPerWorld[gpRaceData->WorldID];
	int count = NumCarsPerWorld[gpRaceData->WorldID];
	int i;
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->RacerData[i].ControlType == tRacerControlComputer) {
			sCharacterInfo* pc = &p_characters[i];
			int* pm = &p_models[i];
			int index;
			switch (gpRaceData->WorldID) {
			case tWorldDino:
				if (gpRaceData->RaceType == tRaceTypeAdventureRace && gpRaceData->TrackID == 5) {
					index = 0x1f;
				}
				else {
					index = GenericRacerNPCs[i];
				}
				break;
			case tWorldXalax:
				if ((gpRaceData->RaceType == tRaceTypeAdventureRace && gpRaceData->TrackID == 5) || Tour::Finale()) { // PLUS
					index = 0x35;
				}
				else {
					index = XalaxRacerNPCs[i];
				}
				break;
			default:
				if (gpRaceData->RaceType == tRaceTypeAdventureRace) {
					switch (gpRaceData->TrackID) {
					default:
						index = 8;
						break;
					case 4:
						index = 0xb;
						break;
					case 3:
						index = 10;
						break;
					case 2:
						index = 9;
						break;
					}
				}
				else {
					index = GenericRacerNPCs[i];
				}
				break;
			case tWorldArctic:
			case tWorldMars:
				index = GenericRacerNPCs[i];
				break;
			}

			characters->GetCharacterInfo((char*) g_textBoxSpeakers[index].m_pName, *pc);
			int model = g_textBoxSpeakers[index].m_Model;
			*pm = model;
			if (model == -2) {
				*pm = i % count + base;
			}
		}
	}

	if (!PlusSettings::Original()) {
		return 0; // PLUS: in every world, and the car stays the player's (Plus Cheats.h)
	}
	if (gpRaceData->WorldID != tWorldMars || !(m_pCheatDetector->m_CheatsActivated & (1 << tLegoCheatBeMartian))) {
		return 0;
	}

	sCharacterInfo color;
	characters->GetCharacterInfo((char*) g_textBoxSpeakers[5].m_pName, color);
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->RacerData[i].ControlType == tRacerControlHuman) {
			p_characters[i] = color;
			p_models[i] = 0x1a;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x429060
int cSecondaryManager::GetButtonPressed(int p_mask)
{
	pControls->ReadSecondaryControllerData(-1);
	for (int i = 0; i <= 2; i++) {
		if (pControls->IsControllerActive(i)) {
			if (pControls->GetEdgeControlData(i)->EdgeButtons & p_mask) {
				return 1;
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4290b0
int cSecondaryManager::GetCamera3D(cCamera*& p_out)
{
	int i;
	for (i = 0; i < 3; i++) {
		if (Camera3DKey[i] == -1) {
			break;
		}
	}

	if (i >= 3) {
		return -1;
	}

	int value = cRandom::GetRandomWrapper()->m_Int1.Next();
	Camera3DKey[i] = value;
	if (value == -1) {
		Camera3DKey[i] = 0;
	}

	p_out = pCamera3D[i];
	return Camera3DKey[i];
}

// FUNCTION: LEGORACERS2 0x429130
void cSecondaryManager::ReturnCamera3D(cCamera*& p_out, int p_id)
{
	int i;
	for (i = 0; i < 3; i++) {
		if (Camera3DKey[i] == p_id) {
			break;
		}
	}

	if (i < 3) {
		Camera3DKey[i] = -1;
		p_out = 0;
		pCamera3D[i]->CameraIsActive = 0;
	}
}

// FUNCTION: LEGORACERS2 0x429180
int cSecondaryManager::GetMiniFig(cLegoMiniFig*& p_out)
{
	if (MiniFigKey != -1) {
		return -1;
	}

	MiniFigKey = cRandom::GetRandomWrapper()->m_Int1.Next();
	if (MiniFigKey == -1) {
		MiniFigKey = 0;
	}

	p_out = pMiniFig;
	return MiniFigKey;
}

// FUNCTION: LEGORACERS2 0x4291e0
void cSecondaryManager::ReturnMiniFig(cLegoMiniFig*& p_out, int p_unused)
{
	MiniFigKey = -1;
	p_out = 0;
	pMiniFig->ChangeMiniFigMode(5);
	pMiniFig->m_pBody->HeadOverride(0);
	PlusCheats::HideFigure(); // PLUS
}

// FUNCTION: LEGORACERS2 0x429220
int cSecondaryManager::GetAmbientLight(cAmbientLight*& p_out)
{
	if (AmbLightKey != -1) {
		return -1;
	}

	AmbLightKey = cRandom::GetRandomWrapper()->m_Int1.Next();
	if (AmbLightKey == -1) {
		AmbLightKey = 0;
	}

	p_out = pAmbLight;
	return AmbLightKey;
}

// FUNCTION: LEGORACERS2 0x429280
void cSecondaryManager::ReturnAmbientLight(cAmbientLight*& p_out, int p_unused)
{
	AmbLightKey = -1;
	p_out = 0;
}

// FUNCTION: LEGORACERS2 0x4292a0
int cSecondaryManager::GetDirectionalLight(cDirectionalLight*& p_out)
{
	int i;
	for (i = 0; i < 3; i++) {
		if (DirLightKey[i] == -1) {
			break;
		}
	}

	if (i >= 3) {
		return -1;
	}

	int value = cRandom::GetRandomWrapper()->m_Int1.Next();
	DirLightKey[i] = value;
	if (value == -1) {
		DirLightKey[i] = 0;
	}

	p_out = pDirLight[i];
	return DirLightKey[i];
}

// FUNCTION: LEGORACERS2 0x429320
void cSecondaryManager::ReturnDirectionalLight(cDirectionalLight*& p_out, int p_id)
{
	int i;
	for (i = 0; i < 3; i++) {
		if (DirLightKey[i] == p_id) {
			break;
		}
	}

	if (i < 3) {
		DirLightKey[i] = -1;
		p_out = 0;
		pDirLight[i]->SwitchLight(0);
	}
}

// FUNCTION: LEGORACERS2 0x429370
void cSecondaryManager::SaveGame()
{
	SecState = tSSSave;
	LoadSaveState = tSecLSBegin;
	if (gpRaceData->AdventureMode) {
		gTheGameManager.pStoryManager->SaveStoryData();
	}

	for (int i = 0; i < 0x277c; i++) {
		LoadSaveDataBuffer[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4293b0
void cSecondaryManager::LoadGame()
{
	SecState = tSSLoad;
	LoadSaveState = tSecLSBegin;
	for (int i = 0; i < 0x277c; i++) {
		LoadSaveDataBuffer[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4293d0
void cSecondaryManager::CheckMemCardSpace()
{
	SecState = tSSCheckSpace;
	LoadSaveState = tSecLSBegin;
	m_MemCard1NotPresent = 0;
}

// FUNCTION: LEGORACERS2 0x4293f0
void cSecondaryManager::SetMemoryCardSlot(int p_slot)
{
	m_MemoryCardSlot = p_slot;
}

// FUNCTION: LEGORACERS2 0x429400
int cSecondaryManager::ReadSaveGameFile()
{
	int result = 0;
	if (SaveSlots::Active()) { // PLUS
		result = SaveSlots::Load();
		if (result) {
			SetUpStuffAfterLoadingGameData();
		}
		return result;
	}

	cFileCat::GetFileCat()->SetFlags(1, 1);

	char path[1024];
	GfSave()->GetUserDataPath(path, 0, sizeof(path));
	strcat(path, "\\");
	strcat(path, g_savedGamesDir);
	strcat(path, "\\");
	strcat(path, g_saveFileName);
	if (cFile::FileExists(path)) {
		cFile file(path, tFileRead, 0);
		int size = file.Size();
		if (size == 0x9df0) {
			result = file.Read(&LoadSaveDataBuffer, size, 1);
			file.CloseFile();
			if (result) {
				result = CopyLoadedDataFromBuffer();
			}
		}
	}

	cFileCat::GetFileCat()->SetFlags(1, 0);
	if (result) {
		SetUpStuffAfterLoadingGameData();
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x429580
void cSecondaryManager::SetUpStuffAfterLoadingGameData()
{
	for (int i = 0; i < 2; i++) {
		gpGameData->SetPlayerName(gpGameData->m_PlayerName[i], i);
	}

	PlusSettings::ApplyToGame(); // PLUS
	SetSoundSettings();
	SetSoundQuality();
	gpRenderer->SetOptions(gpGameData->m_DetailLevel, gpGameData->m_ImageQuality, gpGameData->m_GraphicsCompression);

	int value;
	if (GfSave()->LanguageSetting(0, &value)) {
		gpGameData->m_Language = (eLanguageType) value;
	}

	SetNewLanguage(gpGameData->m_Language);
}

int ResizeBackBuffer(int p_width, int p_height); // PLUS: D3D Renderer Setup.cpp
int SwitchFullscreen(int p_full, int p_width, int p_height);

// PLUS: in a window the back buffer is as large as the window's picture, also after the window is resized (the original's
// resolution menu does nothing in a window). Called between frames.
void FollowWindowSize()
{
	static int s_width;
	static int s_height;
	if (!gpRenderer || !gpDisplayChars || gpDisplayChars->m_Fullscreen != 0 || !Platform::WindowVisible()) {
		return;
	}
	int width;
	int height;
	Platform::GetWindowSize(&width, &height);
	if (!s_width) { // the size the display was made with
		s_width = width;
		s_height = height;
	}
	if ((width == s_width && height == s_height) || width < 64 || height < 64) {
		return;
	}
	s_width = width;
	s_height = height;
	gpRenderer->SetLoadingTexture(-1);
	if (!ResizeBackBuffer(width, height)) {
		cSecondaryManager::RequestExitGame();
		return;
	}
	if (gTheGameManager.pSecondaryManager && gTheGameManager.pSecondaryManager->pCamera) {
		gTheGameManager.pSecondaryManager->ResetCameraViewport();
	}
	if (gTheGameManager.pCameras[0]) {
		gTheGameManager.ResetCameraViewports();
	}
	ScreenShape::Refit(); // the windows onto models
	ScreenShape::Resizes()++;
}

// FUNCTION: LEGORACERS2 0x429620
int cSecondaryManager::SetScreenResolution(const sScreenResStore& p_mode, int p_full)
{
	// PORT: the original returned 0 here in a window (Fullscreen == 0).
	int unit = -1;
	if (m_FrontEndStarted) {
		unit = gTheGameManager.pOverlayTextureManager->GetTextureRect(0xb2)->Page;
	}

	cRenderer* display = gpRenderer;
	display->SetLoadingTexture(unit);

	// One mode variable: the current mode, later the new one handed to the app (the original keeps
	// it in memory from the start, address taken below); `old` is the copy the retry uses, copied
	// member by member from `mode` (a struct copy `old = mode` re-reads the GetGraphicsSettings result).
	sAppGraphicsSettings mode = cApplication::GetApp()->GetGraphicsSettings();
	sScreenResStore old;
	old.m_Width = mode.m_Width;
	old.m_Height = mode.m_Height;
	old.m_Bpp = mode.m_Bpp;
	if (gpDisplayChars->m_Fullscreen == 0) { // PORT: a window's size need not be the saved one (/width, /height)
		old.m_Width = gpDisplayChars->m_Width;
		old.m_Height = gpDisplayChars->m_Height;
	}
	display = gpRenderer;
	int wasFull = gpDisplayChars->m_Fullscreen;
	int ok = p_full != -1 && p_full != wasFull ? SwitchFullscreen(p_full, p_mode.m_Width, p_mode.m_Height) // PLUS
		: display->SetScreenResolution(p_mode.m_Width, p_mode.m_Height, p_mode.m_Bpp, 0);
	if (ok == 0 && gpDisplayChars->m_Fullscreen != wasFull) {
		SwitchFullscreen(wasFull, old.m_Width, old.m_Height); // PLUS: and the size below
	}
	// The exit path shares the final `return ok` (L15 tail duplication copies it back): an early `return`
	// there lets c2 fold ok to 0 (`xor eax,eax`) and merge it with the first exit, which kills the late pushes.
	if (ok == 0 && gpRenderer->SetScreenResolution(old.m_Width, old.m_Height, old.m_Bpp, 0) == 0) {
		cSecondaryManager::RequestExitGame();
	} else {
		ResetCameraViewport();
		if (!HasCommandLineSwitch("/stretch")) { // PLUS: the new size may have another shape
			if (gTheGameManager.pCameras[0]) {
				gTheGameManager.ResetCameraViewports();
			}
			ScreenShape::Refit();
			ScreenShape::Resizes()++;
		}
		if (ok) {
			mode.m_Width = p_mode.m_Width;
			mode.m_Height = p_mode.m_Height;
			mode.m_Bpp = p_mode.m_Bpp;
			cApplication::GetApp()->SetGraphicsSettings(mode, 0);
		}
	}

	return ok;
}

// FUNCTION: LEGORACERS2 0x429730
void cSecondaryManager::StartCharacterBuilder(int p_player)
{
	m_pCharacterBuilder->Begin(p_player);
	SecState = tSSCharacterBuilder;
}

// FUNCTION: LEGORACERS2 0x429750
void cSecondaryManager::StartCarBuilder(int p_player, int p_b, int p_choose)
{
	int flag = 1;
	if (gpRaceData->AdventureMode && p_b && !gTheGameManager.pStoryManager->ChangingCar()) { // PLUS: ChangingCar
		flag = 0;
	}

	pCarBuilder->Begin(p_player, p_b, flag, p_choose);
	SecState = tSSCarBuilder;
}

// FUNCTION: LEGORACERS2 0x429790
void cSecondaryManager::SetVideoToPlay(const char* p_name)
{
	char* base = "";
	GfSave()->GetLR2DirectoryPath(&base, 0);
	sprintf(m_VideoName.Name, "%s%s", base, p_name);
}

// File-local helpers for StartFrontEnd (the original builds every description in place on the stack).

// Four floats set in the body of an inline constructor (the original's temporaries: one stack slot
// per argument, like sQuatC / Vector).

// The directional lights' description is Lighting.h sInitDirectionalLight (the original copies g_patchDesc into a
// header local first and that into the description; 0x70 bytes on the stack).

// FUNCTION: LEGORACERS2 0x4297d0
void cSecondaryManager::StartFrontEnd(int p_world)
{
	int i;

	m_FrontEndStarted = 1;
	m_MinimalFrontEndWorldID = p_world;
	gpRenderer->SetVideoRAMScheme(gpGameData->m_vRAMSchemeSecondaries);
	gpRenderer->SetLoadingState(0);
	gOverlayManager.SetNumLayersOnTop(2);
	cLoadingScreensManager* progress = gTheGameManager.pLoadingScreensManager;
	progress->Begin(1);
	if (gpRenderer->SetLoadingState(2) == 0) {
		cSecondaryManager::RequestExitGame();
	}

	progress->Update(1);
	gpRenderer->SetLoadingState(1);
	pCamera->SetCameraActive();
	cSoundInterface::GetSoundSystem(1)->ListenerAdd(&pCamera->Name, pCamera);
	cSoundInterface::GetSoundSystem(1)->MasterSetReverb(0.0f, 0.0f);
	if (gTheGameManager.pReverbAreaManager) {
		gTheGameManager.pReverbAreaManager->Reset();
	}

	cMobilePhysics::ChangeGravity(0.0f);
	GfSave()->LoadEverPresentThings(1);
	progress->SetLoadingProgress(0.05f);
	progress->Update(0);
	gTheGameManager.pOverlayTextureManager->LoadMouseCursorTextures();
	progress->SetLoadingProgress(0.1f);
	progress->Update(0);
	((cGfG554494*) gTheGameManager.pBodypartManager)->CacheAllTheThingsThatNeedCaching();
	progress->SetLoadingProgress(0.2f);
	progress->Update(0);
	gTheGameManager.pNPCTextManager->LoadNPCs(-1);
	progress->SetLoadingProgress(0.3f);
	progress->Update(0);

	// The three cameras.
	sInitCObject camHead(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
	sInitCamera desc(camHead, cRect(0, 0, 0, 0), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f), Vector(0.0f, 0.0f, 0.0f), 0, 0, 0, 0, 1, 0.01f);
	for (i = 0; i < 3; i++) {
		pCamera3D[i] = new cCamera(&desc);
		pCamera3D[i]->InitialiseObject();
		cObjectControl& flags = pCamera3D[i]->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetNoAutoDelete(1);
		pCamera3D[i]->ViewOverlaysType = -1;
		pCamera3D[i]->CameraIsActive = 0;
		pCamera3D[i]->VariableAspect = 0;
		pCamera3D[i]->ZBackClip = 128.0f;
	}

	progress->SetLoadingProgress(0.32f);
	progress->Update(0);

	// The character.
	sInitLegoMiniFig figure(0, 5, 0, 0, 0, NoName);
	pMiniFig = new cLegoMiniFig(figure);
	pMiniFig->InitialiseObject();
	PlusCheats::MakeFigure(); // PLUS
	progress->SetLoadingProgress(0.33f);
	progress->Update(0);

	// The ambient light.
	sInitAmbientLight ambient(String24("NoName"), String24(""), cRGBA(0x96, 0x96, 0x96, 0xff));
	pAmbLight = new cAmbientLight(&ambient);
	pAmbLight->InitialiseObject();

	// The three directional lights. REAL BUG fixed (L1b): the colours were given in the order of the
	// two-argument constructor (sLightInit), which swapped cLight's 0x10 and 0x20 colours against the
	// original; the original builds an sInitDirectionalLight and uses the one-argument constructor.
	sInitCObject head = g_patchDesc;
	sInitDirectionalLight lightDesc(head, sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
		sColour(0.5f, 0.5f, 0.5f, 1.0f), Vector(0.0f, -1.0f, 0.0f));
	for (i = 0; i < 3; i++) {
		pDirLight[i] = new cDirectionalLight(&lightDesc);
		pDirLight[i]->InitialiseObject();
		pDirLight[i]->SwitchLight(0);
	}

	progress->SetLoadingProgress(0.34f);
	progress->Update(0);

	// The car builder's brick list.
	sFileName empty("");
	sFileName* nameD = &empty;
	sFileName* nameC;
	if (p_world < 0) {
		nameC = &UniqueBrickNamesFile;
	}
	else {
		nameC = &UniqueBrickNamesGeneric;
		nameD = &(&UniqueBrickNamesWorldSpecific.m_Sandy)[p_world];
	}

	sBrickCreationWrapper* list[40];
	int total = 0;
	for (i = 0; i < 5; i++) {
		if (i == p_world || p_world == -1) {
			for (int slot = 0; slot < 8; slot++) {
				list[total++] = &gpGameData->m_GarageCars[i * 8 + slot];
			}
		}
	}

	sInitLegoUniqueBlocks bricks(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")));
	AsFileName(bricks.m_ListName) = UniqueBrickNamesFile;
	AsFileName(bricks.m_GenericList) = *nameC;
	AsFileName(bricks.m_WorldList) = *nameD;
	bricks.m_ppCars = pCarCreationData;
	bricks.m_numCars = 0x2e;
	bricks.m_ppGarageCars = list;
	bricks.m_numGarageCars = total;
	bricks.m_TurnBricks = 1;
	bricks.m_UseCollision = 1;
	bricks.m_ProgressStart = 0.34f;
	bricks.m_ProgressEnd = 0.7f;
	pUniqueBlocksManager = new cLegoUniqueBlocks(&bricks);
	pUniqueBlocksManager->InitialiseObject();

	pCarBuilder->Initialise(gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle], p_world);
	progress->SetLoadingProgress(0.8f);
	progress->Update(0);
	if (p_world == -1) {
		m_pCharacterBuilder->Initialise(gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle]);
		progress->SetLoadingProgress(0.9f);
		progress->Update(0);
		gTheGameManager.pOverlayTextureManager->LoadPlayerFaceTextures(0);
		progress->SetLoadingProgress(0.95f);
		progress->Update(0);
		pBackGroundManager->Begin();
		pCircularThing->Begin();
		LoadLanguageStrings();
	}

	cSoundInterface::GetSoundSystem(1)->UpLoadAllSounds();
	progress->SetLoadingProgress(1.0f);
	progress->Update(0);
	gTheGameManager.pLoadingScreensManager->End();
	if (gpRenderer->SetLoadingState(2) == 0) {
		cSecondaryManager::RequestExitGame();
	}

	ResetCameraViewport();
	gpGameData->m_vRAMSchemeSecondaries = gpRenderer->GetVideoRAMScheme();
	pMouseControl->Begin();
	cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
	GfSave()->PlayMusic(tMusicMenu, 1);
	GetLoopTimeController()->ResetTimer(0);
}

// FUNCTION: LEGORACERS2 0x42a380
void cSecondaryManager::FinishFrontEnd(int p_a)
{
	if (DoCDCheck(1)) {
		int i;

		m_FrontEndStarted = 0;
		if (p_a) {
			SetRaceData();
		}

		gOverlayManager.SetNumLayersOnTop(0);
		GfSave()->StopMusic();
		pMouseControl->End();
		if (m_MinimalFrontEndWorldID == -1) {
			DestroyLanguageStrings();
			pCircularThing->End();
			pBackGroundManager->End();
			gTheGameManager.pOverlayTextureManager->RemovePlayerFaceTextures(0);
			m_pCharacterBuilder->Destroy();
		}

		pCarBuilder->Destroy();

		if (pUniqueBlocksManager) {
			pUniqueBlocksManager->ShutDownObject();
			delete pUniqueBlocksManager;
			pUniqueBlocksManager = 0;
		}

		for (i = 2; i >= 0; i--) {
			if (pDirLight[i]) {
				pDirLight[i]->ShutDownObject();
				delete pDirLight[i];
				pDirLight[i] = 0;
			}
		}

		if (pAmbLight) {
			pAmbLight->ShutDownObject();
			delete pAmbLight;
			pAmbLight = 0;
		}

		PlusCheats::DropFigure(); // PLUS
		if (pMiniFig) {
			pMiniFig->ShutDownObject();
			delete pMiniFig;
			pMiniFig = 0;
		}

		for (i = 2; i >= 0; i--) {
			if (pCamera3D[i]) {
				pCamera3D[i]->ShutDownObject();
				delete pCamera3D[i];
				pCamera3D[i] = 0;
			}
		}

		gTheGameManager.pNPCTextManager->DestroyNPCs(-1);
		((cGfG554494*) gTheGameManager.pBodypartManager)->TrashAllTheThingsThatNeedTrashing();
		gTheGameManager.pOverlayTextureManager->RemoveMouseCursorTextures();
		GfSave()->DestroyEverPresentThings(1);
		cSoundInterface::GetSoundSystem(1)->ListenerRemove(pCamera);
		pCamera->CameraIsActive = 0;
		gTheGameManager.pDemoManager->Sleep();
		cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(-1);
		cSoundInterface::GetSoundSystem(1)->FlushCache(0);
	}
}

// FUNCTION: LEGORACERS2 0x42a550
void cSecondaryManager::LoadLanguageStrings()
{
	if (m_pLanguageStringsBuffer == 0) {
		sFileName path;
		m_pLanguageStringsBuffer = cMemorySystem::GetMemorySys()->GetMemory(g_languageStringsTotal, "Language strings store");
		unsigned int mask = 8;
		if (cApplication::GetApp()->IsNTSCBuild() == 0) {
			mask = 0xfffffff7;
		}

		char* data = (char*) m_pLanguageStringsBuffer;
		for (int i = 0; i < 9; i++) {
			if (!(mask & (1 << i))) {
				m_pLanguageStrings[i] = 0;
			}
			else {
				sprintf(path.Name, "%s.%s", LocalisationFileRootName.Name, LocalisationFileExtensions[i]);
				cFile file(path.Name, tFileRead, 0);
				int size = file.Size();
				file.Read(data, size, 1);
				file.CloseFile();
				m_pLanguageStrings[i] = data;
				data += g_languageStringsSize;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x42a660
void cSecondaryManager::DestroyLanguageStrings()
{
	if (m_pLanguageStringsBuffer) {
		for (int i = 8; i >= 0; i--) {
			m_pLanguageStrings[i] = 0;
		}

		if (m_pLanguageStringsBuffer) {
			cMemorySystem* mm = cMemorySystem::GetMemorySys();
			mm->FreeMemory(m_pLanguageStringsBuffer);
			m_pLanguageStringsBuffer = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x42a6b0
void cSecondaryManager::SetNewLanguage(int p_index)
{
	void* data = 0;
	if (m_FrontEndStarted == 0 || (data = m_pLanguageStrings[p_index]) != 0) {
		gOverlayManager.pLocalisationManager->LoadLocalisationFile(p_index, data, 0x10);
		GfSave()->SetDefaultPlayerNames();
	}
}

// FUNCTION: LEGORACERS2 0x42a6f0
void cSecondaryManager::LoadStuffNeededForCDCheck()
{
	cRenderer* display = gpRenderer;
	display->SetLoadingState(0);
	gTheGameManager.pFontManager->LoadFonts(tLegoFontModeBootCDCheck);
	gTheGameManager.pSpecialCharManager->LoadTextures();
	pCamera->SetCameraActive();
	display = gpRenderer;
	if (display->SetLoadingState(2) == 0) {
		cSecondaryManager::RequestExitGame();
	}
}

// FUNCTION: LEGORACERS2 0x42a740
void cSecondaryManager::DestroyStuffNeededForCDCheck()
{
	pCamera->CameraIsActive = 0;
	gTheGameManager.pSpecialCharManager->UnloadTextures();
	gTheGameManager.pFontManager->DestroyFonts(tLegoFontModeBootCDCheck);
}

// FUNCTION: LEGORACERS2 0x42a770
void cSecondaryManager::StartTheRace(int p_a)
{
	if (m_FrontEndStarted) {
		FinishFrontEnd(1);
	}
	else {
		SetRaceData();
	}

	gTheGameManager.GameState = tGSLoadWorld;
	gTheGameManager.Waiting = 0;
	SecState = tSSSleep;
	if (p_a) {
		pBackGroundManager->SetMode(tBackGroundModeOff);
		pMenuBoxManager->SwitchOnOff(0);
		pCircularThing->SwitchOnOff(0);
	}
}

// FUNCTION: LEGORACERS2 0x42a7e0
cLegoRacer* cSecondaryManager::InformRaceHasFinished()
{
	sRaceData* race = gpRaceData;
	cLegoRacer* result = 0;
	int i;
	for (i = 0; i < race->NumberOfRacers; i++) {
		cLegoRacer* car = race->m_pRacer[i];
		if (car->m_pRaceProgress->GetRacePosition() == 1) {
			result = car;
			break;
		}
	}

	switch (race->RaceType) {
	case tRaceTypeLeague:
		if (race->GameType != tGameTypeNetwork && result == race->m_pRacer[0]) {
			race->NumLeagueWins = race->NumLeagueWins + 1;
		}

		gpRaceData->CurrLeagueRace++;
		if (Tour::Active()) {
			Tour::RaceFinished(result == race->m_pRacer[LocalRacer()]); // PLUS
		}
		break;
	case tRaceTypeAdventureRace:
		gTheGameManager.pStoryManager->InformRaceResult(result);
		AutoSave::Request(); // PLUS
		return result;
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x42a860
void cSecondaryManager::RequestExitGame()
{
	g_appState.m_DestroyRequested = 1;
}

// FUNCTION: LEGORACERS2 0x42a870
void cSecondaryManager::FindAndStoreAvailableScreenReses()
{
	m_NumAvailableScreenReses = 0;
	int count = gpRenderer->GetNumScreenResolutions();
	for (int index = 0; index < count; index++) {
		sScreenResStore mode;
		int refresh;

		gpRenderer->GetScreenResolution(index, &mode.m_Width, &mode.m_Height, &mode.m_Bpp, &refresh);
		if (mode.m_Bpp != 0x10 && mode.m_Bpp != 0x20) {
			continue;
		}

		// PLUS: every size that holds the menus, wide ones too; full screen gets its depth from the device, so only 32 bits
		int plus = !HasCommandLineSwitch("/stretch");
		if (plus) {
			int desktopWidth;
			int desktopHeight;
			Platform::GetDesktopSize(&desktopWidth, &desktopHeight);
			if (mode.m_Bpp != 0x20 || mode.m_Width < 640 || mode.m_Height < 480 ||
				(gpDisplayChars->m_Fullscreen == 0 && desktopWidth && (mode.m_Width > desktopWidth || mode.m_Height > desktopHeight))) {
				continue;
			}
		}

		int slow = 0;
		int level = gpRenderer->GetTextureMemory();
		if (level != 0 && level <= 0x18) {
			slow = 1;
		}

		if (plus || (mode.m_Width <= 0x280 && mode.m_Height <= 0x1e0) || (mode.m_Width == 800 && mode.m_Height == 600) ||
			(mode.m_Width == 0x400 && mode.m_Height == 0x300) ||
			(!slow && ((mode.m_Width == 0x500 && mode.m_Height == 0x400) || (mode.m_Width == 0x640 && mode.m_Height == 0x4b0)))) {
			int after = 1;
			if (m_NumAvailableScreenReses >= 0x32 && m_AvailableScreenResTable[0].m_Width < 0x280) {
				after = 0;
			}

			int found = 0;
			int j;
			for (j = 0; j < m_NumAvailableScreenReses; j++) {
				sScreenResStore* entry = &m_AvailableScreenResTable[j];
				if (mode.m_Width == entry->m_Width && mode.m_Height == entry->m_Height && mode.m_Bpp == entry->m_Bpp) {
					found = 1;
					break;
				}

				if (mode.m_Width < entry->m_Width ||
					(mode.m_Width == entry->m_Width &&
					 (mode.m_Height < entry->m_Height || (mode.m_Height == entry->m_Height && mode.m_Bpp < entry->m_Bpp)))) {
					break;
				}
			}

			if (found) {
				continue;
			}

			if (!after) {
				j--;
			}

			if (j >= 0 && j < 0x32) {
				sScreenResStore* dst;
				sScreenResStore* src;
				int step;
				int moves;
				if (after) {
					int n = m_NumAvailableScreenReses;
					if (n >= 0x32) {
						n = 0x31;
					}

					moves = n - j;
					dst = &m_AvailableScreenResTable[n];
					src = dst - 1;
					step = -1;
				}
				else {
					dst = &m_AvailableScreenResTable[0];
					src = dst + 1;
					moves = j;
					step = 1;
				}

				for (; moves > 0; moves--) {
					*dst = *src;
					dst += step;
					src += step;
				}

				m_AvailableScreenResTable[j] = mode;
				if (++m_NumAvailableScreenReses > 0x32) {
					m_NumAvailableScreenReses = 0x32;
				}
			}
		}

	}
}

// FUNCTION: LEGORACERS2 0x42aac0
void cSecondaryManager::ResetCameraViewport()
{
	pCamera->SetDimensions(cRect(0, 0, gpDisplayChars->m_Width, gpDisplayChars->m_Height));
}

// FUNCTION: LEGORACERS2 0x42ab00
void cSecondaryManager::FindKeyboardLayoutType()
{
	CHAR name[12];

	m_KeyboardLayoutLanguage = tLanguageEnglish;
	if (GetKeyboardLayoutNameA(name)) {
		unsigned int value = 0;
		char* cursor = name;
		int i = 0;
		do {
			char ch = *cursor;
			int digit;
			if (ch >= '0' && ch <= '9') {
				digit = ch - '0';
			}
			else if (ch >= 'a' && ch <= 'f') {
				digit = ch - 'a' + 10;
			}
			else if (ch >= 'A' && ch <= 'F') {
				digit = ch - 'A' + 10;
			}
			else {
				return;
			}

			value = value * 16 + digit;
			i++;
			cursor++;
		} while (i < 8);

		switch (value & 0x3ff) {
		case 9:
			m_KeyboardLayoutLanguage = ((value & 0xfc00) != 0x400) ? tLanguageEnglish : tLanguageAmerican;
			return;
		case 6:
			m_KeyboardLayoutLanguage = tLanguageDanish;
			return;
		case 0x13:
			m_KeyboardLayoutLanguage = tLanguageDutch;
			return;
		case 0xc:
			m_KeyboardLayoutLanguage = tLanguageFrench;
			return;
		case 7:
		case 8:
			m_KeyboardLayoutLanguage = tLanguageGerman;
			return;
		case 0x10:
			m_KeyboardLayoutLanguage = tLanguageItalian;
			return;
		case 3:
		case 10:
		case 0x2d:
			m_KeyboardLayoutLanguage = tLanguageSpanish;
			return;
		case 0x1d:
			m_KeyboardLayoutLanguage = tLanguageSwedish;
			return;
		default:
			m_KeyboardLayoutLanguage = tLanguageEnglish;
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x42ac90
int cSecondaryManager::DoCDCheck(int p_a)
{
#ifndef _WIN32 // PORT: no disc drive to look at in a page or on Linux: the player hands the game its files (WEB.md, LINUX.md)
	return 1;
#endif
	if (Setup::Chosen()) { // PLUS: a folder the setup found or made: there is no installer's note of a drive for it
		return 1;
	}
	if (cFile::UserFunc_GetFileSysMode() != tFileSysModeCD) {
		return 1;
	}

	if (m_CDCheckActive != 0) {
		if (SecState == tSSSleep) {
			pControls->ReadSecondaryControllerData(-1);
		}

		if (pControls->AnyControllerActivity() == 0) {
			return 0;
		}
	}

	int result = gTheGameManager.CheckCD();
	if (p_a) {
		if (result) {
			for (int i = 0; i < 2; i++) {
				if (m_pCDCheckStrings[i]) {
					m_pCDCheckStrings[i]->Free();
					m_pCDCheckStrings[i] = 0;
				}
			}

			m_CDCheckActive = 0;
		}
		else {
			if (m_pCDCheckStrings[0] == 0) {
				sTextStringProps desc;
				desc.m_font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle];
				desc.Layer = 0xf;
				m_pCDCheckStrings[0] = gOverlayManager.GetTextString(desc, -1);
				m_pCDCheckStrings[1] = gOverlayManager.GetTextString(desc, -1);

				float scale = 0.5f;
				m_pCDCheckStrings[0]->SetScale(scale);
				m_pCDCheckStrings[0]->SetText(0x39f, 9, 0);
				float width0 = m_pCDCheckStrings[0]->StringWidth;
				if (width0 > 0.8f) {
					scale = (0.8f / width0) * 0.5f;
				}

				m_pCDCheckStrings[0]->SetScale(scale);
				m_pCDCheckStrings[0]->SetPosition(sPoint(0.5f, 0.45f), -1);
				m_pCDCheckStrings[0]->SetText(0x39f, 9, 0);

				scale = 0.5f;
				m_pCDCheckStrings[1]->SetScale(scale);
				m_pCDCheckStrings[1]->SetText(0x2b, 9, 0);
				float width1 = m_pCDCheckStrings[1]->StringWidth;
				if (width1 > 0.8f) {
					scale = (0.8f / width1) * 0.5f;
				}

				m_pCDCheckStrings[1]->SetScale(scale);
				m_pCDCheckStrings[1]->SetPosition(sPoint(0.5f, 0.52f), -1);
				m_pCDCheckStrings[1]->SetText(0x2b, 9, 0);
			}

			m_CDCheckActive = 1;
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x42af30
int cSecondaryManager::CheckGameIsNotRunningStraightOffCDCosThatWouldBeVeryNaughtyAccordingToLego()
{
	if (Platform::DriveType(0) == 4) { // PORT: a CD drive
		cSecondaryManager::RequestExitGame();
		return 1;
	}

	return 0;
}

// STAND-IN, size fitted: PS2 cSecondaryManager::BeginLoadGame is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cSecondaryManager::BeginLoadGame()
{
}
