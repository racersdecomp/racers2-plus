#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Foyer/foyer.h"

#include "Engine/Input/Control Generic.h"
#include "Game Code/Foyer/Hotspots.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Game Control/Race Start.h"
#include "Engine/Objects/GenMobile.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Game Objects/Lego Racer.h" // cLegoRacer
#include "Game Code/Front End/Secondary Manager.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Utilities/screenprint.h"
#include "Game Code/Effects/Secondary Effects Manager.h"

#include "Engine/Collision/scInterface.h"
#include "Engine/Windows/Window Setup.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Game Control/Story Control.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Front End/Secondaries.h"

#include <stdio.h>
#include <string.h>


// The foyer target is the cutscene target (Scripted Event List.h), which forwards to the AI object.

// Static initialisers: 0x43a0e0 (2 pi, from maths.h), 0x43a100 (NoName), 0x43a120 - 0x43a1b0
// (float globals), 0x43a1e0 (the factory) and 0x43b1d0 (g_zeroVec). The matching jmp thunks
// (0x43a0d0 ...) are compiler generated.

// Unit-local constants (.rdata 0x530c60 - 0x530c78; 0x530c64 / 0x530c68 hold Speed Conversion.h's 2.2374 and 3.6, which
// no code of the original reads).

// GLOBAL: LEGORACERS2 0x541c0c
const char* ScriptNames[5] = {"jump short", "jump full", "go away", "no jump", "defeat bosses"};

// GLOBAL: LEGORACERS2 0x541c20
const char* ScriptNamePrefixes[5] = {"sandy", "arctic", "dino", "lom", "cc"};

// GLOBAL: LEGORACERS2 0x541c34
const char* ScriptNameDirs[5] = {"sandy island", "arctic", "adventurers", "mars", "carcraze"};

// GLOBAL: LEGORACERS2 0x541c48
const char* Triggers[4] = {"workmanchallenge", "postmanchallenge", "firemanchallenge",
									  "policemanchallenge"};

// Positions stands between Triggers and Racers: the strings of data initialisers are emitted in reverse declaration
// order, and the original has Racers's strings, then Positions's, then Triggers's (D14).

// Keep this float directly before Positions: the 1-based index into the name table compiles to an address
// relative to it, which the hook harness redirects by the object pointed at.
// GLOBAL: LEGORACERS2 0x530c78
const float c_foyerFadeDuration = 0.7f; // UNSURE-NAME

// Names for the jump point script paths (0x43aec0) and the characters (0x43b1f0), in .rdata.
// GLOBAL: LEGORACERS2 0x530c7c
const char* const Positions[8] = {"intro3_workman2pos", "default_workman2pos", "intro3_postmanpos",
									  "default_postmanpos", "intro3_firemanpos", "default_firemanpos",
									  "intro3_policemanpos", "default_policemanpos"};

// GLOBAL: LEGORACERS2 0x541c58
const char* Racers[4] = {"workman2", "postman", "fireman", "policeman"};

// Which character is where, by foyer state: (position name index, challenge visible) pairs.
// GLOBAL: LEGORACERS2 0x530c9c
const int AllStates[8][8] = {{0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}, {1, 0, 1, 0, 1, 0, 1, 0},
								 {2, 1, 0, 0, 0, 0, 0, 0}, {2, 1, 2, 1, 0, 0, 0, 0}, {2, 1, 2, 1, 2, 1, 0, 0},
								 {2, 1, 2, 1, 2, 1, 2, 1}, {2, 1, 2, 1, 2, 1, 2, 1}};

// GLOBAL: LEGORACERS2 0x56cb90
cRegisterFoyerStartPos RegisterFoyerStartPos = cRegisterFoyerStartPos("cFoyerStartPos");

