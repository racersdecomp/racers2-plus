#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Auto Save.h" // PLUS
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Game Code/Overlay/Font.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"

#include "Game Code/Bonus Games/Arctic Bonus Game.h"
#include "Game Code/Bonus Games/Adventurers Bonus Game.h"
#include "Game Code/Bonus Games/LOM Bonus Game.h"
#include "Game Code/Bonus Games/Sandy Bonus Game.h"
#include "Game Code/Bonus Games/Bonus Game Pickups.h"
#include "Game Code/Bonus Games/CC Bonus Game.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Front End/Secondary Manager.h"
#include "Game Code/Front End/Menu Manager.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Overlay/hud.h"
#include "Game Code/Game Objects/Lego Car.h"




#include "Engine/Core/Random.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Game Code/Game Control/Story Control.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Render/Camera.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Game Code/Front End/Secondaries.h"

#include <math.h>
#include <stdio.h>
#include "Engine/Windows/Window Setup.h"

// match-only GUARD-PAD (rules D35, D37): 23 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20, s_pad21, s_pad22;
};

// 0x4964d0 / 0x4964e0: the maths.h 2 pi initialiser of this unit (TWOPI copy at 0x5784b0).

// GLOBAL: LEGORACERS2 0x534558
const float c_bonusFadeDuration = 1.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53455c
const float c_endPauseDuration = 5.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x534560
const float c_postAwardDelay = 3.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x534564
const float c_carriedIconSpacing = 0.01f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x534568
const float c_dropZoneRadiusSq = 500.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53456c
const float c_dropInterval = 0.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x534570
const float c_scatterSpeed = 10.0f; // UNSURE-NAME

// Tables in .data (0x549348 ...). The countdown table is indexed by the warning beeps already
// played; its entries are the times left (seconds) at which a warning sounds.
// GLOBAL: LEGORACERS2 0x54934c
float TimeGateValues[] = {
	30.0f, 25.0f, 20.0f, 15.0f, 13.0f, 11.0f, 9.0f, 7.0f, 5.0f, 4.0f, 3.0f, 2.5f, 2.0f, 1.66f, 1.33f, 1.0f, 0.75f, 0.5f,
	0.25f, 0.0f, -1.0f,
	// 21 more values follow in the original (not read by this code; kept for the layout).
	1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.4f, 1.6f, 1.6f, 1.8f, 1.8f, 1.8f, 2.0f, 2.0f, 2.0f, 2.0f,
	0.5f, -1.0f
};

// A four byte colour initialised to opaque white (three instances, 0x578254, 0x578498 and 0x57849c).

// The constructor arguments are a macro because reccmp takes the last identifier followed by a
// parenthesis in a GLOBAL declaration as the variable's name.
#define BONUS_DESC_ARGS cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")

// Statics with dynamic initialisers, in the order of their initialiser functions (jmp thunk +
// 0x496500, 0x496520, 0x496550, 0x496580, 0x4965b0, 0x4965e0, 0x496610, 0x496640, 0x496670 and
// 0x4966a0; the thunks and initialisers are compiler-generated).
// GLOBAL: LEGORACERS2 0x5784a8
const sPoint MAP_DOT_SIZE(0.02f, 0.02f / 0.75f);
// GLOBAL: LEGORACERS2 0x578254
cBGRA PLAYER_DOT_COLOUR(0xff, 0xff, 0xff, 0xff);
// GLOBAL: LEGORACERS2 0x578498
cBGRA PICKUP_DOT_COLOUR(0xff, 0xff, 0xff, 0xff);
// GLOBAL: LEGORACERS2 0x57849c
cBGRA TARGET_DOT_COLOUR(0xff, 0xff, 0xff, 0xff);
// Description of every bonus game object (only the head is read by cObject's constructor).
// GLOBAL: LEGORACERS2 0x578218
static sInitCObject init(BONUS_DESC_ARGS);

