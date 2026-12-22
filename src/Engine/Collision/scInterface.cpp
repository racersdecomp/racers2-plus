#include "Engine/Core/Speed Conversion.h"
#include "Engine/Collision/scInterface Implementation.h"

#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Collision/scPartitioner.h"
#include "Engine/Render/Camera.h"

// Reverses a contact: the contact point moves along the normal by the penetration depth, both
// normals are negated, the two bodies are swapped, and the offset between the bodies' positions
// (p_offset, or computed from the bodies' GetPosition, slot 0x14) is added to the point.


// GLOBAL: LEGORACERS2 0x679e30
scCollisionManager* pCollisionManager;

// GLOBAL: LEGORACERS2 0x679e34
ciCollisionSystem* pCollisionSystem;

// GLOBAL: LEGORACERS2 0x679e38
scPartitioner* pPartitioner = 0;

// STAND-IN, size fitted: PS2 cCollisionSystem::GetBoundingRadius is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cCollisionSystem::GetBoundingRadius(cCollisionShell*)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++;
}

// STAND-IN, size fitted: PS2 cCollisionSystem::GetBoundingSphere is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cCollisionSystem::GetBoundingSphere(cCollisionObject*, Vector&, float&)
{
	volatile int fill;

	fill++; fill++;
}

// STAND-IN, size fitted: PS2 cCollisionInfo::Transform is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 3 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cCollisionInfo::Transform(Matrix* p_rot, Vector* p_pos)
{
	volatile int fill;

	rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++;
}

// STAND-IN, size fitted: PS2 cCollisionInfo::Inverse is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cCollisionInfo::Inverse()
{
	volatile int fill;

	rand();
	fill++;
}

// Creates the three singletons the first time one of them is needed.
// FUNCTION: LEGORACERS2 0x4b95e0
void InitCollisionSystem()
{
	if (!pCollisionSystem) {
		pCollisionSystem = new ciCollisionSystem;
	}

	if (!pPartitioner) {
		pPartitioner = new scPartitioner(0x20, Vector(0.0f, 0.0f, 0.0f), 725.0f, 15000, 0x100, 0x80);
	}

	if (!pCollisionManager) {
		pCollisionManager = new scCollisionManager;
	}
}
// FUNCTION: LEGORACERS2 0x4b96f0
void cCollisionInfo::SwapObjects(Vector* p_offset, cAtomPhysics* p_a, cAtomPhysics* p_b)
{
	Vector offset;
	if (!p_offset) {
		offset = *p_a->GetPosition();
		const Vector* pb = p_b->GetPosition();
		offset.x = offset.x - pb->x;
		offset.y = offset.y - pb->y;
		offset.z = offset.z - pb->z;
	}
	else {
		offset = *p_offset;
	}

	float depth = m_Depth;
	m_PointA.x = depth * m_DepthDir.x + m_PointA.x;
	m_PointA.y = depth * m_DepthDir.y + m_PointA.y;
	m_PointA.z = depth * m_DepthDir.z + m_PointA.z;
	m_DepthDir *= -1.0f;
	m_Normal *= -1.0f;
	m_PointA += offset;
	cAtomPhysics* t = m_Objects[0];
	m_Objects[0] = m_Objects[1];
	m_Objects[1] = t;
}

// FUNCTION: LEGORACERS2 0x4b97f0
cCollisionShell* cCollisionSystem::FixUpPointers(cCollisionShell* p_shell)
{
	InitCollisionSystem();
	return pCollisionSystem->FixUpPointersInternal(p_shell);
}

// FUNCTION: LEGORACERS2 0x4b9810
cCollisionObject* cCollisionSystem::Add(cCollisionShell* p_a, cAtomPhysics* p_b)
{
	InitCollisionSystem();
	return pCollisionSystem->AddInternal(p_a, p_b);
}

// FUNCTION: LEGORACERS2 0x4b9830
void cCollisionSystem::DisableCollisions(cCollisionObject* p_body)
{
	InitCollisionSystem();
	pCollisionSystem->DisableObjectInternal(p_body);
}

// FUNCTION: LEGORACERS2 0x4b9850
void cCollisionSystem::EnableCollisions(cCollisionObject* p_a)
{
	pCollisionSystem->EnableObjectInternal(p_a);
}

// FUNCTION: LEGORACERS2 0x4b9870
void cCollisionSystem::Delete(cCollisionObject*& p_a)
{
	InitCollisionSystem();
	pCollisionSystem->DeleteInternal(p_a);
}

// FUNCTION: LEGORACERS2 0x4b9890
int cCollisionSystem::FreeMemory(cCollisionShell*& p_shell)
{
	InitCollisionSystem();
	return pCollisionSystem->FreeMemoryInternal(p_shell);
}

// FUNCTION: LEGORACERS2 0x4b98b0
cCollisionShell* cCollisionSystem::AddTerrain(cTerrain2* p_terrain)
{
	InitCollisionSystem();
	return pCollisionSystem->AddTerrainInternal(p_terrain);
}

// FUNCTION: LEGORACERS2 0x4b98d0
void cCollisionSystem::GenerateBoundingBox(cCollisionShell*& p_shell, cCollisionObject** p_a, int p_b, const Vector* p_c, const Vector* p_d)
{
	InitCollisionSystem();
	pCollisionSystem->GenerateBoundingBoxInternal(p_shell, p_a, p_b, p_c, p_d);
}

// A thiscall method of ciCollisionSystem that ignores this (callers load pCollisionSystem into ecx).
// FUNCTION: LEGORACERS2 0x4b9900
cCollisionObject* ciCollisionSystem::ChangeShell(cCollisionObject* p_out, cCollisionShell* p_value)
{
	// The original's early exit keeps its own `ret 8` (the `return 0` block existed when the jump optimiser ran):
	// the function returns the pointer. Callers ignore the value.
	if (!p_out) {
		return 0;
	}
	p_out->m_pModel = p_value;
	return p_out;
}
