#include "Engine/Core/maths.h"
#include "Engine/Collision/scInterface Implementation.h"

#include "Engine/Core/Memory.h"
// LIB-PULL-PAD (track LIB-LINK; temporary scaffolding): the original pulls unk5052c0.obj from the engine library at
// this point of the undefined-symbol walk (original order oggutil, block, info, framing, synthesis, unk5052c0, obb), so one of this unit's ORIGINAL references (discarded by /OPT:REF) named a
// symbol of it. Which one is not recoverable yet; this directive stands in for it. Delete it when the real reference lands.
#ifndef __clang__ // PORT: VC6 link-order scaffolding
#pragma comment(linker, "/include:?Unk5052c0LinkAnchor@@YAXXZ")
#endif

// Compilation unit 0x4f4c30 - 0x4f50c0. 0x4f4c30 (jmp thunk) / 0x4f4c40: compiler-generated
// dynamic initialiser of this unit's copy of TWOPI (0x6e4e70), from maths.h. Not annotated.
// The virtual functions are not in slot order: slots 6, 5, 4 come first, then the non-virtual
// methods, then slots 1, 2, 3 and 7.

// FUNCTION: LEGORACERS2 0x4f4c50
void ciCollisionSystem::ClearAll()
{
	scNodePtr* node = pPartitioner->m_pInfoList->m_pHead;
	while (node) {
		scNodePtr* next = node->m_pNext;
		((scPartitionerInfo*) node->m_Data)->m_pBody->Disable();
		node = next;
	}
}

// FUNCTION: LEGORACERS2 0x4f4c80
void ciCollisionSystem::UpdateBox(cCollisionObject* p_body, int p_index, const Vector& p_pos, const Quaternion& p_rot)
{
	if (p_body) {
		p_body->UpdateBox(p_index, p_pos, p_rot);
	}
}

// FUNCTION: LEGORACERS2 0x4f4ca0
void ciCollisionSystem::UpdatePosition(cCollisionObject* p_body, const Vector& p_pos, const Matrix& p_rot, int p_c)
{
	if (p_body) {
		p_body->Update(p_pos, p_rot, p_c);
	}
}

// FUNCTION: LEGORACERS2 0x4f4cc0
cCollisionShell* ciCollisionSystem::FixUpPointersInternal(cCollisionShell* p_buffer)
{
	if (!p_buffer) {
		return 0;
	}

	return p_buffer->Read((char*) p_buffer) ? p_buffer : 0;
}

// FUNCTION: LEGORACERS2 0x4f4cf0
cCollisionObject* ciCollisionSystem::AddInternal(cCollisionShell* p_model, cAtomPhysics* p_owner)
{
	if (p_model) {
		return new cCollisionObject((cCollisionShell*) p_model, p_owner);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f4d30
cCollisionShell* ciCollisionSystem::AddTerrainInternal(cTerrain2* p_source)
{
	if (!p_source) {
		return 0;
	}

	cCollisionShell* buffer = (cCollisionShell*) cMemorySystem::GetMemorySys()->GetMemory(0x1894, "Creating a new terrain.");
	cCollisionShell* builder = new cCollisionShell(p_source);
	int offset = 0;
	builder->Write((char*) buffer, offset, 0x1894);
	buffer->Read((char*) buffer);
	delete builder;
	return buffer;
}

// FUNCTION: LEGORACERS2 0x4f4dc0
int ciCollisionSystem::DeleteInternal(cCollisionObject*& p_body)
{
	delete *&p_body;
	p_body = 0;
	return 0;
}

// FUNCTION: LEGORACERS2 0x4f4df0
void ciCollisionSystem::DisableObjectInternal(cCollisionObject* p_body)
{
	if (p_body) {
		p_body->Disable();
	}
}

// FUNCTION: LEGORACERS2 0x4f4e00
void ciCollisionSystem::EnableObjectInternal(cCollisionObject* p_body)
{
	if (p_body) {
		p_body->Enable();
	}
}

// FUNCTION: LEGORACERS2 0x4f4e10
int ciCollisionSystem::FreeMemoryInternal(cCollisionShell*& p_buffer)
{
	if (p_buffer) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(p_buffer);
	}

	p_buffer = 0;
	return 0;
}

// FUNCTION: LEGORACERS2 0x4f4e40
int ciCollisionSystem::FindCollision(cCollisionInfo*& p_out)
{
	pPartitioner->Intersect();
	p_out = pCollisionManager->m_Contacts;
	return pCollisionManager->m_Count;
}

// FUNCTION: LEGORACERS2 0x4f4e70
int ciCollisionSystem::GetClosestMobiles(const Vector& p_centre, float p_radius, void* p_a)
{
	return pPartitioner->GetClosestMobiles(p_centre, p_radius, p_a);
}

// FUNCTION: LEGORACERS2 0x4f4e90
int ciCollisionSystem::RayIntersect(const Vector& p_start, const Vector& p_end, cCollisionInfo& p_result)
{
	return pPartitioner->RayIntersect(p_start, p_end, p_result);
}


// Returns 0; folded into the shared function 0x4047a0.
// FUNCTION: LEGORACERS2 0x4047a0 FOLDED
int ciCollisionSystem::Interfer(cCollisionObject*)
{
	return 0;
}

// Moves p_object back along p_dir in halving steps (starting at 0.1) and returns the distance.
// The position is restored before returning.
// FUNCTION: LEGORACERS2 0x4f4eb0
float ciCollisionSystem::RestObject(cCollisionObject* p_object, const Vector& p_dir, float p_epsilon)
{
	if (!p_object) {
		return 0.0f;
	}

	if (p_epsilon < 0.0001f) {
		p_epsilon = 0.0001f;
	}

	Vector* pos = &p_object->m_Placement.m_Pos;
	float distance = 0.0f;
	float step = 0.1f;
	Vector saved = *pos;

	while (step >= p_epsilon) {
		if (!Interfer(p_object)) {
			do {
				distance += step;
				pos->AddScaled(p_dir, -step);
			} while (!Interfer(p_object));
		}

		distance -= step;
		pos->AddScaled(p_dir, -step);
		step *= 0.5f;
	}

	*pos = saved;
	return distance;
}

// FUNCTION: LEGORACERS2 0x4f4ff0
void ciCollisionSystem::GenerateBoundingBoxInternal(cCollisionShell*& p_shell, cCollisionObject** p_a, int p_b, const Vector* p_c, const Vector* p_d)
{
	scOBox box;
	box.BuildBoundingBox(p_a, p_b, p_c, p_d);

	if (!p_shell) {
		cCollisionShell* shellBuffer =
			(cCollisionShell*) cMemorySystem::GetMemorySys()->GetMemory(0x8c, "Creating a new Bounding box shell.");
		cCollisionShell* builder = new cCollisionShell(box);
		p_shell = builder;
		int size = 0;
		builder->Write((char*) shellBuffer, size, 0x8c);
		shellBuffer->Read((char*) shellBuffer);
		delete p_shell;
		p_shell = shellBuffer;
	}
	else {
		(p_shell)->ResetBoundingBox(box);
	}
}

// SYNTHETIC: LEGORACERS2 0x4b96d0
// cCollisionSystem::`scalar deleting destructor'