// FUNCTION: LEGORACERS2 0x496700
cBonusGameManager::cBonusGameManager()
	: cObject(tGeneral, &init, 0), m_bTexturesAreLoaded(0)
{
}

// SYNTHETIC: LEGORACERS2 0x496730
// cBonusGameManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x496750
cBonusGameManager::~cBonusGameManager()
{
}

// Creates the bonus game of a type: 0 cSandyBonusGame, 1 cArcticBonusGame, 2 cAdventurersBonusGame, 3 0x498420,
// anything else 0x4982c0. The name is a guess.
// FUNCTION: LEGORACERS2 0x496760
cBonusGameManager* cBonusGameManager::Build(int p_type)
{
	cBonusGameManager* game;

	switch (p_type) {
	case tWorldSandyBay:
		game = new cSandyBonusGame;
		break;
	case tWorldArctic:
		game = new cArcticBonusGame;
		break;
	case tWorldDino:
		game = new cAdventurersBonusGame;
		break;
	case tWorldMars:
		game = new cMarsBonusGame;
		break;
	default:
		game = new cCarCrazeBonusGame;
	}

	game->InitialiseObject();
	return game;
}

// Initialises the HUD text and, in three function-local static sound descriptions ("BONUS_SCORE"
// checkpt.vag, "BONUS_GUARD" ststeal.vag, "TIMER_WARN" timeout.vag), the sounds played by the game
// (voices m_pScoreSound / e8 / ec); 0x496de0 - 0x496e00 are the atexit destructors of those statics.
// FUNCTION: LEGORACERS2 0x496860
void cBonusGameManager::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		sTextStringProps textDesc;
		m_pEndString = gOverlayManager.GetTextString(textDesc, -1);
		sPoint pos(0.5f, 0.5f);
		m_pEndString->SetPosition(pos, -1);
		m_pEndString->SetFont(*gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle]);

		static sInitSoundEffect ScoreInit("BONUS_SCORE", "game data\\sounds\\common\\checkpt.vag", "noname");
		static sInitSoundEffect GuardInit("BONUS_GUARD", "game data\\sounds\\weapons\\ststeal.vag", "noname");
		static sInitSoundEffect TimerWarn("TIMER_WARN", "game data\\sounds\\common\\timeout.vag", "noname");
		ScoreInit.m_Positional = 0;
		GuardInit.m_Positional = 0;
		TimerWarn.m_Positional = 0;

		cSoundInterface* sound = cSoundInterface::GetSoundSystem(1);
		sound->SfxAddSound(&ScoreInit, this, 0);
		sound->SfxAddSound(&GuardInit, this, 0);
		sound->SfxAddSound(&TimerWarn, this, 0);
		m_pScoreSound = sound->SfxGetSound(this, &String24("BONUS_SCORE"));
		m_pGuardSound = sound->SfxGetSound(this, &String24("BONUS_GUARD"));
		m_pTimerSound = sound->SfxGetSound(this, &String24("TIMER_WARN"));
	}

	cObject::InitialiseObject();
	m_State = tBonusStateQuit;
}

// FUNCTION: LEGORACERS2 0x496e10
void cBonusGameManager::ShutDownObject()
{
	cObject::ShutDownObject();
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sound->SfxRemoveSound(m_pTimerSound);
	sound->SfxRemoveSound(m_pGuardSound);
	sound->SfxRemoveSound(m_pScoreSound);
	m_pEndString->Free();
	FreeTextures();
}

