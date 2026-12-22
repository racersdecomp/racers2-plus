#include "Engine/Core/Speed Conversion.h"
#include "Engine/Physics/Base Force Objects.h"
#include "Engine/Collision/scPartitionerStatic.h"

#include "Engine/Core/maths.h"

// Compilation unit 0x4cd7a0 - 0x4cdd50: cPassiveForceObject. 0x4cd7a0 (jmp thunk) / 0x4cd7b0: the
// compiler-generated maths.h 2 pi initialiser (not annotated).

// GLOBAL: LEGORACERS2 0x5368d8
const float cPassiveForceObject::m_MaxContactDepth = 0.03f;

// GLOBAL: LEGORACERS2 0x5368dc
const float cPassiveForceObject::m_MaxContactNormalSpeed = 0.3f;

// FUNCTION: LEGORACERS2 0x4cd7c0
cPassiveForceObject::cPassiveForceObject() : m_Force(0, 0, 0)
{
	m_Ends[0].Initialise(0);
	m_Ends[1].Initialise(0);
}

// FUNCTION: LEGORACERS2 0x4cd820
int cPassiveForceObject::ForceObjectIsSleeping()
{
	int i;
	cMaterialPoint* end;
	for (i = 0, end = m_Ends; i < 2; i++, end++) {
		cMobilePhysics* body = end->m_pBody;
		if (body->IsMobile(0) && !FUN_inline_IsFrozen(body)) {
			return 0;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4cd870
void cPassiveForceObject::GetWorldPositionDiff(Vector& p_out)
{
	Vector otherPos;
	m_Ends[0].GetWorldPos(otherPos);
	m_Ends[1].GetWorldPos(p_out);
	p_out -= otherPos;
}

// FUNCTION: LEGORACERS2 0x4cd8c0
void cPassiveForceObject::GetWorldVelocityDiff(Vector& p_out)
{
	Vector otherVel;
	m_Ends[0].GetWorldVel(p_out);
	m_Ends[1].GetWorldVel(otherVel);
	p_out -= otherVel;
}

// FUNCTION: LEGORACERS2 0x4cd910
void cPassiveForceObject::ApplyForce(int p_reverse)
{
	if (ForceObjectIsSleeping()) {
		return;
	}

	int applied = 0;
	for (int i = 0; i < 2; i++) {
		if (!m_Ends[i].m_Static) {
			cMobilePhysics* body = m_Ends[i].m_pBody;
			if (!FUN_inline_IsFrozen(body)) {
				applied = 1;
				Vector impulse = m_Force;
				if (i == 1) {
					impulse *= -1.0f;
				}
				if (p_reverse) {
					impulse *= -1.0f;
				}

				body->F += impulse;
				Vector offset = m_Ends[i].m_WorldRelPos;
				Vector torque;
				torque.Cross(offset, impulse);
				body->T += torque;
			}
		}
	}

	if (applied) {
		cMaterialPoint* end = m_Ends;
		for (int j = 2; j != 0; j--, end++) {
			if (!end->m_Static && FUN_inline_IsFrozen(end->m_pBody)) {
				end->m_pBody->DelayedWakeup = 1;
			}
		}
	}
	int static0 = m_Ends[0].m_Static;
	int static1 = m_Ends[1].m_Static;
	if (!static0 && static1) {
		m_Ends[0].m_pBody->TryToSleep();
	}
	else if (static0 && !static1) {
		m_Ends[1].m_pBody->TryToSleep();
	}
}

// FUNCTION: LEGORACERS2 0x4cdb00
void cPassiveForceObject::SetupContactPoints(cCollisionInfo* p_info)
{
	for (int i = 0; i < 2; i++) {
		cAtomPhysics* body = p_info->m_Objects[i];
		const Vector* src = i == 0 ? &p_info->m_PointA : &p_info->m_PointB;

		Vector point = *src;
		cAtomPhysics* parent = body->GetpParentPhysics();
		while (parent) {
			Vector offset;
			((cMobilePhysics*) body)->GetRelativeAttachedPos(offset);
			point += offset;
			body = parent;
			parent = body->GetpParentPhysics();
		}

		if (body->IsMobile(0)) {
			point.TransposedMatMul(*body->GetRotationMat());
		}
		else {
			point += *body->GetPosition();
		}

		sInitMaterialPoint attach;
		attach.m_Point = point;
		attach.m_pBody = body;
		m_Ends[i].InitialiseWR(&attach, 0);
	}
}

// STAND-IN: called by nothing, so /OPT:REF discards it. The original emits the class's vtable (0x5368e0) in this
// unit, so a discarded function here constructs or destroys a cReactiveForceObject; which one is not known.
cReactiveForceObject::cReactiveForceObject(cCollisionInfo* p_info) : m_JustPrepared(0)
{
	SetupContactPoints(p_info);
}

// FUNCTION: LEGORACERS2 0x4cdc10
void cReactiveForceObject::GetWorldAccelDiff(Vector& p_out)
{
	Vector otherAccel;
	m_Ends[0].GetWorldAcceleration(p_out);
	m_Ends[1].GetWorldAcceleration(otherAccel);
	p_out -= otherAccel;
}

// FUNCTION: LEGORACERS2 0x4cdc60
void cReactiveForceObject::GetWorldForceToProduceAccelerationInDirection(Vector& p_out, const Vector& p_target, const Vector& p_dir)
{
	p_out = p_dir;
	p_out *= m_invMassMatrix;
	Vector response = p_out;
	float scale = p_target.Dot(p_dir) / response.Dot(p_dir);
	p_out.x = scale * p_dir.x;
	p_out.y = scale * p_dir.y;
	p_out.z = scale * p_dir.z;
}

// FUNCTION: LEGORACERS2 0x4cdd00
void cReactiveForceObject::CacheMassMatrix(int p_invert)
{
	Matrix otherInvMass;
	m_Ends[0].GetEffectiveInvMassMatrix(m_invMassMatrix);
	m_Ends[1].GetEffectiveInvMassMatrix(otherInvMass);
	m_invMassMatrix += otherInvMass;
	if (p_invert) {
		m_MassMatrix.Invert(m_invMassMatrix);
	}
}

