#include <math.h> // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Lego Mech Racer.h"
#include "Engine/Core/Description Init.h"

#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Engine/Core/maths.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Race Control.h" // match-only: nothing here uses it; its declarations settle the file-context tie (G10) of SetupFootsteps 0x446790
#include "Game Code/Weapons/Lego Weapons.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Animation/Anim Master.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Collision/scInterface.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Objects/Plus Walker.h" // PLUS
#include "Engine/Render/Render Object.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 16 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15;
};

// The mech's movement modes (m_mode; ChangeMechMode, PS2).
enum eMechMode {
	c_mechModeStanding = 6,
	c_mechModeRunning = 7,
	c_mechModeJumping = 8
};

// Unit 0x445bd0 - 0x447190. 0x445bd0 / 0x445be0 are the maths.h initialiser; the following 5-byte-thunk + initialiser
// pairs (0x445bf0 ... 0x445cd0) initialise the globals below, 0x445cd0 / 0x445ce0 the description of the body.

// GLOBAL: LEGORACERS2 0x5316a8
const float cLegoMechRacer::m_MinRunScale = 0.6f;

// GLOBAL: LEGORACERS2 0x5316ac
const float cLegoMechRacer::m_MaxRunScale = 1.3f;

// GLOBAL: LEGORACERS2 0x5316b0
const float cLegoMechRacer::m_RunScaleAddition = 0.05f;

// GLOBAL: LEGORACERS2 0x5316b4
const float cLegoMechRacer::m_IdleToRunFade = 1.2f;

// The description of the body: sInitSkeleton (skn, bsb, md2) with the object's name.
// GLOBAL: LEGORACERS2 0x56e2a0
sInitSkeleton MechInitSkel = sInitSkeleton(
	sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("BIG STOMPY MECH RACER"), &String24("")),
		sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
			0.5f, 0.2f, 0), 2000.0f, MatDiag(0.005f, 0.005f, 0.005f)),
		"game data\\animation\\bluemech\\bluemech.md2", 1),
	"game data\\animation\\bluemech\\bluemech.bsb",
	"game data\\animation\\bluemech\\bluemech.skn");

// FUNCTION: LEGORACERS2 0x445ec0
cMechBody::cMechBody(sInitSkeleton& p_desc) : cWalkerSkeleton(p_desc)
{
}

// FUNCTION: LEGORACERS2 0x445ef0
cLegoMechRacer::cLegoMechRacer(sInitLegoRacer* p_desc) : cLegoRacer(p_desc)
{
}

// FUNCTION: LEGORACERS2 0x445f40
void cLegoMechRacer::InitialiseObject()
{
	// The object's own name, an array of this unit (the pooled literal belongs to Mech AI.cpp).
	static char AIName[] = "cMechAIObject";

	const PlusWalker::sModel* plus = IsPlayedWalker() ? PlusWalker::Selected : 0; // PLUS
	int created = 0;
	if (!(GetControl().GetMemAlloced())) {
		created = 1;
		m_pBody = new cMechBody(plus ? *plus->m_pDesc : MechInitSkel); // PLUS
		m_pBody->GetControl().SetNoAutoDelete(1);
		m_pBody->m_pMechRacer = this;
		SetupFootsteps();
	}

	if (plus && created == 1) {
		m_pBody->pRenderObject->Initialise(); // PLUS: the model loaded first, to shrink its collision shape
		PlusWalker::ScaleModel(m_pBody->pRenderObject->pModel, plus->m_Scale);
	}
	m_pBody->InitialiseObject();
	if (plus && created == 1) {
		PlusWalker::Turned = plus->m_Backwards ? m_pBody : 0;
		PlusWalker::ScaleBones(m_pBody, plus->m_Scale);
	}
	m_pCurrentMobile = m_pBody;
	if (created == 1) {
		cModel* model = m_pBody->pRenderObject->pModel;
		m_pBody->pRenderObject->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
		model->pShadowFaceInfo->SetDimensions(*model->pBoundingBox, 1.5f, 1.25f);
		model->pShadowFaceInfo->SetNoOffset();
	}

	cObjectControl& flags = m_pBody->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	flags.SetAIData(tAIDataWalker);
	cCollisionSystem::EnableCollisions(m_pBody->cMobilePhysics::GetCollisionObject());
	m_AiObjectClass = AIName;
	m_pAnim = m_pBody->m_pAnimMaster;
	m_pAnim->m_Mode = 1;
	// PLUS: the Martian walkers have only WALK_LOOP and RUN_LOOP
	m_IdleAnimID = m_pAnim->FindAnimationID((char*) (plus ? "WALK_LOOP" : "IDLE_LOOP"), 1);
	m_RunAnimID = m_pAnim->FindAnimationID((char*) (plus ? "RUN_LOOP" : "SUPERRUN_LOOP"), 1);
	m_pAnim->InitAnimIDIntoSlot(m_IdleAnimID, 0);
	m_pAnim->InitAnimIDIntoSlot(m_RunAnimID, 1);
	// PLUS: standing still is the walk clip all but stopped (at 0 the player would never compute a pose)
	m_pAnim->SetManualParameters(0, plus ? 0.0001f : 1.0f, 1.0f, 0);
	m_pAnim->SetManualParameters(1, 1.0f, 0.0f, 0);
	m_RunScale = m_MinRunScale;
	m_RunBlend = 0.0f;
	m_MoveVelocity = Vector(0.0f, 0.0f, 0.0f);
	m_pBody->InitialiseWalkingValues(this, 1);
	if (IsPlayedWalker()) {
		// PLUS: its own weapons pass through it, as a car's do; the shield animator draws its shield
		m_pBody->PhysicsGroup = m_PhysicsGroup;
	}
	cLegoRacer::InitialiseObject();
	if (CanHaveShield() == 1) {
		gTheGameManager.AddToShieldAnimator(m_pBody->pRenderObject, 0);
	}

	m_pBody->pRenderObject->SetFading(0);
	SetDefaultMode();
}