// FUNCTION: LEGORACERS2 0x496e70
int cBonusGameManager::UpdateObject(float p_time)
{
	switch (m_State) {
	case tBonusStateIntro:
		return StateIntro(p_time);
	case tBonusStatePressWhenReady:
		return StatePressWhenReady(p_time);
	case tBonusStateActive:
		return StateActive(p_time);
	case tBonusStateEndPause:
		return StateEndPause(p_time);
	case tBonusStateOutro:
		return StateOutro(p_time);
	case tBonusStateBonusAwardMenu:
		break;
	case tBonusStatePostAwardMenu:
		return StatePostAwardMenu(p_time);
	case tBonusStatePostRaceMenu:
		return 0;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x496f00
void cBonusGameManager::Begin(int p_flag)
{
	gTheGameManager.pSecondaryEffectsManager->FadeScreen(2, c_bonusFadeDuration);
	cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
	m_Timer = 0;
	m_DropTimer = 0;
	m_Score = 0;
	m_numCarriedItems = 0;
	m_Difficulty = p_flag;
	m_bBonusAwarded = 0;
	m_TimeGate = 0;
	m_pRacer = (cLegoNormalRacer*) gpRaceData->m_pRacer[0];
	gTheGameManager.pHUDManager->GetHUDForRacer(m_pRacer);
	m_pRacer->m_pCamera->SetCameraActive();
	m_pRacer->FreezePlayer(1);

	if (gpRaceData->AdventureMode != 0) {
		const char* name = "bonus_intro_2";
		if (p_flag == 0) {
			name = "bonus_intro_1";
		}
		m_pScript = cEventList::GetEventList(name);
	}
	else {
		m_pScript = 0;
	}

	if (HasCommandLineSwitch("/script")) {
		char script[0x20];
		GetCommandLineSwitchString("/script", script, 0x1f);
		m_pScript = cEventList::GetEventList(script);
	}

	if (m_pScript != 0) {
		m_pScript->Activate(m_pRacer, 1);
		m_State = tBonusStateIntro;
	}
	else {
		gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextBonus, -1.0f, 0);
		m_State = tBonusStatePressWhenReady;
		m_pRacer->FreezePlayer(1);
		m_Debounced = 0;
	}

	GetLoopTimeController()->ResetTimer(0);
}

// FUNCTION: LEGORACERS2 0x497090
void cBonusGameManager::Restart()
{
	gTheGameManager.StopMusic();
	gTheGameManager.pHUDManager->ClearAllHUDs();
	gTheGameManager.pSecondaryEffectsManager->FadeScreen(2, c_bonusFadeDuration);
	cSoundInterface::GetSoundSystem(1)->FlushCache(2);
	m_Timer = 0;
	m_DropTimer = 0;
	m_Score = 0;
	m_numCarriedItems = 0;
	m_bBonusAwarded = 0;
	m_TimeGate = 0;
	m_pRacer = (cLegoNormalRacer*) gpRaceData->m_pRacer[0];
	gTheGameManager.pHUDManager->GetHUDForRacer(m_pRacer);
	m_pRacer->m_pCamera->SetCameraActive();
	m_pRacer->FreezePlayer(1);
	GetLoopTimeController()->ResetTimer(0);
	gTheGameManager.ReinitialiseObjectsAndManagers();
	InitMapHUDItems();
	InitScoreHUDItems();
	InitCarriedHUDItems();
	gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextBonus, -1.0f, 0);
	m_State = tBonusStatePressWhenReady;
	m_Debounced = 0;
	m_pRacer->FreezePlayer(1);
	cSoundInterface::GetSoundSystem(1)->MasterPauseSounds(0);
}

// FUNCTION: LEGORACERS2 0x4971d0
void cBonusGameManager::QuitBonus(int p_a)
{
	gTheGameManager.StopMusic();
	gTheGameManager.pHUDManager->ClearAllHUDs();
	gTheGameManager.DestroyTrack();

	if (gpRaceData->AdventureMode == 0 || (p_a != 0 && m_State == tBonusStatePostRaceMenu)) {
		gTheGameManager.GameState = tGSDestroyWorld;
		gTheGameManager.Waiting = 0;
		m_State = tBonusStateQuit;
		return;
	}

	gpRaceData->RaceType = tRaceTypeFoyer;
	FUN_inline_SecondaryManager()->SetRaceData();
	int pending = gpRaceData->WorldID;
	gTheGameManager.GameState = tGSDestroyWorld;
	gTheGameManager.Waiting = 0;
	gTheGameManager.m_NextWorld = pending;
	m_State = tBonusStateQuit;
}

