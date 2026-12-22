#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Objects/Lego Berg Racer.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Game Code/Game Control/Race Control.h"

#include "Engine/Vehicles/AI System.h" // (u12's Lego Racer.h)
#include "Game Code/Front End/Secondary Controls.h"
#include "Engine/Core/Math Macros.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Engine/Terrain/Terrain.h"

#include <math.h>

// The racing AI controller (Berg AI.h). Static initialisers in order: 2 pi (from maths.h), NoName,
// MF_IntoRunBlend, MF_FromBuilderAnimBlend, RS_PowerOptimumTime, RS_PowerDownInv and the factory.

// gTheGameManager.m_gameState (game mode, 4 = a race with the checkpoint supervisor), gTheGameManager.m_pRaceManager (+0x64 is the
// checkpoint supervisor) and gTheGameManager.m_pWeaponsManager (the event sink, a cObject) are cGameManager members.
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Objects/CheckPoint.h"


// The unit's constants, in the order of the original's data (0x531ecc is the pi of maths.h, 0x531ed0 / 0x531ed4 the Speed Conversion.h pair).

// GLOBAL: LEGORACERS2 0x531ee4
const float g_aiSteerDamping = 0.5f; // fraction of the lateral correction taken off the steering. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531ee8
const float g_aiReverseMaxDist = 9.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531eec
const float g_aiReverseMinDot = 0.6f; // UNSURE-NAME

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x531ef0
const float g_aiAvoidAngleDegrees = 50.0f;

// GLOBAL: LEGORACERS2 0x531ef4
const float g_aiStuckTime = 1.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531ef8
const float g_aiAvoidTime = 0.21f; // time spent in the avoiding state. UNSURE-NAME

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x531efc
const float g_aiSameQuadTimeLimit = 2.5f;

// GLOBAL: LEGORACERS2 0x531f00
const float g_aiWeaponInterval = 2.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531f04
const float g_aiLowSpeed = 15.0f; // lower speed limit when cornering / in slow-down quads. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531f08
const float g_aiHighSpeed = 30.0f; // upper speed limit in slow-down quads and when avoiding. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531f0c
const float g_aiTopSpeed = 42.0f; // top speed before the difficulty bonus. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531f10
const float g_aiCoastMinSpeed = 20.0f; // UNSURE-NAME

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x531f14
const float g_aiAvoidMinSpeed = 5.0f;

// Object classes (cObject flags >> 13) that ExaminePerception tries to avoid, in order of preference:
// 5 (checkpoints), 0 (other obstacles).
// GLOBAL: LEGORACERS2 0x531f18
const int PerceptPriority[2] = {tAIDataCheckpoint, tAIDataObstacle};

// GLOBAL: LEGORACERS2 0x56f748
cRegisterBergAIObject RegisterBergAIObject = cRegisterBergAIObject("cBergAIObject");

// GLOBAL: LEGORACERS2 0x543560
cObjectFactory* pBergAIObj = &RegisterBergAIObject;

// FUNCTION: LEGORACERS2 0x453480
cAIController::cAIController(sObjectDesc* p_desc) : cLegoAIObject(p_desc)
{
}

// InitialiseObject and Recovering are identical to cMechAIObject's; the linker folded them together.
// FUNCTION: LEGORACERS2 0x459950 FOLDED
void cAIController::InitialiseObject()
{
	cObject::InitialiseObject();
	m_Skill = gpRaceData->CurrentDifficulty;
	m_PowerSkill = gpRaceData->CurrentDifficulty;
	m_CorneringSkill = 0.3f;
	m_AwarenessSkill = 1.0f;
	m_BrakingSkill = 1.0f;
	ResetObject();
}

