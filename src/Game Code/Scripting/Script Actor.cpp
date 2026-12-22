#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Scripting/Script Actor.h"

#include "Engine/Core/maths.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Engine/Animation/skeleton.h"
#include "Engine/Animation/SplineSkeleton.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Animation/Anim Handler.h"

// The player is the AI object (cLegoNormalRacer, Lego Normal Racer.h).

#include "Engine/Core/Random.h"
#include "Game Code/Scripting/Actor Factory.h"
#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"

// Unit 0x47bf90 - 0x47ca60. 0x47bf90 / 0x47bfa0 is the 2 pi initialiser pair; 0x47bfb0 / 0x47bfc0,
// 0x47bfd0 / 0x47bfe0, 0x47c000 / 0x47c010 and 0x47c030 / 0x47c040 are the jmp thunk + dynamic
// initialiser pairs of the globals below (compiler-generated, not annotated).

// Sets the fade level: p_value counts up for slot 1 and down for the other slot.
static inline void SetRigFade(cAnimMaster* p_display, float p_value, int p_slot)
{
	p_display->SetManualBlend(p_slot == 1 ? p_value : 1.0f - p_value);
}

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5331b8
extern const float g_rigFadeTime = 0.4f;

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x572b30
float g_rigFadePerSecond = 1.0f / g_rigFadeTime;

// GLOBAL: LEGORACERS2 0x572b58
float cScriptActor::m_Speed = 0.0f;

// FUNCTION: LEGORACERS2 0x47c060
cScriptActor::cScriptActor() : m_pOwner(0), m_Mode(0), m_NameA(), m_FaceTexturesRequired(0), m_NameB()
{
}

