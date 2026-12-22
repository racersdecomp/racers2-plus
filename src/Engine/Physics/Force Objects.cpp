// One compilation unit (0x4fba10 - 0x4fc030): the constraint list used by the force classes. It
// opens with the maths.h initialiser (0x4fba10 jmp -> 0x4fba20, copy at 0x6f99ac, pi at 0x5371f8);
// the cForceSpring / cForceUniJoint factory objects are built by the initialisers at 0x4fbfd0 /
// 0x4fc000 (jmp thunks to 0x4fbfe0 / 0x4fc010). A second unit with its own maths.h initialiser
// (0x4fc030) follows.
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Physics/Force Objects.h"
#include "Engine/Collision/scPartitionerStatic.h"

#include <math.h>

// An int set to 1 that nothing reads: the head of this unit's .data. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x54b950
int g_forceObjectsEnabled = 1;

#define AT(T, p, off) (*(T*) ((char*) (p) + (off)))

// FUNCTION: LEGORACERS2 0x4fba30
int cForceContact::PreparePhysics()
{
	if (ForceObjectIsSleeping()) {
		return 0;
	}

	cMaterialPoint* end = m_Ends;
	int n = 2;
	do {
		end->CacheWorldRelPos();
		end->CacheAccelVec();
		end++;
		n--;
	} while (n);

	CacheMassMatrix(0);
	m_JustPrepared = 1;
	m_Force = Vector(0, 0, 0);
	return 0;
}

// FUNCTION: LEGORACERS2 0x4fbab0
int cForceContact::UpdatePhysics()
{
	float scale;
	if (ForceObjectIsSleeping()) {
		return 0;
	}

	if (m_JustPrepared == 0) {
		ApplyForce(1);
	}

	m_JustPrepared = 0;

	Vector* dir;
	{
		// own scope: `normal` below shares this vector's stack slot
		Vector sep;
		GetWorldPositionDiff(sep);
		dir = &m_Normal;
		// the grouping of the terms below matters: regrouping changes race behaviour
		scale = ((sep.y * dir->y) + (sep.z * dir->z)) + (sep.x * dir->x);
	}
	if (scale < 0.0f) {
		return 0;
	}

	Vector rel;
	GetWorldVelocityDiff(rel);

	Vector push(0.0f, 0.0f, 0.0f);
	// UNSURE-REF: reference local reproduces original order; author intent unverified. Reading the normal through
	// its own reference gives this sum the z, y, x term order.
	const Vector& normalDir = m_Normal;
	float v = ((rel.y * normalDir.y) + (rel.z * normalDir.z)) + (rel.x * normalDir.x); // PORT: grouped as the original
	Vector normal;
	normal = normalDir;
	normal *= v;
	rel -= normal;

	if (v < cPassiveForceObject::m_MaxContactNormalSpeed) {
		Vector accel;
		GetWorldAccelDiff(accel);
		float along = (accel.y * dir->y + accel.z * dir->z) + accel.x * dir->x;
		if (along < 0.0f) {
			push = *dir;
			push *= -along;
		}
	}

	float limit = cPassiveForceObject::m_MaxContactNormalSpeed;
	float half = cPassiveForceObject::m_MaxContactDepth * 0.5f;
	float k = (half - scale) * -16.0f;
	Vector spring;
	spring = *dir;
	spring *= k;
	push += spring;
	Vector damp;
	if (v < limit) {
		damp = normal;
		damp *= -7.0f;
	}
	else {
		v = limit * -7.0f;
		damp = *dir;
		damp *= v;
	}
	push += damp;
	Vector* impulse = &m_Force;
	GetWorldForceToProduceAccelerationInDirection(*impulse, push, *dir);

	float mass = m_Ends[1].m_pBody->CoF; // PORT: was the float at x86 offset 0x50
	float mass0 = m_Ends[0].m_pBody->CoF; // PORT: was the float at x86 offset 0x50
	if (mass < mass0) {
		mass0 = mass;
	}

	float lengthSq = rel.GetLengthSquared();
	if (lengthSq >= 0.001f) {
		// FP-A1: scale is defined inside its first use (fld st(0); fmul [rel.x])
		rel.x *= (scale = sqrtf(impulse->DotXYZ(*impulse) / lengthSq) * mass0); // PORT: grouped as the original
		rel.y *= scale;
		rel.z *= scale;
		*impulse -= rel;
	}
	ApplyForce(0);
	return 0;
}