// FUNCTION: LEGORACERS2 0x453500
void cAIController::ResetObject()
{
	m_RadiusSq = 1400.0f;
	if (m_pSupervisor->m_Count > 0) {
		m_pSection = m_pSupervisor->m_Sections[0];
		m_Quad = 0;
	}

	float f = g_aiTopSpeed * 0.5f;
	float scaled = f * gpRaceData->CurrentDifficulty; // read before the stores below
	m_maxSpeed = scaled + f;
	m_StateTimer = 10000.0f;
	m_Dir = Vector(0.0f, 0.0f, 1.0f);
	m_Forward = 1;
	m_Locked = 1;
	m_AiReachedTarget = 1;
	m_WeaponInterval = 10000.0f;
	m_Tick = 1;
	m_State = tAIStateWaiting;
	m_Speed = 0.0f;
	m_SameQuadTime = 0.0f;
	m_ManoeuvreCount = 0;
	m_StuckCount = 0;
	m_WrongWayTime = 0.0f;
	m_FireTimer = 0.0f;
	m_CheckpointTestTime = 0.0f;
	m_SaveTimer = 0.0f;
	m_WeaponTimer = 0.0f;
	m_pTarget = 0;
	sAINear* entry = m_Near;
	for (; entry != &m_Near[32]; entry++) {
		entry->m_Dist = 0.0f;
		entry->m_Dot = 0.0f;
		entry->m_pBody = 0;
	}

	m_NearCount = 0;
	m_Input.SetBit0(0);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	m_Input.m_D[0] = 0;
	m_Input.m_D[1] = 0;
}

// FUNCTION: LEGORACERS2 0x453620
void cAIController::StartSequenceInitiated()
{
	m_StateTimer = RS_PowerWindowTime;
	m_WeaponInterval = g_aiWeaponInterval;
}

// The per-frame update. Work is spread over a 25 frame cycle (m_tick): every odd frame the track
// position and velocity are refreshed, frame 1 collects the nearby objects, 9 chooses the
// direction, 17 chooses an object to avoid.
// FUNCTION: LEGORACERS2 0x453640
int cAIController::UpdateObject(float p_time)
{
	if (gTheGameManager.GetGameState() == tGSFoyer) {
		return 0;
	}

	m_CheckpointTestTime += p_time;
	m_SaveTimer -= p_time;
	if (m_SaveTimer < 0.0f) {
		m_SavedPos = *m_pCar->GetPosition();
		m_SavedRot = *m_pCar->GetQuaternion();
		m_SaveTimer = 2.0f;
	}

	// PLUS: under a human driver (/playas) no automatic ice spikes and no reset for standing still
	int played = ((cBergBody*) m_pCar)->m_pAi->GetRacerControl() != tRacerControlComputer;
	if (played) {
		m_SameQuadTime = 0.0f;
	}

	m_WeaponTimer += p_time;
	if (!played && m_WeaponTimer > m_WeaponInterval) {
		BergSMASH();
	}

	m_Tick++;
	if (m_Tick & 1) {
		Matrix* matrix = m_pCar->GetRotationMat();
		Vector dir;
		dir.x = matrix->Get(2);
		dir.y = matrix->Get(5);
		dir.z = matrix->Get(8);
		m_Vel = m_pCar->GetVel();
		if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
			m_pLastSection = m_pSection;
			m_LastQuad = m_Quad;
			m_pSupervisor->FindNextPoint(&m_pSection, &m_Quad, *m_pCar->GetPosition(), dir, m_Forward, 0, 0);
		}

		if (m_Vel.DotXYZ(m_Vel) < 0.001f) { // PORT: grouped as the original
			m_Speed = 0.0f;
		}
		else {
			m_Speed = m_Vel.Normalise();
		}
	}

	if (m_Tick == 0x19) {
		m_Tick = 0;
	}

	if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		float limit = m_pSection->m_SpeedLimit;
		if (m_pCar->GetPosition()->y < limit) {
			m_pLastSection = m_pSection;
			m_LastQuad = m_Quad;
			m_pSupervisor->FindWhereIAm(&m_pSection, &m_Quad, *m_pCar->GetPosition());
			float limit2 = m_pSection->m_SpeedLimit;
			if (m_pCar->GetPosition()->y < limit2 - 100.0f) {
				PinkMe();
			}
		}
	}

	if (m_Tick == 1) {
		PerceiveEnvironment();
	}

	if (m_Tick == 9) {
		if (gTheGameManager.GetGameState() == tGSRace) {
			CheckpointTest(m_CheckpointTestTime);
		}

		m_CheckpointTestTime = 0.0f;
	}

	if (m_Tick == 0x11 && m_Locked == 0) {
		ExaminePerception();
	}

	switch (m_State) {
	case tAIStateRecovering:
		Recovering();
		break;
	case tAIStateAvoiding:
	case 5:
	case 6:
		m_StateTimer -= p_time;
		if (m_StateTimer < 0.0f) {
			m_State = tAIStateDriving;
			m_Locked = 0;
		}
		break;
	}

	if (m_State != tAIStateWaiting && m_State != tAIStateRecovering && m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		if (m_pLastSection == m_pSection && m_LastQuad == m_Quad) {
			m_SameQuadTime += p_time;
		}
		else {
			m_SameQuadTime = 0.0f;
		}
	}
	if (m_State == tAIStateWaiting) {
		m_StateTimer -= p_time;
		if (m_StateTimer < 0.0f) {
			m_State = tAIStateDriving;
			m_Locked = 0;
		}
	}
	else if (m_SameQuadTime > g_aiSameQuadTimeLimit) {
		m_Input.m_D[0] = 0x7f;
		m_Input.SetBit0(0);
		m_Input.SetBit2(1);
		PinkMe();
		m_Locked = 1;
		m_SameQuadTime = 0.0f;
	}
	else {
		DecideWhereToGo(p_time);
	}

	if (m_FireTimer > 0.0f) {
		m_FireTimer -= p_time;
	}
	else {
		m_Input.SetBit3(0);
	}
	return 1;
}