// Create the camera object (a cSplineSkeleton with an empty description), mark it, get the shared
// character for the rig's mode and load the face textures of the character's group. The description's
// run speed (0x70) is read by the constructor and left unset here, as in the original.
// FUNCTION: LEGORACERS2 0x47c090
void cScriptActor::Initialise()
{
	sInitSplineSkeleton desc;
	desc.m_OffsetX = 0.0f;
	desc.m_OffsetY = 0.0f;
	desc.m_StartPercent = 0.0f;

	cSplineSkeleton* camera = new cSplineSkeleton(&desc);
	m_pCamera = camera;
	camera->InitialiseObject();
	camera->GetControl().SetNoAutoDelete(1);
	// Through a pointer to the field: the original reloads m_flags after this store (may-alias edge).
	unsigned int* state = &camera->m_unk0x9c;
	*state &= ~2;
	camera->GetControl().SetUpdateSleep(1);

	if (m_Mode) {
		m_pOwner = cActorFactory::Instance()->NewActor(m_Mode);
	}

	if (m_FaceTexturesRequired) {
		m_pNextExpression = ((cLegoSkeleton*) m_pOwner)->m_pMiniFig;
		int group = m_pNextExpression->m_HeadID;
		cBodypartManager* db = gTheGameManager.pBodypartManager;
		for (int i = 0; i < 8; i++) {
			db->CacheFace(group, i, 1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x47c1f0
void cScriptActor::Shutdown()
{
	if (m_FaceTexturesRequired) {
		int faceId = m_pNextExpression->m_HeadID;
		cBodypartManager* bodyParts = gTheGameManager.pBodypartManager;

		if (bodyParts) {
			for (int i = 7; i >= 0; i--) {
				bodyParts->CacheFace(faceId, i, 0);
			}
		}
	}

	if (m_Mode) {
		cActorFactory::Instance()->DeleteActor(m_Mode);
	}

	m_pCamera->ShutDownObject();

	delete m_pCamera;

	m_pCamera = 0;
}

// FUNCTION: LEGORACERS2 0x47c260
void cScriptActor::SetSkeleton(cSkeleton* p_owner)
{
	m_pOwner = p_owner;
}

// FUNCTION: LEGORACERS2 0x47c270
void cScriptActor::SetFaceTexturesRequired()
{
	m_FaceTexturesRequired = 1;
}

// FUNCTION: LEGORACERS2 0x47c280
void cScriptActor::StartScript()
{
	if (m_Mode == tActorSecondPlace || m_Mode == tActorThirdPlace) {
		SetupPodiumActor();
	}

	m_AnimPending = 0;
	m_Slot = 0;
	m_Elapsed = 0.0f;
	m_State = tExpressionNone;

	cAnimMaster* display = m_pOwner->m_pAnimMaster;
	display->m_Mode = 1;
	display->InitAnimIntoSlot(m_NameA.Name, 0);
	float rate0 = display->m_Tracks[0]->m_Speed;
	m_Rate[0] = rate0;
	m_Scale[0] = 1.0f;
	display->InitAnimIntoSlot(m_NameA.Name, 1);
	float rate1 = display->m_Tracks[1]->m_Speed;
	m_Rate[1] = rate1;
	m_Scale[1] = 1.0f;
	float duration = display->m_Tracks[0]->m_pEntry->m_Duration;
	m_Duration = duration;
	display->SetManualParameters(0, 1.0f, 0.0f, 0);
	display->SetManualParameters(1, 1.0f, 1.0f, 0);
	display->SetManualBlend(0.0f);
	display->SetAnimBlend(0.0f, 2);
	display->SetAnimBlend(0.0f, 3);
	m_pOwner->HeadOverride(0);
	m_Following = 0;

	m_pCamera->GetControl().SetUpdateSleep(0);
}

// FUNCTION: LEGORACERS2 0x47c370
void cScriptActor::EndScript()
{
	StopMotion();

	cAnimMaster* display = m_pOwner->m_pAnimMaster;
	display->InitAnimIntoSlot(m_NameA.Name, 0);
	display->InitAnimIntoSlot(m_NameA.Name, 1);
	display->SetManualSpeed(0, m_Rate[0]);
	display->SetManualSpeed(1, m_Rate[1]);

	m_pCamera->GetControl().SetUpdateSleep(1);
}

// FUNCTION: LEGORACERS2 0x47c3d0
void cScriptActor::Update(float p_dt)
{
	cAnimMaster* display = m_pOwner->m_pAnimMaster;
	m_pOwner->m_SkeletonDisplayOff |= 0x4000;

	m_Elapsed = p_dt + m_Elapsed;

	if (m_Elapsed < g_rigFadeTime) {
		SetRigFade(display, g_rigFadePerSecond * m_Elapsed, m_Slot);
	} else if (m_Elapsed < m_Duration) {
		display->StopAnim(m_Slot);

		if (m_AnimPending) {
			m_AnimPending = 0;
			SetNextAnim(m_NameB, m_NextSpeed, m_NextDuration);
		}
	} else {
		SetNextAnim(m_NameA, 1.0f, 3.4028235e38f);
	}

	display->SetManualSpeed(0, cScriptActor::m_Speed * m_Scale[0]);
	display->SetManualSpeed(1, cScriptActor::m_Speed * m_Scale[1]);

	if (m_State != tExpressionNone) {
		float st = p_dt + m_StateTime;
		m_StateTime = st;

		if (st < m_StateLength) {
			if (m_State == tExpressionTalk) {
				if (st > m_NextTime) {
					m_Toggle = m_Toggle == 0;
					cRandqfloat* rf = &cRandom::GetRandomWrapper()->m_Float1;
					float r = rf->FUN_inline_Next01();
					int v = r < 0.65f ? tExpressionHappy2 : tExpressionSurprised1;

					m_pNextExpression->PickExpression(m_Toggle * v);

					if (m_Toggle) {
						m_NextTime = cRandom::GetRandomWrapper()->m_Float1.GetScaledRand(0.2f) + m_NextTime + 0.1f;
					} else {
						m_NextTime = cRandom::GetRandomWrapper()->m_Float1.GetScaledRand(0.2f) + m_NextTime + 0.05f;
					}
				}
			} else if (m_State == tExpressionTalkSad && st > m_NextTime) {
				m_Toggle = m_Toggle == 0;
				cRandqfloat* rf = &cRandom::GetRandomWrapper()->m_Float1;
				int v = rf->FUN_inline_Next01() < 0.65f ? 1 : 4;

				if (m_Toggle) {
					v = tExpressionSad1;
				} else {
					v += 2;
				}

				m_pNextExpression->PickExpression(v);

				if (m_Toggle) {
					rf = &cRandom::GetRandomWrapper()->m_Float1;
					m_NextTime = rf->FUN_inline_Next01() * 0.2f + m_NextTime + 0.1f;
				} else {
					m_NextTime = cRandom::GetRandomWrapper()->m_Float1.GetScaledRand(0.2f) + m_NextTime + 0.05f;
				}
			}
		} else {
			m_State = tExpressionNone;
			m_pNextExpression->PickExpression(tExpressionHappy1);
		}
	}

	if (m_Following) {
		Quaternion* rot = m_pTarget->GetQuaternion();
		Vector v = m_Offset;
		Matrix m;
		m = *rot;
		v *= m;
		const Vector* pos = m_pTarget->GetPosition();
		v += *pos;
		m_pOwner->SetPosition(v);
		m_pOwner->SetOrientation(*rot);
	}
}

// FUNCTION: LEGORACERS2 0x47c780
void cScriptActor::SetNextAnim(String24& p_name, float p_speed, float p_duration)
{
	if (m_Elapsed < g_rigFadeTime) {
		m_NameB = p_name;
		m_NextSpeed = p_speed;
		m_NextDuration = p_duration;
		m_AnimPending = 1;
		return;
	}

	cAnimMaster* display = m_pOwner->m_pAnimMaster;
	display->InitAnimIntoSlot(p_name.Name, m_Slot);
	display->SetManualBlend(m_Slot == 1 ? 1.0f : 0.0f);

	if (p_duration == 0.0f) {
		m_Duration = display->m_Tracks[m_Slot]->m_pEntry->m_Duration / p_speed - g_rigFadeTime;
	} else {
		m_Duration = p_duration;
	}

	m_Elapsed = 0.0f;
	display->SetManualSpeed(m_Slot, p_speed);
	m_Scale[m_Slot] = p_speed;
	m_Slot = m_Slot == 0;
}

// FUNCTION: LEGORACERS2 0x47c870
void cScriptActor::SetNextExpression(int p_state, float p_length)
{
	m_State = p_state;
	m_StateLength = p_length;
	m_StateTime = 0.0f;
	m_pNextExpression = ((cLegoSkeleton*) m_pOwner)->m_pMiniFig;

	if (p_state == tExpressionTalk || p_state == tExpressionTalkSad) {
		m_Toggle = 0;
		m_NextTime = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() * 0.2f + 0.1f;
		m_pNextExpression->PickExpression(tExpressionHappy1);
		return;
	}

	m_pNextExpression->PickExpression(p_state);
}

// FUNCTION: LEGORACERS2 0x47c900
void cScriptActor::StartMotion(cSpline* p_spline)
{
	m_pCamera->SetSplineAndSkeleton(p_spline, m_pOwner);
	m_pCamera->StartMotion();
	m_Following = 0;
}

// FUNCTION: LEGORACERS2 0x47c930
void cScriptActor::StopMotion()
{
	m_pCamera->StopMotion();
}

// FUNCTION: LEGORACERS2 0x47c940
void cScriptActor::SetPosition(const Vector& p_pos)
{
	m_Following = 0;
	StopMotion();
	m_pOwner->SetPosition(p_pos);
}

// FUNCTION: LEGORACERS2 0x47c970
void cScriptActor::SetOrientation(const Quaternion& p_rot)
{
	m_pOwner->SetOrientation(p_rot);

	Vector forward;
	forward.x = 0.0f;
	forward.y = 0.0f;
	forward.z = 1.0f;
	Matrix matrix;
	matrix = p_rot;
	forward *= matrix;
}

// FUNCTION: LEGORACERS2 0x47c9c0
void cScriptActor::LinkToMobile(const cMobilePhysics* p_target, const Vector& p_offset)
{
	m_pTarget = p_target;
	m_Offset = p_offset;
	m_Following = 1;
	StopMotion();
}

// FUNCTION: LEGORACERS2 0x47ca00
void cScriptActor::SetupPodiumActor()
{
	sRaceData* params = gpRaceData;
	int want = (m_Mode != tActorSecondPlace) + 2;
	int count = params->NumberOfRacers;

	for (int i = 0; i < count; i++) {
		cLegoNormalRacer* player = (cLegoNormalRacer*) params->m_pRacer[i];

		if (player->m_pRaceProgress->GetRacePosition() == want) {
			m_pOwner = player->m_pMiniFig->m_pBody;
			player->SetModeStanding();
			return;
		}
	}
}
