#include "Engine/Core/Speed Conversion.h"
#include "Engine/Physics/Collision Physics.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Physics/Rigid Physics.h"

#include "Engine/Core/maths.h"

// Compilation unit 0x4fc030 - 0x4fc750. Starts with
// the compiler-generated initialiser of this unit's TWOPI (0x6f99cc) at 0x4fc030 / 0x4fc040.

// Every cross product below is Vector::Cross on a local; the last one (rj) is past the inline budget and is called
// (0x4d5be0).

// Normal impulse against a fixed body: same as 0x4fc1f0 without the second body's terms
// (the caller has already multiplied the restitution at +0x10 by the other body's). Checked
// against the disassembly term by term (r x n, inertia, (I^-1 (r x n)) x r, j = k n, r x j).
// FUNCTION: LEGORACERS2 0x4fc050
void cCollisionPhysics::TrackCollisionImpulse(cPhysicsCollInfo& p_body, cCollisionInfo& p_contact)
{
	Vector zero(0.0f, 0.0f, 0.0f);
	p_body.m_LinearImpulse = zero;
	p_body.m_AngularImpulse = zero;
	float dot = p_contact.m_RelVel.Dot(p_contact.m_Normal);
	if (dot < 0.0f) {
		float scale = 1.0f + p_body.m_CoR;
		float t = -(dot * scale);
		Vector r;
		Vector u;
		u = r.Cross(p_contact.m_PointA, p_contact.m_Normal);
		u *= *p_body.m_pInvInertia;
		r.Cross(u, p_contact.m_PointA);
		float denom = p_contact.m_Normal.Dot(r) + p_body.m_invMass;
		float k = t / denom;
		p_body.m_LinearImpulse = p_contact.m_Normal;
		p_body.m_LinearImpulse *= k;
		p_body.m_AngularImpulse.Cross(p_contact.m_PointA, p_body.m_LinearImpulse);
	}
}

// Normal impulse between two bodies: contact point r_a = c+0x00 (relative to a), r_b = c+0x3c
// (relative to b), normal n = c+0x0c, relative velocity v = c+0x30. If approaching (n.v < 0):
// j = n * -(1 + e_a e_b)(n.v) / (inv_a + inv_b + n.((I_a^-1 (r_a x n)) x r_a) + n.((I_b^-1 (r_b x n)) x r_b));
// a gets +j and r_a x j, b gets -j and -(r_b x j) (results at body+0x14 / +0x20).
// FUNCTION: LEGORACERS2 0x4fc1f0
void cCollisionPhysics::ObjectCollisionImpulse(cPhysicsCollInfo& p_a, cPhysicsCollInfo& p_b, cCollisionInfo& p_contact)
{
	Vector zero(0.0f, 0.0f, 0.0f);
	p_a.m_LinearImpulse = zero;
	p_a.m_AngularImpulse = zero;
	p_b.m_LinearImpulse = zero;
	p_b.m_AngularImpulse = zero;
	cCollisionInfo* c = &p_contact;
	float dot = c->m_RelVel.Dot(c->m_Normal);
	if (dot < 0.0f) {
		float restitution = p_a.m_CoR * p_b.m_CoR;
		float t = -(dot * (1.0f + restitution));
		Vector r;
		Vector u;
		Vector w;
		r.Cross(c->m_PointA, c->m_Normal);
		u = r;
		u *= *p_a.m_pInvInertia;
		w.Cross(u, c->m_PointA);
		float termA = w.DotXZY(c->m_Normal) + p_a.m_invMass; // PORT: grouped as the original
		r.Cross(c->m_PointB, c->m_Normal);
		u = r;
		u *= *p_b.m_pInvInertia;
		w.Cross(u, c->m_PointB);
		float termB = w.DotXZY(c->m_Normal) + p_b.m_invMass; // PORT: grouped as the original
		float k = t / (termA + termB);

		Vector j = c->m_Normal;
		j *= k;
		p_a.m_LinearImpulse = j;
		p_a.m_AngularImpulse.Cross(c->m_PointA, j);
		p_b.m_LinearImpulse -= j;
		Vector rj;
		rj.Cross(c->m_PointB, j);
		p_b.m_AngularImpulse -= rj;
	}
}

// Push-out fraction for an embedded body from its approach speed: 0.3 at 5 or less, rising linearly to 0.7 at 20 and
// above. No PS2 symbol (inlined into the PS2 MoveEmbeddedObject); UNSURE-NAME.
// FUNCTION: LEGORACERS2 0x4fc4e0
float EmbeddedPushFraction(float p_speed)
{
	float clamped;
	if (p_speed < 5.0f) {
		clamped = 5.0f;
	} else if (p_speed > 20.0f) {
		clamped = 20.0f;
	} else {
		clamped = p_speed;
	}

	float t = (clamped - 5.0f) * (1.0f / 15.0f); // PORT: times the reciprocal, as VC6 compiled the division
	return t * (0.7f - 0.3f) + 0.3f;
}

// Splits a unit of weight between two masses in inverse proportion (half each when the masses sum below 1). No PS2
// symbol (inlined into the PS2 MoveEmbeddedMobiles); UNSURE-NAME.
// FUNCTION: LEGORACERS2 0x4fc530
void InverseMassShares(float p_massA, float p_massB, float* p_outA, float* p_outB)
{
	float sum = p_massA + p_massB;
	if (sum < 1.0f) {
		*p_outB = 0.5f;
		*p_outA = 0.5f;
		return;
	}

	*p_outA = p_massB / sum;
	*p_outB = p_massA / sum;
}

// FUNCTION: LEGORACERS2 0x4fc580
void cCollisionPhysics::MoveEmbeddedMobiles(cMobilePhysics* p_bodyA, cMobilePhysics* p_bodyB, cCollisionInfo& p_contact)
{
	if (!(p_contact.m_Flags & 2)) {
		float weightA;
		float weightB;
		InverseMassShares(p_bodyA->GetMass(), p_bodyB->GetMass(), &weightA, &weightB);
		Vector moveA = *p_bodyA->GetPos();
		Vector moveB = *p_bodyB->GetPos();
		float push = weightA * p_contact.m_Depth * 0.5f;
		moveA.x = push * p_contact.m_DepthDir.x + moveA.x;
		moveA.y = push * p_contact.m_DepthDir.y + moveA.y;
		moveA.z = push * p_contact.m_DepthDir.z + moveA.z;
		push = weightB * p_contact.m_Depth * -0.5f;
		moveB.x = push * p_contact.m_DepthDir.x + moveB.x;
		moveB.y = push * p_contact.m_DepthDir.y + moveB.y;
		moveB.z = push * p_contact.m_DepthDir.z + moveB.z;
		p_bodyA->SetPos(moveA);
		p_bodyB->SetPos(moveB);
	}
}

// FUNCTION: LEGORACERS2 0x4fc680
void cCollisionPhysics::MoveEmbeddedObject(cMobilePhysics* p_body, cCollisionInfo& p_contact)
{
	if (!(p_contact.m_Flags & 2) && p_contact.m_Normal.Dot(p_contact.m_DepthDir) >= 0.0f) {
		float bounce = -p_contact.m_RelVel.Dot(p_contact.m_DepthDir);
		bounce = EmbeddedPushFraction(bounce);
		Vector move = *p_body->GetPos();
		float push = bounce * p_contact.m_Depth;
		move.x = push * p_contact.m_DepthDir.x + move.x;
		move.y = push * p_contact.m_DepthDir.y + move.y;
		move.z = push * p_contact.m_DepthDir.z + move.z;
		p_body->SetPos(move);
	}
}