// Decide the steering from the car's heading, the direction to follow and the lateral position in
// the current quad, and update the button bits. Writes m_input.
// FUNCTION: LEGORACERS2 0x453a60
void cAIController::DecideWhereToGo(float p_time)
{
	sAIQuadRec* quad = 0;
	if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		quad = &m_pSection->m_Quads[m_Quad];
	}

	Vector target;
	if (m_State == tAIStateDriving) {
		Matrix* matrix = m_pCar->GetRotationMat();
		Vector forward = Vector(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
		if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
			m_pSupervisor->GetAverageCurve(&m_pSection, &m_Quad, *m_pCar->GetPosition(), m_Forward, target, 0, forward);
		}
		else {
			target = m_Dir;
		}
	}
	else {
		target = m_Dir;
	}

	Matrix* matrix = m_pCar->GetRotationMat();
	Vector fwd;
	fwd.x = matrix->Get(2);
	fwd.y = matrix->Get(5);
	fwd.z = matrix->Get(8);
	fwd.y = 0.0f;
	target.y = 0.0f;
	if (FUN_inline_LenXZ(target) < 0.001f) {
		target = Vector(0.0f, 0.0f, 1.0f);
	}

	if (FUN_inline_LenXZ(fwd) < 0.001f) {
		fwd = Vector(0.0f, 0.0f, 1.0f);
	}

	fwd.Normalise();
	target.Normalise();
	float dot = FUN_inline_Dot(target, fwd);
	if (dot > 1.0f) {
		dot = 1.0f;
	}
	else if (dot < -1.0f) {
		dot = -1.0f;
	}

	float steer = (float) sqrt(1.0f - dot);
	matrix = m_pCar->GetRotationMat();
	fwd.x = matrix->Get(0);
	fwd.y = matrix->Get(3);
	fwd.z = matrix->Get(6);
	fwd.y = 0.0f;
	if (FUN_inline_LenXZ(fwd) < 0.001f) {
		fwd = Vector(1.0f, 0.0f, 0.0f);
	}

	fwd.Normalise();
	float side = FUN_inline_Dot(target, fwd);
	if (side < 0.0f) {
		steer = -steer;
	}

	if (m_State == tAIStateDriving && quad != 0) {
		fwd = quad->m_Pos;
		fwd -= *m_pCar->GetPosition();
		fwd.y = 0.0f;
		Vector qdir = quad->m_Dir;
		if (m_Forward == 0) {
			qdir.x = -qdir.x;
			qdir.z = -qdir.z;
		}

		Vector perp;
		FUN_inline_Perp(perp, qdir);
		perp.Normalise();
		float lat = FUN_inline_Dot(perp, fwd);
		float w0 = quad->m_Width0;
		float w1 = quad->m_Width1;
		float dist;
		if (lat >= 0.0f) {
			dist = lat;
			if (m_Forward != 0) {
				dot = dist / w0;
			}
			else {
				dot = dist / w1;
			}

			steer = steer + (dot - g_aiSteerDamping * dot);
		}
		else {
			dist = -lat;
			if (m_Forward != 0) {
				dot = dist / w1;
			}
			else {
				dot = dist / w0;
			}

			steer = steer - (dot - g_aiSteerDamping * dot);
		}

		if (dist < g_aiReverseMaxDist && dot > g_aiReverseMinDot && m_Speed > g_aiLowSpeed) {
			m_Input.SetBit1(1);
			steer = (m_CorneringSkill + 1.0f) * steer;
			m_StateTimer = p_time + m_StateTimer;
		}
		else if (dot > 1.0f) {
			m_Input.SetBit0(0);
			steer = (m_CorneringSkill + 1.0f) * steer;
			m_StateTimer = p_time + m_StateTimer;
		}
		else {
			m_Input.SetBit1(0);
			m_Input.SetBit0(1);
			m_Input.SetBit2(0);
			m_StateTimer = 0.0f;
		}

		unsigned short extra = quad->m_SlowDown;
		if (extra > 0) {
			float f = 1.0f - (float) extra * 0.00125f;
			float lo = (g_aiTopSpeed - g_aiLowSpeed) * f + g_aiLowSpeed;
			float hi = (g_aiTopSpeed - g_aiHighSpeed) * f + g_aiHighSpeed;
			if (m_Speed > hi) {
				m_Input.SetBit1(1);
			}
			else if (m_Speed > lo) {
				m_Input.SetBit0(0);
			}
		}

		if (m_Speed > m_maxSpeed) {
			m_Input.SetBit0(0);
		}

		if (m_StateTimer > g_aiStuckTime) {
			m_pLastSection = m_pSection;
			m_LastQuad = m_Quad;
			m_pSupervisor->FindWhereIAm(&m_pSection, &m_Quad, *m_pCar->GetPosition());
			m_State = tAIStateRecovering;
		}
	}

	float out = steer;
	if (out < -1.0f) {
		out = -1.0f;
	}
	else if (out > 1.0f) {
		out = 1.0f;
	}

	m_Input.m_D[0] = (signed char) (out * 127.0f);
}

