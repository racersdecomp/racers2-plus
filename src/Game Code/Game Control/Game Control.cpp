#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "Engine/Core/Net Play.h"
#include "Game Code/Game Control/Auto Save.h" // PLUS
#include "platform/Platform.h"
#include "port/setup.h"
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/Description Init.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Ensure Objects Linked.h"
#include "Game Code/Overlay/hud.h"
#include "Game Code/Front End/Menu.h"

#include "Game Code/Game Control/Demo Mode.h"
#include "Game Code/Cinematics/CinematicDirector.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Game Code/Effects/FireWorks.h"
#include "Game Code/Effects/Flame Trail.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Plus Plane.h" // PLUS
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Game Code/Game Control/Pause Mode.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Game Objects/cReverbArea.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Engine/Render/Visualization Objects Internal.h"

#include "Engine/Render/Display Options.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/File Support Generic.h"
#include "Engine/Windows/Screen Shot.h"
#include "Game Code/Load World.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Overlay.h"
#include <stdio.h>
#include <string.h>
#include <new.h>
#include <windows.h>
#include <shfolder.h>

// ci-ui merge: Game Control.h placeholders forward to the real classes (inline, so calls name the real functions).
#include "Game Code/Network/Network Control.h"
#include "Engine/Vehicles/AI System.h"
#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Game Code/Scripting/Script Trigger Manager.h" // (also stubs_g6.h: Instance)
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Core/Localisation Strings.h"
#include "Game Code/Utilities/screenprint.h"
#include "Game Code/Overlay/Font.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Game Control/Battle Control.h"
#include "Game Code/Game Objects/Collision SFX Holder.h"
#include "Engine/Render/Special Chars.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Front End/Plus Cheats.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 2 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01;
};



// Unit 0x406dd0 - 0x40a870. Compiler-generated static initialisers, in order: 0x406dd0/0x406de0
// (maths.h 2 pi, pi at 0x52f510), 0x406e00, 0x406e30, 0x406e60 (NoName), 0x406e80, 0x406eb0,
// 0x406ed0/0x406ee0 (the description of the manager), 0x406f40 (constructs the manager and
// registers its destructor) and 0x406f80/0x406f90.

// Initialised pointers into the manager (+0x130 settings, +0x80ec game state).
// GLOBAL: LEGORACERS2 0x53e3bc
sGameData* gpGameData = &gTheGameManager.GameData;

// GLOBAL: LEGORACERS2 0x53e3c0
sRaceData* gpRaceData = &gTheGameManager.RaceData;

// The unit's initialised data is laid out in declaration order: the language file
// extensions follow the two pointers, and the registry key / value names follow them as char arrays (two keys
// and "Config" are unreferenced; a pooled literal would sit among the functions' strings and would be shared).
// GLOBAL: LEGORACERS2 0x53e3c4
char LocalisationFileExtensions[9][4] = {"dan", "dut", "bri", "ame", "fre", "ger", "ita", "spa", "swe"};

