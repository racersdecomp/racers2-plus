#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Battle Control.h"
#include "Engine/Core/maths.h"

#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Input/Control Generic.h"
#include "Game Code/Overlay/HUD Widget.h" // cSecondaryManager, cCarDisplay
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Network/Network Control.h"
#include "Game Code/Overlay/hud.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Front End/Message Box.h"
#include "Game Code/Front End/Secondaries.h"

// Unit 0x405f50 - 0x4069c0: the Battle Manager (cBattleManager). The unit starts with maths.h's
// TWOPI initialiser (0x405f50) and compiler-generated initialisers of derived constants
// (0x405f70, 0x405fa0, 0x405ff0, 0x406020: 0x554258 = 0.8 * 3 - 0.8, 0x554250 = 1 / 0.25,
// 0x554254 = 1 / 0.5, 0x55425c = 1 / (the constant at 0x52f434)), none of which this unit reads
// (not reproduced), and the "noname" name initialiser 0x405fc0 / 0x405fd0.

// GLOBAL: LEGORACERS2 0x52f438
const float g_battleIntroTime = 5.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x52f43c
const float g_battleStartTime = 1.0f; // UNSURE-NAME

// FUNCTION: LEGORACERS2 0x406040
cBattleManager::cBattleManager(sInitBattleManager* p_desc) : cObject(tGeneral, p_desc, 0), m_State(8)
{
}

// SYNTHETIC: LEGORACERS2 0x406080
// cBattleManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4060a0
cBattleManager::~cBattleManager()
{
}

