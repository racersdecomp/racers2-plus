#include "Engine/Core/Speed Conversion.h"
#include "Engine/Physics/Base Force Objects.h"

#include "Engine/Core/maths.h"

// Compilation unit 0x4cdd50 - 0x4ce3a0: cMaterialPoint, one end of a cPassiveForceObject. 0x4cdd50 (jmp
// thunk) / 0x4cdd60: the compiler-generated maths.h 2 pi initialiser (not annotated).

// FUNCTION: LEGORACERS2 0x4cdd70
void cMaterialPoint::InitialiseWR(sInitMaterialPoint* p_attach, int p_static)
{
	if (!p_attach) {
		m_pBody = 0;
		m_Local = Vector(0, 0, 0);
		m_Static = 1;
		return;
	}

	m_pBody = (cMobilePhysics*) p_attach->m_pBody;
	m_Local = p_attach->m_Point;
	if (p_static) {
		m_Static = 1;
	}
	else {
		m_Static = !m_pBody->IsMobile(0);
	}
}

// FUNCTION: LEGORACERS2 0x4cde00
void cMaterialPoint::Initialise(sInitMaterialPoint* p_attach)
{
	if (p_attach) {
		InitialiseWR(p_attach, 0);
		if (m_Static) {
			m_Local *= *m_pBody->GetRotationMat();
			m_Local += *m_pBody->GetPosition();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4cde60
void cMaterialPoint::GetWorldPos(Vector& p_out)
{
	if (m_Static) {
		p_out = m_Local;
		return;
	}

	p_out = m_WorldRelPos;
	p_out += *m_pBody->GetPosition();
}

// FUNCTION: LEGORACERS2 0x4cdec0
void cMaterialPoint::CacheWorldRelPos()
{
	if (m_Static) {
		m_WorldRelPos = m_Local;
		return;
	}

	m_WorldRelPos = m_Local;
	m_WorldRelPos *= *m_pBody->GetRotationMat();
}

// FUNCTION: LEGORACERS2 0x4cdf10
void cMaterialPoint::GetWorldVel(Vector& p_out)
{
	if (m_Static) {
		p_out = Vector(0, 0, 0);
		return;
	}

	Vector offset = m_WorldRelPos;
	cMobilePhysics* body = m_pBody;
	p_out.Cross(body->w, offset);
	p_out += body->Vel;
}

// FUNCTION: LEGORACERS2 0x4cdff0
void cMaterialPoint::CacheAccelVec()
{
	if (m_Static) {
		m_AccelVec = Vector(0, 0, 0);
		return;
	}

	cMobilePhysics* body = m_pBody;
	Vector offset = m_WorldRelPos;
	Vector centripetal;
	centripetal.Cross(body->w, offset);
	centripetal.Cross(body->w, centripetal);
	m_AccelVec = centripetal;

	Vector angularAccel;
	angularAccel.Cross(body->L, body->w);
	angularAccel *= body->InvI;
	Vector tangential;
	tangential.Cross(angularAccel, offset);
	m_AccelVec += tangential;
}

// FUNCTION: LEGORACERS2 0x4ce1c0
void cMaterialPoint::GetWorldAcceleration(Vector& p_out)
{
	cMobilePhysics* body = m_pBody;
	if (m_Static || FUN_inline_IsFrozen(body)) {
		p_out = Vector(0, 0, 0);
		return;
	}

	float invMass = body->InvMass;
	p_out.x = invMass * body->F.x;
	p_out.y = invMass * body->F.y;
	p_out.z = invMass * body->F.z;
	Vector offset = m_WorldRelPos;
	p_out.x = m_AccelVec.x + p_out.x;
	p_out.y = m_AccelVec.y + p_out.y;
	p_out.z = m_AccelVec.z + p_out.z;

	Vector alpha = body->T;
	alpha *= body->InvI;
	Vector tangential;
	tangential.Cross(alpha, offset);
	p_out += tangential;
}

// FUNCTION: LEGORACERS2 0x4ce300
void cMaterialPoint::GetEffectiveInvMassMatrix(Matrix& p_out)
{
	if (m_Static) {
		FUN_inline_SetDiagonal(&p_out, 0.0f);
		return;
	}

	Vector offset = m_WorldRelPos;
	cMobilePhysics* body = m_pBody;
	Matrix skew;
	skew.CreateSkewSymTransSquared(offset);
	p_out.GetMatMul(body->InvI, skew);

	float invMass = body->InvMass;
	p_out.m[0][0] += invMass;
	p_out.m[1][1] += invMass;
	p_out.m[2][2] += invMass;
}
