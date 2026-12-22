#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/AI/Bonusgame AI.h"

#include "Engine/Core/maths.h"
#include <math.h>
#include <stdlib.h>

// LIBRARY: LEGORACERS2 0x51a0d0
// __CIacos

#include "Game Code/AI/Car AI.h"
#include "Engine/Vehicles/AI System.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Scripting/Scripted Event List.h"

// Path calls are made on m_supervisor directly; a forwarding wrapper would evaluate GetPosition before the pushes.

// Unit 0x454be0 - 0x455ae0. 0x454be0 / 0x454bf0 are the maths.h initialiser; 0x454c00 .. 0x454c80
// are the dynamic initialisers of the globals below.

// GLOBAL: LEGORACERS2 0x531fb8
static const float k_lateralSteerDamping = 0.7f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531fbc
static const float k_bonusTopSpeed = 18.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x531fc0
static const float k_maxAirSteerTime = 0.6f; // UNSURE-NAME

// VTABLE: LEGORACERS2 0x531fc4
class cRegisterBonusAIObject : public cObjectFactory {
public:
	cRegisterBonusAIObject(const char* p_name) : cObjectFactory(p_name) {}
	// FUNCTION: LEGORACERS2 0x454cb0
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cBonusAIObject((sObjectDesc*) p_desc); }
};

// GLOBAL: LEGORACERS2 0x56f788
cRegisterBonusAIObject RegisterBonusAIObject = cRegisterBonusAIObject("cBonusAIObject");

// GLOBAL: LEGORACERS2 0x543578
cObjectFactory* pBonusAIObj = &RegisterBonusAIObject;

// GLOBAL: LEGORACERS2 0x56f7c0
int cBonusAIObject::RefCount = 0;

// FUNCTION: LEGORACERS2 0x454ce0
cBonusAIObject::cBonusAIObject(sObjectDesc* p_desc) : cLegoAIObject(p_desc)
{
	m_BonusNumber = ++RefCount;
}

// The same body as cCarAIObject's; the linker folded the two.
// FUNCTION: LEGORACERS2 0x455d60 FOLDED
void cBonusAIObject::InitialiseObject()
{
	cObject::InitialiseObject();
	ResetObject();
}

// FUNCTION: LEGORACERS2 0x454d80
void cBonusAIObject::ResetObject()
{
	m_RadiusSq = 1600.0f;
	if (m_pSupervisor->m_Count > 0) {
		m_pSection = m_pSupervisor->m_Sections[0];
		m_Quad = 0;
	}
	float delay = k_bonusTopSpeed * 0.5f;
	float randomised = delay;
	randomised *= gpRaceData->CurrentDifficulty;
	delay = m_maxSpeed = randomised + delay;
	m_Dir = Vector(0.0f, 0.0f, 1.0f);
	m_CarState = tCarAIStateWaiting;
	m_Tick = m_BonusNumber;
	m_BonusStateTimer = 1.0f;
	m_CarSpeed = 0;
	m_AirTime = 0;
	m_RecoverTime = 0;
	m_ChaseCooldown = 0;
	m_LastTargetDist = 0;
	m_SavedPos = *m_pCar->GetPosition();
	m_SavedRot = *m_pCar->GetQuaternion();
	m_Input.SetBit0(0);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	m_Input.m_D[0] = 0;
	m_Input.m_D[1] = 0;
}

// FUNCTION: LEGORACERS2 0x454eb0
int cBonusAIObject::UpdateObject(float p_time)
{
	if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		if (++m_Tick == 4) {
			PerceiveEnvironment();
		}

		if (m_Tick & 1) {
			Matrix* matrix = m_pCar->GetRotationMat();
			Vector dir;
			float fx = matrix->m[0][2];
			dir.x = fx;
			float fy = matrix->m[1][2];
			dir.y = fy;
			float fz = matrix->m[2][2];
			dir.z = fz;
			m_pSupervisor->FindNextPoint(&m_pSection, &m_Quad,
													   *m_pCar->GetPosition(), dir, 1, 0, 0);
		}
		else {
			Vector velocity = m_pCar->GetVel();
			// the parentheses round the y product set the order of the float terms
			if (((velocity.y * velocity.y) + velocity.z * velocity.z) + velocity.x * velocity.x < // PORT: grouped as the original
				0.001f) {
				m_CarSpeed = 0;
			}
			else {
				m_CarSpeed = velocity.Normalise();
			}
			if (m_CarState != tCarAIStateFollowing) {
				ChaseStuff();
			}
		}

		if (m_Tick == 5) {
			m_Tick = 0;
		}

		switch (m_CarState) {
		case tCarAIStateFollowing:
			Following(p_time);
			break;
		case tCarAIStateRecovering:
			Recovering();
			break;
		}

		if (m_CarState == tCarAIStateWaiting) {
			m_BonusStateTimer -= p_time;
			if (m_BonusStateTimer < 0.0f) {
				m_pSupervisor->FindWhereIAm(&m_pSection, &m_Quad,
														   *m_pCar->GetPosition());
				m_CarState = tCarAIStateDriving;
			}
		}
		else {
			DecideWhereToGo(p_time);
		}
	}

	if (m_ChaseCooldown > 0.0f) {
		m_ChaseCooldown -= p_time;
	}
	return 1;
}