// Out of line in the original: the slot points at the shared extern thunk group (D39).
// FUNCTION: LEGORACERS2 0x43a3c0 FOLDED
void cBattleManager::InitialiseObject()
{
	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x4060b0
int cBattleManager::UpdateObject(float p_dt)
{
	int i;
	int count;
	int human;

	p_dt = p_dt + m_Time;
	m_Time = p_dt;

	switch (m_State) {
	case tBattleStateStart:
		GetLoopTimeController()->ResetTimer(0);
		gTheGameManager.ReinitialiseObjectsAndManagers();
		if (gpRaceData->GameType == tGameTypeNetwork) {
			gpNetworkManager->SetBroadcastingControlData(1);
		}

		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			gTheGameManager.SetHumanInputRecorded(gpRaceData->m_pRacer[i], 1);
			gpRaceData->FUN_inline_Racer(i)->FreezePlayer(1);
			m_Slots[i].m_Score = 100.0f;
			m_Slots[i].m_Out = 0;
			m_Slots[i].m_Rank = 1;
		}

		m_NextScore = -1000.0f;
		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			if (gpRaceData->FUN_inline_Racer(i)->GetRacerControl() == tRacerControlHuman) {
				gTheGameManager.pHUDManager->GetHUDForRacer(gpRaceData->m_pRacer[i]);
			}
		}

		cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
		gTheGameManager.SetCamerasActive();
		m_State = tBattleStateIntro;
		m_Time = 0.0f;
		gTheGameManager.pSecondaryManager->pMessageBox->Begin(0x153, sPoint(0.5f, 0.5f), 0.8f);
		gTheGameManager.PlayMusic(tMusicWorld, 1);
		GetLoopTimeController()->ResetTimer(0);
		break;
	case tBattleStateIntro:
		UpdateBattleInfo();
		if (m_Time >= g_battleIntroTime) {
			m_Time = 0.0f;
			m_State = tBattleStateWaitToPlay;
			for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
				gpRaceData->FUN_inline_Racer(i)->FreezePlayer(0);
				gTheGameManager.pSecondaryManager->pMessageBox->Begin(0x154, sPoint(0.5f, 0.5f), 0.8f);
			}

			gTheGameManager.PlayMusic(tMusicWorld, 2);
			gpInputSystem->SwitchAllForceFeedback(1);
		}

		break;
	case tBattleStateWaitToPlay:
		if (p_dt >= g_battleStartTime) {
			m_Time = 0.0f;
			m_State = tBattleStatePlaying;
			gTheGameManager.pSecondaryManager->pMessageBox->End();
		}

		// fall through
	case tBattleStatePlaying:
		count = 0;
		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			if (gpRaceData->FUN_inline_Racer(i)->m_Mode != 1) {
				if (m_Slots[i].m_Out == 0) {
					m_Slots[i].m_Out = 1;
					m_Slots[i].m_Score = m_NextScore;
					m_NextScore = m_NextScore + 100.0f;
					gpRaceData->FUN_inline_Racer(i)->SetRacerControl(tRacerControlComputer);
					gTheGameManager.SetHumanInputRecorded(gpRaceData->m_pRacer[i], 0);
					if ((FUN_inline_Session()->m_ServerState >= 7 && FUN_inline_Session()->m_ServerState < 10) ||
						(FUN_inline_Session()->m_ClientState >= 9 && FUN_inline_Session()->m_ClientState < 12)) {
						FUN_inline_Session()->NetworkRacerFinished(gpRaceData->FUN_inline_Racer(i)->GetPlayerId());
					}
				}

				count++;
			}
		}

		UpdateBattleInfo();
		if (count >= gpRaceData->NumberOfRacers - 1) {
			m_State = tBattleStateResult;
			m_Time = 0.0f;
			gpInputSystem->SwitchAllForceFeedback(0);
			for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
				if (m_Slots[i].m_Out == 0) {
					gpRaceData->FUN_inline_Racer(i)->SetRacerControl(tRacerControlComputer);
					gTheGameManager.SetHumanInputRecorded(gpRaceData->m_pRacer[i], 0);
				}
			}

			if (gpRaceData->GameType != tGameTypeNetwork) {
				float y = 0.25f;
				if (m_Slots[0].m_Out != 0) {
					y = 0.75f;
				}
				gTheGameManager.pSecondaryManager->pMessageBox->Begin(0x210, sPoint(0.5f, y), 0.8f);
				return 1;
			}

			for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
				if (gpRaceData->FUN_inline_Racer(i)->GetPlayerKind() == 1) {
					human = i;
				}
			}

			FUN_inline_Session()->NetworkRacerFinished(gpRaceData->FUN_inline_Racer(human)->GetPlayerId());
			if (m_Slots[human].m_Out != 0) {
				gTheGameManager.pSecondaryManager->pMessageBox->Begin(0x211, sPoint(0.5f, 0.5f), 0.8f);
			}
			else {
				gTheGameManager.pSecondaryManager->pMessageBox->Begin(0x210, sPoint(0.5f, 0.5f), 0.8f);
			}

			if (FUN_inline_Session()->m_Mode == eNetControlModeServer) {
				m_State = tBattleStateNetWaitEnd;
			}
		}

		break;
	case tBattleStateNetWaitEnd:
		if (FUN_inline_Session()->CanEndRace() != 0) {
			m_Time = 0.0f;
			m_State = tBattleStateResult;
			gpInputSystem->SwitchAllForceFeedback(0);
		}

		break;
	case tBattleStateResult:
		if (p_dt >= RS_ResultTime) {
			if (gpRaceData->GameType == tGameTypeNetwork) {
				if (FUN_inline_Session()->m_Mode == eNetControlModeClient) {
					m_State = tBattleStateFinished;
					m_Time = 0.0f;
					break;
				}

				m_State = tBattleStateWaitButton;
				m_Time = 0.0f;
				break;
			}

			m_State = tBattleStateWaitButton;
			m_Time = 0.0f;
		}

		break;
	case tBattleStateWaitButton:
		if (CheckHumanRacersForButtonPress(-1) != 0) {
			gTheGameManager.pSecondaryManager->pMessageBox->End();
			gTheGameManager.pHUDManager->ClearAllHUDs();
			gTheGameManager.pSecondaryManager->StartMenu(tMenuPostRace);
			m_State = tBattleStateFinished;
			for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
				gpRaceData->FUN_inline_Racer(i)->FreezePlayer(1);
			}
		}

		break;
	}

	return 1;
}