// FUNCTION: LEGORACERS2 0x497280
void cBonusGameManager::NotifyBonusHasBeenAwarded()
{
	m_State = tBonusStatePostAwardMenu;
	m_Timer = 0;
	gTheGameManager.pHUDManager->NotifyBonusHasBeenAwarded();
}

// FUNCTION: LEGORACERS2 0x4972a0
int cBonusGameManager::StateIntro(float p_time)
{
	if (m_pScript->IsRunning() == 0) {
		m_State = tBonusStatePressWhenReady;
		m_Debounced = 0;
		m_pRacer->FreezePlayer(1);
		gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextBonus, -1.0f, 0);
		return 1;
	}
	return 0;
}

// Returned by value: the original keeps the (dead) store into the return temporary, a 4-byte slot below
// `state`.
struct sButtonBits {
	int m_bits;
};

inline sButtonBits GetButtonBits(cControlData* p_state)
{
	sButtonBits b;
	b.m_bits = (p_state->m_Buttons[0] << 8) | p_state->m_Buttons[1];
	return b;
}

// FUNCTION: LEGORACERS2 0x497300
int cBonusGameManager::StatePressWhenReady(float p_time)
{
	cControlData state;
	gpControlInterface->ReadController(m_pRacer, state, 0, 1);

	if (GetButtonBits(&state).m_bits == 0) {
		if (m_Debounced == 0) {
			m_Debounced = 1;
			return 1;
		}
	}
	else if (m_Debounced != 0) {
		gTheGameManager.PlayMusic(tMusicBonus, 1);
		gpInputSystem->SwitchAllForceFeedback(1);
		m_State = tBonusStateActive;
		m_pRacer->FreezePlayer(0);
		gTheGameManager.pNPCTextManager->RemoveNPCText();
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4973c0
int cBonusGameManager::StateActive(float p_time)
{
	m_GameTimer = m_GameTimer - p_time;
	if (m_GameTimer < TimeGateValues[m_TimeGate]) {
		m_pTimerSound->SetPitch(2.0f);
		m_pTimerSound->StartSound();
		m_TimeGate++;
	}

	if (m_GameTimer < 0.0f) {
		m_GameTimer = 0;
		m_bSuccess = 0;
		PrepareEndState(0x8b);
	}

	if (m_Score >= m_TargetScore) {
		m_bSuccess = 1;
		PrepareEndState(0x23);
	}

	if (m_numCarriedItems != 0) {
		Vector target = m_vTargetPos;
		Vector* pos = m_pRacer->GetPosition();
		target -= *pos;
		float distSq = target.GetLengthSquared();
		if (distSq < c_dropZoneRadiusSq) {
			m_DropTimer = m_DropTimer - p_time;
			if (m_DropTimer < 0.0f) {
				m_DropTimer = c_dropInterval;
				DropPickup();
			}
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4974f0
void cBonusGameManager::DropPickup()
{
	cGeneralMobile** pickups = m_Pickups;
	cBonusPickup* pickup;
	int i;

	for (i = 0; i < m_numPickups; i++, pickups++) {
		pickup = (cBonusPickup*) *pickups;
		if (pickup->m_PickupState == tBonusPickupStateCarried) {
			goto found;
		}
	}
	return;

found:
	m_pScoreSound->StartSound();
	Vector from = *m_pRacer->GetPosition();
	Vector to = m_vTargetPos;
	from.y = from.y + 2.0f;
	to.y = to.y + 6.0f;
	pickup->SetState(tBonusPickupStateInAir, &from, &to);
	m_numCarriedItems--;
	m_Score++;
}

// FUNCTION: LEGORACERS2 0x4975b0
void cBonusGameManager::DropAllPickups()
{
	m_pGuardSound->StartSound();

	cGeneralMobile** pickups = m_Pickups;
	int i = 0;
	if (0 < m_numPickups) {
		do {
			cBonusPickup* pickup = (cBonusPickup*) *pickups;
			if (pickup->m_PickupState == tBonusPickupStateCarried) {
				Vector spawn = *m_pRacer->GetPosition();
				Vector up(0.0f, 1.0f, 0.0f);
				Matrix m;
				m = *m_pRacer->m_pCar->GetQuaternion();
				up *= m;
				spawn.x += up.x;
				spawn.y += up.y;
				spawn.z += up.z;
				pickup->SetPosition(spawn);

				Vector velocity;
				float vy = c_scatterSpeed;
				velocity.y = vy;
				float r = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next();
				float rx = r - 1.0f;
				velocity.x = (rx - 0.5f) * c_scatterSpeed * 2.0f;
				velocity.z = (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() - 0.5f) * c_scatterSpeed * 2.0f;
				pickup->cMobilePhysics::P = velocity;
				pickup->GetVel() = velocity;
				m_numCarriedItems--;
				pickup->SetState(tBonusPickupStateDropped, 0, 0);
			}
			i++;
			pickups++;
		} while (i < m_numPickups);
	}
}

// FUNCTION: LEGORACERS2 0x497780
int cBonusGameManager::CheckForNewRecordTime()
{
	int result = 0;
	sBestTime* record = gpGameData->m_BestTimes.GetBestBonusTime(gpRaceData->WorldID, m_Difficulty);
	float time = record->Time;
	float limit = m_StartTime - m_GameTimer;

	if (time < 0.0f || limit < time) {
		result = 1;
		sBestTime copy(gpGameData->m_PlayerName[0], limit);
		gpGameData->m_BestTimes.SetBestBonusTime(gpRaceData->WorldID, m_Difficulty, copy);
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x497820
void cBonusGameManager::PrepareEndState(int p_a)
{
	if (m_bSuccess == 1) {
		CheckForNewRecordTime();
	}

	m_State = tBonusStateEndPause;
	m_pEndString->SetText(p_a, 1, 0);
	sPoint pos(0.5f, 0.5f);
	m_pEndString->SetPosition(pos, -1);
	m_Timer = 0;
	m_pRacer->SetIgnoreControllerInputs(1);
	m_pRacer->StopPlayerMoving(1);
	gpInputSystem->SwitchAllForceFeedback(0);
}

// FUNCTION: LEGORACERS2 0x4978b0
int cBonusGameManager::StateEndPause(float p_time)
{
	p_time = p_time + m_Timer;
	m_Timer = p_time;

	if (p_time < c_endPauseDuration) {
		m_pEndString->SetVisibility((int) (p_time * 3.0f) & 1);
		return 1;
	}

	m_pScript = 0;
	if (gpRaceData->AdventureMode != 0) {
		AutoSave::Request(); // PLUS
		if (m_bSuccess != 0) {
			m_bBonusAwarded = gTheGameManager.pStoryManager->NotifyBonusGameWon();
			if (m_bBonusAwarded != 0) {
				m_pScript = cEventList::GetEventList("bonus_win");
			}
		}
		else {
			m_pScript = cEventList::GetEventList("bonus_lose");
		}
	}

	if (m_pScript != 0) {
		m_pScript->Activate(m_pRacer, 1);
		m_State = tBonusStateOutro;
	}
	else {
		if (m_bSuccess == 0 || m_bBonusAwarded == 0) {
			FUN_inline_SecondaryManager()->StartMenu(tMenuPostRace);
			m_State = tBonusStatePostRaceMenu;
		}
		else {
			m_State = tBonusStateBonusAwardMenu;
			FUN_inline_SecondaryManager()->StartMenu(tMenuBonusAward);
			m_pRacer->SetIgnoreControllerInputs(1);
			m_pRacer->StopPlayerMoving(1);
		}
	}
	m_pEndString->SetVisibility(0);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4979d0
int cBonusGameManager::StateOutro(float p_time)
{
	if (m_pScript->IsRunning() == 0) {
		m_pRacer->SetIgnoreControllerInputs(1);
		m_pRacer->StopPlayerMoving(1);
		if (m_bSuccess == 0 || m_bBonusAwarded == 0) {
			FUN_inline_SecondaryManager()->StartMenu(tMenuPostRace);
			m_State = tBonusStatePostRaceMenu;
			return 1;
		}
		m_State = tBonusStateBonusAwardMenu;
		FUN_inline_SecondaryManager()->StartMenu(tMenuBonusAward);
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x497a50
int cBonusGameManager::StatePostAwardMenu(float p_time)
{
	p_time = p_time + m_Timer;
	m_Timer = p_time;
	if (p_time > c_postAwardDelay) {
		FUN_inline_SecondaryManager()->StartMenu(tMenuPostRace);
		m_State = tBonusStatePostRaceMenu;
	}
	return 1;
}

// STAND-IN, size fitted: PS2 cBonusGameManager::StatePostRaceMenu is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBonusGameManager::StatePostRaceMenu(float)
{
	rand(); rand();
}

// FUNCTION: LEGORACERS2 0x497a90
void cBonusGameManager::SetUpHUD(sBonusGameHUDItems& p_items)
{
	m_ppCarriedOverlays = p_items.m_ppCarriedOverlays;
	m_ppPickupOverlays = p_items.m_ppPickupOverlays;
	m_pPlayerOverlay = p_items.m_pPlayerOverlay;
	m_pTargetOverlay = p_items.m_pTargetOverlay;
	m_pScoreOverlay = p_items.m_pScoreOverlay;
	m_pScoreString = p_items.m_pScoreString;
	m_pMapOverlay = p_items.m_pMapOverlay;
	m_MapTexture = p_items.m_MapTexture;
	LoadTextures();
	InitMapHUDItems();
	InitScoreHUDItems();
	InitCarriedHUDItems();
}

// FUNCTION: LEGORACERS2 0x497b10
void cBonusGameManager::InitMapHUDItems()
{
	cHUDPositions* config = &gTheGameManager.pHUDManager->HUDPositions;
	m_MapOrigin = *config->GetHUDPosition(0x41);
	m_MapSize = *config->GetHUDPosition(0x42);

		cTerrain2* bounds;
	bounds = gpRaceData->m_pBaseTerrain;
	m_TerrainMinx = bounds->GetPmin().x;
	m_TerrainMinz = bounds->GetPmin().z;
	m_invTerrainSizex = 1.0f / (bounds->GetPmax().x - m_TerrainMinx);
	m_invTerrainSizez = 1.0f / (bounds->GetPmax().z - m_TerrainMinz);
	LoadPickups();
}

// FUNCTION: LEGORACERS2 0x497be0
void cBonusGameManager::InitScoreHUDItems()
{
	cHUDManager* hud = gTheGameManager.pHUDManager;
	m_pScoreString->SetPosition(*hud->HUDPositions.GetHUDPosition(0x45), -1);
	cFont* font = FUN_inline_FontHolder()->m_pFonts[FontHandleHUDNormal];
	m_pScoreString->SetFont(*font);
	m_pScoreString->SetLayer(4);
	float* scale = (float*) hud->HUDPositions.GetHUDPosition(0x46);
	m_ScoreStringScale = *scale;
	m_pScoreOverlay->SetPosition(*hud->HUDPositions.GetHUDPosition(0x43));
	m_pScoreOverlay->SetSize(*hud->HUDPositions.GetHUDPosition(0x44));
	m_pScoreOverlay->SetTexturePage(m_PickupIconOn);
}

// The sprite loops of VTable0x80: the position / size scratch is four floats.
struct sBonusSpriteStep {
	sPoint m_pos;
	sPoint m_size;
};

// FUNCTION: LEGORACERS2 0x497c80
void cBonusGameManager::InitCarriedHUDItems()
{
	cHUDPositions* config = &gTheGameManager.pHUDManager->HUDPositions;
	sBonusSpriteStep step;
	step.m_pos = *config->GetHUDPosition(0x47);
	step.m_size = *config->GetHUDPosition(0x48);

	for (int i = 0; i < 5; i++) {
		cOverlay* sprite = m_ppCarriedOverlays[i];
		sprite->SetTexturePage(m_PickupIconOff);
		sprite->SetPosition(step.m_pos);
		sprite->SetSize(step.m_size);
		sprite->SetVisibility(0);
		step.m_pos.m_X = step.m_size.m_X + step.m_pos.m_X + c_carriedIconSpacing;
	}
}

// FUNCTION: LEGORACERS2 0x497d20
void cBonusGameManager::UpdateScoreHUDItems()
{
	char text[16];
	sprintf(text, "%d/%d", m_Score, m_TargetScore);
	m_pScoreString->SetText((unsigned char*) text, 0, 0);
	m_pScoreString->SetScale(m_ScoreStringScale);
	m_pScoreOverlay->SetVisibility(1);
}

// FUNCTION: LEGORACERS2 0x497d80
void cBonusGameManager::UpdateMapHUDItems()
{
	sPoint screen;
	Matrix m;

	int i = 0;
	if (0 < m_numPickups) {
		do {
			if (((cBonusPickup*) m_Pickups[i])->m_PickupState == 1) {
				cOverlay* sprite = m_ppPickupOverlays[i];
				sprite->SetVisibility(1);
				GetMapDotPosition(screen, *m_Pickups[i]->GetPosition());
				sprite->SetPosition(screen);
			}
			else {
				m_ppPickupOverlays[i]->SetVisibility(0);
			}
			i++;
		} while (i < m_numPickups);
	}

	GetMapDotPosition(screen, *m_pRacer->GetPosition());
	m = *m_pRacer->GetOrientation();
	m_pPlayerOverlay->SetAngle(atan2(m.m[0][2], -m.m[2][2]) - g_pi * 0.5f); // PORT: not rounded, as in the original
	m_pPlayerOverlay->SetPosition(screen);
	m_pPlayerOverlay->SetVisibility(1);

	if (m_bShowTarget != 0) {
		GetMapDotPosition(screen, m_vTargetPos);
		m_pTargetOverlay->SetPosition(screen);
		m_pTargetOverlay->SetVisibility(1);
	}
	else {
		m_pTargetOverlay->SetVisibility(0);
	}
	m_pMapOverlay->SetVisibility(1);
}

// FUNCTION: LEGORACERS2 0x497ee0
void cBonusGameManager::UpdateCarriedHUDItems()
{
	int i = 0;
	if (0 < m_numCarriedItems) {
		do {
			cOverlay* sprite = m_ppCarriedOverlays[i];
			sprite->SetVisibility(1);
			sprite->SetTexturePage(m_PickupIconOn);
			i++;
		} while (i < m_numCarriedItems);
	}

	i = m_numCarriedItems;
	if (i < m_maxCarriedItems) {
		do {
			cOverlay* sprite = m_ppCarriedOverlays[i];
			sprite->SetVisibility(1);
			sprite->SetTexturePage(m_PickupIconOff);
			i++;
		} while (i < m_maxCarriedItems);
	}
}

// FUNCTION: LEGORACERS2 0x497f50
void cBonusGameManager::LoadTextures()
{
	m_PlayerTexture = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\arrow.tga", tMapTypeBase, -1, 1, 1);
	m_PickupTexture = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\pickup.tga", tMapTypeBase, -1, 1, 1);
	m_TargetTexture = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\target.tga", tMapTypeBase, -1, 1, 1);

	m_pPlayerOverlay->SetColour(PLAYER_DOT_COLOUR);
	m_pPlayerOverlay->SetSize(MAP_DOT_SIZE);
	m_pPlayerOverlay->SetTexturePage(m_PlayerTexture);
	m_pTargetOverlay->SetColour(TARGET_DOT_COLOUR);
	m_pTargetOverlay->SetSize(MAP_DOT_SIZE);
	m_pTargetOverlay->SetTexturePage(m_TargetTexture);

	for (int i = 0; i < 16; i++) {
		cOverlay* sprite = m_ppPickupOverlays[i];
		sprite->SetColour(PICKUP_DOT_COLOUR);
		sprite->SetSize(MAP_DOT_SIZE);
		sprite->SetTexturePage(m_PickupTexture);
		sprite->SetVisibility(0);
	}
	m_bTexturesAreLoaded = 1;
}

// FUNCTION: LEGORACERS2 0x498070
void cBonusGameManager::FreeTextures()
{
	if (m_bTexturesAreLoaded != 0) {
		gpRenderer->UnloadTexture(m_PlayerTexture, 1);
		gpRenderer->UnloadTexture(m_PickupTexture, 1);
		gpRenderer->UnloadTexture(m_TargetTexture, 1);
		gpRenderer->UnloadTexture(m_PickupIconOn, 1);
		gpRenderer->UnloadTexture(m_PickupIconOff, 1);
		gpRenderer->UnloadTexture(m_MapTexture, 1);
	}
}

// FUNCTION: LEGORACERS2 0x498100
void cBonusGameManager::UpdateHUD()
{
	UpdateScoreHUDItems();
	UpdateMapHUDItems();
	UpdateCarriedHUDItems();
}

// FUNCTION: LEGORACERS2 0x498120
void cBonusGameManager::LoadPickups()
{
	m_numPickups = 0;
	while (1) {
		char name[16];
		sprintf(name, "pickup%i", m_numPickups);
		cBonusPickup* pickup = (cBonusPickup*) cObject::GetcObject(String24(name), 0, 0);
		if (pickup == 0) {
			break;
		}
		m_Pickups[m_numPickups] = pickup;
		pickup->SetState(tBonusPickupStateActive, 0, 0);
		m_numPickups++;
	}

	cBonusPickup* target = (cBonusPickup*) cObject::GetcObject(String24("target"), 1, 0);
	m_vTargetPos = *target->GetPosition();
}

// FUNCTION: LEGORACERS2 0x4981d0
void cBonusGameManager::GetMapDotPosition(sPoint& p_out, const Vector& p_pos)
{
	float z = (1.0f - (p_pos.z - m_TerrainMinz) * m_invTerrainSizez) - 0.5f;
	z = -z;
	z = (z + 0.5f) * 0.8f + 0.05f;
	float a = z * m_MapSize.m_X;
	float x = (((p_pos.x - m_TerrainMinx) * m_invTerrainSizex) - 0.5f) + 0.5f;
	x = x * 0.8f + 0.05f;
	float b = x * m_MapSize.m_Y;
	sPoint off(a, b);
	p_out.m_X = m_MapOrigin.m_X;
	p_out.m_Y = m_MapOrigin.m_Y;
	p_out += off;
}

// STAND-IN, size fitted: PS2 cBonusGameManager::GetPickupIndex is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cBonusGameManager::GetPickupIndex(cGeneralMobile*)
{
	rand();

	return 0;
}

// Returns 8 for every index below 5. The name is a guess.
// FUNCTION: LEGORACERS2 0x498270
int cBonusGameManager::GetNumberOfRacers(int p_index)
{
	int table[5] = { 8, 8, 8, 8, 8 };
	return table[p_index];
}
