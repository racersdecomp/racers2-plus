#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "Game Code/Overlay/Font.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "Game Code/Game Control/Battle Control.h"

#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Cinematics/CinematicDirector.h"
#include "Engine/Input/Control Generic.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Engine/Core/Debug Handling.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Game Code/Effects/Screen Fades.h"
#include "Game Code/Network/Network Control.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Story Control.h"
#include "Engine/Objects/GenMobile.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Game Control/Demo Mode.h"
#include "Game Code/Overlay/hud.h"
#include "Engine/Core/maths.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Engine/Core/Random.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Objects/LapTimer.h"
#include "Engine/Windows/Window Setup.h"

// Static initialisers: 0x40b8d0 (2 pi, from maths.h), 0x40b8f0, 0x40b920, 0x40b950 (the "noname"
// name), 0x40b970 and 0x40b9a0 (constants derived from the unit's own values).

// GLOBAL: LEGORACERS2 0x52f734
const float g_k0x52f734 = 0.03f;
// GLOBAL: LEGORACERS2 0x52f738
const float g_k0x52f738 = 3.0f;
// GLOBAL: LEGORACERS2 0x52f73c
const float g_k0x52f73c = 1.0f;

// The vtable of cRaceManager (0x52f740) comes between these two groups of constants.

const float g_k0x52f794 = 60.0f;
const float g_k0x52f7a0 = 1.1f;
// External linkage: Weapon Slizer.cpp's angle table reads this constant. A plain namespace-scope const is
// file-local in C++, so that reference used to resolve to a zero autostub.


inline cCheckPointObjectInfo* GetRaceState(int p_index)
{
	return gpRaceData->GetRacer(p_index)->m_pRaceProgress;
}

// The best race time of car p_index.
inline float GetRaceTime(int p_index)
{
	float t = GetRaceState(p_index)->pTimer->PreviousLapTime;
	return t;
}

// FUNCTION: LEGORACERS2 0x40b9c0
cRaceManager::cRaceManager(sInitRaceManager* p_desc)
	: cObject(tGeneral, p_desc, 0), m_Time(0), m_IsReplay(0), m_pCheckPointSupervisor(0), m_pStartOfRace(0), m_State(tRaceManagerStateEnded), m_SinceWinner(-1.0f)
{
}

// SYNTHETIC: LEGORACERS2 0x40ba10
// cRaceManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x40ba30
cRaceManager::~cRaceManager()
{
}

// FUNCTION: LEGORACERS2 0x40ba40
void cRaceManager::InitialiseObject()
{
	cObject::InitialiseObject();
	sInitStartOfRace desc(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("Start of Race Manager"), &String24("")));
	m_pStartOfRace = new cStartOfRace(&desc);
	m_pStartOfRace->InitialiseObject();
	cObjectControl& flags = m_pStartOfRace->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	flags.SetNoAutoDelete(1);
}

// FUNCTION: LEGORACERS2 0x40baf0
void cRaceManager::ShutDownObject()
{
	if (m_pStartOfRace) {
		m_pStartOfRace->ShutDownObject();
		if (m_pStartOfRace) {
			delete m_pStartOfRace;
		}

		m_pStartOfRace = 0;
	}

	cObject::ShutDownObject();
}