// STAND-IN, size fitted: PS2 cBattleManager::GetLoser is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cBattleManager::GetLoser(cLegoRacer* p_car)
{
	volatile int fill;

	fill++; fill++;

	return 0;
}

// Scores the players (life ratio of the cars still in) and ranks them best first.
// FUNCTION: LEGORACERS2 0x406710
void cBattleManager::UpdateBattleInfo()
{
	int i;
	int j;
	int rank;
	int best;
	int found;
	float top;

	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		m_Slots[i].m_Rank = -1;
		if (m_Slots[i].m_Out == 0) {
			cLegoCar* car = (cLegoCar*) gpRaceData->FUN_inline_Racer(i)->GetCurrentMobile();
			m_Slots[i].m_Score = car->m_Health / car->m_maxHealth;
		}
	}

	rank = 1;
	while (1) {
		best = 0;
		found = 0;
		top = -1100.0f;
		for (j = 0; j < gpRaceData->NumberOfRacers; j++) {
			if (m_Slots[j].m_Rank < 0 && top < m_Slots[j].m_Score) {
				top = m_Slots[j].m_Score;
				best = j;
				found = 1;
			}
		}

		if (!found) {
			break;
		}

		m_Slots[best].m_Rank = rank;
		rank++;
	}
}

// FUNCTION: LEGORACERS2 0x4067e0
cLegoRacer* cBattleManager::GetOpponent(cLegoRacer* p_car)
{
	cLegoRacer* other = 0;

	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->m_pRacer[i] != p_car) {
			other = gpRaceData->m_pRacer[i];
		}
	}

	return other;
}

// FUNCTION: LEGORACERS2 0x406810 FOLDED
int cBattleManager::CheckHumanRacersForButtonPress(int p_mask)
{
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->RacerData[i].ControlType == tRacerControlHuman) {
			cControlData* input = ((cLegoRacer*) gpRaceData->m_pRacer[i])->GetControlData(1);
			if (p_mask & ((input->m_Buttons[0] << 8) | input->m_Buttons[1])) {
				return 1;
			}
		}
	}

	return gTheGameManager.pSecondaryManager->GetButtonPressed(1);
}

// FUNCTION: LEGORACERS2 0x406880
void cBattleManager::EndBattle(int p_flag)
{
	int i;

	gTheGameManager.pSecondaryManager->pMessageBox->End();
	gTheGameManager.pHUDManager->ClearAllHUDs();
	if (gpRaceData->GameType == tGameTypeNetwork) {
		gpNetworkManager->SetBroadcastingControlData(0);
	}

	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		gpRaceData->FUN_inline_Racer(i)->SetDefaultMode();
		gpRaceData->FUN_inline_Racer(i)->FreezePlayer(1);
	}

	m_State = tBattleStateEnded;
	gTheGameManager.pWeaponsManager->DeActivateAllWeapons();
	if (p_flag != 0) {
		gTheGameManager.DestroyTrack();
	}

	gTheGameManager.StopMusic();
}

// FUNCTION: LEGORACERS2 0x406930
void cBattleManager::RestartBattle()
{
	EndBattle(0);
	m_State = tBattleStateStart;
	cSoundInterface::GetSoundSystem(1)->FlushCache(2);
}

// FUNCTION: LEGORACERS2 0x406960
void cBattleManager::QuitBattle()
{
	EndBattle(1);
	gTheGameManager.GameState = tGSDestroyWorld;
	gTheGameManager.Waiting = 0;
}

// FUNCTION: LEGORACERS2 0x406980
int cBattleManager::GetFightPosition(cLegoRacer* p_car)
{
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		if (gpRaceData->m_pRacer[i] == p_car) {
			return m_Slots[i].m_Rank;
		}
	}

	return 0;
}
