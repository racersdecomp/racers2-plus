#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Bonus Games/LOM Bonus Game.h"
#include "Game Code/Bonus Games/Bonus Game Pickups.h"
#include "Engine/Render/Models.h" // gpRenderer

#include "Engine/Core/maths.h"
#include "Engine/Sound/PC Sound Engine.h"

// Unit 0x498400-0x498540. 0x498400/0x498410 are the maths.h initialiser.

// FUNCTION: LEGORACERS2 0x498420
cMarsBonusGame::cMarsBonusGame()
{
	m_PickupModel = "game data\\common\\models\\pickups\\bonus_mars.md2";
}

// The deleting destructor 0x498440 is compiler-generated.
// SYNTHETIC: LEGORACERS2 0x498440
// cMarsBonusGame::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x498460
cMarsBonusGame::~cMarsBonusGame()
{
}

// FUNCTION: LEGORACERS2 0x498470
void cMarsBonusGame::Begin(int p_flag)
{
	cBonusGameManager::Begin(p_flag);

	if (p_flag) {
		m_StartTime = 240.0f;
	}
	else {
		m_StartTime = 300.0f;
	}

	m_TargetScore = 10;
	m_GameTimer = m_StartTime;
	m_maxCarriedItems = 5;
	m_bShowTarget = 1;
}

// FUNCTION: LEGORACERS2 0x4984c0
void cMarsBonusGame::Restart()
{
	cBonusGameManager::Restart();

	if (m_Difficulty) {
		m_TargetScore = 10;
	}
	else {
		m_TargetScore = 10;
	}

	m_maxCarriedItems = 5;
	m_GameTimer = m_StartTime;
	m_bShowTarget = 1;
}

// PS2 has one copy per bonus game (identical bodies); the PC link folded them (ICF) into this one.
// FUNCTION: LEGORACERS2 0x4984f0 FOLDED
void cMarsBonusGame::ProcessPickup(void* p_pickup)
{
	if (m_numCarriedItems < m_maxCarriedItems && ((cBonusPickup*) p_pickup)->m_PickupState == 1) {
		if (!((cBonusPickup*) p_pickup)->IgnoreRacerCollision()) {
			m_numCarriedItems++;
			((cBonusPickup*) p_pickup)->SetState(tBonusPickupStateCarried, 0, 0);
			m_pScoreSound->StartSound();
		}
	}
}

// Defined last (sib3): if the ICF survivor of this pair is this copy rather than CC Bonus Game.cpp's, it must not sit
// between this unit's maths.h initialisers and its first function (initpairs aligns per gap between matched functions).
// Same code as cCarCrazeBonusGame::LoadTextures (0x4983b0): the original's cMarsBonusGame vtable points at it.
// FUNCTION: LEGORACERS2 0x4983b0 FOLDED
void cMarsBonusGame::LoadTextures()
{
	cBonusGameManager::LoadTextures();

	m_PickupIconOn = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\power crystals full.tga", tMapTypeBase, -1, 1, 1);
	m_PickupIconOff = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\power crystals grey.tga", tMapTypeBase, -1, 1, 1);
}