// The first five dwords of a record (the name).
// FUNCTION: LEGORACERS2 0x40bb20
int cRaceManager::UpdateObject(float p_time)
{
	int i;
	int count;

	m_Time = FSUM(p_time, m_Time);

	switch (m_State) {
	case tRaceManagerStateStart: {
		float fade = g_k0x52f73c;
		gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeIn, fade);
		cCheckPointSupervisor* cps = m_pCheckPointSupervisor;
		sRaceData* gs = gpRaceData;
		int loop = gs->RaceType == tRaceTypeTimeAttack;
		cps->m_Laps = gs->NumberOfLaps;
		cps->m_Loop = loop;
		m_pWinner = 0;
		m_SinceWinner = -1.0f; // PLUS
		// The mode as an if/else local: `(m_isReplay != 0) + 1` in the
		// argument is a local round-robin temp and turns the scratch registers of this block.
		int mode;
		if (m_IsReplay != 0) {
			mode = 2;
		}
		else {
			mode = 1;
		}
		gTheReplayChecker.SetMobileReplayCheckerMode(mode);
		if (HasCommandLineSwitch("/loadcontroldata")) {
			gpControlInterface->LoadController(0, sFileName("ControlData.dat").Name);
			m_IsReplay = 1;
		}

		if (m_IsReplay == 0 && gpRaceData->RaceType == tRaceTypeAdventureRace) {
			gTheGameManager.pStoryManager->SetStoryRaceDifficulty();
		}

		int v = m_IsReplay;
		GetLoopTimeController()->ResetTimer(v);
		gTheGameManager.ReinitialiseObjectsAndManagers();
		SetCinematicsEnabled(m_IsReplay != 0 || gpRaceData->RaceType == tRaceTypeDemo);

		if (gpRaceData->GameType == tGameTypeNetwork) {
			gpNetworkManager->SetBroadcastingControlData(1);
		}

		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			gTheGameManager.SetHumanInputRecorded(gpRaceData->m_pRacer[i], m_IsReplay == 0);
			gpRaceData->GetRacer(i)->SetIgnoreControllerInputs(0);
		}

		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			if (gpRaceData->GetRacer(i)->GetRacerControl() == tRacerControlHuman &&
				(NetLocalRacer() < 0 || i == NetLocalRacer())) { // PLUS
				gTheGameManager.pHUDManager->GetHUDForRacer(gpRaceData->m_pRacer[i]);
			}
		}

		cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
		gTheGameManager.PlayMusic(tMusicWorld, (gpRaceData->TrackID != 5 ? -2 : 0) + 3);
		cStartOfRace* lights = m_pStartOfRace;
		lights->m_State = tStartOfRaceStateBegin;
		lights->m_Time = 0;
		m_State = tRaceManagerStateCountdown;
		m_Time = 0;
		m_pCheckPointSupervisor->ResetTimers();
		v = m_IsReplay;
		GetLoopTimeController()->ResetTimer(v);
		return 1;
	}
	case tRaceManagerStateCountdown:
		if (m_pStartOfRace->m_State == tStartOfRaceStateGo) {
			if (m_IsReplay == 0 && gpRaceData->RaceType != tRaceTypeDemo) {
				gpInputSystem->SwitchAllForceFeedback(1);
			}

			m_pCheckPointSupervisor->ResetTimers();
			m_pCheckPointSupervisor->StartTimers();
			m_State = (gpRaceData->RaceType == tRaceTypeDemo) + 2; // Racing, or Demo when 1: arithmetic, enumerator form changes the codegen
			m_Time = 0;
			gTheGameManager.PlayMusic(tMusicWorld, (gpRaceData->TrackID != 5 ? -2 : 0) + 4);
			return 1;
		}
		break;
	case tRaceManagerStateRacing: {
		AdjustDynamicCatchup();
		sRaceData* gs = gpRaceData;
		if (gs->RaceType == tRaceTypeTimeAttack && (GetRaceState(0)->GetStateFlags() & 4) != 0) {
			float time = GetRaceTime(0);
			sBestTime* entry = gpGameData->m_BestTimes.GetBestLapTime(gs->WorldID, gs->TrackID, cBestTimes::Apart()); // PLUS: Apart
			float best = entry->Time;
			if (best < 0.0f || time < best) {
				sBestTime copy(gpGameData->m_PlayerName[0], time);
				gpGameData->m_BestTimes.SetBestLapTime(gpRaceData->WorldID, gpRaceData->TrackID, copy, cBestTimes::Apart());
			}
		}

		count = 0;
		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			cLegoRacer* racer = gpRaceData->GetRacer(i);
			if (racer->GetRacerControl() == tRacerControlHuman || racer->GetRacerControl() == tRacerControlNetwork) {
				cCheckPointObjectInfo* state = racer->m_pRaceProgress;
				if (state->GetLap() > state->GetNumLaps()) {
					if ((GetNetworkControl()->m_ServerState >= 7 && GetNetworkControl()->m_ServerState < 10) ||
						(GetNetworkControl()->m_ClientState >= 9 && GetNetworkControl()->m_ClientState < 12)) {
						GetNetworkControl()->NetworkRacerFinished(racer->GetPlayerId());
					}
					else {
						gTheGameManager.SetHumanInputRecorded(racer, 0);
						racer->SetRacerControl(tRacerControlComputer);
						if (m_SinceWinner < 0.0f) { // PLUS
							m_SinceWinner = 0.0f;
						}
					}
				}
				else {
					count++;
				}
			}
			else if (racer->m_Mode == tRacerModeCutScene) {
				count++;
			}
		}

		// PLUS: online the others have a limited time once the first is in; who is still on the way then keeps his place.
		if (count != 0 && m_SinceWinner >= 0.0f && NetFinishLimit() > 0.0f) {
			m_SinceWinner += p_time;
			if (m_SinceWinner >= NetFinishLimit()) {
				for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
					if (gpRaceData->GetRacer(i)->GetRacerControl() == tRacerControlHuman) {
						gpRaceData->GetRacer(i)->SetRacerControl(tRacerControlComputer);
					}
				}
				count = 0;
			}
		}

		if (count != 0) {
			if (m_IsReplay == 0) {
				return 1;
			}

			if (gTheGameManager.pSecondaryManager->GetButtonPressed(0xffffffff) == 0) {
				return 1;
			}

			if (gTheGameManager.pEndCredits != 0 && gTheGameManager.pEndCredits->m_Active != 0) {
				return 1;
			}
		}

		m_State = tRaceManagerStateFinishing;
		SetCinematicsEnabled(1);
		cInputManager* input = gpInputSystem;
		input->SwitchAllForceFeedback(0);
		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			gTheGameManager.SetHumanInputRecorded(gpRaceData->m_pRacer[i], 0);
		}

		if (HasCommandLineSwitch("/savecontroldata")) {
			gpControlInterface->SaveController(0, sFileName("ControlData.dat").Name);
		}

		if (m_IsReplay != 0) {
			gTheGameManager.pSecondaryManager->StartMenu(tMenuPostRace);
			m_State = tRaceManagerStatePostRaceMenu;
			m_Time = RS_ResultTime;
		}
		else {
			m_Time = 0;
			m_EndOfRaceScript = PriorToUpdatingCarUpgradeStatusDecideWhetherOrNotToPlayEndOfRaceScripts();
			m_pWinner = gTheGameManager.pSecondaryManager->InformRaceHasFinished();
		}

		if (gpRaceData->GameType == tGameTypeNetwork) {
			for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
				gpRaceData->GetRacer(i)->SetRacerControl(tRacerControlComputer);
				if (GetNetworkControl()->m_Mode == eNetControlModeServer) {
					m_State = tRaceManagerStateNetWaitEnd;
				}
			}

			return 1;
		}

		break;
	}
	case tRaceManagerStateCredits: {
		cCredits* list = gTheGameManager.pEndCredits;
		if (list != 0) {
			list->Start();
		}

		m_State = tRaceManagerStateStart;
		return 1;
	}
	case tRaceManagerStateDemo: {
		AdjustDynamicCatchup();
		int done = gTheGameManager.pSecondaryManager->GetButtonPressed(0xffffffff);
		int over = GetRaceState(0)->GetLap() > GetRaceState(0)->GetNumLaps();
		if (m_Time > 60.0f) {
			over = 1;
		}
		if (done != 0 || over != 0) {
			m_Time = 0;
			m_State = tRaceManagerStateDemoEnd;
			float fade = g_k0x52f738;
			gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeOut, fade);
			gTheGameManager.pDemoManager->Sleep();
			return 1;
		}

		break;
	}
	case tRaceManagerStateNetWaitEnd:
		AdjustDynamicCatchup();
		if (GetNetworkControl()->CanEndRace() != 0) {
			m_Time = 0;
			m_State = tRaceManagerStateFinishing;
			return 1;
		}

		break;
	case tRaceManagerStateFinishing:
		AdjustDynamicCatchup();
		if (m_Time >= RS_ResultTime) {
			if (gpRaceData->GameType == tGameTypeNetwork && GetNetworkControl()->m_Mode == eNetControlModeClient) {
				m_State = tRaceManagerStatePostRaceMenu;
				m_IsReplay = 0;
				m_Time = 0;
				return 1;
			}

			m_State = tRaceManagerStatePostRaceWait;
			m_IsReplay = 0;
			m_Time = 0;
			return 1;
		}

		break;
	case tRaceManagerStatePostRaceWait:
		AdjustDynamicCatchup();
		if (CheckHumanRacersForButtonPress(-1) != 0) {
			if (m_IsReplay == 0) {
				AdjustDynamicDifficulty();
			}

			m_pEndOfRaceEvents = 0;
			if (m_pWinner != 0) {
				int ilm = m_pWinner->m_ControlType;
				m_pEndOfRaceEvents = GetEndOfRaceScript(ilm == tRacerControlHuman);
			}

			gTheGameManager.pHUDManager->ClearAllHUDs();
			if (m_pEndOfRaceEvents != 0) {
				StopRacersAndWeapons();
				m_pEndOfRaceEvents->Activate(gpRaceData->m_pRacer[0], 1);
				m_State = tRaceManagerStateEndScript;
				return 1;
			}

			gTheGameManager.pSecondaryManager->StartMenu(tMenuPostRace);
			SetCinematicsEnabled(0);
			m_State = tRaceManagerStatePostRaceMenu;
			return 1;
		}

		break;
	case tRaceManagerStateEndScript:
		if (m_pEndOfRaceEvents->IsRunning() == 0) {
			gTheGameManager.pHUDManager->ClearAllHUDs();
			for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
				cLegoRacer* racer = gpRaceData->GetRacer(i);
				racer->FreezePlayer(1);
				racer->SetIgnoreControllerInputs(1);
			}

			if (gTheGameManager.pStoryManager->DoINeedToPlayTheCredits() != 0) {
				RestartRace(1);
				return 1;
			}

			gTheGameManager.pSecondaryManager->StartMenu(tMenuPostRace);
			SetCinematicsEnabled(0);
			m_State = tRaceManagerStatePostRaceMenu;
			return 1;
		}

		break;
	case tRaceManagerStatePostRaceMenu:
		AdjustDynamicCatchup();
		return 1;
	case tRaceManagerStateDemoEnd:
		if (m_Time > g_k0x52f738) {
			QuitRace(1);
		}

		break;
	}

	return 1;
}