// FUNCTION: LEGORACERS2 0x446180
void cLegoMechRacer::ShutDownObject()
{
	if (CanHaveShield() == 1) {
		gTheGameManager.RemoveFromShieldAnimator(m_pBody->pRenderObject);
	}

	cLegoRacer::ShutDownObject();
	m_pCurrentMobile->pRenderObject->SetShadowable(0, 0, 1);
	m_pBody->ShutDownObject();
	ShutdownFootsteps();
	if (PlusWalker::Turned == m_pBody) {
		PlusWalker::Turned = 0; // PLUS
	}
	if (m_pBody) {
		delete m_pBody;
	}
}

// FUNCTION: LEGORACERS2 0x4461e0
int cLegoMechRacer::UpdateObject(float p_time)
{
	int result = cLegoRacer::UpdateObject(p_time);
	if (CanHaveShield() == 1) {
		m_pBody->pRenderObject->SetForcedMaterial(m_ForcedMaterial);
		m_pBody->pRenderObject->SetForcedTexture(m_ForcedTexture);
		m_pBody->pRenderObject->SetOverrideType(1);
		if (m_ShieldDuration > 0.0f) {
			float fade = m_ShieldFade; // float local: the orig passes it with fld / fstp [esp]
			gTheGameManager.SetShieldAnimator(m_pBody->pRenderObject, fade);
		}
	}

	switch (m_Mode) {
	case c_mechModeStanding:
		ModeStanding(p_time);
		break;
	case c_mechModeRunning:
		ModeRunning(p_time);
		break;
	case c_mechModeJumping:
		ModeJumping(p_time);
		break;
	}

	cControlData input = GetWalkerInput(); // PLUS
	int analog = input.m_D[0];
	float value = analog * 0.007874016f;
	float steer = 0.0f;
	if (value > 0.1f) {
		steer = 100.0f;
	}
	else if (value < -0.1f) {
		steer = -100.0f;
	}

	float pace = 1.0f;
	if (IsPlayedWalker()) {
		// PLUS: a human turns faster than the boss does, and slower while turning, to get round a track
		steer = 100.0f * k_PlayedWalkerTurn * value;
		pace = 1.0f - (1.0f - k_PlayedWalkerCornerPace) * fabsf(value);
		const PlusWalker::sModel* plus = PlusWalker::Selected;
		if (plus) {
			// their clips' own root motion is 4 to 20 units a second (and jerks): a steady speed instead
			m_pBody->m_Velocity = Vector(0.0f, 0.0f, plus->m_Speed * m_RunBlend * (m_RunScale / m_MaxRunScale));
		}
	}

	m_pBody->SteerWalkerSkeletonByAngle(steer);
	m_pBody->MoveWalkerSkeleton(pace, 0);
	if (IsPlayedWalker()) {
		// PLUS: the original never updates the mech racer's own position (the HUD map and weapons read it)
		m_Position = *m_pBody->GetPosition();
		m_Orientation.Quaternion::operator=(*m_pBody->GetQuaternion());
		m_Orientation *= m_Tilt;
		UpdatePlayedWalker();
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x446350
int cMechBody::SpecialCameraControl(cCamera* p_camera, int& p_result)
{
	const PlusWalker::sModel* plus = m_pMechRacer->IsPlayedWalker() ? PlusWalker::Selected : 0; // PLUS
	m_pMechRacer->ProcessNormalRacerCamera(p_camera, p_result, plus ? plus->m_CamDistance : 20.0f, plus ? plus->m_CamHeight : 1.0f);
	return 1;
}

// FUNCTION: LEGORACERS2 0x446380
void cLegoMechRacer::ChangeMechMode(int p_mode)
{
	switch (p_mode) {
	case c_mechModeStanding:
		InitModeStanding();
		break;
	case c_mechModeRunning:
		InitModeRunning();
		break;
	case c_mechModeJumping:
		InitModeJumping();
		break;
	}
}

// FUNCTION: LEGORACERS2 0x4463b0
void cLegoMechRacer::SetDefaultMode()
{
	Quaternion rot = *GetOrientation();
	m_pBody->SetForwardDirFromQuat(rot);
	ChangeCurrentMobile((cGeneralMobile*) m_pCurrentMobile, (cGeneralMobile*) m_pBody);
	InitModeStanding();
}

// FUNCTION: LEGORACERS2 0x446410
void cLegoMechRacer::InitModeStanding()
{
	m_Mode = 6;
}

// FUNCTION: LEGORACERS2 0x446420
void cLegoMechRacer::ModeStanding(float p_time)
{
	cControlData in = GetWalkerInput(); // PLUS
	if (in.m_Bit0) {
		ChangeMechMode(7);
	}

	if (m_RunBlend > 0.0f) {
		m_RunBlend = m_RunBlend - m_IdleToRunFade * p_time;
		if (m_RunBlend < 0.0f) {
			m_RunBlend = 0.0f;
		}
	}

	const PlusWalker::sModel* plus = IsPlayedWalker() ? PlusWalker::Selected : 0; // PLUS
	m_pAnim->SetManualParameters(0, plus ? 0.0001f : 1.0f, 1.0f - m_RunBlend, 0);
	m_pAnim->SetManualParameters(1, plus ? m_RunScale * plus->m_AnimSpeed / m_MaxRunScale : m_RunScale, m_RunBlend, 0);
}

// FUNCTION: LEGORACERS2 0x4464c0
void cLegoMechRacer::InitModeRunning()
{
	m_Mode = 7;
}

// FUNCTION: LEGORACERS2 0x4464d0
void cLegoMechRacer::ModeRunning(float p_time)
{
	if (m_RunBlend < 1.0f) {
		m_RunBlend = m_IdleToRunFade * p_time + m_RunBlend;
		if (m_RunBlend > 1.0f) {
			m_RunBlend = 1.0f;
		}

		const PlusWalker::sModel* plus = IsPlayedWalker() ? PlusWalker::Selected : 0; // PLUS
		m_pAnim->SetManualParameters(0, plus ? 0.0001f : 1.0f, 1.0f - m_RunBlend, 0);
	}

	cControlData input = GetWalkerInput(); // PLUS
	if (input.m_Bit1) {
		m_RunScale = m_RunScale - m_RunScaleAddition * 3.0f;
	}
	else if (input.m_Bit0) {
		if (m_RunScale < m_MaxRunScale) {
			m_RunScale = m_RunScaleAddition + m_RunScale;
			if (m_RunScale > m_MaxRunScale) {
				m_RunScale = m_MaxRunScale;
			}
		}
	}
	else {
		m_RunScale = m_RunScale - m_RunScaleAddition * 0.2f;
	}

	if (m_RunScale < m_MinRunScale) {
		m_RunScale = m_MinRunScale;
		ChangeMechMode(6);
	}

	const PlusWalker::sModel* plus = IsPlayedWalker() ? PlusWalker::Selected : 0; // PLUS
	m_pAnim->SetManualParameters(1, plus ? m_RunScale * plus->m_AnimSpeed / m_MaxRunScale : m_RunScale, m_RunBlend, 0);
	if (m_RunScale > 0.0f) {
		m_pBody->ProcessFootsteps(1);
	}
}

// Empty on PC (PS2 has a body); the linker shared it with the other empty `ret 4` functions.
// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cLegoMechRacer::ModeJumping(float)
{
}

// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cLegoMechRacer::StopPlayerMoving(int p_flag)
{
	if (IsPlayedWalker()) { // PLUS
		m_RacerFlags = p_flag ? m_RacerFlags | 0x200 : m_RacerFlags & ~0x200;
	}
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLegoMechRacer::KillPlayerMotion()
{
}

// FUNCTION: LEGORACERS2 0x446620
void cLegoMechRacer::InitModeJumping()
{
	m_Mode = 8;
}

// FUNCTION: LEGORACERS2 0x446630 FOLDED
void cLegoMechRacer::SetIgnorePlayerInputs(int p_flag)
{
	SetIgnoreControllerInputs(p_flag);
}

// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cLegoMechRacer::TurboBoost(float p_a)
{
}

// FUNCTION: LEGORACERS2 0x446640 FOLDED
void cLegoMechRacer::SetPosition(const Vector& p_pos, int p_flag)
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

// 0x43e710 (the code is identical to the 0x43e0e0 class's, which the linker folded: not annotated here)
// FUNCTION: LEGORACERS2 0x43e710 FOLDED
void cLegoMechRacer::SetOrientation(const Quaternion& p_rot, int p_flag)
{
	m_pBody->SetOrientation(p_rot);
	if (p_flag) {
		Quaternion* dst = &m_Orientation;
		Quaternion* rot = m_pBody->GetQuaternion();
		*dst = *rot;
		*dst *= m_Tilt;
	}
}

// FUNCTION: LEGORACERS2 0x4466b0
void cLegoMechRacer::HitRacerWithWeapon(int p_a, float p_b, void* p_c)
{
	TriggerShield(5.0f);
}

// FUNCTION: LEGORACERS2 0x4466c0
void cMechBody::ProcessMessage(String24& p_name, void* p_data)
{
	cLegoRacer* driver = m_pRacer;
	// PLUS: a played mech collects pickups
	if (driver && driver->IsPlayedWalker() && p_name == LRMSG_HitPickup) {
		driver->ProcessMessage(LRMSG_HitPickup, p_data);
	}
	if (driver && driver->m_RacerType == tRacerTypeMarsBoss) {
		if (p_name == LRMSG_HitByCorkScrew) {
			driver->HitRacerWithWeapon(4, 255.0f, 0);
		}

		if (p_name == LRMSG_HitBySlizer) {
			m_pRacer->HitRacerWithWeapon(5, 0.0f, 0);
			((cLegoWeapon*) p_data)->DeactivateWeapon();
		}

		if (p_name == LRMSG_HitByBloodhound) {
			m_pRacer->HitRacerWithWeapon(3, 170.0f, 0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x446790
void cLegoMechRacer::SetupFootsteps()
{
	cMechBody* body = m_pBody; // same local as ShutdownFootsteps
	float volume = 0.5f;          // as in cLegoMiniFig::SetupLegodudeFootsteps
	int numVoices = 6;
	sSkelFootsteps* steps = &body->m_Footsteps;
	steps->m_On = 1;
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	String24* owner = &m_pBody->Name;
	const PlusWalker::sModel* plus = IsPlayedWalker() ? PlusWalker::Selected : 0;
	if (plus) {
		SetupPlusFootsteps(*plus); // PLUS
		return;
	}
	static sInitSoundEffect BlueSound1("Thud", "game data\\sounds\\mars\\bluemech\\foot.vag", *owner);
	static sInitSoundEffect BlueSound2("Piston", "game data\\sounds\\mars\\bluemech\\pressure.vag", *owner);
	static sInitSoundEffect BlueSound3("Swivel", "game data\\sounds\\mars\\bluemech\\turner.vag", *owner);
	static sInitSoundEffect BlueSound4("Thud2", "game data\\sounds\\mars\\bluemech\\foot.vag", *owner);
	static sInitSoundEffect BlueSound5("Piston2", "game data\\sounds\\mars\\bluemech\\pressure.vag", *owner);
	static sInitSoundEffect BlueSound6("Swivel2", "game data\\sounds\\mars\\bluemech\\turner.vag", *owner);
	sound->SfxAddSound(&BlueSound1, m_pBody, 0);
	sound->SfxAddSound(&BlueSound2, m_pBody, 0);
	sound->SfxAddSound(&BlueSound3, m_pBody, 0);
	sound->SfxAddSound(&BlueSound4, m_pBody, 0);
	sound->SfxAddSound(&BlueSound5, m_pBody, 0);
	sound->SfxAddSound(&BlueSound6, m_pBody, 0);
	steps->m_Voices[0] = sound->SfxGetSound(m_pBody, &String24("Thud"));
	steps->m_Voices[1] = sound->SfxGetSound(m_pBody, &String24("Piston"));
	steps->m_Voices[2] = sound->SfxGetSound(m_pBody, &String24("Swivel"));
	steps->m_Voices[3] = sound->SfxGetSound(m_pBody, &String24("Thud2"));
	steps->m_Voices[4] = sound->SfxGetSound(m_pBody, &String24("Piston2"));
	steps->m_Voices[5] = sound->SfxGetSound(m_pBody, &String24("Swivel2"));
	steps->m_numVoices = numVoices;
	for (int i = 0; i < 6; i++) {
		steps->m_Voices[i]->SetVol(volume, volume);
		steps->m_Voices[i]->SetPitch(1.0f);
		steps->m_Voices[i]->SetFlags(0x80);
		steps->m_Voices[i]->StopSound();
	}

	steps->m_numSteps = 6;
	steps->m_Steps[0].m_Frame = 0.0f;
	steps->m_Steps[0].m_VoiceIndex = 0;
	steps->m_Steps[0].m_Dust = 8.0f;
	steps->m_Steps[1].m_Frame = 2.0f;
	steps->m_Steps[1].m_VoiceIndex = 1;
	steps->m_Steps[1].m_Dust = 0.0f;
	steps->m_Steps[2].m_Frame = 5.0f;
	steps->m_Steps[2].m_VoiceIndex = 2;
	steps->m_Steps[2].m_Dust = 0.0f;
	steps->m_Steps[3].m_Frame = 15.0f;
	steps->m_Steps[3].m_VoiceIndex = 3;
	steps->m_Steps[3].m_Dust = 8.0f;
	steps->m_Steps[4].m_Frame = 17.0f;
	steps->m_Steps[4].m_VoiceIndex = 4;
	steps->m_Steps[4].m_Dust = 0.0f;
	steps->m_Steps[5].m_Frame = 20.0f;
	steps->m_Steps[5].m_VoiceIndex = 5;
	steps->m_Steps[5].m_Dust = 0.0f;
}

// PLUS: six voices whatever the walker (ShutdownFootsteps removes six), the first m_NumSteps of them used
void cLegoMechRacer::SetupPlusFootsteps(const PlusWalker::sModel& p_model)
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sSkelFootsteps* steps = &m_pBody->m_Footsteps;
	static const char* names[6] = {"Thud", "Piston", "Swivel", "Thud2", "Piston2", "Swivel2"};
	for (int i = 0; i < 6; i++) {
		sInitSoundEffect desc(names[i], p_model.m_Sounds[i], m_pBody->Name);
		sound->SfxAddSound(&desc, m_pBody, 0);
		steps->m_Voices[i] = sound->SfxGetSound(m_pBody, &String24(names[i]));
		steps->m_Voices[i]->SetVol(0.5f, 0.5f);
		steps->m_Voices[i]->SetPitch(1.0f);
		steps->m_Voices[i]->SetFlags(0x80);
		steps->m_Voices[i]->StopSound();
		steps->m_Steps[i].m_Frame = p_model.m_StepFrame[i];
		steps->m_Steps[i].m_VoiceIndex = i;
		steps->m_Steps[i].m_Dust = 0.0f;
	}
	steps->m_numVoices = 6;
	steps->m_numSteps = p_model.m_NumSteps;
}

// FUNCTION: LEGORACERS2 0x447120
void cLegoMechRacer::ShutdownFootsteps()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	cMechBody* body = m_pBody;
	sSkelFootsteps* steps = &body->m_Footsteps;
	sound->SfxRemoveSound(steps->m_Voices[5]);
	sound->SfxRemoveSound(steps->m_Voices[4]);
	sound->SfxRemoveSound(steps->m_Voices[3]);
	sound->SfxRemoveSound(steps->m_Voices[2]);
	sound->SfxRemoveSound(steps->m_Voices[1]);
	sound->SfxRemoveSound(steps->m_Voices[0]);
}