// FUNCTION: LEGORACERS2 0x45a4e0 FOLDED
void cAIController::Recovering()
{
	if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		sAIQuadRec* quad = &m_pSection->m_Quads[m_Quad];
		m_SameQuadTime += (FMUL(cMobilePhysics::DeltaTime, 0.2f));
		m_Dir = quad->m_Pos;
		Vector carPos = *m_pCar->GetPosition();
		carPos.y -= 4.0f;
		m_Dir -= carPos;
		if (m_Dir.DotXYZ(m_Dir) < 0.001f) { // PORT: grouped as the original
			m_Dir = Vector(0.0f, 0.0f, 1.0f);
		}

		float dist = m_Dir.Normalise();
		float width = __min(quad->m_Width0, quad->m_Width1);
		if (dist < width) {
			m_State = tAIStateDriving;
			m_SameQuadTime = 0.0f;
		}
		else if (width * 4.0f > dist) {
			dist = (dist - width) / (width * 3.0f);
			Matrix* matrix = m_pCar->GetRotationMat();
			Vector fwd;
			fwd.Set(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
			Vector track;
			m_pSupervisor->GetAverageCurve(&m_pSection, &m_Quad, *m_pCar->GetPosition(), m_Forward, track, 0, fwd);
			track.x = (1.0f - dist) * track.x;
			track.y = (1.0f - dist) * track.y;
			track.z = (1.0f - dist) * track.z;
			m_Dir.x = dist * m_Dir.x;
			m_Dir.y = dist * m_Dir.y;
			m_Dir.z = dist * m_Dir.z;
			m_Dir += track;
		}
	}

	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
}

