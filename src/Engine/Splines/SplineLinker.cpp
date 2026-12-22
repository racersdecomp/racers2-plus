#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Splines/SplineLinker.h"

// Static initialisers: 0x4d6ae0/0x4d6af0 (2 pi, from maths.h), 0x4d7330/0x4d7340 (the factory).

// FUNCTION: LEGORACERS2 0x4d6b00
cSplineLinker::cSplineLinker(sInitSplineLinker* p_desc)
	: cObject(tGeneral, p_desc, 0), m_pSpline(0), m_pTarget(0), m_DistOffsetReal(p_desc->m_DistOffset), m_LoopValue(p_desc->m_Loop),
	  m_LookAheadDist(p_desc->m_LookAhead), m_OffsetX(p_desc->m_OffsetX), m_OffsetY(p_desc->m_OffsetY),
	  m_StartPercent(p_desc->m_StartPercent)
{
	m_Distance = 0;
	m_Flags = 0;
	if (p_desc->m_OrientToSpline) {
		m_Flags = 4;
	}

	if (m_LoopValue != 0.0f) {
		m_Flags |= 2;
	}

	if (m_LookAheadDist != 0.0f) {
		m_Flags |= 8;
	}

	if (p_desc->m_KeepOffset) {
		m_Flags |= 0x10;
	}
}

// Whether a name is set (differs from the empty name).
static inline int IsNameSet(const String24* p_name)
{
	String24 empty("");
	return !(*p_name == empty);
}

// FUNCTION: LEGORACERS2 0x4d6c00
void cSplineLinker::InitialiseObject()
{
	cObject::InitialiseObject();
	m_Name = ((sInitSplineLinker*) pDesc)->m_SplineName;
	m_TargetName = ((sInitSplineLinker*) pDesc)->m_TargetName;
	{
		if (IsNameSet(&m_Name)) {
			m_pSpline = (cSplineObject*) cObject::GetcObject(m_Name, 1, 0);
		} else {
			m_Flags |= 0x80;
		}
	}

	{
		if (IsNameSet(&m_TargetName)) {
			cObject* target = cObject::GetcObject(m_TargetName, 1, 0);
			m_pTarget = (cGeneralMobile*) target;
			SyncPathedMobile(target->pPhysicsObject);
			cSplineObject* spline = m_pSpline;
			if (spline) {
				float len = spline->m_Length;
				m_Length = len;
			} else {
				m_Length = 0;
			}

			if (m_Flags & 8) {
				if (m_LookAheadDist > 0.0f) {
					float halfLength = m_Length * 0.5f;
					if (halfLength < m_LookAheadDist) {
						m_LookAheadDist = halfLength;
					}
				} else {
					float halfLength = m_Length * -0.5f;
					if (halfLength > m_LookAheadDist) {
						m_LookAheadDist = halfLength;
					}
				}
			}

			m_Distance = m_StartPercent * m_Length * 0.01f;
			if (!(m_Flags & 0x10)) {
				return;
			}

			if (!m_pTarget) {
				return;
			}

			if (!spline) {
				return;
			}

			Vector pos = ((sObjectDesc*) m_pTarget->pDesc)->m_Placement.Pos;
			Vector out;
			spline->GetPoint(out, 0, 0);
			Vector offset = pos;
			offset -= out;
			m_InitialOffset = offset;
			return;
		}

		m_Flags |= 0x80;
	}
}

// FUNCTION: LEGORACERS2 0x4d6e30
int cSplineLinker::UpdateObject(float p_time)
{
	if (m_Flags & 0x80) {
		return 0;
	}

	FollowSpline(m_pSpline, m_pTarget, p_time);
	return 1;
}

// The velocity that takes the body to p_pos in p_time.
inline void AimVelocity(cGeneralMobile* p_body, Vector& p_velocity, const Vector& p_pos, float p_time)
{
	Vector delta = p_pos;
	delta -= *p_body->GetPosition();
	delta *= 1.0f / p_time;
	p_velocity = delta;
}

// Sync a mobile's body through the derived pointer, without a base conversion.
// UNSURE-NAME: invented helper name.
inline void SyncPathedMobile(cGeneralMobile* p_body)
{
	p_body->SyncPathedMobile();
}

