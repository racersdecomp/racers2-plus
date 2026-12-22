#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Objects/Stomper Mech.h"
#include "Engine/Animation/Anim Master.h"

#include "Game Code/Game Objects/cFlare.h"
#include "Engine/Core/maths.h"
#include "Engine/Sound/PC Sound Engine.h" // sInitSoundEffect
#include "Game Code/Effects/Camera Shaker.h"

#include <string.h>

// match-only GUARD-PAD (rules D35, D37): 47 unused class-static declarations move 2 of 2 guards of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20, s_pad21, s_pad22, s_pad23, s_pad24, s_pad25, s_pad26, s_pad27, s_pad28, s_pad29,
		s_pad30, s_pad31, s_pad32, s_pad33, s_pad34, s_pad35, s_pad36, s_pad37, s_pad38, s_pad39,
		s_pad40, s_pad41, s_pad42, s_pad43, s_pad44, s_pad45, s_pad46;
};

// Static initialisers: 0x4919d0 (2 pi, maths.h), 0x4919f0 (name), 0x491a10 / 0x491a40 (floats),
// 0x4933d0 (the factory). 0x493160 - 0x493230 are the (empty) destructors of the fourteen static
// sound descriptions in the slot 4 function; 0x493420 / 0x493430 / 0x493440 are compiler thunks.

// Defined further down, where the original has its initialiser 0x4933d0: its name string follows the
// strings of the functions before it (D14).

// GLOBAL: LEGORACERS2 0x5490ec
cObjectFactory* pRegisterLegoStomperMech = &RegisterLegoStomperMech;

// FUNCTION: LEGORACERS2 0x491a60
cLegoStomperMech::cLegoStomperMech(sInitSkeleton& p_desc)
	: cSkeleton(p_desc), m_StepCount(0), m_StepIndex(0), m_PreviousStepIndex(0), m_Wrapped(0), m_WrapTime(0)
{
}