// Credits: creates the 159 texts. The original writes one statement per text (no table): the string
// id, the style (red headings, orange sub-headings, pale blue names) and the gap to the previous
// text (0.1 for headings, none for names). The first text sits at m_top.
// FUNCTION: LEGORACERS2 0x40c460
inline void cCredits::InitText()
{
	cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal];

	m_WindowMin = sPoint(0.0f, 0.0f);
	m_WindowMax = sPoint(1.0f, 1.0f);
	m_Top = 0.55f;

	sTextStringProps red;
	// the constructor already sets the clip window (PS2 stores it once per description)
	red.m_font = font;
	red.Position = sPoint(0.5f, 0.0f);
	red.Colour = cBGRA(0xff, 0x5a, 0x5a, 0xff);
	red.TextFlags = 9;
	red.Scale = 1.3f;
	red.WorkTime = 1.0f;
	red.Layer = 0;
	red.OverlayCamera = tOverlayCameraFull;

	sTextStringProps blue;
	blue.ClipWindow[0] = sPoint(0.0f, 0.0f);
	blue.ClipWindow[1] = sPoint(1.0f, 1.0f);
	blue.m_font = font;
	blue.Position = sPoint(0.5f, 0.0f);
	blue.Colour = cBGRA(0xc3, 0xc3, 0xff, 0xff);
	blue.TextFlags = 9;
	blue.Scale = 1.0f;
	blue.WorkTime = 1.0f;
	blue.Layer = 0;
	blue.OverlayCamera = tOverlayCameraFull;

	sTextStringProps orange;
	orange.ClipWindow[0] = sPoint(0.0f, 0.0f);
	orange.ClipWindow[1] = sPoint(1.0f, 1.0f);
	orange.m_font = font;
	orange.Position = sPoint(0.5f, 0.0f);
	orange.Colour = cBGRA(0xff, 0xa0, 0, 0xff);
	orange.TextFlags = 9;
	orange.Scale = 1.2f;
	orange.Layer = 0;
	orange.OverlayCamera = tOverlayCameraFull;

	sCreditsString* slot = &m_Items[0];
	slot->Create(0x248, &red, m_Top, 1);
	slot++;
	slot->Create(0x249, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x21d, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x24a, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x21c, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x295, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x224, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x24b, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x220, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x22c, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x223, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x21e, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x21f, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x225, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x24e, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x22d, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x24f, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x221, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x222, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x250, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x22a, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x251, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x229, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x22b, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x228, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x226, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x330, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3a9, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x252, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x227, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x253, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x26e, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x293, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x254, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x331, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x255, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x26f, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x256, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x332, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x25a, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x22e, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x25b, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x22f, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x25c, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x274, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x374, &red, 0.1f, 0);
	slot++;
	slot->Create(0x25d, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x275, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x25e, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x276, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x373, &red, 0.1f, 0);
	slot++;
	slot->Create(0x257, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x271, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x258, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x272, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x259, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x273, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x25f, &red, 0.1f, 0);
	slot++;
	slot->Create(0x267, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x27f, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3b7, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x3b8, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x32e, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x277, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x32f, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x27b, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x278, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x262, &red, 0.1f, 0);
	slot++;
	slot->Create(0x263, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x279, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x264, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x27a, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3ad, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3ba, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x380, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x265, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x27d, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x381, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x382, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3ae, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3af, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x266, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x3b9, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x27c, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x27e, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x383, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x384, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x385, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x386, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x387, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3b0, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3b1, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3b2, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3b3, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3b4, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x388, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x389, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3ab, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3ac, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x38a, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x38b, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x38c, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x38d, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x38e, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x268, &red, 0.1f, 0);
	slot++;
	slot->Create(0x37e, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x280, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x37f, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x341, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x376, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x281, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3b5, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x342, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x343, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x344, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x345, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x346, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3a6, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x269, &red, 0.1f, 0);
	slot++;
	slot->Create(0x377, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x282, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x378, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x283, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x26a, &red, 0.1f, 0);
	slot++;
	slot->Create(0x379, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x284, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x37a, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x285, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x37b, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x286, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x37c, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x287, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3a0, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x3a1, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x26b, &red, 0.1f, 0);
	slot++;
	slot->Create(0x37d, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x291, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3a4, &orange, 0.1f, 0);
	slot++;
	slot->Create(0x3a5, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x26c, &red, 0.1f, 0);
	slot++;
	slot->Create(0x28f, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x290, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x339, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x38f, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x288, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x289, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x28a, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x28b, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x28c, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x28d, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x28e, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x33a, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3a7, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3a8, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3c0, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3c1, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3bd, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3be, &blue, 0.0f, 0);
	slot++;
	slot->Create(0x3bf, &blue, 0.0f, 0);

	m_Count = &slot[1] - m_Items; // slot is the last text
	if (m_Count > 180) {
		Fatal("Too Many Strings in credits.");
	}

	float fps = (float) (int) cAtomPhysics::PhysicsFPS;
	sCreditsString* last = &m_Items[m_Count - 1];
	m_ScrollStep = FNEG(FDIV(FSUM(last->GetBottom(), 0.5f), (fps * 120.0f)));
}