// GLOBAL: LEGORACERS2 0x53e3e8
static char g_registryKeyA[] = "Software\\LEGO media\\games\\LEGO Racers 2"; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53e410
static char g_registryKeyB[] = "Software\\LEGO media\\games\\LEGO Racers 2"; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53e438
static char g_registryConfigValue[] = "Config"; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53e440
static char g_regKeyUser[] = "Software\\LEGO media\\games\\LEGO Racers 2"; // HKEY_CURRENT_USER key path. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53e468
static char g_regValueLanguage[] = "Language"; // registry value name. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53e474
static char g_regKeyMachine[] = "SOFTWARE\\LEGO media\\games\\LEGO Racers 2"; // HKEY_LOCAL_MACHINE key path. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53e49c
static char g_regValueMoviesPath[] = "moviespath"; // registry value name. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53e4a8
static char g_regValueCDPath[] = "CDpath"; // registry value name. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5542c0
sInitGameManager GameManagerInit = sInitGameManager(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Game Manager"), &String24("")));

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x5542f4
char g_installFolder[0x100];

// GLOBAL: LEGORACERS2 0x5543f8
cGameManager gTheGameManager = cGameManager(&GameManagerInit);

// GLOBAL: LEGORACERS2 0x55dfe0
sFileName LocalisationFileRootName = sFileName("Game Data\\Text\\Lego Strings");

// FUNCTION: LEGORACERS2 0x406fa0
cGameManager::cGameManager(sInitGameManager* p_desc)
	: cObject(tGeneral, p_desc, 0), GameState(tGSSecondaries), Waiting(0), m_NextWorld(-1), m_InitialisedOK(0), m_BootVideosPlayed(0), pPauseDetector(0),
	  pPauseController(0), pLocalisationStringsManager(0), pSecondaryManager(0), pRaceManager(0), pBattleManager(0), pFoyerManager(0), pHUDManager(0),
	  pStoryManager(0), pOverlayTextureManager(0), pTextBoxManager(0), pNPCTextManager(0), pBodypartManager(0), pUniqueBlocksManager(0), pEffectsManager(0),
	  pWeaponsManager(0), pMenuManager(0), pSpecialCharManager(0), pNetControl(0), pBonusGameManager(0), pKillSphereSupervisor(0), pReverbAreaManager(0),
	  pCollSFXManager(0), pLoadingScreensManager(0), pEndCredits(0), pWorld(0), LoadedWorldID(-1)
{
	for (int i = 0; i < 3; i++) {
		pCameras[i] = 0;
	}
}

// 0x4071a0 is sBestTime::sBestTime (inline, Game Data.h).

// 0x4071d0: scalar deleting destructor (compiler-generated).

// SYNTHETIC: LEGORACERS2 0x4071d0
// cGameManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x407240
cGameManager::~cGameManager()
{
}

// File-local helpers for InitialiseObject (0x407250).



// The Bodypart Manager's description: the head and the eight part list file names, copied in from named
// sFileNames (copy construction only: the original calls no sFileName constructor for them).
// UNSURE-NAME: the member names follow cBodypartManager's.
struct sGmBodyDesc {
	sGmBodyDesc(const sInitCObject& p_head, const sFileName& p_0, const sFileName& p_1, const sFileName& p_2,
		const sFileName& p_3, const sFileName& p_4, const sFileName& p_5, const sFileName& p_6, const sFileName& p_7)
		: m_head(p_head), m_headsFile(p_0), m_torsosFile(p_1), m_legsFile(p_2), m_facesFile(p_3), m_alienHeadsFile(p_4),
		  m_alienTorsosFile(p_5), m_ramaHeadsFile(p_6), m_ramaTorsosFile(p_7)
	{
	}

	sInitCObject m_head;  // 0x00
	sFileName m_headsFile; // 0x34
	sFileName m_torsosFile; // 0xb4
	sFileName m_legsFile; // 0x134
	sFileName m_facesFile; // 0x1b4
	sFileName m_alienHeadsFile; // 0x234
	sFileName m_alienTorsosFile; // 0x2b4
	sFileName m_ramaHeadsFile; // 0x334
	sFileName m_ramaTorsosFile; // 0x3b4
};

// FUNCTION: LEGORACERS2 0x407250
void cGameManager::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_InitialisedOK = cSecondaryManager::CheckGameIsNotRunningStraightOffCDCosThatWouldBeVeryNaughtyAccordingToLego() == 0;
		if (m_InitialisedOK == 0) {
			return;
		}

		SetUpLR2Path();
		InitCollisionSystem();
		for (int i = 0; i < 8; i++) {
			gpControlInterface->AssignControls(this, i, 1, 0);
			pControllers[i] = gpControlInterface->GetController(this, i, 0, 1);
		}

		InitialiseGameData();
		InitialiseRaceData();
		InitialiseInitRaceData();
		pLocalisationStringsManager = new cLocalisationStringsManager;
		pLocalisationStringsManager->Initialise(LocalisationFileRootName, LocalisationFileExtensions[0], 9);
		pLocalisationStringsManager->LoadLocalisationFile(gpGameData->m_Language, 0, 0x10);
		gOverlayManager.RegisterLocalisationManager(pLocalisationStringsManager);
		SetDefaultPlayerNames();
		pFontManager = new cLegoFontManager;
		pFontManager->Initialise();

		sInitCObject pauseDesc(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Pause Detector"), &String24(""));
		pPauseDetector = new cPauseDetector(&pauseDesc);
		pPauseDetector->GetControl().SetNoAutoDelete(1);
		pPauseDetector->InitialiseObject();
		pPauseController = new cLegoPauseController;
		pPauseController->Initialise();
		cSoundInterface::GetSoundSystem(1)->SetFileRootPath("host0:..\\");

		sFileName heads("game data\\characters\\heads\\heads.txt");
		sFileName torsos("game data\\characters\\bodies\\torsos.txt");
		sFileName legs("game data\\characters\\bodies\\legs.txt");
		sFileName faces("game data\\characters\\heads\\faces.txt");
		sFileName alienHeads("game data\\Aliens\\alien heads\\heads.txt");
		sFileName alienTorsos("game data\\Aliens\\alien bodies\\torsos.txt");
		sFileName ramaHeads("game data\\Ramas\\rama heads\\heads.txt");
		sFileName ramaTorsos("game data\\Ramas\\Rama bodies\\torsos.txt");
		sGmBodyDesc bodyDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Bodypart Manager"), &String24("")), heads, torsos,
			legs, faces, alienHeads, alienTorsos, ramaHeads, ramaTorsos);
		pBodypartManager = new cBodypartManager(&bodyDesc.m_head, &bodyDesc.m_headsFile);
		pBodypartManager->GetControl().SetNoAutoDelete(1);
		pBodypartManager->InitialiseObject();

		pOverlayTextureManager = new cOverlayTextureManager;
		pStoryManager = new cStoryManager;
		pStoryManager->Initialise();

		sInitSecondaryManager secondaryDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Secondary Manager"), &String24("")));
		pSecondaryManager = new cSecondaryManager(&secondaryDesc);
		pSecondaryManager->GetControl().SetNoAutoDelete(1);
		pSecondaryManager->InitialiseObject();

		sInitCObject killDesc(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("KillSphereSupervisor"), &String24(""));
		pKillSphereSupervisor = new cKillSphereSupervisor(killDesc);
		pKillSphereSupervisor->GetControl().SetNoAutoDelete(1);
		pKillSphereSupervisor->InitialiseObject();

		sInitCObject reverbDesc(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("ReverbManager"), &String24(""));
		pReverbAreaManager = new cReverbAreaManager(&reverbDesc);
		pReverbAreaManager->GetControl().SetNoAutoDelete(1);
		pReverbAreaManager->InitialiseObject();

		sInitBattleManager battleDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Battle Manager"), &String24("")));
		pBattleManager = new cBattleManager(&battleDesc);
		pBattleManager->GetControl().SetNoAutoDelete(1);
		pBattleManager->InitialiseObject();

		sInitFoyerManager foyerDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Foyer Manager"), &String24("")));
		pFoyerManager = new cFoyerManager(&foyerDesc);
		pFoyerManager->GetControl().SetNoAutoDelete(1);
		pFoyerManager->InitialiseObject();

		sInitTextBoxManager textBoxDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Text Box Manager"), &String24("")));
		pTextBoxManager = new cTextBoxManager(&textBoxDesc);
		pTextBoxManager->GetControl().SetNoAutoDelete(1);
		pTextBoxManager->InitialiseObject();

		sInitNPCTextManager npcDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NPC Text Manager"), &String24("")));
		pNPCTextManager = new cNPCTextManager(&npcDesc);
		pNPCTextManager->GetControl().SetNoAutoDelete(1);
		pNPCTextManager->InitialiseObject();

		sInitSecondaryEffectsManager fxDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("SecondaryFX Manager"), &String24("")));
		pSecondaryEffectsManager = new cSecondaryEffectsManager(&fxDesc);
		pSecondaryEffectsManager->GetControl().SetNoAutoDelete(1);
		pSecondaryEffectsManager->InitialiseObject();

		sInitMenuManager menuDesc(sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Menu Manager"), &String24("")));
		pMenuManager = new cMenuManager(&menuDesc);
		pMenuManager->GetControl().SetNoAutoDelete(1);
		pMenuManager->InitialiseObject();

		pSpecialCharManager = new cLegoSpecialCharManager;
		pSpecialCharManager->Initialise();

		sInitNetworkControl networkDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Network App Layer"), &String24("")));
		pNetControl = new cNetworkControl(&networkDesc);
		pNetControl->GetControl().SetNoAutoDelete(1);
		pNetControl->InitialiseObject();

		pDemoManager = new cDemoManager;
		pDemoManager->GetControl().SetNoAutoDelete(1);
		pDemoManager->InitialiseObject();

		// One record per player, copied out of the game data (0x344 bytes apart from 0x4c).
		sInitLegoRacer** slot = pRacerInitData;
		for (int racer = 0; racer < 8; racer++) {
			*slot = new sInitLegoRacer(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("EMPTY"), &String24("")),
				gpRaceData->RacerData[racer]);
			slot++;
		}

		pLoadingScreensManager = new cLoadingScreensManager;
		pLoadingScreensManager->Initialise();

		sInitScreenPrint printerDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("ScreenPrinter"), &String24("")));
		Tools.pScreenPrinter = new cScreenPrint(printerDesc);
		Tools.pScreenPrinter->GetControl().SetNoAutoDelete(1);
		Tools.pScreenPrinter->InitialiseObject();

		if (HasCommandLineSwitch("/overdraw")) {
			cApplication::GetApp()->m_DrawOverdrawMap = 1;
		}

		RegisterMaterialAnimators();
		pEndCredits = new cCredits;
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x407f40
void cGameManager::ShutDownObject()
{
	cCredits* list = pEndCredits;
	if (list) {
		list->m_Count = 0;
		list->m_Active = 0;
		delete list;
	}

	UnregisterMaterialAnimators();
	if (Tools.pScreenPrinter) {
		Tools.pScreenPrinter->ShutDownObject();
		delete Tools.pScreenPrinter;
		Tools.pScreenPrinter = 0;
	}

	if (pLoadingScreensManager) {
		pLoadingScreensManager->ShutDown();
		delete pLoadingScreensManager;
		pLoadingScreensManager = 0;
	}

	sInitLegoRacer** record = pRacerInitData;
	for (int i = 8; i != 0; i--) {
		if (*record) {
			delete *record;
			*record = 0;
		}

		record++;
	}

	if (pDemoManager) {
		pDemoManager->ShutDownObject();
		delete pDemoManager;
		pDemoManager = 0;
	}

	if (pNetControl) {
		pNetControl->ShutDownObject();
		delete pNetControl;
		pNetControl = 0;
	}

	if (pSpecialCharManager) {
		pSpecialCharManager->ShutDown();
		delete pSpecialCharManager;
		pSpecialCharManager = 0;
	}

	if (pMenuManager) {
		pMenuManager->ShutDownObject();
		delete pMenuManager;
		pMenuManager = 0;
	}

	if (pSecondaryEffectsManager) {
		pSecondaryEffectsManager->ShutDownObject();
		delete pSecondaryEffectsManager;
		pSecondaryEffectsManager = 0;
	}

	if (pNPCTextManager) {
		pNPCTextManager->ShutDownObject();
		delete pNPCTextManager;
		pNPCTextManager = 0;
	}

	if (pTextBoxManager) {
		pTextBoxManager->ShutDownObject();
		delete pTextBoxManager;
		pTextBoxManager = 0;
	}

	if (pFoyerManager) {
		pFoyerManager->ShutDownObject();
		delete pFoyerManager;
		pFoyerManager = 0;
	}

	if (pBattleManager) {
		pBattleManager->ShutDownObject();
		delete pBattleManager;
		pBattleManager = 0;
	}

	if (pReverbAreaManager) {
		pReverbAreaManager->ShutDownObject();
		delete pReverbAreaManager;
		pReverbAreaManager = 0;
	}

	if (pKillSphereSupervisor) {
		pKillSphereSupervisor->ShutDownObject();
		delete pKillSphereSupervisor;
		pKillSphereSupervisor = 0;
	}

	if (pSecondaryManager) {
		pSecondaryManager->ShutDownObject();
		delete pSecondaryManager;
		pSecondaryManager = 0;
	}

	if (pStoryManager) {
		pStoryManager->ShutDown();
		delete pStoryManager;
		pStoryManager = 0;
	}

	if (pOverlayTextureManager) {
		delete pOverlayTextureManager;
		pOverlayTextureManager = 0;
	}

	if (pBodypartManager) {
		pBodypartManager->ShutDownObject();
		delete pBodypartManager;
		pBodypartManager = 0;
	}

	if (pPauseController) {
		delete pPauseController;
		pPauseController = 0;
	}

	if (pPauseDetector) {
		pPauseDetector->ShutDownObject();
		delete pPauseDetector;
		pPauseDetector = 0;
	}

	if (pFontManager) {
		pFontManager->ShutDown();
		delete pFontManager;
	}

	if (pLocalisationStringsManager) {
		gOverlayManager.UnregisterLocalisationManager(pLocalisationStringsManager);
		pLocalisationStringsManager->Destroy();
		delete pLocalisationStringsManager;
		pLocalisationStringsManager = 0;
	}

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4082a0
int cGameManager::UpdateObject(float p_time)
{
	if (!m_InitialisedOK) {
		return 0;
	}

	AutoSave::Update(); // PLUS

	switch (GameState) {
	case tGSSecondaries:
		if (Waiting == 0) {
			pSecondaryEffectsManager->m_pScreenFades->ScreenFade(0, 0);
			pSecondaryManager->Begin();
			Waiting = 1;
		}

		break;
	case tGSLoadWorld: {
		int ok = 1;
		if (pSecondaryManager->m_FrontEndStarted) {
			ok = pSecondaryManager->DoCDCheck(1);
			if (ok) {
				pSecondaryManager->FinishFrontEnd(1);
			}
		}

		if (!ok) {
			break;
		}


		pSecondaryManager->SetRaceData();
		if (HasCommandLineSwitch("/foyer")) {
			GameState = tGSFoyer;
		}
		else {
			if (HasCommandLineSwitch("/track")) {
				gpRaceData->TrackID = GetCommandLineSwitchInt("/track");
			}

			eGameStateType mode;
			switch (gpRaceData->RaceType) {
			case tRaceTypeFoyer:
				mode = tGSFoyer;
				break;
			case tRaceTypeBonusGame:
				mode = tGSBonus;
				break;
			case tRaceTypeBattle:
				mode = tGSBattle;
				break;
			default:
				mode = tGSRace;
				break;
			}

			GameState = mode;
		}

		Waiting = 0;
		LoadWorld();
		unsigned int option = Tour::Mirrored(); // PLUS: the cheat, or a tour's race
		gpRenderer->SetMirrored(option);
		gpControlInterface->m_MirrorSteering = option;
		break;
	}
	case tGSDestroyWorld: {
		if (!pSecondaryManager->DoCDCheck(1)) {
			break;
		}

		DestroyWorld();
		int next = m_NextWorld;
		if (next >= 0 && next < 5) {
			gpRaceData->WorldID = next;
			m_NextWorld = -1;
			GameState = tGSLoadWorld;
			Waiting = 0;
		}
		else {
			GameState = tGSSecondaries;
			Waiting = 0;
			gpRenderer->SetMirrored(0);
			gpControlInterface->m_MirrorSteering = 0;
		}

		break;
	}
	case tGSFoyer:
		if (Waiting == 0) {
			LoadFoyer();
			GetLoopTimeController()->ResetTimer(0);
			gTheGameManager.SetCamerasActive();
			pFoyerManager->Begin();
			Waiting = 1;
		}

		break;
	case tGSRace: {
		cCredits* list = pEndCredits;
		if (list && list->m_Active) {
			sCreditsString* it = list->m_Items;
			for (int i = 0; i < list->m_Count; it++, i++) {
				// original: the text is moved before its pointer is tested for null
				sPoint delta(0.0f, list->m_ScrollStep);
				it->m_pText->MovePosition(delta);
				cTextString* item = it->m_pText;
				int visible;
				if (item) {
					float top = item->Desc.Position.m_Y;
					if (item->GetStringHeight() + item->Desc.Position.m_Y > list->m_WindowMin.m_Y && top < list->m_WindowMax.m_Y) {
						visible = 1;
					}
					else {
						visible = 0;
					}
				}
				else {
					visible = 0;
				}

				item->SetVisibility(visible);
			}

			float bottom;
			sCreditsString* last = &list->m_Items[list->m_Count - 1];
			if (!last->m_pText) {
				bottom = -1.0f;
			}
			else {
				bottom = last->m_pText->GetStringHeight() + last->m_pText->Desc.Position.m_Y;
			}

			if (bottom < list->m_WindowMin.m_Y) {
				list->Stop();
			}
		}

		if (Waiting == 0) {
			LoadTrack();
			if (pNetControl->m_Mode == eNetControlModeNone) {
				pRaceManager->m_State = tRaceManagerStateStart;
			}

			Waiting = 1;
		}

		break;
	}
	case tGSBattle:
		if (Waiting == 0) {
			LoadTrack();
			GetLoopTimeController()->ResetTimer(0);
			if (pNetControl->m_Mode == eNetControlModeNone) {
				pBattleManager->m_State = 0;
			}

			Waiting = 1;
		}

		break;
	case tGSBonus:
		if (Waiting == 0) {
			LoadTrack();
			GetLoopTimeController()->ResetTimer(0);
			pBonusGameManager->Begin(gpRaceData->TrackID - 1);
			Waiting = 1;
		}

		break;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4086a0
void cCredits::Stop()
{
	if (m_Active) {
		sCreditsString* item = m_Items;
		for (int i = 0; i < m_Count; item++, i++) {
			item->m_pText->Free();
		}

		m_Active = 0;
		m_Count = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4086e0
void cGameManager::ReinitialiseObjectsAndManagers()
{
	cObjectList::GetpObjList()->ReInitialiseAllObjects();
	ResetInGameManagers();
	cRandom* random = cRandom::GetRandomWrapper();
	random->m_Float0.ran = random->m_CriticalFloatSeed;
	random->m_Int0.m_Seed = random->m_CriticalIntSeed;
	random->m_CriticalEnabled = 1;
}

// FUNCTION: LEGORACERS2 0x408710
void cGameManager::LoadWorld()
{
	PlusCheats::TakeLook(); // PLUS
	gpRenderer->SetVideoRAMScheme(gpGameData->m_vRAMSchemeGame);
	gpRenderer->SetLoadingState(0);
	cLoadingScreensManager* progress = gTheGameManager.pLoadingScreensManager;
	progress->Begin(0);
	if (!gpRenderer->SetLoadingState(2)) {
		cSecondaryManager::RequestExitGame();
	}

	progress->Update(1);
	gpRenderer->SetLoadingState(1);
	LoadEverPresentThings(0);
	progress->SetLoadingProgress(0.05f);
	progress->Update(0);
	CreateCameras();
	progress->SetLoadingProgress(0.06f);
	progress->Update(0);
	CreateInGameManagers(0.06f, 0.2f);
	cCinematicDirector::Instance();
	cTriggerManager::Instance();
	progress->SetLoadingProgress(0.21f);
	progress->Update(0);
	pWorld = new cLegoWorld(GetWorldName(gpRaceData->WorldID));
	pWorld->InitialiseObject();
	progress->SetLoadingProgress(0.22f);
	progress->Update(0);
	LoadedWorldID = gpRaceData->WorldID;
}

// FUNCTION: LEGORACERS2 0x408850
void cGameManager::DestroyWorld()
{
	pTextBoxManager->EndAllTextBoxes();
	if (pWorld) {
		pWorld->ShutDownObject();
		delete pWorld;
		pWorld = 0;
	}

	cTriggerManager::Delete();
	cCinematicDirector::Delete();
	DestroyInGameManagers();
	DestroyCameras();
	DestroyEverPresentThings(0);
	LoadedWorldID = -1;
	gpInputSystem->SwitchAllForceFeedback(0);
	cControlData state;
	gpControlInterface->ReadController(this, state, 0, 1);
	cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(-1);
	cSoundInterface::GetSoundSystem(1)->FlushCache(0);
}

// FUNCTION: LEGORACERS2 0x408910
sFileName& cGameManager::GetWorldName(int p_level)
{
	char name[0x40];

	if (HasCommandLineSwitch("/levelname")) {
		GetCommandLineSwitchString("/levelname", name, 0x40);
	}
	else {
		switch (p_level) {
		case tWorldArctic:
			strcpy(name, "arctic");
			break;
		case tWorldDino:
			strcpy(name, "dino");
			break;
		case tWorldMars:
			strcpy(name, "mars");
			break;
		case tWorldXalax:
			strcpy(name, "carcraze");
			break;
		default:
			strcpy(name, "sandy");
		}
	}

	// static local at 0x55e108 (not a reccmp GLOBAL: D8)
	// ?$S34@?8??GetWorldName@cGameManager@@QAEAAUsFileName@@H@Z@4EA

	// static local at 0x55e060 (not a reccmp GLOBAL: D8)
	// ?WorldName@?8??GetWorldName@cGameManager@@QAEAAUsFileName@@H@Z@4U2@A
	static sFileName WorldName;
	sprintf(WorldName.Name, "Game Data\\Saved Worlds\\%s.wrl", name);
	return WorldName;
}

// FUNCTION: LEGORACERS2 0x408a10
void cGameManager::CreateCamera(int p_index, const cRect& p_viewport, int p_a, int p_flag)
{
	sInitCObject head(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
	sInitCamera desc(head, p_viewport, sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f), Vector(0.0f, 0.0f, 0.0f), p_index, 0, 0, 0, 1, 0.01f);

	cCamera* camera = new cCamera(&desc);
	pCameras[p_index] = camera;
	camera->InitialiseObject();
	camera->CameraIsActive = 0;
	camera->ViewOverlaysType = p_a;
	if (p_flag) {
		cSoundInterface::GetSoundSystem(1)->ListenerAdd(&camera->Name, camera);
		camera->m_HasListenerAttached = 1;
	}
	else {
		camera->bViewObjects = 0;
	}
}

// The "NoName" object at 0xa0 of the manager is the unique brick list (cLegoUniqueBlocks, vtable 0x52f68c,
// Unique Blocks.h); its constructor is inline here (0x408ec2). It was a placeholder class with the
// cObject vtable, so its InitialiseObject never loaded the list (the standalone race crashed building the
// car's bricks from it).

// FUNCTION: LEGORACERS2 0x408bf0
void cGameManager::CreateInGameManagers(float p_start, float p_end)
{
	float span = p_end - p_start;

	sInitEffectsManager effectsDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Effects Manager"), &String24("")));
	pEffectsManager = new cEffectsManager(&effectsDesc);
	pEffectsManager->GetControl().SetNoAutoDelete(1);
	pEffectsManager->InitialiseObject();
	pLoadingScreensManager->SetLoadingProgress(span * 0.1f + p_start);
	pLoadingScreensManager->Update(0);

	sInitWeaponsManager weaponsDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Weapons Manager"), &String24("")));
	pWeaponsManager = new cWeaponsManager(&weaponsDesc);
	pWeaponsManager->GetControl().SetNoAutoDelete(1);
	pWeaponsManager->InitialiseObject();
	float second = span * 0.2f + p_start;
	pLoadingScreensManager->SetLoadingProgress(second);
	pLoadingScreensManager->Update(0);

	// original: the address of this STACK array is stored in the object (cLegoUniqueBlocks::m_ppCars); nothing in the
	// unique-bricks unit reads +0x1e0 back, so the dangling pointer is never used.
	sBrickCreationWrapper* players[8];
	for (int i = 0; i < 8; i++) {
		players[i] = &gpRaceData->RacerData[i].Bricks;
	}

	sInitCObject noNameDesc(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
	float bricksOffset = span * 0.7f;
	sInitLegoUniqueBlocks bricks(noNameDesc, players, gpRaceData->NumberOfRacers, second, bricksOffset + p_start,
		UniqueBrickNamesFile, sFileName(""), sFileName(""));
	pUniqueBlocksManager = new cLegoUniqueBlocks(&bricks);
	pUniqueBlocksManager->InitialiseObject();
	pNPCTextManager->LoadNPCs(gpRaceData->WorldID);
	pLoadingScreensManager->SetLoadingProgress(span * 0.75f + p_start);
	pLoadingScreensManager->Update(0);

	cOverlayTextureManager* list = gTheGameManager.pOverlayTextureManager;
	for (int j = 0; j < gpRaceData->NumberOfRacers; j++) {
		if (gpRaceData->RacerData[j].ControlType == tRacerControlHuman) {
			list->LoadPlayerFaceTextures(&gpRaceData->RacerData[j].Character);
		}
	}

	pLoadingScreensManager->SetLoadingProgress(span * 0.8f + p_start);
	pLoadingScreensManager->Update(0);
	pBonusGameManager = cBonusGameManager::Build(gpRaceData->WorldID);
	pLoadingScreensManager->SetLoadingProgress(span * 0.9f + p_start);
	pLoadingScreensManager->Update(0);

	sInitCObject collDesc(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("CollSFX Manager"), &String24(""));
	pCollSFXManager = new cCollisionSFXManager(&collDesc);
	pCollSFXManager->InitialiseObject();
	pLoadingScreensManager->SetLoadingProgress(span + p_start);
	pLoadingScreensManager->Update(0);
}

// A 0x14-byte record with an empty out-of-line constructor; only that constructor is left (0x460680,
// one of the original's identical empty functions). Declared here, not in Game Data.h: an extra
// struct type in that header flips scheduling ties in other units (0x4297d0, 0x446790).
// SIZE 0x14
struct sGameControlRecord { // UNSURE-NAME
	sGameControlRecord();

	char m_pad0x00[0x14];
};

// 0x409190 is the shared empty constructor, annotated as sPoint::sPoint (stubs.cpp).
// FUNCTION: LEGORACERS2 0x460680 FOLDED
sGameControlRecord::sGameControlRecord()
{
}

// FUNCTION: LEGORACERS2 0x4091a0
void cGameManager::ResetInGameManagers()
{
	if (pWeaponsManager) {
		pWeaponsManager->InitialiseObject();
	}

	if (pEffectsManager) {
		pEffectsManager->InitialiseObject();
	}

	pEffectsManager->m_pFlameTrails->Reset();
}

// FUNCTION: LEGORACERS2 0x4091e0
void cGameManager::DestroyInGameManagers()
{
	if (pCollSFXManager) {
		pCollSFXManager->ShutDownObject();
		delete pCollSFXManager;
		pCollSFXManager = 0;
	}

	if (pBonusGameManager) {
		pBonusGameManager->ShutDownObject();
		delete pBonusGameManager;
		pBonusGameManager = 0;
	}

	gTheGameManager.pOverlayTextureManager->RemovePlayerFaceTextures(&gpRaceData->RacerData[0].Character);
	pNPCTextManager->DestroyNPCs(LoadedWorldID);

	if (pUniqueBlocksManager) {
		pUniqueBlocksManager->ShutDownObject();
		delete pUniqueBlocksManager;
		pUniqueBlocksManager = 0;
	}

	if (pWeaponsManager) {
		pWeaponsManager->ShutDownObject();
		delete pWeaponsManager;
		pWeaponsManager = 0;
	}

	if (pEffectsManager) {
		pEffectsManager->ShutDownObject();
		delete pEffectsManager;
		pEffectsManager = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4092d0
void cGameManager::CreateCameras()
{
	switch (gpRaceData->ViewportSetup) {
	case tViewportSingle: {
		int fullHeight = gpDisplayChars->m_Height;
		int fullWidth = gpDisplayChars->m_Width;
		CreateCamera(0, cRect(0, 0, fullWidth, fullHeight), tOverlayCameraFull, 1);
		break;
	}
	case tViewportHorizontal: {
		int width = gpDisplayChars->m_Width;
		int half = (unsigned int) gpDisplayChars->m_Height >> 1;
		CreateCamera(0, cRect(0, 0, width, half), tOverlayCameraSplitscreen1, 1);
		CreateCamera(1, cRect(0, half, width, half), tOverlayCameraSplitscreen2, 1);
		int fullHeight = gpDisplayChars->m_Height;
		int fullWidth = gpDisplayChars->m_Width;
		CreateCamera(2, cRect(0, 0, fullWidth, fullHeight), tOverlayCameraFull, 0);
		break;
	}
	case tViewportVertical: {
		int half = (unsigned int) gpDisplayChars->m_Width >> 1;
		int height = gpDisplayChars->m_Height;
		CreateCamera(0, cRect(0, 0, half, height), tOverlayCameraSplitscreen1, 1);
		CreateCamera(1, cRect(half, 0, half, height), tOverlayCameraSplitscreen2, 1);
		int fullHeight = gpDisplayChars->m_Height;
		int fullWidth = gpDisplayChars->m_Width;
		CreateCamera(2, cRect(0, 0, fullWidth, fullHeight), tOverlayCameraFull, 0);
		break;
	}
	}
}

// FUNCTION: LEGORACERS2 0x409440
void cGameManager::ResetCameraViewports()
{
	switch (gpRaceData->ViewportSetup) {
	case tViewportSingle: {
		int fullHeight = gpDisplayChars->m_Height;
		int fullWidth = gpDisplayChars->m_Width;
		pCameras[0]->SetDimensions(cRect(0, 0, fullWidth, fullHeight));
		break;
	}
	case tViewportHorizontal: {
		int width = gpDisplayChars->m_Width;
		int half = (unsigned int) gpDisplayChars->m_Height >> 1;
		pCameras[0]->SetDimensions(cRect(0, 0, width, half));
		pCameras[1]->SetDimensions(cRect(0, half, width, half));
		int fullHeight = gpDisplayChars->m_Height;
		int fullWidth = gpDisplayChars->m_Width;
		pCameras[2]->SetDimensions(cRect(0, 0, fullWidth, fullHeight));
		break;
	}
	case tViewportVertical: {
		int half = (unsigned int) gpDisplayChars->m_Width >> 1;
		int height = gpDisplayChars->m_Height;
		pCameras[0]->SetDimensions(cRect(0, 0, half, height));
		pCameras[1]->SetDimensions(cRect(half, 0, half, height));
		int fullHeight = gpDisplayChars->m_Height;
		int fullWidth = gpDisplayChars->m_Width;
		pCameras[2]->SetDimensions(cRect(0, 0, fullWidth, fullHeight));
		break;
	}
	}
}

// FUNCTION: LEGORACERS2 0x409550
void cGameManager::DestroyCameras()
{
	cCamera** slot = &pCameras[2];
	int i = 3;

	do {
		if (*slot) {
			cCamera* camera = *slot;
			if (camera->m_HasListenerAttached) {
				cSoundInterface::GetSoundSystem(1)->ListenerRemove(*slot);
				camera->m_HasListenerAttached = 0;
			}

			camera->ShutDownObject();
			delete camera;
			*slot = 0;
		}

		slot--;
		i--;
	} while (i != 0);
}

// FUNCTION: LEGORACERS2 0x4095b0
void cGameManager::SetCamerasActive()
{
	cCamera** slot = pCameras;
	for (int i = 0; i < 3; i++, slot++) {
		if (*slot) {
			(*slot)->SetCameraActive();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4095e0
void cGameManager::LoadFoyer()
{
	if (pFoyerManager->m_ExploreRequested) {
		pWorld->LoadLayerMask(String24("Explore"), 1);
	}
	else {
		pWorld->LoadLayerMask(String24("Foyer"), 1);
	}
	pLoadingScreensManager->SetLoadingProgress(0.25f);
	pLoadingScreensManager->Update(0);
	pWorld->InitialiseGameObjects(0.25f, 0.8f);

	sInitHUDManager hudDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("HUD Manager"), &String24("")), HUDModeNeitherRaceNorBonusGame);
	pHUDManager = new cHUDManager(&hudDesc);
	pHUDManager->InitialiseObject();
	cObjectControl* hudFlags = &pHUDManager->GetControl();
	hudFlags->SetNoAutoDelete(1);
	pLoadingScreensManager->SetLoadingProgress(0.9f);
	pLoadingScreensManager->Update(0);
	gpRaceData->RacerData[0].Camera = 0;
	gpRaceData->m_pRacer[0] = cLegoRacer::CreateARacer(0);
	pFoyerManager->m_pRacer = gpRaceData->m_pRacer[0];
	pLoadingScreensManager->SetLoadingProgress(0.95f);
	pLoadingScreensManager->Update(0);
	CachePlayerExpressions(1);
	PlusPlane::Load(pFoyerManager->m_ExploreRequested); // PLUS
	pLoadingScreensManager->SetLoadingProgress(0.97f);
	pLoadingScreensManager->Update(0);
	if (!pFoyerManager->m_ExploreRequested) {
		pFoyerManager->LoadJumpPointScripts(LoadedWorldID);
	}

	cTriggerManager* mode = cTriggerManager::Instance();
	mode->m_PlayerActive = 1;
	mode->m_pPlayer = gpRaceData->m_pRacer[0];
	pLoadingScreensManager->SetLoadingProgress(0.99f);
	pLoadingScreensManager->Update(0);
	cFireWorkManager* effects = pEffectsManager->m_pFireWorks;
	effects->SwitchFireWorks((int) pStoryManager->ShouldFireworksBeOn());
	pLoadingScreensManager->SetLoadingProgress(1.0f);
	pLoadingScreensManager->Update(0);
	gTheGameManager.pLoadingScreensManager->End();
	if (!gpRenderer->SetLoadingState(2)) {
		cSecondaryManager::RequestExitGame();
	}

	ResetCameraViewports();
	gpGameData->m_vRAMSchemeGame = gpRenderer->GetVideoRAMScheme();
	cSoundInterface::GetSoundSystem(1)->UpLoadAllSounds();
	cMemorySystem::GetMemorySys()->FreeSpaceRemaining();
}

// FUNCTION: LEGORACERS2 0x409880
void cGameManager::DestroyFoyer()
{
	if (!pFoyerManager->m_ExploreMode) {
		pFoyerManager->DestroyJumpPointScripts(LoadedWorldID);
	}

	CachePlayerExpressions(0);
	PlusPlane::Unload(); // PLUS
	gpRaceData->m_pRacer[0]->ShutDownObject();
	delete gpRaceData->m_pRacer[0];
	gpRaceData->m_pRacer[0] = 0;
	pHUDManager->ShutDownObject();
	delete pHUDManager;
	pHUDManager = 0;
	pWorld->ShutdownGameObjects();
	if (pFoyerManager->m_ExploreMode) {
		pWorld->RemoveLayerMask(String24("Explore"));
	}
	else {
		pWorld->RemoveLayerMask(String24("Foyer"));
	}
}


// Track mode setup of the checkpoint supervisor: the lap count and the battle flag (arguments evaluated at the call).
static inline void SetupCpSupervisor(cCheckPointSupervisor* p_cp, int p_laps, int p_battle)
{
	p_cp->m_Laps = p_laps;
	p_cp->m_Loop = p_battle;
}

// FUNCTION: LEGORACERS2 0x409950
void cGameManager::LoadTrack()
{
	cRandom* random = cRandom::GetRandomWrapper();
	cRandqfloat& floatGen = random->m_Float0; // UNSURE-REF: reference local reproduces original order; author intent unverified
	cRandomInt& intGen = random->m_Int0; // UNSURE-REF: reference local reproduces original order; author intent unverified
	random->m_CriticalFloatSeed = floatGen.ran;
	random->m_CriticalIntSeed = intGen.m_Seed;
	random->m_CriticalEnabled = 0;

	if (GameState == tGSRace) {
		sInitRaceManager raceDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Race Manager"), &String24("")));
		pRaceManager = new cRaceManager(&raceDesc);
		pRaceManager->GetControl().SetNoAutoDelete(1);
		pRaceManager->InitialiseObject();
	}

	pLoadingScreensManager->SetLoadingProgress(0.23f);
	pLoadingScreensManager->Update(0);
	pWorld->LoadLayerMask(String24("Static"), 1);
	pLoadingScreensManager->SetLoadingProgress(0.24f);
	pLoadingScreensManager->Update(0);

	char name[0x14]; // not cleared, as in the original (set for modes 4, 5 and 6)
	if (GameState == tGSRace) {
		sprintf(name, "Track %d", gpRaceData->TrackID);
	}
	else if (GameState == tGSBattle) {
		sprintf(name, "Battle");
	}
	else if (GameState == tGSBonus) {
		sprintf(name, "Bonus");
	}

	pWorld->LoadLayerMask(String24(name), 0);
	pLoadingScreensManager->SetLoadingProgress(0.25f);
	pLoadingScreensManager->Update(0);
	pWorld->InitialiseGameObjects(0.25f, 0.85f);
	if (GameState == tGSRace) {
		Tour::AddWeather(); // PLUS
	}

	sInitHUDManager hudDesc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("HUD Manager"), &String24("")), HUDModeRace);
	if (GameState == tGSBonus) {
		hudDesc.m_Mode = HUDModeBonusGame;
	}
	pHUDManager = new cHUDManager(&hudDesc);
	pHUDManager->InitialiseObject();
	cObjectControl* hudFlags = &pHUDManager->GetControl();
	hudFlags->SetNoAutoDelete(1);
	pLoadingScreensManager->SetLoadingProgress(0.9f);
	pLoadingScreensManager->Update(0);

	if (GameState != tGSBattle) {
		String24 aiName("AI Supervisor Bonus");
		if (GameState == tGSRace) {
			sprintf(aiName.Name, "AI Supervisor Track %d", gpRaceData->TrackID);
		}

		cObject* supervisor = cObject::GetcObject(aiName, 1, 0);
		if (pRaceManager) {
			pRaceManager->m_pAiSupervisor = (cAISupervisor*) supervisor;
		}
	}

	if (GameState == tGSRace) {
		String24 cpName;
		sprintf(cpName.Name, "CP Supervisor Track %d", gpRaceData->TrackID);
		cCheckPointSupervisor* cp = (cCheckPointSupervisor*) cObject::GetcObject(cpName, 1, 0);
		pRaceManager->m_pCheckPointSupervisor = cp;
		SetupCpSupervisor(cp, gpRaceData->NumberOfLaps, gpRaceData->RaceType == tRaceTypeTimeAttack);
		if (gpRaceData->RaceType == tRaceTypeAdventureRace) {
			gTheGameManager.pStoryManager->SetStoryRaceDifficulty();
		}
		else {
			switch (gpRaceData->WorldID) {
			case tWorldSandyBay:
				gpRaceData->CurrentDifficulty = 0.35f;
				break;
			case tWorldDino:
				gpRaceData->CurrentDifficulty = 0.5f;
				break;
			default:
				gpRaceData->CurrentDifficulty = 0.7f;
				break;
			}
		}
	}

	int humans = 0;
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->m_pRacer[i] == 0) {
			if (gpRaceData->RacerData[i].ControlType == tRacerControlHuman) {
				// PLUS: netplay: the one camera is this machine's player's
				gpRaceData->RacerData[i].Camera = NetLocalRacer() < 0 ? humans : i == NetLocalRacer() ? 0 : -1;
				humans++;
			}
			else {
				gpRaceData->RacerData[i].Camera = -1;
			}

			gpRaceData->m_pRacer[i] = cLegoRacer::CreateARacer(i);
		}
	}

	pLoadingScreensManager->SetLoadingProgress(0.95f);
	pLoadingScreensManager->Update(0);
	CachePlayerExpressions(1);
	pLoadingScreensManager->SetLoadingProgress(0.98f);
	pLoadingScreensManager->Update(0);
	cTriggerManager* mode = cTriggerManager::Instance();
	if (gpRaceData->AdventureMode != 0) {
		mode->m_PlayerActive = 1;
		mode->m_pPlayer = gpRaceData->m_pRacer[0];
	}
	else {
		mode->m_PlayerActive = 0;
	}

	cFireWorkManager* effects = pEffectsManager->m_pFireWorks;
	effects->SwitchFireWorks((int) pStoryManager->ShouldFireworksBeOn());
	if (pNetControl->m_Mode != eNetControlModeNone) {
		pNetControl->LoadingComplete();
	}

	pLoadingScreensManager->SetLoadingProgress(1.0f);
	pLoadingScreensManager->Update(0);
	gTheGameManager.pLoadingScreensManager->End();
	if (!gpRenderer->SetLoadingState(2)) {
		cSecondaryManager::RequestExitGame();
	}

	ResetCameraViewports();
	gpGameData->m_vRAMSchemeGame = gpRenderer->GetVideoRAMScheme();
	if (GameState == tGSRace) {
		pRaceManager->LoadSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();
	}

	cSoundInterface::GetSoundSystem(1)->UpLoadAllSounds();
	cMemorySystem::GetMemorySys()->FreeSpaceRemaining();
}

// FUNCTION: LEGORACERS2 0x409e50
void cGameManager::DestroyTrack()
{
	char name[0x14];

	if (pRaceManager) {
		pRaceManager->RemoveSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();
	}

	Tour::RemoveWeather(); // PLUS: while its cameras are there
	CachePlayerExpressions(0);
	for (int i = gpRaceData->NumberOfRacers - 1; i >= 0; i--) {
		if (gpRaceData->m_pRacer[i]) {
			gpRaceData->m_pRacer[i]->ShutDownObject();
			if (gpRaceData->m_pRacer[i]->m_pGhostCar) {
				operator delete(gpRaceData->m_pRacer[i]->m_pGhostCar);
			}

			delete gpRaceData->m_pRacer[i];
			gpRaceData->m_pRacer[i] = 0;
		}
	}

	cSoundInterface::GetSoundSystem(1)->UpdateSoundSystem(-1);
	pHUDManager->ShutDownObject();
	delete pHUDManager;
	pHUDManager = 0;
	pWorld->ShutdownGameObjects();

	if (GameState == tGSRace) {
		sprintf(name, "Track %d", gpRaceData->TrackID);
	}
	else if (GameState == tGSBattle) {
		sprintf(name, "Battle");
	}
	else {
		sprintf(name, "Bonus");
	}

	pWorld->RemoveLayerMask(String24(name));
	pWorld->RemoveLayerMask(String24("Static"));
	if (pRaceManager) {
		pRaceManager->ShutDownObject();
		delete pRaceManager;
		pRaceManager = 0;
	}
}

// FUNCTION: LEGORACERS2 0x409fc0
void cGameManager::AssignController(cLegoRacer* p_racer)
{
	if (p_racer->m_RacerID < 8) {
		gpControlInterface->ReassignController(this, p_racer, p_racer->m_RacerID, 0);
	}
}

// FUNCTION: LEGORACERS2 0x409fe0
void cGameManager::UnassignController(cLegoRacer* p_racer)
{
	if (p_racer->m_RacerID < 8) {
		gpControlInterface->ReassignController(p_racer, this, 0, p_racer->m_RacerID);
	}
}

// FUNCTION: LEGORACERS2 0x40a000
void cGameManager::SetDefaultControllerMappings(sLegoControllerMappings* p_config, eDeviceType p_mode, int p_index)
{
	p_config->m_JoystickDeviceIndex = p_index;
	p_config->m_ChosenDevice = p_mode;
	p_config->m_Analog = 1;

	for (int i = 0; i < 9; i++) {
		p_config->m_JoystickButtonMappings[i].Kind = 0;
		p_config->m_KeyboardButtonMappings[i].Kind = 0;
	}

	for (int j = 0; j < 2; j++) {
		p_config->m_KeyboardAxisMappings[j].Kind = 0;
	}

	p_config->m_JoystickButtonMappings[5].Value = 1;
	p_config->m_JoystickButtonMappings[7].Value = 1;
	p_config->m_JoystickButtonMappings[8].Value = 1;
	p_config->m_JoystickButtonMappings[0].Value = 0;
	p_config->m_JoystickButtonMappings[1].Value = 3;
	p_config->m_JoystickButtonMappings[2].Value = 4;
	p_config->m_JoystickButtonMappings[8].Kind = 1;
	p_config->m_JoystickButtonMappings[3].Value = 6;
	p_config->m_JoystickButtonMappings[4].Value = 7;
	p_config->m_JoystickButtonMappings[6].Value = 2;
	p_config->m_JoystickButtonMappings[7].Kind = 2;

	if (p_index == 0) {
		p_config->m_KeyboardAxisMappings[0].Value = 0xcb;
		p_config->m_KeyboardAxisMappings[1].Value = 0xcd;
		p_config->m_KeyboardButtonMappings[0].Value = 0xc8;
		p_config->m_KeyboardButtonMappings[1].Value = 0x39;
		p_config->m_KeyboardButtonMappings[2].Value = 0xd0;
		p_config->m_KeyboardButtonMappings[3].Value = 2;
		p_config->m_KeyboardButtonMappings[4].Value = 3;
		p_config->m_KeyboardButtonMappings[5].Value = 4;
		p_config->m_KeyboardButtonMappings[6].Value = 5;
		p_config->m_KeyboardButtonMappings[7].Value = 6;
		p_config->m_KeyboardButtonMappings[8].Value = 7;
	}
	else {
		p_config->m_KeyboardAxisMappings[0].Value = 0x4b;
		p_config->m_KeyboardAxisMappings[1].Value = 0x4d;
		p_config->m_KeyboardButtonMappings[0].Value = 0x48;
		p_config->m_KeyboardButtonMappings[1].Value = 0x4c;
		p_config->m_KeyboardButtonMappings[2].Value = 0x50;
		p_config->m_KeyboardButtonMappings[3].Value = 0xd2;
		p_config->m_KeyboardButtonMappings[4].Value = 0xc7;
		p_config->m_KeyboardButtonMappings[5].Value = 0xc9;
		p_config->m_KeyboardButtonMappings[6].Value = 0xd3;
		p_config->m_KeyboardButtonMappings[7].Value = 0xcf;
		p_config->m_KeyboardButtonMappings[8].Value = 0xd1;
	}
}

// FUNCTION: LEGORACERS2 0x40a150
void cGameManager::SetHumanInputRecorded(cLegoRacer* p_racer, int p_value)
{
	if (p_racer->m_RacerID < 8) {
		pControllers[p_racer->m_RacerID]->RecordData = p_value;
	}
}


// FUNCTION: LEGORACERS2 0x40a170
void cGameManager::LoadEverPresentThings(int p_a)
{
	pFontManager->LoadFonts((eLegoFontMode) (p_a != 0));
	FixUpFonts();
	pSpecialCharManager->LoadTextures();
	pSecondaryManager->LoadSounds(p_a);
	gTheGameManager.pOverlayTextureManager->LoadTextBoxTextures();
	pMenuManager->ModeInitialise((eMenuMode) (p_a == 0));
}

// FUNCTION: LEGORACERS2 0x40a1d0
void cGameManager::DestroyEverPresentThings(int p_a)
{
	pMenuManager->ModeShutDown((eMenuMode) (p_a == 0));
	gTheGameManager.pOverlayTextureManager->RemoveTextBoxTextures();
	pSecondaryManager->RemoveSounds();
	pSpecialCharManager->UnloadTextures();
	pFontManager->DestroyFonts((eLegoFontMode) (p_a != 0));
}

// FUNCTION: LEGORACERS2 0x40a230
void cGameManager::FixUpFonts()
{
	pMenuManager->FixUpFonts();
	Tools.pScreenPrinter->FixUpFonts();
}

// FUNCTION: LEGORACERS2 0x40a250
void cGameManager::CachePlayerExpressions(int p_player)
{
	int id = gpRaceData->RacerData[LocalRacer()].Character.FaceID; // PLUS
	if (PlusCheats::Alien(LocalRacer())) {
		return; // PLUS
	}
	if (id >= 0) {
		for (int i = 0; i < 8; i++) {
			pBodypartManager->CacheFace(id, i, p_player);
		}
	}
}

// FUNCTION: LEGORACERS2 0x40a290
void cGameManager::PlayMusic(eMusicType p_track, int p_fade)
{
	if (!HasCommandLineSwitch("/nomusic") && !NetResim()) { // PLUS: not again in a tick run again
		cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
		sFileName path;
		char* base = "";
		GetLR2DirectoryPath(&base, 0);

		const char* track;
		switch (p_track) {
		case tMusicWorld:
		case tMusicWorld2:
			switch (gpRaceData->WorldID) {
			case tWorldArctic:
				track = "arctic";
				break;
			case tWorldDino:
				track = "dino";
				break;
			case tWorldMars:
				track = "mars";
				break;
			case tWorldXalax:
				track = "xalax";
				break;
			default:
				track = "sandybay";
			}
			break;
		case tMusicBonus:
			track = "bonus";
			break;
		default:
			track = "menu";
		}

		sprintf(path.Name, "%sgame data\\music\\%s", base, track);
		sound->CdStopTrack();
		sound->CdSetStreamingMusic(path.Name, 1);
		if (p_fade > 0) {
			sound->CdPlayTrack(p_fade);
		}

		float volume = gpGameData->m_MusicVolume;
		sound->CdSetVol(volume, volume);
	}
}

// FUNCTION: LEGORACERS2 0x40a3b0
void cGameManager::StopMusic()
{
	cSoundInterface::GetSoundSystem(1)->CdStopTrack();
}

// FUNCTION: LEGORACERS2 0x40a3d0
void cGameManager::SetDefaultPlayerNames()
{
	wchar_t* text;

	pLocalisationStringsManager->GetString(0x391, text);
	GameData.SetPlayerName(sPlayerName(text), 0);
	pLocalisationStringsManager->GetString(0x392, text);
	GameData.SetPlayerName(sPlayerName(text), 1);
}

// FUNCTION: LEGORACERS2 0x40a440
void cGameManager::PlayBootVideos()
{
	m_BootVideosPlayed = 1;

	const char* paths[3];
	paths[0] = "Game Data\\Movies\\LEGO splash.mpg";
	paths[1] = "Game Data\\Movies\\ATD splash.mpg";
	paths[2] = "Game Data\\Movies\\LR2 splash.mpg";
	char* base = "";
	GetLR2DirectoryPath(&base, 0);

	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	if (!sound->IsSuspended()) {
		sound->Suspend();
	}

	cGmMoviePlayer* player = GetVideoPlayer();
	sFileName path;
	int i;
	const char** name;
	// PORT: "/skipintro" leaves the three boot videos out.
	int count = HasCommandLineSwitch("/skipintro") ? 0 : 3;
	for (i = 0, name = paths; i < count; i++, name++) {
		sprintf(path.Name, "%s%s", base, *name);
		player->PlayVideo(path.Name, i != 0);
	}

	GetLoopTimeController()->ResetTimer(0);
	sound->Restore();
}

// FUNCTION: LEGORACERS2 0x40a540
int cGameManager::LanguageSetting(int p_set, int* p_language)
{
	// PORT: the registry calls are the platform layer's.
	if (p_set) {
		if (*p_language >= 0 && *p_language < 9) {
			return Platform::UserSetting(g_regKeyUser, g_regValueLanguage, p_language, 1);
		}
		return 0;
	}

	int value;
	if (Platform::UserSetting(g_regKeyUser, g_regValueLanguage, &value, 0)) {
		*p_language = value;
		if (value >= 0 && value < 9) {
			return 1;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x40a600
int cGameManager::GetLR2DirectoryPath(char** p_path, int p_cd)
{
	const char* name = g_regValueCDPath;
	if (!p_cd) {
		name = g_regValueMoviesPath;
		if (Platform::PathExists("Game Data\\Movies")) { // PLUS: the game's folder has its own: no disc for them
			return 0;
		}
	}

	if (!Platform::InstallSetting(g_regKeyMachine, name, g_installFolder, 0xff)) {
		return 0;
	}

	int length = strlen(g_installFolder); // PORT: at most 0xfd, which leaves room for the slash
	if (length > 0 && g_installFolder[length - 1] != '\\') {
		g_installFolder[length] = '\\';
		g_installFolder[length + 1] = 0;
	}

	*p_path = g_installFolder;
	return 1;
}

// FUNCTION: LEGORACERS2 0x40a6d0
int cGameManager::CheckCD()
{
	char* base;
	int ok = 0;

	if (gTheGameManager.GetLR2DirectoryPath(&base, 1)) {
		sFileName name;
		sprintf(name.Name, "%slanguage\\export.Swe", base);
		cFileCat::GetFileCat()->SetFlags(1, 1);
		if (cFile::FileExists(name.Name)) {
			if (GetPathDriveType(name.Name) == 4) {
				ok = 1;
			}
		}

		cFileCat::GetFileCat()->SetFlags(1, 0);
	}

	return ok;
}

// FUNCTION: LEGORACERS2 0x40a760
void cGameManager::SetUpLR2Path()
{
	char path[1024]; // PORT: was an sFileName
	GetUserDataPath(path, 1, sizeof(path));
	strcat(path, "\\Photos");
	SetScreenShotDirectory(path);
}

// Writes "<My Documents>\Games\LEGO Racers 2" to p_path, creating the two directories when p_create
// is set. 0x8005 is CSIDL_PERSONAL | CSIDL_FLAG_CREATE.
// FUNCTION: LEGORACERS2 0x40a7d0
void cGameManager::GetUserDataPath(char* p_path, int p_create, int p_size)
{
	// PORT: was SHGetFolderPathA. At most 41 characters follow, here and at the callers
	// ("\\Games\\LEGO Racers 2\\Saved Games\\GameSave"). The callers' buffers are no sFileName (0x80 bytes) as the
	// original's: a long Documents folder was cut and had no saves.
	Platform::UserPath(p_path, p_size - 41);
	strcat(p_path, "\\Games");
	if (p_create) {
		Platform::MakeDirectory(p_path);
	}

	strcat(p_path, "\\LEGO Racers 2");
	if (p_create) {
		Platform::MakeDirectory(p_path);
	}
}

// STAND-IN: the original's gamemgr .bss ends after GetWorldName's guard with an unreferenced guard byte
// (0x55e109) and an unreferenced 8-aligned 24-byte object (0x55e110-0x55e128): the storage of a function-local
// String24 in a function the linker discarded. Function, name and initialiser are invented (no PS2 counterpart).
String24& GetDefaultName()
{
	static String24 DefaultText("noname"); // name fitted to the .bss order
	return DefaultText;
}