// FUNCTION: LEGORACERS2 0x491ab0
void cLegoStomperMech::InitialiseObject()
{
	int created = 0;
	if (!(GetControl().GetMemAlloced())) {
		created = 1;
		cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);

		char buf[256];
		strcpy(buf, Name.Name);
		StrToUpper(buf); // PORT: strupr
		char first = buf[0]; // UNSURE-FORM: a local for buf[0] in the BLUE/BEAST tests only; all-buf[0], all-first and the extra buf[1] local measured
		if (first == 'B' && buf[1] == 'L' && buf[2] == 'U' && buf[3] == 'E') {
			m_Type = tStomperTypeBlue;
		}
		else if (buf[0] == 'H' && buf[1] == 'O' && buf[2] == 'P' && buf[3] == 'P' && buf[4] == 'E' && buf[5] == 'R') {
			m_Type = tStomperTypeHopper;
		}
		else if (first == 'B' && buf[1] == 'E' && buf[2] == 'A' && buf[3] == 'S' && buf[4] == 'T') {
			m_Type = tStomperTypeBeast;
		}
		else if (buf[0] == 'T' && buf[1] == 'R' && buf[2] == 'E' && buf[3] == 'X') {
			m_Type = tStomperTypeTRex;
		}
		else if (buf[0] == 'S' && buf[1] == 'T' && buf[2] == 'E' && buf[3] == 'G') {
			m_Type = tStomperTypeSteg;
		}
		else {
			m_Type = tStomperTypeUnknown;
		}

		switch (m_Type) {
		case tStomperTypeBlue: {
			m_StepCount = 6;
			static sInitSoundEffect BlueSound1("Thud", "game data\\sounds\\mars\\bluemech\\foot.vag", GetName());
			static sInitSoundEffect BlueSound2("Piston", "game data\\sounds\\mars\\bluemech\\pressure.vag", GetName());
			static sInitSoundEffect BlueSound3("Swivel", "game data\\sounds\\mars\\bluemech\\turner.vag", GetName());
			static sInitSoundEffect BlueSound4("Thud2", "game data\\sounds\\mars\\bluemech\\foot.vag", GetName());
			static sInitSoundEffect BlueSound5("Piston2", "game data\\sounds\\mars\\bluemech\\pressure.vag", GetName());
			static sInitSoundEffect BlueSound6("Swivel2", "game data\\sounds\\mars\\bluemech\\turner.vag", GetName());
			sm->SfxAddSound(&BlueSound1, this, 0);
			sm->SfxAddSound(&BlueSound2, this, 0);
			sm->SfxAddSound(&BlueSound3, this, 0);
			sm->SfxAddSound(&BlueSound4, this, 0);
			sm->SfxAddSound(&BlueSound5, this, 0);
			sm->SfxAddSound(&BlueSound6, this, 0);
			cSoundVoice* sound0 = sm->SfxGetSound(this, &String24("Thud"));
			cSoundVoice* sound1 = sm->SfxGetSound(this, &String24("Piston"));
			cSoundVoice* sound2 = sm->SfxGetSound(this, &String24("Swivel"));
			cSoundVoice* sound3 = sm->SfxGetSound(this, &String24("Thud2"));
			cSoundVoice* sound4 = sm->SfxGetSound(this, &String24("Piston2"));
			cSoundVoice* sound5 = sm->SfxGetSound(this, &String24("Swivel2"));
			m_Steps[0].m_Time = 0.0f;
			m_Steps[0].m_pSound = sound0;
			m_Steps[0].m_Dust = 8.0f;
			m_Steps[1].m_Time = 2.0f;
			m_Steps[1].m_pSound = sound1;
			m_Steps[1].m_Dust = 0.0f;
			m_Steps[2].m_Time = 5.0f;
			m_Steps[2].m_pSound = sound2;
			m_Steps[2].m_Dust = 0.0f;
			m_Steps[3].m_Time = 15.0f;
			m_Steps[3].m_pSound = sound3;
			m_Steps[3].m_Dust = 8.0f;
			m_Steps[4].m_Time = 17.0f;
			m_Steps[4].m_pSound = sound4;
			m_Steps[4].m_Dust = 0.0f;
			m_Steps[5].m_Time = 20.0f;
			m_Steps[5].m_pSound = sound5;
			m_Steps[5].m_Dust = 0.0f;
			break;
		}
		case tStomperTypeBeast: {
			m_StepCount = 4;
			static sInitSoundEffect BeastSound1("BLift", "game data\\sounds\\mars\\scorleg.vag", GetName());
			static sInitSoundEffect BeastSound2("BThud", "game data\\sounds\\mars\\bluemech\\foot.vag", GetName());
			static sInitSoundEffect BeastSound3("BLift2", "game data\\sounds\\mars\\scorleg.vag", GetName());
			static sInitSoundEffect BeastSound4("BThud2", "game data\\sounds\\mars\\bluemech\\foot.vag", GetName());
			sm->SfxAddSound(&BeastSound1, this, 0);
			sm->SfxAddSound(&BeastSound2, this, 0);
			sm->SfxAddSound(&BeastSound3, this, 0);
			sm->SfxAddSound(&BeastSound4, this, 0);
			cSoundVoice* sound0 = sm->SfxGetSound(this, &String24("BLift"));
			cSoundVoice* sound1 = sm->SfxGetSound(this, &String24("BThud"));
			cSoundVoice* sound2 = sm->SfxGetSound(this, &String24("BLift2"));
			cSoundVoice* sound3 = sm->SfxGetSound(this, &String24("BThud2"));
			m_Steps[0].m_Time = 1.0f;
			m_Steps[0].m_pSound = sound0;
			m_Steps[0].m_Dust = 0.0f;
			m_Steps[1].m_Time = 40.0f;
			m_Steps[1].m_pSound = sound1;
			m_Steps[1].m_Dust = 10.0f;
			m_Steps[2].m_Time = 51.0f;
			m_Steps[2].m_pSound = sound2;
			m_Steps[2].m_Dust = 0.0f;
			m_Steps[3].m_Time = 90.0f;
			m_Steps[3].m_pSound = sound3;
			m_Steps[3].m_Dust = 10.0f;
			break;
		}
		case tStomperTypeHopper: {
			m_StepCount = 2;
			static sInitSoundEffect HopSound1("FHop", "game data\\sounds\\mars\\froghop.vag", GetName());
			static sInitSoundEffect HopSound2("FThud", "game data\\sounds\\mars\\frogfoot.vag", GetName());
			sm->SfxAddSound(&HopSound1, this, 0);
			sm->SfxAddSound(&HopSound2, this, 0);
			cSoundVoice* sound0 = sm->SfxGetSound(this, &String24("FHop"));
			cSoundVoice* sound1 = sm->SfxGetSound(this, &String24("FThud"));
			m_Steps[0].m_Time = 16.0f;
			m_Steps[0].m_pSound = sound0;
			m_Steps[0].m_Dust = 0.0f;
			m_Steps[1].m_Time = 30.0f;
			m_Steps[1].m_pSound = sound1;
			m_Steps[1].m_Dust = 4.0f;
			break;
		}
		case tStomperTypeTRex: {
			m_StepCount = 2;
			static sInitSoundEffect FootSound1("Foot", "game data\\sounds\\mars\\bluemech\\foot.vag", GetName());
			sm->SfxAddSound(&FootSound1, this, 0);
			cSoundVoice* sound0 = sm->SfxGetSound(this, &String24("Foot"));
			m_Steps[0].m_Time = 3.0f;
			m_Steps[0].m_pSound = sound0;
			m_Steps[0].m_Dust = 5.0f;
			m_Steps[1].m_Time = 17.0f;
			m_Steps[1].m_pSound = sound0;
			m_Steps[1].m_Dust = 5.0f;
			break;
		}
		case tStomperTypeSteg: {
			m_StepCount = 2;
			static sInitSoundEffect FootSound1("Foot", "game data\\sounds\\mars\\bluemech\\foot.vag", GetName());
			sm->SfxAddSound(&FootSound1, this, 0);
			cSoundVoice* sound0 = sm->SfxGetSound(this, &String24("Foot"));
			m_Steps[0].m_Time = 0.0f;
			m_Steps[0].m_pSound = sound0;
			m_Steps[0].m_Dust = 6.0f;
			m_Steps[1].m_Time = 30.0f;
			m_Steps[1].m_pSound = sound0;
			m_Steps[1].m_Dust = 6.0f;
			break;
		}
		default:
			m_StepCount = 0;
			break;
		}
	}

	cSkeleton::InitialiseObject();
	if (created == 1) {
		cRenderObject* inst = pRenderObject;
		cModel* model = inst->pModel;
		inst->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
		model->pShadowFaceInfo->SetDimensions(*model->pBoundingBox, 1.5f, 1.25f);
		model->pShadowFaceInfo->SetNoOffset();
	}
}