// Creates a text: p_flag 0 puts it p_delta below the previous entry's text, otherwise p_delta below
// the description's own position.
// FUNCTION: LEGORACERS2 0x40e360
inline void sCreditsString::Create(int p_id, const sTextStringProps* p_desc, float p_delta, int p_flag)
{
	sPoint pos = p_desc->Position;
	if (p_flag == 0) {
		pos.m_Y = this[-1].GetBottom() + p_delta;
	}
	else {
		pos.m_Y += p_delta;
	}

	m_pText = gOverlayManager.GetTextString(*p_desc, p_id);
	FitToScreenWidth();
	m_pText->SetText(p_id, 9, 0);
	if (m_pText != 0) {
		m_pText->SetVisibility(0);
		m_pText->SetPosition(pos, -1);
	}
}

// FUNCTION: LEGORACERS2 0x40e430
inline float sCreditsString::GetBottom()
{
	if (m_pText == 0) {
		return 0.0f;
	}

	return m_pText->GetStringHeight() + m_pText->Desc.Position.m_Y;
}

// FUNCTION: LEGORACERS2 0x40e450
inline void sCreditsString::FitToScreenWidth()
{
	if (m_pText != 0) {
		float width = m_pText->StringWidth;
		if (width > 0.9f) {
			m_pText->SetScale((m_pText->GetScale() / width) * 0.9f);
		}
	}
}

