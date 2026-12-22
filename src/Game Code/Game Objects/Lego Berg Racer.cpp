#include <math.h> // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Lego Berg Racer.h"
#include "Engine/Core/Description Init.h"
#include "Engine/Core/maths.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Collision/scInterface.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Objects/Lego Object Messages.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 18 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17;
};

// Static initialisers of this unit: 0x43ddd0/0x43dde0 (2 pi, from maths.h), 0x43ddf0/0x43de00
// ("noname"), 0x43de10/0x43de20, 0x43de40/0x43de50, 0x43de70/0x43de80, 0x43dea0/0x43deb0 (the
// derived constants below), 0x43ded0/0x43dee0 (the Berg's description BergInitSkel, Description Init.h).

// GLOBAL: LEGORACERS2 0x56cdb8
sInitSkeleton BergInitSkel = sInitSkeleton(
	sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("BIG BERG RACER"), &String24("")),
		sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
			0.8f, 0.1f, 0), 1000.0f, MatDiag(0.005f, 0.005f, 0.005f)),
		"game data\\animation\\theberg\\theberg.md2", 1),
	"game data\\animation\\theberg\\theberg.bsb",
	"game data\\animation\\theberg\\theberg.skn");

// Per-unit constants (loaded from this unit's .rdata, not folded).
// GLOBAL: LEGORACERS2 0x531310
const float cLegoBergRacer::m_MinRunScale = 0.3f;
// GLOBAL: LEGORACERS2 0x531314
const float cLegoBergRacer::m_MaxRunScale = 1.1f;
// GLOBAL: LEGORACERS2 0x531318
const float cLegoBergRacer::m_RunScaleAddition = 0.05f;
// GLOBAL: LEGORACERS2 0x53131c
const float cLegoBergRacer::m_IdleToRunFade = 1.2f;

// FUNCTION: LEGORACERS2 0x43e0c0
cBergBody::cBergBody(sInitSkeleton& p_desc) : cWalkerSkeleton(p_desc)
{
}

// FUNCTION: LEGORACERS2 0x43e0e0
cLegoBergRacer::cLegoBergRacer(sInitLegoRacer* p_desc) : cLegoRacer(p_desc)
{
}

// FUNCTION: LEGORACERS2 0x43e100
void cLegoBergRacer::InitialiseObject()
{
	// The object's own name, an array of this unit (the pooled literal belongs to Berg AI.cpp, D14).
	static char AIName[] = "cBergAIObject";

	int created = 0;
	if (!(GetControl().GetMemAlloced())) {
		created = 1;
		m_pBody = new cBergBody(BergInitSkel);
		m_pBody->GetControl().SetNoAutoDelete(1);
		m_pBody->m_pAi = this;
		SetupFootsteps();
	}
	m_pBody->InitialiseObject();
	m_pCurrentMobile = m_pBody;
	if (created == 1) {
		cRenderObject* instance = m_pBody->pRenderObject;
		cModel* model = instance->pModel;
		instance->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
		model->pShadowFaceInfo->SetDimensions(*model->pBoundingBox, 0.8f, 1.25f);
		model->pShadowFaceInfo->SetNoOffset();
	}
	m_pBody->PhysicsGroup = m_PhysicsGroup;
	cObjectControl* flags = &m_pBody->GetControl();
	flags->SetAIData(tAIDataWalker);
	cCollisionSystem::EnableCollisions(m_pBody->GetCollisionObject());
	{
		String24 name(AIName);
		m_AiObjectClass = name;
	}
	m_pAnim = (cAnimMaster*) m_pBody->m_pAnimMaster;
	m_pAnim->m_Mode = 1;
	m_IdleAnimID = m_pAnim->FindAnimationID("IDLE_LOOP", 1);
	m_RunAnimID = m_pAnim->FindAnimationID("RUN_LOOP", 1);
	m_pAnim->InitAnimIDIntoSlot(m_IdleAnimID, 0);
	m_pAnim->InitAnimIDIntoSlot(m_RunAnimID, 1);
	m_pAnim->SetManualParameters(0, 1.0f, 1.0f, 0);
	m_pAnim->SetManualParameters(1, 1.0f, 0.0f, 0);
	m_RunScale = cLegoBergRacer::m_MinRunScale;
	m_RunBlend = 0.0f;
	m_unk0x214 = Vector(0.0f, 0.0f, 0.0f);
	// PLUS: a played Berg gets the ground's surface and magnet tracks, which need the walker's racer
	m_pBody->InitialiseWalkingValues(IsPlayedWalker() ? this : 0, 0);
	cLegoRacer::InitialiseObject();
	SetDefaultMode();
	m_pBody->pRenderObject->SetFading(0);
}

