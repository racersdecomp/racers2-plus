#include "Engine/Core/maths.h"
#include "Engine/Collision/scPartitioner.h"

#include "Engine/Core/Memory.h"

// Compilation unit 0x4f5120 - 0x4f5480. 0x4f5120 (jmp thunk) / 0x4f5130: compiler-generated
// dynamic initialiser of this unit's copy of TWOPI (0x6e4e78), from maths.h. Not annotated.

// FUNCTION: LEGORACERS2 0x4f5140
scInfoList::scInfoList(scNodeBuffer* p_pool) : scListPtr(p_pool, 0)
{
}

// FUNCTION: LEGORACERS2 0x4f5160
int scInfoList::AddInfo(scPartitionerInfo* p_item)
{
	return GetTag(scListPtr::Add(p_item));
}

// FUNCTION: LEGORACERS2 0x4f5180
int scInfoList::Remove(scPartitionerInfo* p_item)
{
	scListPtr::Remove((intptr_t) p_item);
	return -1;
}

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN, size fitted: PS2 scInfoList::BuildObjectList is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (144 bytes, 8 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
cCollisionObject** scInfoList::BuildObjectList(int& p_count)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	fill++;

	p_count = 0;
	scNodePtr* node;
	for (node = m_pHead; node; node = node->m_pNext) {
		p_count++;
	}

	cCollisionObject** list = new cCollisionObject*[p_count];
	for (int i = 0; i < p_count; i++) {
		list[i] = GetCollisionObject(i);
	}

	return list;
}

// FUNCTION: LEGORACERS2 0x4f5190
scPartitionerInfo* scInfoList::GetInfo(int p_index)
{
	return (scPartitionerInfo*) GetItem(p_index);
}

// FUNCTION: LEGORACERS2 0x4f51a0
cCollisionObject* scInfoList::GetCollisionObject(int p_index)
{
	return GetInfo(p_index)->m_pBody;
}

// FUNCTION: LEGORACERS2 0x4f51b0
scPartitioner::scPartitioner(int p_a, const Vector& p_b, float p_c, int p_poolSize, int p_d, int p_unused)
{
	m_pNodeBuffer = new scNodeBuffer(p_poolSize);
	m_pInfoList = new scInfoList(m_pNodeBuffer);
	m_pStatic = new scPartitionerStatic(p_a, p_b, p_c, p_d, m_pNodeBuffer);
	m_pMobile = new scPartitionerMobile(0x200, m_pNodeBuffer, m_pInfoList);
}

// STAND-IN, size fitted: PS2 scPartitioner::BuildObjectList is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
cCollisionObject** scPartitioner::BuildObjectList(int& p_count)
{
	volatile int fill;

	fill++; fill++;

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f5260
int scPartitioner::AddStatic(scPartitionerInfo* p_item)
{
	int handle = m_pInfoList->AddInfo(p_item);
	if (handle != -1) {
		m_pStatic->Add(p_item);
	}

	return handle;
}

// FUNCTION: LEGORACERS2 0x4f5290
int scPartitioner::AddMobile(scPartitionerInfo* p_item)
{
	int handle = m_pInfoList->AddInfo(p_item);
	if (handle != -1) {
		scPartitionerMobile* other = m_pMobile;
		other->m_X.AddInfo(p_item);
		other->m_Z.AddInfo(p_item);
	}

	return handle;
}

// FUNCTION: LEGORACERS2 0x4f52d0
int scPartitioner::RemoveStatic(scPartitionerInfo* p_item)
{
	m_pStatic->Remove(p_item);
	return m_pInfoList->Remove(p_item);
}

// FUNCTION: LEGORACERS2 0x4f52f0
int scPartitioner::RemoveMobile(scPartitionerInfo* p_item)
{
	scPartitionerMobile* other = m_pMobile;

	if (p_item->m_pNodeX) {
		other->m_X.Remove(p_item->m_pNodeX);
	}

	if (p_item->m_pNodeZ) {
		other->m_Z.Remove(p_item->m_pNodeZ);
	}

	return m_pInfoList->Remove(p_item);
}

// FUNCTION: LEGORACERS2 0x4f5330
void scPartitioner::UpdateStatic(scPartitionerInfo* p_item)
{
	m_pStatic->Move(p_item);
}

// FUNCTION: LEGORACERS2 0x4f5340
void scPartitioner::UpdateMobile(scPartitionerInfo* p_item)
{
	scPartitionerMobile* other = m_pMobile;
	other->m_X.Update(p_item->m_pNodeX);
	other->m_Z.Update(p_item->m_pNodeZ);
}

// FUNCTION: LEGORACERS2 0x4f5370
void scPartitioner::Intersect()
{
	pCollisionManager->m_Count = 0;
	m_pStatic->Intersect(m_pMobile);
	m_pMobile->Intersect();
}

// FUNCTION: LEGORACERS2 0x4f53a0
int scPartitioner::GetClosestMobiles(const Vector& p_centre, float p_radius, void* p_a)
{
	scPartitionerInfo volume(p_centre, p_radius);
	int result = m_pMobile->GetMobilesInArea(&volume, (cAtomPhysics**) p_a);
	return result;
}

// FUNCTION: LEGORACERS2 0x4f53e0
int scPartitioner::RayIntersect(const Vector& p_start, const Vector& p_end, cCollisionInfo& p_result)
{
	scPartitionerInfo volume(p_start, p_end);
	Vector dir = p_end;
	dir.x -= p_start.x;
	dir.y -= p_start.y;
	dir.z -= p_start.z;
	p_result.m_Depth = 1.0f;
	int hitMobile = m_pMobile->RayIntersect(&volume, p_start, dir, p_result);
	int hitStatic = m_pStatic->RayIntersect(&volume, &p_start, &dir, p_result);
	return hitMobile | hitStatic;
}