// FUNCTION: LEGORACERS2 0x40e490
void cRaceManager::AdjustDynamicDifficulty()
{
	float best = 1e+11f;
	float lowSum = 0.0f;
	float highSum = 0.0f;
	int sets = 0;
	int bestPlayer = -1;
	int count = gpRaceData->NumberOfRacers;
	sInitRacerData* slot = gpRaceData->RacerData;
	int i;
	for (i = 0; i < count; i++, slot++) {
		cLapTimer* record = GetRaceState(i)->pTimer;
		if (slot->ControlType == tRacerControlHuman) {
			if (record->RaceTime.Frac + record->RaceTime.Sec < best) {
				// the time is read again through the new best player
				bestPlayer = i;
				best = GetRaceState(bestPlayer)->pTimer->RaceTime.Frac + GetRaceState(bestPlayer)->pTimer->RaceTime.Sec;
			}
		}
		else {
			int laps = record->NumLapTimes;
			float high = 0.0f;
			float low = 1e+11f;
			if (laps > 0) {
				sets++;
				for (int k = 0; k < laps; k++) {
					if (record->pLapTimes[k] > high) {
						high = record->pLapTimes[k];
					}

					if (record->pLapTimes[k] < low) {
						low = record->pLapTimes[k];
					}
				}

				lowSum = low + lowSum;
				highSum = highSum + high;
			}
		}
	}

	if (sets != 0) {
		cLapTimer* record = GetRaceState(bestPlayer)->pTimer;
		int laps = record->NumLapTimes;
		if (laps != 0) {
			float n = (float) sets;
			lowSum = lowSum / n;
			highSum = highSum / n;
			float sum = 0.0f;
			for (i = 0; i < record->NumLapTimes; i++) {
				sum = sum + record->pLapTimes[i];
			}

			float average = sum / (float) laps;
			float change = 0.0f;
			if (average < lowSum) {
				change = g_k0x52f734;
			}
			else if (average > highSum) {
				change = -g_k0x52f734;
			}

			gTheGameManager.pStoryManager->m_DifficultyOffset = change + gTheGameManager.pStoryManager->m_DifficultyOffset;
		}
	}
}