// Steering. Works out the direction the car should head in (towards the path ahead, or the stored
// target direction), the angle between that and the car's heading (scaled to -1 .. 1 over 90
// degrees, signed by which side the target is on), corrects it by how far the car is to either side
// of the current node's line, sets the control bits and writes the steering axis (-127 .. 127).

// FUNCTION: LEGORACERS2 0x455070
void cBonusAIObject::DecideWhereToGo(float p_time)
{
	sAIQuadRec* node = &m_pSection->m_Quads[m_Quad];
	Vector target;
	Matrix* m;
	Vector heading;
	if (m_CarState == tCarAIStateDriving) {
		m = m_pCar->GetRotationMat();
		m_pSupervisor->GetAverageCurve(&m_pSection, &m_Quad, *m_pCar->GetPosition(), 1, target, 0, Vector(m->m[0][2], m->m[1][2], m->m[2][2]));
	}
	else {
		target = m_Dir;
	}

	m = m_pCar->GetRotationMat();
	heading.x = m->Get(2);
	heading.y = m->Get(5);
	heading.z = m->Get(8);
	heading.y = 0.0f;
	target.y = 0.0f;
	if (cAIObject::FUN_inline_LenXZ(target) < 0.001f) {
		target = Vector(0.0f, 0.0f, 1.0f);
	}
	if (cAIObject::FUN_inline_LenXZ(heading) < 0.001f) {
		heading = Vector(0.0f, 0.0f, 1.0f);
	}
	heading.Normalise();
	target.Normalise();
	float steer = cAIObject::FUN_inline_Dot(target, heading);
	if (steer > 1.0f) {
		steer = 1.0f;
	}
	else if (steer < -1.0f) {
		steer = -1.0f;
	}
	// PORT: the CRT's acos at 24-bit precision: the root is rounded, the arc tangent is not before the division
	float sine = F32(sqrt((1.0f + steer) * (1.0f - steer)));
	steer = atan2(sine, steer) / ((g_pi * 0.0055555557f) * 90.0f);

	m = m_pCar->GetRotationMat();
	heading.x = m->Get(0);
	heading.y = m->Get(3);
	heading.z = m->Get(6);
	heading.y = 0.0f;
	if (cAIObject::FUN_inline_LenXZ(heading) < 0.001f) {
		heading = Vector(1.0f, 0.0f, 0.0f);
	}
	heading.Normalise();
	if (cAIObject::FUN_inline_Dot(target, heading) < 0.0f) {
		steer = -steer;
	}

	if (m_CarState == tCarAIStateDriving) {
		heading = node->m_Pos;
		heading -= *m_pCar->GetPosition();
		heading.y = 0.0f;
		Vector side;
		cAIObject::FUN_inline_Perp(side, node->m_Dir);
		side.Normalise();
		float lateral = cAIObject::FUN_inline_Dot(side, heading);
		if (lateral >= 0.0f) {
			float t = lateral / node->m_Width0;
			steer = (t - k_lateralSteerDamping * t) + steer;
		}
		else {
			lateral = -lateral; // negated before the divide (fchs precedes fdiv in the original)
			float t = lateral / node->m_Width1;
			steer = steer - (t - k_lateralSteerDamping * t);
		}
		m_Input.SetBit1(0);
		m_Input.SetBit0(1);
		m_Input.SetBit2(0);
		m_BonusStateTimer = 0;
		if (m_CarSpeed > m_maxSpeed) {
			m_Input.SetBit1(1);
		}
	}

	if (((cLegoCar*) m_pCar)->m_WheelsOnGround == 0) {
		m_AirTime = p_time + m_AirTime;
		if (m_AirTime > k_maxAirSteerTime) {
			steer = 0.0f;
			m_Input.SetBit1(1);
		}
	}
	else {
		m_AirTime = 0;
	}

	float out = steer;
	if (out < -1.0f) {
		out = -1.0f;
	}
	else if (out > 1.0f) {
		out = 1.0f;
	}
	m_Input.m_D[0] = (unsigned char) (int) (out * 127.0f);
}

