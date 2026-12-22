#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Bonus Games/Arctic Bonus Game.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"

#include "Game Code/Bonus Games/Bonus Game Pickups.h"
#include "Game Code/NPC/NPC Text.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Objects/World Properties.h"
#include "Engine/Sound/PC Sound Engine.h"

// Unit 0x4955e0-0x495a10. 0x4955e0/0x4955f0 are the maths.h initialiser; 0x495600/0x495610
// (NoName), 0x495620/0x495630 and 0x495650/0x495660 are further dynamic initialisers.

// GLOBAL: LEGORACERS2 0x5343d4
static const float k_dropZoneRadiusSq = 500.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5343d8
static const float k_dropInterval = 0.5f; // UNSURE-NAME

// Indexed by m_numCarriedItems.
// GLOBAL: LEGORACERS2 0x54927c
static float GravityMultiplier[6] = {1.0f, 1.0f, 0.8f, 0.6f, 0.5f, -0.2f};

// FUNCTION: LEGORACERS2 0x495680
cArcticBonusGame::cArcticBonusGame()
{
	m_PickupModel = "game data\\common\\models\\pickups\\bonus_arctic.md2";
}

// The deleting destructor 0x4956a0 is compiler-generated.
// SYNTHETIC: LEGORACERS2 0x4956a0
// cArcticBonusGame::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4956c0
cArcticBonusGame::~cArcticBonusGame()
{
}

// FUNCTION: LEGORACERS2 0x4956d0
void cArcticBonusGame::Begin(int p_flag)
{
	cBonusGameManager::Begin(p_flag);

	if (p_flag) {
		m_StartTime = 300.0f;
	}
	else {
		m_StartTime = 360.0f;
	}

	m_TargetScore = 8;
	m_GameTimer = m_StartTime;
	m_maxCarriedItems = 5;
	m_bShowTarget = 1;
	m_BaseGravity = cMobilePhysics::AccelDueToGravity;
}

// FUNCTION: LEGORACERS2 0x495730
void cArcticBonusGame::Restart()
{
	cBonusGameManager::Restart();

	if (m_Difficulty) {
		m_StartTime = 300.0f;
	}
	else {
		m_StartTime = 360.0f;
	}

	m_TargetScore = 8;
	m_GameTimer = m_StartTime;
	m_maxCarriedItems = 5;
	m_bShowTarget = 1;
	m_BaseGravity = cMobilePhysics::AccelDueToGravity;
}

// FUNCTION: LEGORACERS2 0x495780
void cArcticBonusGame::LoadTextures()
{
	cBonusGameManager::LoadTextures();

	m_PickupIconOn = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\balloon.tga", tMapTypeBase, -1, 1, 1);
	m_PickupIconOff = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\balloon_grey.tga", tMapTypeBase, -1, 1, 1);
}

// FUNCTION: LEGORACERS2 0x4957d0
void cArcticBonusGame::ProcessPickup(void* p_pickup)
{
	if (m_numCarriedItems < m_maxCarriedItems && ((cBonusPickup*) p_pickup)->m_PickupState == 1) {
		if (!((cBonusPickup*) p_pickup)->IgnoreRacerCollision()) {
			m_numCarriedItems++;
			if (m_numCarriedItems == m_maxCarriedItems) {
				m_FullLoadTime = 0;
				m_FullLoadState = 0;
			}

			((cBonusPickup*) p_pickup)->SetState(tBonusPickupStateCarried, 0, 0);
			m_pScoreSound->StartSound();
		}
	}
}

// FUNCTION: LEGORACERS2 0x495830
float cArcticBonusGame::BonusGameGravity()
{
	return GravityMultiplier[m_numCarriedItems] * m_BaseGravity;
}

// FUNCTION: LEGORACERS2 0x495850
int cArcticBonusGame::StateActive(float p_time)
{
	m_GameTimer -= p_time;
	if (m_GameTimer < 0.0f) {
		m_GameTimer = 0;
		m_bSuccess = 0;
		PrepareEndState(0x8b);
	}

	if (m_Score == m_TargetScore) {
		m_bSuccess = 1;
		PrepareEndState(0x23);
	}

	if (m_numCarriedItems != 0) {
		Vector pos = m_vTargetPos;
		const Vector* target = m_pRacer->GetPosition();

		pos -= *target;
		float distSq = pos.GetLengthSquared();
		if (distSq < k_dropZoneRadiusSq) {
			m_DropTimer -= p_time;
			if (m_DropTimer < 0.0f) {
				m_DropTimer = k_dropInterval;
				DropPickup();
			}
		}
	}

	if (m_numCarriedItems == m_maxCarriedItems) {
		m_FullLoadTime += p_time;

		switch (m_FullLoadState) {
		case 0:
			if (m_FullLoadTime > 1.0f) {
				m_FullLoadState = 1;
				cNPCTextManager* voice = gTheGameManager.pNPCTextManager;
				voice->StartNPCText(tNPCTypeSparky, String24("BONUS_ARC1"), 7.5f, 0);
				return 1;
			}
			break;
		case 1:
			if (m_FullLoadTime > 8.5f) {
				DropAllPickups();
				cMobilePhysics::ChangeGravity(m_BaseGravity);
				gTheGameManager.pNPCTextManager->RemoveNPCText(tNPCTypeSparky);
				m_FullLoadState = 2;
				return 1;
			}
			break;
		}
	}

	return 1;
}

// STAND-IN, size fitted: PS2 cArcticBonusGame::Reset is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cArcticBonusGame::Reset()
{
	rand(); rand();
}