// FUNCTION: LEGORACERS2 0x40e640
void cRaceManager::AdjustDynamicCatchup()
{
	if (gpRaceData->CatchUp != 0) {
		int count = gpRaceData->NumberOfRacers;
		float high = -1.0f;
		float low = 99999.9f;
		int i;
		for (i = 0; i < count; i++) {
			cCheckPointObjectInfo* state = GetRaceState(i);
			float progress = (float) state->GetLap() + state->LapLinePos;
			if (progress > high) {
				high = progress;
			}

			if (progress < low) {
				low = progress;
			}
		}

		float mid = (low + high) * 0.5f;
		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			cLegoRacer* racer = gpRaceData->GetRacer(i);
			cCheckPointObjectInfo* state = racer->m_pRaceProgress;
			float diff = mid - ((float) state->GetLap() + state->LapLinePos);
			if (diff < -0.25f) {
				diff = -0.25f;
			}
			else if (diff > 0.25f) {
				diff = 0.25f;
			}

			racer->m_TorqueScale = diff * 0.8f + 1.1f;
		}
	}
}

// FUNCTION: LEGORACERS2 0x40e730
void cRaceManager::EndRace(int p_flag)
{
	int i;

	cCredits* list = gTheGameManager.pEndCredits;
	if (list != 0 && list->m_Active != 0) {
		sCreditsString* text = list->m_Items;
		int index;
		for (index = 0; index < list->m_Count; text++, index++) {
			text->m_pText->Free();
		}

		list->m_Active = 0;
		list->m_Count = 0;
	}

	cRandom::GetRandomWrapper()->m_CriticalEnabled = 0;
	gTheGameManager.pHUDManager->ClearAllHUDs();
	m_pCheckPointSupervisor->ResetCheckPointSystem();
	m_pStartOfRace->End();
	if (gpRaceData->GameType == tGameTypeNetwork) {
		gpNetworkManager->SetBroadcastingControlData(0);
	}

	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		cLegoRacer* racer = gpRaceData->GetRacer(i);
		racer->SetDefaultMode();
		gpRaceData->GetRacer(i)->FreezePlayer(1);
	}

	m_State = tRaceManagerStateEnded;
	gTheGameManager.pWeaponsManager->DeActivateAllWeapons();
	gTheGameManager.pEffectsManager->InitialiseObject();
	if (p_flag != 0) {
		gTheGameManager.DestroyTrack();
	}

	gTheGameManager.StopMusic();
}

