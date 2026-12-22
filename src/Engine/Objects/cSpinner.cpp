#include "Engine/Core/Speed Conversion.h"
#include "Engine/Objects/cSpinner.h"

#include "Engine/Core/maths.h"
#include "Engine/Physics/Rigid Physics.h" // PS2 cSpinner.cpp instantiated cMobilePhysics / cAtomPhysics inlines

#include <math.h>

// Compilation unit 0x4d73d0 - 0x4d7890: cSpinner and its factory. Not annotated
// (compiler-generated): 0x4d73d0 (jmp thunk) / 0x4d73e0, the maths.h 2 pi initialiser (copy at
// 0x67bb5c, pi at 0x536b20), and 0x4d7830 (jmp thunk) / 0x4d7840, the construction of
// gRegisterSpinner (cRegisterSpinner has no destructor, so there is no atexit).

// The physics frame time (PS2 cAtomPhysics::PhysicsDeltaTime).
#define FRAME_TIME cAtomPhysics::PhysicsDeltaTime

// FUNCTION: LEGORACERS2 0x4d73f0
cSpinner::cSpinner(sInitSpinner* p_desc)
	: cObject(tGeneralP4, p_desc, 0), m_Axis(p_desc->m_Axis), m_Speed(p_desc->m_Speed),
	  m_Direction(1), m_Offset(0), m_BasePos(0, 0, 0)
{
}

// FUNCTION: LEGORACERS2 0x4d7460
void cSpinner::CalculateRotationQuat()
{
	m_Angle = ((g_pi * m_Speed * 2.0f) * (1.0f / 60.0f)) * FRAME_TIME; // PORT: times the reciprocal, as VC6 compiled the division
	m_Axis.Normalise();

	// Axis-angle -> quaternion through the PS2 Quaternion(const Vector&, float) constructor: the temporary's
	// copy into m_rot is what keeps &m_rot (esi) and one element (edi) in callee-saved registers.
	float half = m_Angle * 0.5f;
	Vector axis = m_Axis;
	ExtFloat s = sinf(half); // PORT: not rounded, as in the original
	axis.x = axis.x * s;
	axis.y = axis.y * s;
	axis.z = axis.z * s;
	m_Rot = Quaternion(axis, F32(cosf(half)));
	m_Rot.Normalise();
}

// FUNCTION: LEGORACERS2 0x4d7510
void cSpinner::InitialiseObject()
{
	cObject::InitialiseObject();

	if (pParent) {
		cAtomPhysics* body = FUN_inline_Body();
		int on = 1;
		if (!body->IsMobile(0)) {
			on = 0;
		}
		body->PathedMobile = on;
	}

	m_Speed = FUN_inline_Desc()->m_Speed;
	m_Axis = FUN_inline_Desc()->m_Axis;
	CalculateRotationQuat();

	if (FUN_inline_Desc()->m_Range < 1e-6f || FUN_inline_Desc()->m_MoveSpeed < 1e-6f ||
		FUN_inline_Desc()->m_Direction.DotXYZ(FUN_inline_Desc()->m_Direction) < 1e-7f) { // PORT: grouped as the original
		m_Direction = 0;
	}
	else {
		m_Direction = 1;
	}

	if (m_Direction) {
		m_Offset = FUN_inline_Desc()->m_Start;
		if (m_Offset > FUN_inline_Desc()->m_Range) {
			m_Offset = FUN_inline_Desc()->m_Range;
		}

		if (pParent) {
			Vector p;
			cAtomPhysics* body = FUN_inline_Body();
			if (body) {
				Vector* pos = body->GetPosition();
				m_BasePos = *pos;
				p = *pos;
				Vector& dir = FUN_inline_Desc()->m_Direction; // UNSURE-REF: reference local reproduces original order; author intent unverified
				p.AddScaled(dir, m_Offset);
				body->SetPosition(p);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4ba270 FOLDED
void cSpinner::ShutDownObject()
{
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4d7680
int cSpinner::UpdateObject(float p_dt)
{
	if (pParent) {
		cAtomPhysics* body = FUN_inline_Body();
		if (body) {
			{
				Quaternion rot = *body->GetQuaternion();
				rot *= m_Rot;
				rot.Normalise();
				body->SetOrientation(rot);
			}

			sInitSpinner* desc = FUN_inline_Desc();
			int direction = m_Direction;
			if (direction) {
				float step = direction * desc->m_MoveSpeed * p_dt;
				m_Offset += step;
				if (m_Offset < 0.0f || m_Offset > desc->m_Range) {
					m_Offset -= step;
					m_Direction = -direction;
				}

				Vector p = m_BasePos;
				float offset = m_Offset;
				p.x = offset * desc->m_Direction.x + p.x;
				p.y = offset * desc->m_Direction.y + p.y;
				p.z = offset * desc->m_Direction.z + p.z;
				body->SetPosition(p);
			}

			if (FUN_inline_Body()->IsMobile(0)) {
				Vector& spin = ((cMobilePhysics*) body)->w; // UNSURE-REF: reference local reproduces original order; author intent unverified
				Vector& move = ((cMobilePhysics*) body)->Vel; // UNSURE-REF: reference local reproduces original order; author intent unverified
				spin = desc->m_Axis;
				spin *= ((g_pi * 2.0f) * (1.0f / 60.0f)) * desc->m_Speed; // PORT: times the reciprocal, as VC6 compiled the division
				move = desc->m_Direction;
				move *= m_Direction * desc->m_MoveSpeed;
			}
			// Own exit for the main path: the early exits then share an epilogue without ebx and the
			// push of ebx is placed after them.
			return 1;
		}
	}

	return 1;
}

// GLOBAL: LEGORACERS2 0x67bb40
cRegisterSpinner gRegisterSpinner;

// GLOBAL: LEGORACERS2 0x54accc
cObjectFactory* pRegisterSpinner = &gRegisterSpinner;