// Choose which nearby object to avoid: sort the list by m_dot, then look for an object of each
// class in PerceptPriority that is close enough and for which an avoidance manoeuvre can be started.
// FUNCTION: LEGORACERS2 0x454070
void cAIController::ExaminePerception()
{
	if ((unsigned char) m_pCar->GetControl().GetAIData() == tAIDataRacerCar && m_NearCount != 0) {
		if (m_NearCount > 1) {
			int swapped;
			do {
				swapped = 0;
				for (int i = 0; i < m_NearCount - 1; i++) {
					if (m_Near[i].m_Dot < m_Near[i + 1].m_Dot) {
						swapped = 1;
						sAINear tmp = m_Near[i + 1];
						m_Near[i + 1] = m_Near[i];
						m_Near[i] = tmp;
					}
				}
			} while (swapped);
		}

		cAtomPhysics* oldTarget = m_pTarget;
		for (int k = 0; k < 2; k++) {
			int found = 0;
			int i = 0;
			while (i < m_NearCount) {
				cAtomPhysics* body = m_Near[i].m_pBody;
				char cls = (char) body->pOwner->GetControl().GetAIData();
				m_pTarget = body;
				if (cls == PerceptPriority[k]) {
					switch (cls) {
					case tAIDataCheckpoint:
						if (m_Near[i].m_Dist < m_RadiusSq * 0.5f) {
							found = DoCheckpointInteraction();
						}
						break;
					case tAIDataObstacle:
						if (m_Near[i].m_Dist < m_RadiusSq * 0.5f) {
							found = DoObstacleAvoid();
						}
						break;
					default:
						found = 0;
						break;
					}
				}

				if (found != 0) {
					i = m_NearCount;
				}
				else {
					i++;
				}
			}

			if (found != 0) {
				return;
			}
		}

		m_pTarget = oldTarget;
	}
}