// FUNCTION: LEGORACERS2 0x40e830
void cRaceManager::RestartRace(int p_a)
{
	m_IsReplay = p_a;
	Tour::ResetRace(); // PLUS
	EndRace(0);
	cSoundInterface::GetSoundSystem(1)->FlushCache(2);
	m_State = gTheGameManager.pStoryManager->DoINeedToPlayTheCredits() != 0 ? tRaceManagerStateCredits : tRaceManagerStateStart;
}

// FUNCTION: LEGORACERS2 0x40e870
void cRaceManager::NextRace(int p_world, int p_race, int p_c)
{
	if (p_c != -1) {
		gpRaceData->NumberOfLaps = p_c;
	}

	if (p_world == gpRaceData->WorldID && p_race == gpRaceData->TrackID) {
		RestartRace(0);
		return;
	}

	EndRace(1);
	gpRaceData->WorldID = p_world;
	gpRaceData->TrackID = p_race;
	gTheGameManager.m_NextWorld = p_world;
	gTheGameManager.GameState = tGSDestroyWorld;
	gTheGameManager.Waiting = 0;
}

// FUNCTION: LEGORACERS2 0x40e8e0
void cRaceManager::QuitRace(int p_a)
{
	int eight = m_State == tRaceManagerStatePostRaceMenu;
	EndRace(1);
	if (gpRaceData->RaceType == tRaceTypeAdventureRace) {
		if (eight && p_a != 0) {
			gTheGameManager.GameState = tGSDestroyWorld;
			gTheGameManager.Waiting = 0;
			return;
		}
		gpRaceData->RaceType = tRaceTypeFoyer;
		int world = gpRaceData->WorldID;
		gTheGameManager.GameState = tGSDestroyWorld;
		gTheGameManager.Waiting = 0;
		gTheGameManager.m_NextWorld = world;
		return;
	}
	gTheGameManager.GameState = tGSDestroyWorld;
	gTheGameManager.Waiting = 0;
}