// FUNCTION: LEGORACERS2 0x4554e0
void cBonusAIObject::Recovering()
{
	sAIQuadRec* node = &m_pSection->m_Quads[m_Quad];
	m_Dir = node->m_Pos;
	m_Dir -= *m_pCar->GetPosition();
	if (m_Dir.DotXYZ(m_Dir) < 0.001f) { // PORT: grouped as the original
		m_Dir = Vector(0.0f, 0.0f, 1.0f);
	}
	float len = m_Dir.Normalise();
	float limit = __min(node->m_Width0, node->m_Width1);
	if (len < limit) {
		m_CarState = tCarAIStateDriving;
	}
	m_RecoverTime = cMobilePhysics::DeltaTime + m_RecoverTime;
	if (m_RecoverTime > 5.0f) {
		PinkMe();
	}
	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
}

// FUNCTION: LEGORACERS2 0x455610
void cBonusAIObject::Following(float p_time)
{
	Matrix* matrix = m_pCar->GetRotationMat();
	Vector fwd;
	float fx = matrix->m[0][2];
	fwd.x = fx;
	float fy = matrix->m[1][2];
	fwd.y = fy;
	float fz = matrix->m[2][2];
	fwd.z = fz;
	m_Dir = *m_pTarget->GetPosition();
	m_Dir -= *m_pCar->GetPosition();
	if (m_Dir.DotXYZ(m_Dir) < 0.001f) { // PORT: grouped as the original
		m_Dir = Vector(0.0f, 0.0f, 1.0f);
	}
	float len = m_Dir.Normalise();
	if (m_LastTargetDist < len) {
		m_BonusStateTimer -= p_time;
	}
	m_LastTargetDist = len;
	int quadrant;
	{
		Vector up;
		up.x = 0.0f;
		up.y = 1.0f;
		up.z = 0.0f;
		quadrant = FindQuadrant(fwd, m_Dir, up);
	}
	if (m_BonusStateTimer < 0.0f || quadrant) {
		m_RecoverTime = 0;
		m_ChaseCooldown = 10.0f;
		m_CarState = tCarAIStateRecovering;
	}
	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	if (len < 4.0f) {
		m_Input.SetBit0(0);
	}
}

// FUNCTION: LEGORACERS2 0x4557a0
void cBonusAIObject::ChaseStuff()
{
	if (cEventList::m_bAnyScriptActive == 0 && m_ChaseCooldown <= 0.0f) {
		m_pTarget = (cAtomPhysics*) gpRaceData->m_pRacer[0]->GetCurrentMobile()->cObject::pPhysicsObject;
		Vector* target = m_pTarget->GetPosition();
		Vector toTarget;
		if (m_pCar->GetPosition()->DistanceSquared(*target) <= m_RadiusSq) {
			Matrix* matrix = m_pCar->GetRotationMat();
			Vector fwd;
			float fx = matrix->m[0][2];
			fwd.x = fx;
			float fy = matrix->m[1][2];
			fwd.y = fy;
			float fz = matrix->m[2][2];
			fwd.z = fz;
			toTarget = *m_pTarget->GetPosition();
			toTarget -= *m_pCar->GetPosition();
			if (FindQuadrant(fwd, toTarget, Vector(0.0f, 1.0f, 0.0f)) == tAIQuadrantAhead) {
				m_BonusStateTimer = 20.0f;
				m_CarState = tCarAIStateFollowing;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x455900
void cBonusAIObject::PinkMe()
{
	Vector pos;
	Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	sAIQuadRec* node = &m_pSection->m_Quads[m_Quad];
	m_SavedPos = node->m_Pos;
	m_SavedPos.y += 2.0f;
	Vector dir = node->m_Dir;
	m_SavedRot.CreateLineOfSightOri(dir, Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f), 0);
	pos = m_SavedPos;
	rot = m_SavedRot;
	cLegoCar* car = (cLegoCar*) m_pCar;
	if ((char) car->GetControl().GetAIData() != tAIDataRacerCar) {
		m_pCar->FUN_inline_MobileBody()->SetPosition(pos);
		m_pCar->FUN_inline_MobileBody()->SetOrientation(rot);
		m_pCar->FUN_inline_MobileBody()->ZeroKineticEnergy();
	}
	else {
		car->m_pRacer->SetPosition(pos, 0);
		car->m_pRacer->SetOrientation(rot, 0);
		car->FUN_inline_MobileBody()->SetPosition(pos);
		car->FUN_inline_MobileBody()->SetOrientation(rot);
		car->RequestKillMotion(cAtomPhysics::PhysicsDeltaTime * 4.0f);
	}

	m_CarState = tCarAIStateDriving;
	m_Locked = 0;
	m_Input.SetBit0(0);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
}

// SYNTHETIC: LEGORACERS2 0x454d40
// cBonusAIObject::`scalar deleting destructor'