// FUNCTION: LEGORACERS2 0x493240
void cLegoStomperMech::ShutDownObject()
{
	pRenderObject->SetShadowable(0, 0, 1);
	cSkeleton::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x493260
int cLegoStomperMech::UpdateObject(float p_time)
{
	int result = cSkeleton::UpdateObject(p_time);
	if (m_Type) {
		cAnimPlayer* anim = m_pAnimMaster->m_Tracks[0]; // the current animation
		float frame = anim->m_Pose.m_Frame;
		float rate = anim->m_pEntry ? anim->m_pEntry->m_FrameRate : 30.0f;
		float animTime = (30.0f / rate) * frame;
		if (m_Wrapped && animTime < m_WrapTime) {
			m_Wrapped = 0;
		}

		int whole = FloatToInt(animTime);
		(void) whole;
		sStomperStep* step = &m_Steps[m_StepIndex];
		if (animTime >= step->m_Time && !m_Wrapped) {
			Vector pos = *GetPosition();
			m_StepIndex++;
			if (m_StepIndex >= m_StepCount) {
				m_StepIndex = 0;
				m_Wrapped = 1;
				m_WrapTime = animTime;
			}

			if (step->m_pSound) {
				step->m_pSound->StartSound();
			}

			float dust = step->m_Dust;
			if (dust != 0.0f) {
				gTheGameManager.pEffectsManager->m_pCameraShaker->MakeAShake(tShakeLocalFading, pos, 0.2f, 45.0f, dust, 0);
			}
		}

		result = 1;
	}

	return result;
}

// GLOBAL: LEGORACERS2 0x5773d8
cRegisterLegoStomperMech RegisterLegoStomperMech = cRegisterLegoStomperMech("cLegoStomperMech");