// FUNCTION: LEGORACERS2 0x4fbe50
void cContactForceController::ClearAll()
{
	m_Count = 0;
}

// FUNCTION: LEGORACERS2 0x4fbe60
void cContactForceController::AddContacts(cCollisionInfo* p_contacts, int p_count)
{
	int i;
	cCollisionInfo* contact;
	for (i = 0, contact = p_contacts; i < p_count; i++, contact++) {
		if (!(contact->m_Flags & 0x40)) {
			cAtomPhysics* shapeA = contact->m_Objects[0];
			cAtomPhysics* shapeB = contact->m_Objects[1];
			if (contact->m_Flags & 0x20) {
				shapeA->StoreSpecialContact(contact);
				shapeB->StoreSpecialContact(contact);
			}
			else if (contact->m_Flags & 2) {
				if (m_Count >= 0x80) {
					return;
				}

				cForceContact* constraint = &m_Constraints[m_Count++];
				constraint->SetupContactPoints(contact);
				constraint->m_Normal = contact->m_Normal;
				constraint->m_Force = Vector(0, 0, 0);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4fbf50
int cContactForceController::PreparePhysics()
{
	int i = 0;
	if (m_Count > 0) {
		cForceContact* constraint = m_Constraints;
		do {
			constraint->PreparePhysics();
			i++;
			constraint++;
		} while (i < m_Count);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4fbf90
int cContactForceController::UpdatePhysics()
{
	int i = 0;
	if (m_Count > 0) {
		cForceContact* constraint = m_Constraints;
		do {
			constraint->UpdatePhysics();
			i++;
			constraint++;
		} while (i < m_Count);
	}

	return 0;
}

// GLOBAL: LEGORACERS2 0x6f99b0
cRegisterForceSpring RegisterForceSpring = cRegisterForceSpring("cForceSpring");

// GLOBAL: LEGORACERS2 0x6f9990
cRegisterForceUniJoint RegisterForceUniJoint = cRegisterForceUniJoint("cForceUniJoint");

// SYNTHETIC: LEGORACERS2 0x4e6740
// cContactForceController::`scalar deleting destructor'

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.
class cForceSpring {
public:
	void SetWRPos(int p_end, Vector& p_pos);
	void PreparePhysics();
};

// STAND-IN, size fitted: PS2 cForceSpring::SetWRPos is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cForceSpring::SetWRPos(int p_end, Vector& p_pos)
{
}

// STAND-IN, size fitted: PS2 cForceSpring::PreparePhysics is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cForceSpring::PreparePhysics()
{
}

// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.
class cForceUniJoint {
public:
	void PreparePhysics();
	void UpdatePhysics();
	int GetObjectSize();
	int GetSpecialType();
};

// STAND-IN, size fitted: PS2 cForceUniJoint::PreparePhysics is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cForceUniJoint::PreparePhysics()
{
	volatile int fill;

	rand(); rand();
	fill++;
}

// STAND-IN, size fitted: PS2 cForceUniJoint::UpdatePhysics is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cForceUniJoint::UpdatePhysics()
{
}

// STAND-IN, size fitted: PS2 cForceUniJoint::GetObjectSize is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cForceUniJoint::GetObjectSize()
{
	volatile int fill;

	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++; fill++;

	return 0;
}

// STAND-IN, size fitted: PS2 cForceUniJoint::GetSpecialType is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cForceUniJoint::GetSpecialType()
{
	volatile int fill;

	rand();
	fill++; fill++; fill++;

	return 0;
}