// Linear momentum from the velocity; the angular momentum is given.
inline void SetMomenta(cGeneralMobile* p_target, const Vector& p_angular)
{
	p_target->L.SetScaled(p_target->GetVel(), p_target->Mass);
	p_target->P = p_angular;
}

// FUNCTION: LEGORACERS2 0x4d6e60
void cSplineLinker::FollowSpline(cSplineObject* p_spline, cGeneralMobile* p_target, float p_time)
{
	float distance = p_time * m_DistOffsetReal + m_Distance;
	if (distance >= m_Length) {
		distance = distance - m_Length;
	}
	else if (distance < 0.0f) {
		distance = distance + m_Length;
	}

	Vector point;
	int segment;
	float fraction = p_spline->GetPointAtDistance(point, distance, segment);
	m_Distance = distance;

	Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	if (m_Flags & 4) {
		Vector from;
		Vector to;
		Vector up;
		if (m_Flags & 8) {
			// 'to' stays unset on this path, as in the original.
			p_spline->GetPointAtDistance(from, distance, segment);
		}
		else {
			p_spline->GetDirection(from, segment, fraction);
			to = Vector(0.0f, 0.0f, 0.0f);
		}

		p_spline->GetNormal(up, segment, fraction);
		if (m_DistOffsetReal < 0.0f) {
			up *= -1.0f;
		}

		rot.CreateLineOfSightOri(from, to, up, 0);
	}

	Vector pos(m_OffsetX, m_OffsetY, 0.0f);
	Matrix matrix;
	matrix = rot;
	pos *= matrix;
	pos += point;
	if (m_Flags & 0x10) {
		pos += m_InitialOffset;
	}

	if (p_target->IsMobile(0)) {
		// The body is simulated: give it the velocity that reaches the point in this step.
		AimVelocity(p_target, p_target->GetVel(), pos, p_time);
		Vector& spin = p_target->w; // UNSURE-REF: reference local reproduces original order; author intent unverified
		spin = Vector(0.0f, 0.0f, 0.0f);
		SetMomenta(p_target, Vector(0.0f, 0.0f, 0.0f));
	}

	AimVelocity(p_target, p_target->GetVel(), pos, p_time);

	p_target->SetPosition(pos);
	if (m_Flags & 4) {
		p_target->SetOrientation(rot);
	}
}

// FUNCTION: LEGORACERS2 0x4d7260
void cSplineLinker::SetVelocity(float p_speed)
{
	m_DistOffsetReal = p_speed;
}

// FUNCTION: LEGORACERS2 0x4d7270
void cSplineLinker::StartMotion(cSplineObject* p_spline, cGeneralMobile* p_target, int p_flag, float p_speed)
{
	if (p_flag) {
		m_Flags = 4;
	} else {
		m_Flags = 0;
	}

	m_DistOffsetReal = p_speed;
	m_pSpline = p_spline;
	m_pTarget = p_target;
	SyncPathedMobile(p_target);
	float len = m_pSpline->m_Length;
	m_Length = len;
	m_Distance = 0;
}

// FUNCTION: LEGORACERS2 0x4d7300
void cSplineLinker::StopMotion()
{
	cGeneralMobile* target = m_pTarget;
	if (target) {
		target->SetPathedMobile(0);
	}

	m_Flags |= 0x80;
}

// GLOBAL: LEGORACERS2 0x67bb20
cRegisterSplineLinker RegisterSplineLinker = cRegisterSplineLinker("cSplineLinker");

// GLOBAL: LEGORACERS2 0x54acb8
cObjectFactory* pRegisterSplineLinker = &RegisterSplineLinker;

// FUNCTION: LEGORACERS2 0x4d7390
int cRegisterSplineLinker::ConvertInitDataToNewFormat(void* p_aV, unsigned int& p_bV, int p_command, unsigned int p_dV)
{
	intptr_t p_a = (intptr_t) p_aV; // PORT
	int p_d = (int) p_dV;
	sInitSplineLinker* desc = (sInitSplineLinker*) p_a;
	switch (p_command) {
	case 2:
		if ((unsigned int) p_d < 0x84) {
			return 0;
		}

		p_bV = 0x84;
		desc->m_OffsetX = 0;
		desc->m_OffsetY = 0;
		desc->m_StartPercent = 0;
		return 1;
	}

	return 0;
}