// FUNCTION: LEGORACERS2 0x43e330
void cLegoBergRacer::ShutDownObject()
{
	cLegoRacer::ShutDownObject();
	((cBergBody*) m_pCurrentMobile)->pRenderObject->SetShadowable(0, 0, 1);
	m_pBody->ShutDownObject();
	ShutdownFootsteps();
	if (m_pBody) {
		delete m_pBody;
	}
}

// FUNCTION: LEGORACERS2 0x43e370
int cLegoBergRacer::UpdateObject(float p_time)
{
	int result = cLegoRacer::UpdateObject(p_time);
	switch (m_Mode) {
	case tBergModeStanding:
		ModeStanding(p_time);
		break;
	case tBergModeRunning:
		ModeRunning(p_time);
		break;
	}
	float axis = (float) GetWalkerInput().m_D[0] * (1.0f / 127.0f); // PLUS
	float turn = 0.0f;
	if (axis > 0.1f) {
		turn = 100.0f;
	} else if (axis < -0.1f) {
		turn = -100.0f;
	}
	float pace = 3.5f;
	if (IsPlayedWalker()) { // PLUS: as the played mech
		turn = 100.0f * k_PlayedWalkerTurn * axis;
		pace *= 1.0f - (1.0f - k_PlayedWalkerCornerPace) * fabsf(axis);
	}
	m_pBody->SteerWalkerSkeletonByAngle(turn);
	m_pBody->MoveWalkerSkeleton(pace, 0);
	SetPosition(*m_pBody->GetPosition(), 1);
	SetOrientation(*m_pBody->GetQuaternion(), 1);
	if (IsPlayedWalker()) {
		UpdatePlayedWalker(); // PLUS
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x43e450
int cBergBody::SpecialCameraControl(cCamera* p_camera, int& p_result)
{
	m_pAi->ProcessNormalRacerCamera(p_camera, p_result, 8.0f, 1.0f);
	return 1;
}

// FUNCTION: LEGORACERS2 0x43e480
void cLegoBergRacer::ChangeBergMode(int p_state)
{
	if (p_state != tBergModeRunning) {
		InitModeStanding();
	} else {
		InitModeRunning();
	}
}

// FUNCTION: LEGORACERS2 0x43e4a0
void cLegoBergRacer::SetDefaultMode()
{
	Quaternion rot = *GetOrientation();
	m_pBody->SetForwardDirFromQuat(rot);
	ChangeCurrentMobile((cGeneralMobile*) m_pCurrentMobile, (cGeneralMobile*) m_pBody);
	InitModeStanding();
}

// FUNCTION: LEGORACERS2 0x43e500
void cLegoBergRacer::InitModeStanding()
{
	m_Mode = tBergModeStanding;
}

// FUNCTION: LEGORACERS2 0x43e510
void cLegoBergRacer::ModeStanding(float p_time)
{
	cControlData input = GetWalkerInput(); // PLUS
	if (input.m_Buttons[1] & 1) {
		ChangeBergMode(10);
	}
	if (m_RunBlend > 0.0f) {
		m_RunBlend = m_RunBlend - cLegoBergRacer::m_IdleToRunFade * p_time;
		if (m_RunBlend < 0.0f) {
			m_RunBlend = 0.0f;
		}
	}
	m_pAnim->SetManualParameters(0, 1.0f, 1.0f - m_RunBlend, 0);
	m_pAnim->SetManualParameters(1, m_RunScale, m_RunBlend, 0);
}

// FUNCTION: LEGORACERS2 0x43e5b0
void cLegoBergRacer::InitModeRunning()
{
	m_Mode = tBergModeRunning;
}

// FUNCTION: LEGORACERS2 0x43e5c0
void cLegoBergRacer::ModeRunning(float p_time)
{
	if (m_RunBlend < 1.0f) {
		m_RunBlend = cLegoBergRacer::m_IdleToRunFade * p_time + m_RunBlend;
		if (m_RunBlend > 1.0f) {
			m_RunBlend = 1.0f;
		}
		m_pAnim->SetManualParameters(0, 1.0f, 1.0f - m_RunBlend, 0);
	}
	cControlData state = GetWalkerInput(); // PLUS
	if (state.m_Bit1) {
		m_RunScale = m_RunScale - cLegoBergRacer::m_RunScaleAddition * 3.0f;
	} else if (state.m_Bit0) {
		if (m_RunScale < cLegoBergRacer::m_MaxRunScale) {
			m_RunScale = cLegoBergRacer::m_RunScaleAddition + m_RunScale;
			if (m_RunScale > cLegoBergRacer::m_MaxRunScale) {
				m_RunScale = cLegoBergRacer::m_MaxRunScale;
			}
		}
	} else {
		m_RunScale = m_RunScale - cLegoBergRacer::m_RunScaleAddition * 0.2f;
	}
	if (m_RunScale < cLegoBergRacer::m_MinRunScale) {
		m_RunScale = cLegoBergRacer::m_MinRunScale;
		ChangeBergMode(9);
	}
	m_pAnim->SetManualParameters(1, m_RunScale, m_RunBlend, 0);
	if (m_RunScale > 0.1f) {
		m_pBody->ProcessFootsteps(1);
	}
}

// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cLegoBergRacer::StopPlayerMoving(int p_flag)
{
	if (IsPlayedWalker()) { // PLUS
		m_RacerFlags = p_flag ? m_RacerFlags | 0x200 : m_RacerFlags & ~0x200;
	}
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLegoBergRacer::KillPlayerMotion()
{
}

// Out of line in the original: the slots point at the extern fold groups (D39).
// FUNCTION: LEGORACERS2 0x446630 FOLDED
void cLegoBergRacer::SetIgnorePlayerInputs(int p_flag)
{
	SetIgnoreControllerInputs(p_flag);
}

// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cLegoBergRacer::TurboBoost(float p_a)
{
}

// FUNCTION: LEGORACERS2 0x446640 FOLDED
void cLegoBergRacer::SetPosition(const Vector& p_pos, int p_flag)
{
	m_pBody->SetPosition(p_pos);
	if (p_flag) {
		Vector* dst = &m_Position;
		Vector* pos = m_pBody->GetPosition();
		*dst = *pos;
		dst->x = m_PositionOffset.x + dst->x;
		dst->y = m_PositionOffset.y + dst->y;
		dst->z = m_PositionOffset.z + dst->z;
	}
}

// FUNCTION: LEGORACERS2 0x43e710 FOLDED
void cLegoBergRacer::SetOrientation(const Quaternion& p_rot, int p_update)
{
	m_pBody->SetOrientation(p_rot);
	if (p_update) {
		m_Orientation.Quaternion::operator=(*m_pBody->GetQuaternion());
		m_Orientation *= m_Tilt;
	}
}

// FUNCTION: LEGORACERS2 0x4c1d20 FOLDED
void cLegoBergRacer::HitRacerWithWeapon(int p_a, float p_b, void* p_c)
{
}

// FUNCTION: LEGORACERS2 0x489970 FOLDED
void cBergBody::ProcessMessage(String24& p_event, void* p_data)
{
	// PLUS: a played Berg collects pickups
	if (m_pAi->IsPlayedWalker() && p_event == LRMSG_HitPickup) {
		m_pAi->ProcessMessage(LRMSG_HitPickup, p_data);
	}
}

// FUNCTION: LEGORACERS2 0x43e770
void cLegoBergRacer::SetupFootsteps()
{
	cBergBody* body = m_pBody;
	sSkelFootsteps* voice = body->FUN_inline_Voice();
	voice->m_On = 1;
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	String24* owner = &m_pBody->Name;
	// static local at 0x56cfd8 (not a reccmp GLOBAL: D8)
	static sInitSoundEffect BergSound1("Thud", "game data\\sounds\\footstep\\grass07.vag", *owner);
	sound->SfxAddSound(&BergSound1, m_pBody, 0);
	voice->m_Voices[0] = sound->SfxGetSound(m_pBody, &String24("Thud"));
	voice->m_numVoices = 1;
	voice->m_Voices[0]->SetVol(0.5f, 0.5f);
	voice->m_Voices[0]->SetPitch(1.0f);
	voice->m_Voices[0]->SetFlags(0x80);
	voice->m_Voices[0]->StopSound();
	voice->m_Steps[0].m_unk0x04 = 1.0f;
	voice->m_Steps[1].m_unk0x04 = 1.0f;
	voice->m_numSteps = 2;
	voice->m_Steps[0].m_Frame = 0;
	voice->m_Steps[0].m_VoiceIndex = 0;
	voice->m_Steps[1].m_Frame = 15.0f;
	voice->m_Steps[1].m_VoiceIndex = 0;
}

// FUNCTION: LEGORACERS2 0x43e980
void cLegoBergRacer::ShutdownFootsteps()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sound->SfxRemoveSound(m_pBody->FUN_inline_Voice()->m_Voices[0]);
}

// FUNCTION: LEGORACERS2 0x43e9b0
Vector* cLegoBergRacer::GetLastGroundContact()
{
	return &m_pBody->m_LastGroundContact;
}

// FUNCTION: LEGORACERS2 0x43e9c0
Vector* cLegoBergRacer::GetSurfaceNormal()
{
	return &m_pBody->m_SurfaceNormal;
}