// FUNCTION: LEGORACERS2 0x40e970
void cRaceManager::QuitRaceToBonus(int p_bonus)
{
	EndRace(1);
	gpRaceData->TrackID = p_bonus + 1;
	gpRaceData->RaceType = tRaceTypeBonusGame;
	int world = gpRaceData->WorldID;
	gTheGameManager.GameState = tGSDestroyWorld;
	gTheGameManager.Waiting = 0;
	gTheGameManager.m_NextWorld = world;
}

// PS2 cRaceManager::CheckHumanRacersForButtonPress: the same body as cBattleManager's, so the link shares it.
// FUNCTION: LEGORACERS2 0x406810 FOLDED
int cRaceManager::CheckHumanRacersForButtonPress(int p_mask)
{
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->RacerData[i].ControlType == tRacerControlHuman) {
			cControlData* input = gpRaceData->m_pRacer[i]->GetControlData(1);
			if (p_mask & ((input->m_Buttons[0] << 8) | input->m_Buttons[1])) {
				return 1;
			}
		}
	}

	return gTheGameManager.pSecondaryManager->GetButtonPressed(1);
}

// FUNCTION: LEGORACERS2 0x40e9c0
cEventList* cRaceManager::GetEndOfRaceScript(int p_won)
{
	if (gpRaceData->RaceType == tRaceTypeAdventureRace) {
		if (gpRaceData->WorldID == tWorldSandyBay || gpRaceData->TrackID == 5) {
			if (m_EndOfRaceScript != 0) {
				return cEventList::GetEventList(p_won ? "boss_win" : "boss_lose");
			}
		}
		else if (p_won != 0) {
			return cEventList::GetEventList("standard_win");
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x40ea20
int cRaceManager::PriorToUpdatingCarUpgradeStatusDecideWhetherOrNotToPlayEndOfRaceScripts()
{
	sRaceData* gs = gpRaceData;
	cStoryManager* save = gTheGameManager.pStoryManager;
	if (gs->AdventureMode != 0) {
		if (gs->WorldID == tWorldSandyBay) {
			return save->m_Unlocks.HasGoldenBrickRace(0, gs->TrackID) == 0;
		}

		if (gs->TrackID == 5) {
			if (save->HasBossBeenDefeated(gs->WorldID) != 0 && gpRaceData->WorldID != tWorldXalax) {
				return 0;
			}
		}
	}

	return 1;
}


// FUNCTION: LEGORACERS2 0x40ea80
void cRaceManager::StopRacersAndWeapons()
{
	gTheGameManager.pWeaponsManager->DeActivateAllWeapons();
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		cLegoRacer* racer = gpRaceData->GetRacer(i);
		racer->RepairRacer();
		racer->FreezePlayer(1);
		racer->SetPosition(Vector(0, 0, 0), 1);
	}
}

// FUNCTION: LEGORACERS2 0x40eb00
void cRaceManager::SetCinematicsEnabled(int p_enabled)
{
	int on = p_enabled != 0;
	cCinematicDirector* cine = cCinematicDirector::Instance();
	cine->SetViewportState(0, on);
	if (gpRaceData->GameType == tGameTypeSplitScreen && NetLocalRacer() < 0) { // PLUS
		cine->SetViewportState(1, on);
	}
}

// FUNCTION: LEGORACERS2 0x40eb40
void cRaceManager::LoadSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr()
{
	m_pStartOfRace->m_pLights->LoadStartSounds();
}

// FUNCTION: LEGORACERS2 0x40eb50
void cRaceManager::RemoveSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr()
{
	m_pStartOfRace->m_pLights->RemoveStartSounds();
}