// Start an avoidance manoeuvre around the car m_target (class 0). Returns 1 if one was started.
// FUNCTION: LEGORACERS2 0x4541f0
int cAIController::DoObstacleAvoid()
{
	if (m_Speed < g_aiAvoidMinSpeed) {
		return 0;
	}

	Vector tp = *m_pTarget->GetPosition();
	float radius = m_pTarget->pOwner->Radius;
	float d = ApproxCollisionPredict(tp, radius);
	if (d > 1.0f) {
		return 0;
	}

	float gap = 1.0f - d;
	tp = *m_pTarget->GetPosition();
	Vector* carPos = m_pCar->GetPosition();
	tp.x = tp.x - carPos->x;
	tp.y = tp.y - carPos->y;
	tp.z = tp.z - carPos->z;
	Matrix* matrix = m_pCar->GetRotationMat();
	Vector fwd;
	fwd.Set(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
	Vector dir;
	if (m_State == tAIStateDriving && m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		m_pSupervisor->GetAverageCurve(&m_pSection, &m_Quad, *m_pCar->GetPosition(), m_Forward, dir, 0, fwd);
	}
	else {
		dir = fwd;
	}

	Vector perp;
	Vector up;
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	perp.Cross(up, tp);
	perp.Normalise();
	float angle = (perp.Dot(dir) < 0.0f) ? -((g_pi * (1.0f / 180.0f)) * g_aiAvoidAngleDegrees) : (g_pi * (1.0f / 180.0f)) * g_aiAvoidAngleDegrees;

	float scale = gap * 0.5f;
	scale = scale + 0.5f;
	RotVectorAroundAnAxis(dir, up, scale * angle, 0);
	m_Dir = dir;
	m_State = tAIStateAvoiding;
	m_StateTimer = g_aiAvoidTime;
	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	if (m_Speed > g_aiHighSpeed) {
		if (gap > 0.5f) {
			m_Input.SetBit0(0);
		}

		if (gap > 0.8f) {
			m_Input.SetBit1(1);
		}
	}

	return 1;
}

// Same for a bonus object (class 5). Returns 1 if a manoeuvre was started.
// FUNCTION: LEGORACERS2 0x4544a0
int cAIController::DoCheckpointInteraction()
{
	int result = 0;
	Matrix* matrix = m_pCar->GetRotationMat();
	Vector fwd;
	fwd.x = FUN_inline_MGet(matrix, 0, 2);
	fwd.y = FUN_inline_MGet(matrix, 1, 2);
	fwd.z = FUN_inline_MGet(matrix, 2, 2);
	Vector diff = *m_pTarget->GetPosition();
	diff -= *m_pCar->GetPosition();
	if (FindQuadrant(fwd, diff, Vector(0.0f, 1.0f, 0.0f)) == tAIQuadrantAhead) {
		Matrix* targetMatrix = m_pTarget->GetRotationMat();
		Vector tf;
		tf.x = FUN_inline_MGet(targetMatrix, 0, 2);
		tf.y = FUN_inline_MGet(targetMatrix, 1, 2);
		tf.z = FUN_inline_MGet(targetMatrix, 2, 2);
		if (m_Forward != 0) {
			tf.x = -tf.x;
			tf.y = -tf.y;
			tf.z = -tf.z;
		}

		Vector negDiff;
		negDiff.x = -diff.x;
		negDiff.y = -diff.y;
		negDiff.z = -diff.z;
		if (FindQuadrant(tf, negDiff, Vector(0.0f, 1.0f, 0.0f)) == tAIQuadrantAhead) {
			Vector tp = *m_pTarget->GetPosition();
			float radius = m_pTarget->pOwner->Radius;
			float d = ApproxCollisionPredict(tp, radius);
			if (d > 1.0f) {
				d = 1.0f;
			}
			else if (d < 0.8f) {
				return 0;
			}

			Vector axis;
			axis.x = 0.0f;
			axis.y = 1.0f;
			axis.z = 0.0f;
			Vector perp;
			perp.Cross(axis, diff);
			perp.Normalise();
			float angle = (perp.Dot(fwd) >= 0.0f) ? (g_pi * (1.0f / 180.0f)) * -90.0f : (g_pi * (1.0f / 180.0f)) * 90.0f;

			RotVectorAroundAnAxis(fwd, axis, (d * 0.5f) * angle, 0);
			m_State = tAIStateAvoiding;
			m_Dir = fwd;
			m_StateTimer = g_aiAvoidTime;
			m_Input.SetBit0(1);
			m_Input.SetBit1(0);
			m_Input.SetBit2(0);
			if (d > 0.9f && m_Speed > g_aiCoastMinSpeed) {
				m_Input.SetBit0(0);
			}

			result = 1;
		}
	}

	return result;
}

// Put the car back on the track at the last saved position (m_savedPos2 when m_hasSaved2, else the
// position saved every two seconds, or the centre of the current quad in a race), facing along the
// track, and restart the controller in state 1.
// FUNCTION: LEGORACERS2 0x454790
void cAIController::PinkMe()
{
	Vector pos;
	Vector up(0.0f, 1.0f, 0.0f);
	Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	Vector dir;

	if (m_HasSaved2 != 0) {
		pos = m_SavedPos2;
		rot = m_SavedRot2;
	}
	else {
		if (gTheGameManager.GetGameState() == tGSRace && m_pSupervisor->m_Count > 0 && m_pSection != 0) {
			sAIQuadRec* quad = &m_pSection->m_Quads[m_Quad];
			pos = quad->m_Pos;
			pos.y = pos.y + 2.0f;
			dir = quad->m_Dir;
			if (m_Forward == 0) {
				dir.x = -dir.x;
				dir.y = -dir.y;
				dir.z = -dir.z;
			}

			rot.CreateLineOfSightOri(dir, Vector(0.0f, 0.0f, 0.0f), up, 0);
		}
		else {
			pos = m_SavedPos;
			pos.y = pos.y + 2.0f;
			rot = m_SavedRot;
		}
	}

	m_pCar->FUN_inline_MobileBody()->SetPosition(pos);
	m_pCar->FUN_inline_MobileBody()->SetOrientation(rot);
	m_pCar->FUN_inline_MobileBody()->ZeroKineticEnergy();
	m_State = tAIStateDriving;
	m_Locked = 0;
	m_Input.SetBit0(0);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
}

// Choose the direction of travel (m_forward) in a race: reverse it when the next checkpoint is
// behind the car and the car has been heading away from it for 1.5 s.
// FUNCTION: LEGORACERS2 0x454990
void cAIController::CheckpointTest(float p_time)
{
	if (m_pSupervisor->m_Count <= 0) {
		return;
	}

	cAISection* section = m_pSection;
	if (section == 0) {
		return;
	}

	cCheckPointSupervisor* race = gTheGameManager.pRaceManager->m_pCheckPointSupervisor;
	if (race == 0) {
		return;
	}

	cCheckPointObjectInfo* progress = race->FUN_inline_Find(m_pCar);
	if (progress == 0) {
		return;
	}

	if (progress->GetLap() > progress->GetNumLaps()) {
		m_Forward = 1;
		return;
	}

	int next = progress->NearestCPIndex;
	if (next == 0) {
		return;
	}

	int quad = m_Quad;
	cAISection* sec = section;
	cCheckPoint* cp = race->m_CheckPoints[next - 1];
	Vector pos = *cp->GetPosition();
	m_pSupervisor->FindWhereIAm(&sec, &quad, pos);
	int r = m_pSupervisor->IsPointInFront(m_pSection, m_Quad, sec, quad, m_Forward, 0);
	if ((m_Forward != 0 && r == 0) || (m_Forward == 0 && r != 0)) {
		m_WrongWayTime = p_time + m_WrongWayTime;
	}
	else {
		m_WrongWayTime = 0.0f;
	}

	if (m_WrongWayTime > g_aiStuckTime) {
		m_Forward = (m_Forward == 0);
		m_WrongWayTime = 0.0f;
	}
}

// Sends "PLAYER DEMANDS WEAPON" and "PLAYER FIRES WEAPON" for the car's racer, unless the car has already
// finished the race, and shortens the interval to the next use (not below 1).
// FUNCTION: LEGORACERS2 0x454b00
void cAIController::BergSMASH()
{
	if (gTheGameManager.GetGameState() == tGSRace) {
		cCheckPointSupervisor* race = gTheGameManager.pRaceManager->m_pCheckPointSupervisor;
		if (race != 0) {
			cCheckPointObjectInfo* progress = race->FUN_inline_Find(m_pCar);
			if (progress != 0 && progress->GetLap() > progress->GetNumLaps()) {
				return;
			}
		}
	}

	sAIEventData data;
	data.m_pRacer = ((cBergBody*) m_pCar)->m_pAi;
	data.m_WeaponType = 9;
	gTheGameManager.pWeaponsManager->ProcessMessage(LRMSG_PlayerDemandsWeapon, &data);
	gTheGameManager.pWeaponsManager->ProcessMessage(LRMSG_PlayerFiresWeapon, ((cBergBody*) m_pCar)->m_pAi);
	m_WeaponTimer = 0.0f;
	m_WeaponInterval = m_WeaponInterval - 0.05f;
	if (m_WeaponInterval < 1.0f) {
		m_WeaponInterval = 1.0f;
	}
}

// The deleting destructor (0x4534e0) is compiler generated and shared with the siblings.
