#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Animation/SplineSkeleton.h"
#include "Engine/Objects/GenMobile.h"
#include "Engine/Animation/skeleton.h"
#include "Engine/Animation/Anim Master.h"

// Static initialisers: 0x4d6290/0x4d62a0 (2 pi, from maths.h), 0x4d69d0/0x4d69e0 (the factory).

// FUNCTION: LEGORACERS2 0x4d62b0
cSplineSkeleton::cSplineSkeleton(sInitSplineSkeleton* p_desc)
	: cObject(tGeneralM2, p_desc, 0), m_pSpline(0), m_pTarget(0), m_Speed(0.0f), m_Drift(0.0f, 0.0f, 0.0f),
	  m_OffsetX(p_desc->m_OffsetX), m_OffsetY(p_desc->m_OffsetY), m_StartPercent(p_desc->m_StartPercent),
	  m_RunSpeed(p_desc->m_RunSpeed), m_AnimResetPending(0)
{
	m_Distance = 0;
	m_Flags = 2;
}

// FUNCTION: LEGORACERS2 0x4d6350
void cSplineSkeleton::InitialiseObject()
{
	cObject::InitialiseObject();
	sInitSplineSkeleton* desc = (sInitSplineSkeleton*) pDesc;
	m_Name = desc->m_SplineName;
	m_TargetName = desc->m_TargetName;
	m_pTarget = 0;
	m_pSpline = 0;
	int same;
	{
		String24 empty("");
		same = m_Name == empty;
	}

	if (!same) {
		m_pSpline = (cSplineObject*) cObject::GetcObject(m_Name, 1, 0);
		{
			String24 empty("");
			same = m_TargetName == empty;
		}

		if (!same) {
			cObject* target = cObject::GetcObject(m_TargetName, 1, 0);
			m_pTarget = (cSkeleton*) target;
			cAtomPhysics* body = target->pPhysicsObject;
			FUN_inline_SyncBody(body);
			float len = m_pSpline->m_Length;
			m_Length = len;
			float& startPercent = m_StartPercent; // UNSURE-REF: reference local reproduces original order; author intent unverified
			len = len * startPercent;
			m_AnimResetPending = 1;
			m_Distance = len * 0.01f;
			if (m_pTarget->m_pAnimMaster) {
				ResetAnimParams();
			}
			Vector zero;
			zero.x = 0;
			zero.y = 0;
			zero.z = 0;
			m_Drift = zero;
			return;
		}
	}

	m_Flags |= 0x20;
}

// FUNCTION: LEGORACERS2 0x4d64d0
void cSplineSkeleton::SetSplineAndSkeleton(cSplineObject* p_spline, cSkeleton* p_target)
{
	m_pSpline = p_spline;
	m_pTarget = p_target;
	cAtomPhysics* body = p_target->cObject::pPhysicsObject;
	FUN_inline_SyncBody(body);
	float len = m_pSpline->m_Length;
	m_Length = len;
}

// FUNCTION: LEGORACERS2 0x4d6530
void cSplineSkeleton::StartMotion()
{
	if (m_pTarget && m_pSpline) {
		float distance = m_StartPercent * m_Length * 0.01f;
		m_Flags &= 0xffffffdf;
		m_Distance = distance;
		cAtomPhysics* body = m_pTarget->cObject::pPhysicsObject;
		FUN_inline_SyncBody(body);
	}
}

// FUNCTION: LEGORACERS2 0x4d65a0
void cSplineSkeleton::StopMotion()
{
	if (m_pTarget && m_pSpline) {
		cAtomPhysics* body = m_pTarget->cObject::pPhysicsObject;
		body->SetPathedMobile(0);
		m_Flags |= 0x20;
	}
}


// FUNCTION: LEGORACERS2 0x4d65d0
int cSplineSkeleton::UpdateObject(float p_time)
{
	if (m_Flags & 0x20) {
		return 0;
	}

	if (m_AnimResetPending && m_pTarget->m_pAnimMaster) {
		ResetAnimParams();
	}

	// x, y: sideways drift speeds; z: speed along the spline
	Vector drift = m_pTarget->m_Velocity;
	m_Speed = drift.z;
	m_Drift.x = drift.x * p_time + m_Drift.x;
	m_Drift.y = drift.y * p_time + m_Drift.y;

	float distance = drift.z * p_time + m_Distance;
	if (distance >= m_Length) {
		if (m_Flags & 2) {
			distance = distance - m_Length;
		}
		else {
			distance = m_Length;
		}
	}
	else if (distance < 0.0f) {
		if (m_Flags & 2) {
			distance = distance + m_Length;
		}
		else {
			distance = 0.0f;
		}
	}

	Vector point;
	int segment;
	float fraction = m_pSpline->GetPointAtDistance(point, distance, segment);
	m_Distance = distance;

	Vector up(0.0f, 1.0f, 0.0f);
	if (m_Flags & 4) {
		m_pSpline->GetNormal(up, segment, fraction);
	}

	Vector tangent;
	m_pSpline->GetDirection(tangent, segment, fraction);

	Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	Vector origin(0.0f, 0.0f, 0.0f);
	rot.CreateLineOfSightOri(tangent, origin, up, 0);

	Vector offset = m_Drift;
	offset.x = offset.x + m_OffsetX;
	offset.y = offset.y + m_OffsetY;
	Matrix matrix;
	matrix = rot;
	offset *= matrix;
	point += offset;

	if (m_pTarget->IsMobile(0)) {
		// The body is simulated: give it the velocity that reaches the point in this step.
		Vector delta = point;
		delta -= *m_pTarget->GetPosition();
		Vector& velocity = m_pTarget->GetVel(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		delta *= 1.0f / p_time;
		velocity = delta;
		m_pTarget->w = Vector(0.0f, 0.0f, 0.0f);
		m_pTarget->L.SetScaled(m_pTarget->GetVel(), m_pTarget->Mass);
		m_pTarget->P = Vector(0.0f, 0.0f, 0.0f);
	}

	m_pTarget->SetPosition(point);
	m_pTarget->SetOrientation(rot);
	return 1;
}

// GLOBAL: LEGORACERS2 0x67bb00
cRegisterSplineSkeleton RegisterSplineSkeleton = cRegisterSplineSkeleton("cSplineSkeleton");

// GLOBAL: LEGORACERS2 0x54aca4
cObjectFactory* pRegisterSplineSkeleton = &RegisterSplineSkeleton;

// FUNCTION: LEGORACERS2 0x4d6a30
int cRegisterSplineSkeleton::ConvertInitDataToNewFormat(void* p_aV, unsigned int& p_bV, int p_command, unsigned int p_dV)
{
	sInitSplineSkeleton* desc = (sInitSplineSkeleton*) p_aV;
	switch (p_command) {
	case 2:
		if (p_dV < 0x74) {
			return 0;
		}
		p_bV = 0x74;
		desc->m_OffsetX = 0.0f;
		desc->m_OffsetY = 0.0f;
		desc->m_StartPercent = 0.0f;
		desc->m_RunSpeed = 1.0f;
		return 1;
	case 3:
		if (p_dV < 0x74) {
			return 0;
		}
		p_bV = 0x74;
		desc->m_RunSpeed = 1.0f;
		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4d6aa0
void cSplineSkeleton::ResetAnimParams()
{
	m_pTarget->m_pAnimMaster->ResetAnimations();
	float runSpeed = m_RunSpeed;
	m_pTarget->m_pAnimMaster->m_RunSpeed = runSpeed;
	m_AnimResetPending = 0;
}