// FUNCTION: LEGORACERS2 0x43a2b0
void cFoyerStartPos::InitialiseObject()
{
	if (gTheGameManager.pFoyerManager) {
		gTheGameManager.pFoyerManager->RegisterStartPos(this);
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x43a2d0
void cFoyerStartPos::ShutDownObject()
{
	if (gTheGameManager.pFoyerManager) {
		gTheGameManager.pFoyerManager->UnregisterStartPos(this);
	}

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x43a2f0
cFoyerManager::cFoyerManager(sInitFoyerManager* p_desc)
	: cObject(tGeneral, p_desc, 0), m_State(tFoyerStateNone), m_NextState(tFoyerStateNone), m_HotSpot(-1), m_pRacer(0), m_HasPos(0),
	  m_TeleportWorld(-1), m_ExploreMode(0), m_ExploreRequested(0), m_pScriptList(0), m_Script(-1)
{
	int i;
	for (i = 0; i < 13; i++) {
		m_HotSpots[i] = 0;
	}

	for (i = 0; i < 13; i++) {
		m_StartPos[i] = 0;
	}

	cEventList** jump = &m_Jumps[0][0];
	for (i = 0; i < 25; i++) {
		jump[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x43a390
// cFoyerManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x43a3b0
cFoyerManager::~cFoyerManager()
{
}

// FUNCTION: LEGORACERS2 0x43a3c0 FOLDED
void cFoyerManager::InitialiseObject()
{
	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x43a3d0
void cFoyerManager::Begin()
{
	m_State = tFoyerStateStart;
	m_ExploreMode = m_ExploreRequested;
	m_ExploreRequested = 0;
	gTheGameManager.pSecondaryEffectsManager->FadeScreen(2, c_foyerFadeDuration);
}

// FUNCTION: LEGORACERS2 0x43a410
void cFoyerManager::RegisterHotSpot(const cFoyerHotSpot* p_spot)
{
	m_HotSpots[p_spot->m_Index] = (cFoyerHotSpot*) p_spot;
}

// FUNCTION: LEGORACERS2 0x43a420
void cFoyerManager::UnregisterHotSpot(const cFoyerHotSpot* p_spot)
{
	m_HotSpots[p_spot->m_Index] = 0;
}

// FUNCTION: LEGORACERS2 0x43a440
void cFoyerManager::RegisterStartPos(const cFoyerStartPos* p_pos)
{
	int slot = p_pos->m_Slot;
	if (slot >= 0 && slot < 13) {
		m_StartPos[slot] = (cFoyerStartPos*) p_pos;
	}
}

// FUNCTION: LEGORACERS2 0x43a460
void cFoyerManager::UnregisterStartPos(const cFoyerStartPos* p_pos)
{
	int slot = p_pos->m_Slot;
	if (slot >= 0 && slot < 13) {
		m_StartPos[slot] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x43a480
int cFoyerManager::UpdateObject(float p_time)
{
	switch (m_State) {
	case tFoyerStateStart: {
		m_HotSpot = -1;
		int slot;
		if (gpRaceData->AdventureMode != 0 && m_ExploreMode == 0) {
			slot = gTheGameManager.pStoryManager->m_FoyerStartSlot;
		}
		else {
			slot = tFoyerHotSpotJumpPoint;
		}

		cFoyerStartPos* start = m_StartPos[slot];
		m_pRacer->SetPosition(start->m_Pos, 1);
		m_pRacer->SetOrientation(start->m_Rot, 1);
		gTheGameManager.pHUDManager->GetHUDForRacer(m_pRacer);
		SetTargetPos(1);
		m_pScriptList = 0;
		cStoryManager* save = gTheGameManager.pStoryManager;
		int scene = save->GetJumpPointScript(gpRaceData->WorldID);
		m_Script = scene;
		if (scene != -1) {
			if (scene == tFoyerScriptIntro) {
				m_pScriptList = cEventList::GetEventList("foyer_intro");
			}
			else if (scene == tFoyerScriptWorldCompleted) {
				m_pScriptList = cEventList::GetEventList("world_completed");
			}
			else {
				m_pScriptList = cEventList::GetEventList(SandyStoryScriptNames[scene].Name);
			}
			if (m_pScriptList) {
				m_pScriptList->Activate(m_pRacer, 1);
				m_State = tFoyerStateScript;
				SetTargetPos(0);
			}
			else {
				m_Script = -1;
			}
		}

		if (m_pScriptList == 0) {
			m_State = tFoyerStateIdle;
		}

		cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
		gTheGameManager.PlayMusic(tMusicFoyer, 1);
		gpInputSystem->SwitchAllForceFeedback(1);
		SetBossGate();
		if (gpRaceData->WorldID == tWorldSandyBay) {
			SetChallengePositions(gTheGameManager.pStoryManager->m_StoryScript);
		}

		GetLoopTimeController()->ResetTimer(0);
		return 1;
	}
	case tFoyerStateIdle: {
		int spot = -1;
		for (int i = 0; i < 13; i++) {
			if (m_HotSpots[i]) {
				if (m_HotSpots[i]->CheckObjectActivation(*(m_pRacer->GetPosition()))) {
					spot = m_HotSpots[i]->m_Index;
					break;
				}
			}
		}

		if (m_HotSpot != spot) {
			switch (spot) {
			case tFoyerHotSpotRace:
			case tFoyerHotSpotRace + 1:
			case tFoyerHotSpotRace + 2:
			case tFoyerHotSpotRace + 3:
			case tFoyerHotSpotBossRace: {
				cTrackLockData bits = gTheGameManager.pStoryManager->m_RaceBits;
				if (bits.IsTrackUnlocked(gpRaceData->WorldID, spot + 1) || gpRaceData->AdventureMode == 0) {
					GoToRace(spot + 1);
				}
				break;
			}
			case tFoyerHotSpotBonus:
				break;
			case tFoyerHotSpotBonus + 1:
				break;
			case tFoyerHotSpotBonus + 2:
				break;
			case tFoyerHotSpotJumpPoint: {
				int index = gTheGameManager.pStoryManager->GetStartOfFoyerScript(tWorldSandyBay);
				cEventList* scene = m_Jumps[0][index - tFoyerScriptJumpShort];
				if (scene) {
					scene->Activate(m_pRacer, 1);
					m_Script = index;
					m_pScriptList = scene;
					m_State = tFoyerStateScript;
					SetTargetPos(0);
				}
				break;
			}
			default:
				gTheGameManager.Tools.pScreenPrinter->ClearString(0);
			}
		}

		m_HotSpot = spot;
		return 1;
	}
	case tFoyerStateScript: {
		if (m_pScriptList->IsRunning()) {
			break;
		}

		cEventList* scene = m_pScriptList;
		m_pScriptList = 0;
		switch (m_Script) {
		case tStoryScriptWorkmanChallenge:
		case tStoryScriptPostmanChallenge:
		case tStoryScriptFiremanChallenge:
		case tStoryScriptPolicemanChallenge:
			GoToRace(m_Script - tStoryScriptWorkmanChallenge + 1);
			break;
		case tFoyerScriptJumpShort:
		case tFoyerScriptJumpFull: {
			int result = scene->m_Result;
			if (result == tEventListResultYes) {
				GoToWorld(m_HotSpot - tFoyerHotSpotJumpPoint);
			}
			else if (result == tEventListResultNo) {
				gTheGameManager.pStoryManager->AtJumpPointNotTeleporting();
				m_State = tFoyerStateIdle;
			}
			else {
				SetTargetPos(1);
				m_State = tFoyerStateIdle;
			}
			break;
		}
		case tFoyerScriptGoAway:
		case tFoyerScriptNoJump:
		case tFoyerScriptDefeatBosses:
			gTheGameManager.pStoryManager->AtJumpPointNotTeleporting();
			m_State = tFoyerStateIdle;
			break;
		default:
			m_State = tFoyerStateIdle;
			SetTargetPos(1);
			if (gpRaceData->WorldID == tWorldSandyBay) {
				SetChallengePositions(m_Script + 1);
			}
		}

		if (m_pScriptList == 0) {
			m_Script = -1;
			return 1;
		}
		break;
	}
	case tFoyerStateFade:
		if (gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->m_State == 0) {
			m_State = m_NextState;
			m_NextState = tFoyerStateNone;
			return 1;
		}
		break;
	case tFoyerStateStartRace: {
		EndFoyer();
		gpRaceData->RaceType = tRaceTypeAdventureRace;
		GetSecondaryManager()->SetRaceData();
		int next = gpRaceData->WorldID;
		gTheGameManager.GameState = tGSDestroyWorld;
		gTheGameManager.Waiting = 0;
		gTheGameManager.m_NextWorld = next;
		return 1;
	}
	case tFoyerStateTeleport:
		EndFoyer();
		gTheGameManager.pStoryManager->TeleportToWorld(m_TeleportWorld);
		m_TeleportWorld = -1;
		return 1;
	case tFoyerStateStartBonus: {
		EndFoyer();
		gpRaceData->RaceType = tRaceTypeBonusGame;
		GetSecondaryManager()->SetRaceData();
		int next = gpRaceData->WorldID;
		gTheGameManager.GameState = tGSDestroyWorld;
		gTheGameManager.Waiting = 0;
		gTheGameManager.m_NextWorld = next;
		return 1;
	}
	case tFoyerStatePrompt: {
		unsigned int buttons = GetSecondaryManager()->pControls->ReadButtons() & 0x202;
		m_Countdown = m_Countdown - p_time;
		if (m_Countdown < 0.0f || buttons != 0) {
			gTheGameManager.pNPCTextManager->RemoveNPCText();
			FreezePlayers(0);
			m_State = tFoyerStateIdle;
		}
		break;
	}
	case tFoyerStateQuit:
		EndFoyer();
		if (gTheGameManager.pStoryManager->ChangingCar()) { // PLUS
			m_ExploreRequested = m_ExploreMode;
			gTheGameManager.pStoryManager->GoToCars();
			return 1;
		}
		if (m_ExploreMode == 0 && m_ExploreRequested == 0) {
			gTheGameManager.GameState = tGSDestroyWorld;
			gTheGameManager.Waiting = 0;
			return 1;
		}

		int next = gpRaceData->WorldID;
		gTheGameManager.GameState = tGSDestroyWorld;
		gTheGameManager.Waiting = 0;
		gTheGameManager.m_NextWorld = next;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x43aa60
void cFoyerManager::EndFoyer()
{
	gTheGameManager.StopMusic();
	gpInputSystem->SwitchAllForceFeedback(0);
	m_pRacer->FreezePlayer(1);
	gTheGameManager.pHUDManager->ClearAllHUDs();
	gTheGameManager.DestroyFoyer();
	m_State = tFoyerStateNone;
}

// FUNCTION: LEGORACERS2 0x43aab0
void cFoyerManager::QuitFoyer()
{
	DoScreenFade(tFoyerStateQuit);
}

// FUNCTION: LEGORACERS2 0x43aac0
void cFoyerManager::GoToWorld(int p_a)
{
	m_State = tFoyerStateTeleport;
	m_TeleportWorld = p_a;
	gTheGameManager.pStoryManager->m_FoyerStartSlot = gpRaceData->WorldID + tFoyerHotSpotJumpPoint;
}

// FUNCTION: LEGORACERS2 0x43aaf0
void cFoyerManager::GoToRace(int p_raceNumber)
{
	gpRaceData->TrackID = p_raceNumber;
	if (gpRaceData->WorldID) {
		DoScreenFade(tFoyerStateStartRace);
		gTheGameManager.pStoryManager->m_FoyerStartSlot = p_raceNumber - 1;
	} else {
		m_State = tFoyerStateStartRace;
		gTheGameManager.pStoryManager->m_FoyerStartSlot = p_raceNumber - 1;
	}
}

// FUNCTION: LEGORACERS2 0x43ab40
void cFoyerManager::GoToBonus(int p_a, int p_b)
{
	gpRaceData->TrackID = p_a + 1;
	DoScreenFade(tFoyerStateStartBonus);
	gTheGameManager.pStoryManager->m_FoyerStartSlot = p_b + tFoyerHotSpotBonus;
}

// FUNCTION: LEGORACERS2 0x43ab70
void cFoyerManager::DoScreenFade(eFoyerStateType p_nextState)
{
	m_State = tFoyerStateFade;
	m_NextState = p_nextState;
	gTheGameManager.pSecondaryEffectsManager->FadeScreen(3, c_foyerFadeDuration);
}

// FUNCTION: LEGORACERS2 0x43aba0
void cFoyerManager::FreezePlayers(int p_freeze)
{
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		m_pRacer->FreezePlayer(p_freeze);
	}

	SetTargetPos(p_freeze == 0);
}

// FUNCTION: LEGORACERS2 0x43abf0
int cFoyerManager::GetTargetPos(Vector& p_out)
{
	if (!m_HasPos) {
		return 0;
	}

	p_out = m_Pos;
	return 1;
}

// FUNCTION: LEGORACERS2 0x43ac30
void cFoyerManager::SetTargetPos(int p_a)
{
	int other;
	eStoryScript script;
	if (gpRaceData->AdventureMode != 0 && m_ExploreMode == 0) {
		if (p_a != 0) {
			m_HasPos = 1;
			gTheGameManager.pStoryManager->GetFoyerTarget(script, other);
			if (script != tStoryScriptNone) {
				SetFoyerTargetTrigger(script);
				return;
			}

			if (other != -1) {
				SetFoyerTargetHotSpot((eFoyerHotSpotType) other);
				return;
			}
		}

		m_HasPos = 0;
	}
}

// FUNCTION: LEGORACERS2 0x43acb0
void cFoyerManager::SetFoyerTargetTrigger(int p_index)
{
	if (p_index >= 0 && p_index <= 6) {
		cPositionalObj* object = (cPositionalObj*) cObject::GetcObject(SandyStoryScriptNames[p_index], 1, 0);
		if (object) {
			m_Pos = object->m_Pos;
			m_HasPos = 1;
		} else {
			m_HasPos = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x43ad10
void cFoyerManager::SetFoyerTargetHotSpot(eFoyerHotSpotType p_index)
{
	cFoyerHotSpot* spot = m_HotSpots[p_index];
	if (spot) {
		m_Pos = spot->m_Pos;
		m_HasPos = 1;
	} else {
		m_HasPos = 0;
	}
}

// FUNCTION: LEGORACERS2 0x43ad60
void cFoyerManager::LoadJumpPointScripts(int p_set)
{
	int count = p_set ? 1 : 5;
	sFileName name;
	for (int i = 0; i < count; i++) {
		if (i != p_set) {
			int jumpCount = 1;
			if (p_set == 0) {
				jumpCount = 5;
				if (i != 4) {
					jumpCount = 4;
				}
			}

			for (int j = 0; j < jumpCount; j++) {
				GetJumpPointScriptFileName(name, p_set, i, j);
				m_Jumps[i][j] = cEventList::Create(name);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x43ae20
void cFoyerManager::DestroyJumpPointScripts(int p_set)
{
	sFileName name;
	int setCount = p_set ? 1 : 5;
	for (int i = setCount - 1; i >= 0; i--) {
		if (i != p_set) {
			for (int j = 4; j >= 0; j--) {
				if (m_Jumps[i][j]) {
					GetJumpPointScriptFileName(name, p_set, i, j);
					cEventList::Destroy(name);
					m_Jumps[i][j] = 0;
				}
			}
		}
	}
}

// Builds the path of the jump point script for a world, area and jump kind.
// FUNCTION: LEGORACERS2 0x43aec0
void cFoyerManager::GetJumpPointScriptFileName(sFileName& p_out, int p_set, int p_world, int p_jump)
{
	char levelName[0x40];
	if (HasCommandLineSwitch("/levelname")) {
		GetCommandLineSwitchString("/levelname", levelName, 0x40);
		if (strcmp(levelName, "geoff#\\default world") == 0) {
			sprintf(p_out.Name, "Game Data\\scripts\\%s\\Default Jump Point\\%s %s.txt", ScriptNameDirs[p_set],
					ScriptNamePrefixes[p_world], ScriptNames[p_jump]);
			return;
		}
	}

	sprintf(p_out.Name, "Game Data\\scripts\\%s\\Jump Point\\%s %s.txt", ScriptNameDirs[p_set], ScriptNamePrefixes[p_world],
			ScriptNames[p_jump]);
}

// FUNCTION: LEGORACERS2 0x43afb0
void cFoyerManager::NotifyScriptHasStarted(int p_trigger)
{
	if (p_trigger != -1) {
		m_pScriptList = cEventList::GetEventList(SandyStoryScriptNames[p_trigger].Name);
		if (m_pScriptList) {
			m_Script = p_trigger;
			m_State = tFoyerStateScript;
			SetTargetPos(0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x43b000
void cFoyerManager::ActivateJumpPointScript(int p_world)
{
	int trigger = gTheGameManager.pStoryManager->GetStartOfFoyerScript(p_world);
	cEventList* cutscene = m_Jumps[p_world][trigger - tFoyerScriptJumpShort];
	if (cutscene) {
		if (!cutscene->IsRunning()) {
			cutscene->Activate(m_pRacer, 1);
			m_Script = trigger;
			m_pScriptList = cutscene;
			m_State = tFoyerStateScript;
			SetTargetPos(0);
			m_HotSpot = p_world + tFoyerHotSpotJumpPoint;
		}
	}
}

// FUNCTION: LEGORACERS2 0x43b070
void cFoyerManager::SetBossGate()
{
	if (gpRaceData->WorldID != tWorldSandyBay && m_ExploreMode == 0) {
		cStoryManager* save = gTheGameManager.pStoryManager;
		cObject* barrier = cObject::GetcObject(String24("boss_barrier"), 0, 0);
		cObject* barrier2 = cObject::GetcObject(String24("boss_barrier2"), 0, 0);
		if (save->m_RaceBits.IsTrackUnlocked(gpRaceData->WorldID, 5)) {
			if (barrier) {
				barrier->GetControl().SetRenderSleep(1);
				cCollisionSystem::DisableCollisions(barrier->pPhysicsObject->GetCollisionObject());
			}

			if (barrier2) {
				barrier2->GetControl().SetRenderSleep(0);
				cCollisionSystem::EnableCollisions(barrier2->pPhysicsObject->GetCollisionObject());
			}
		} else {
			if (barrier2) {
				barrier2->GetControl().SetRenderSleep(1);
				cCollisionSystem::DisableCollisions(barrier2->pPhysicsObject->GetCollisionObject());
			}

			if (barrier) {
				barrier->GetControl().SetRenderSleep(0);
				cCollisionSystem::EnableCollisions(barrier->pPhysicsObject->GetCollisionObject());
			}
		}
	}
}

// PS2 foyer.cpp Hidden: where an unused challenge racer is parked.
// GLOBAL: LEGORACERS2 0x56cb80
const sFoyerVec3Zero Hidden;

// FUNCTION: LEGORACERS2 0x43b1f0
void cFoyerManager::SetChallengePositions(int p_state)
{
	const int* entry = AllStates[p_state];
	for (int i = 0; i < 4; i++) {
		cGeneralMobile* character = (cGeneralMobile*) cObject::GetcObject(String24(Racers[i]), 1, 0);
		cObject* challenge = cObject::GetcObject(String24(Triggers[i]), 1, 0);
		int slot = entry[i * 2];
		if (slot != 0) {
			// The name table Positions starts one entry after c_foyerFadeDuration; the entry is never 0 here (1-based).
			// Index the table itself, not &c_foyerFadeDuration: the standalone exe has no table after its float.
			String24 name(Positions[slot + i * 2 - 1]);
			cDirectionalObj* spot = (cDirectionalObj*) cObject::GetcObject(name, 1, 0);
			character->SetPosition(spot->m_Pos);
			character->SetOrientation(spot->m_Rot);
		} else {
			character->SetPosition(Hidden);
		}

		unsigned int hidden = entry[i * 2 + 1] == 0;
		challenge->GetControl().SetUpdateSleep(hidden);
	}

	if (p_state == tStoryScriptIntro2) {
		cStoryManager* story = gTheGameManager.pStoryManager;
		if (story->m_RaceBits.HasWorldBeenVisited(tWorldSandyBay)) {
			cEventList* scene = cEventList::GetEventList("intro");
			cGeneralMobile* node = (cGeneralMobile*) scene->GetActorSkeleton(1);
			cDirectionalObj* spot = (cDirectionalObj*) cObject::GetcObject(String24("intro2_sparkypos"), 1, 0);
			node->SetPosition(spot->m_Pos);
			node->SetOrientation(spot->m_Rot);
		}
	}
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cFoyerManager::FollowTheArrow is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cFoyerManager::FollowTheArrow()
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++;
}
