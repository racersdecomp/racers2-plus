// One compilation unit (0x507790 - 0x508490): the collision broad phase. It opens with the
// compiler-generated dynamic initialiser of maths.h's TWOPI (0x507790 jmp -> 0x5077a0, this
// unit's copy at 0x6fd5b8, pi at 0x537530), so the unit includes maths.h first.
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Collision/scPartitionerMobile.h"
#include "Game Code/Scripting/Script Actor.h"

#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/scPartitioner.h"
#include "Engine/Core/Memory.h"

#define ENTRY(p_node) ((scPartitionerInfo*) (p_node)->m_Data)
inline void XorSwap(intptr_t& p_a, intptr_t& p_b) // PORT: was int
{
	p_a ^= p_b;
	p_b ^= p_a;
	p_a ^= p_b;
}

// FUNCTION: LEGORACERS2 0x5077b0
scTest::scTest()
{
	m_Hi = 0;
	m_Lo = 0;
}

// FUNCTION: LEGORACERS2 0x5077c0
scTest::scTest(int p_key)
{
	Reset(p_key);
}

// FUNCTION: LEGORACERS2 0x5077e0
scTest::scTest(int p_first, int p_second)
{
	if (p_second < p_first) {
		p_first ^= p_second;
		p_second ^= p_first;
		p_first ^= p_second;
	}

	m_Hi = p_second;
	m_Lo = p_first;
}

// FUNCTION: LEGORACERS2 0x47c260 FOLDED
void scTest::Reset(int p_key)
{
	m_Key = p_key;
}

// FUNCTION: LEGORACERS2 0x507800
int scTest::operator<(const scTest& p_other)
{
	return GetTest() < p_other.GetTest();
}

// FUNCTION: LEGORACERS2 0x507830
int scTest::operator>=(const scTest& p_other)
{
	return GetTest() >= p_other.GetTest();
}

// FUNCTION: LEGORACERS2 0x507860
int scTest::operator==(const scTest& p_other)
{
	return GetTest() == p_other.GetTest();
}

// FUNCTION: LEGORACERS2 0x507890
int scTest::GetObj0()
{
	return m_Lo;
}

// FUNCTION: LEGORACERS2 0x5078a0
int scTest::GetObj1()
{
	return m_Hi;
}

// FUNCTION: LEGORACERS2 0x5078b0 FOLDED
int scTest::GetTest() const
{
	return m_Key;
}


// FUNCTION: LEGORACERS2 0x5078c0
scTestList::scTestList(int p_capacity, scInfoList* p_owner)
{
	m_Capacity = p_capacity;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pEntries = (sScEntry*) mm->GetMemory(m_Capacity * sizeof(sScEntry), "New scList32.");
	m_Head.m_Next = 0xffff;
	m_pEnd = &m_pEntries[0xffff];
	m_Unique = 0;
	m_Count = 0;
	m_pOwner = p_owner;
}

// FUNCTION: LEGORACERS2 0x507910
int scTestList::AddNewTest(int p_a, int p_b)
{
	if (!CanCollide(p_a, p_b)) {
		return 1;
	}

	scTest pair(p_a, p_b);
	return FUN_inline_Insert(pair.GetTest());
}

// FUNCTION: LEGORACERS2 0x507a00
int scTestList::CanCollide(int p_indexA, int p_indexB)
{
	scPartitionerInfo* entryB = GetInfo(p_indexB);
	return GetInfo(p_indexA)->CanCollide(entryB);
}

// FUNCTION: LEGORACERS2 0x507a80
void scTestList::Intersect(const scTestList& p_other) const
{
	if (!m_Count || !p_other.m_Count) {
		return;
	}

	sScEntry* entry = &m_pEntries[m_Head.m_Next];
	sScEntry* other = &p_other.m_pEntries[p_other.m_Head.m_Next];
	scTest pair;
	scTest otherPair(other->m_Value);

	while (entry != m_pEnd) {
		pair.Reset(entry->m_Value);

		if (pair >= otherPair) {
			if (pair == otherPair) {
				cCollisionObject* bodyA = GetBody(pair.GetObj0());
				cCollisionObject* bodyB = GetBody(pair.GetObj1());
				pCollisionManager->Intersect(bodyA, bodyB);
			}
			else {
				while (otherPair < pair) {
					other = &p_other.m_pEntries[other->m_Next];
					if (other == p_other.m_pEnd) {
						return;
					}

					otherPair.Reset(other->m_Value);
				}

				if (pair == otherPair) {
					cCollisionObject* bodyA = GetBody(pair.GetObj0());
					cCollisionObject* bodyB = GetBody(pair.GetObj1());
					pCollisionManager->Intersect(bodyA, bodyB);
				}
			}
		}

		entry = &m_pEntries[entry->m_Next];
	}
}

// FUNCTION: LEGORACERS2 0x507bc0
cCollisionObject* scTestList::GetBody(int p_index) const
{
	return m_pOwner->GetCollisionObject(p_index);
}

// FUNCTION: LEGORACERS2 0x507bd0
scPartitionerInfo* scTestList::GetInfo(int p_index)
{
	return m_pOwner->GetInfo(p_index);
}

// FUNCTION: LEGORACERS2 0x507be0
scXSpanList::scXSpanList(scInfoList* p_owner, scNodeBuffer* p_pool) : cAxisList(p_pool)
{
	m_pOwner = p_owner;
}

// FUNCTION: LEGORACERS2 0x507c10
float scXSpanList::GetXmin(scNodePtr* p_node)
{
	return ENTRY(p_node)->m_minX;
}

// FUNCTION: LEGORACERS2 0x507c20 FOLDED
int scXSpanList::CanCollide(scNodePtr* p_a, scNodePtr* p_b)
{
	return ENTRY(p_a)->CanCollide(ENTRY(p_b));
}

// FUNCTION: LEGORACERS2 0x507c90
float scXSpanList::GetXmax(scNodePtr* p_node)
{
	return ENTRY(p_node)->m_maxX;
}

// FUNCTION: LEGORACERS2 0x507d00 FOLDED
int scXSpanList::GetInfoTag(scNodePtr* p_node)
{
	return ENTRY(p_node)->m_Index;
}

// FUNCTION: LEGORACERS2 0x507ca0 FOLDED
int scXSpanList::Remove(scNodePtr* p_node)
{
	return RemoveNode(p_node);
}

// FUNCTION: LEGORACERS2 0x507ca0 FOLDED
int scZSpanList::Remove(scNodePtr* p_node)
{
	return RemoveNode(p_node);
}

// FUNCTION: LEGORACERS2 0x507cb0
scZSpanList::scZSpanList(scInfoList* p_owner, scNodeBuffer* p_pool) : cAxisList(p_pool)
{
	m_pOwner = p_owner;
}

// FUNCTION: LEGORACERS2 0x507ce0
float scZSpanList::GetZmin(scNodePtr* p_node)
{
	return ENTRY(p_node)->m_minZ;
}

// FUNCTION: LEGORACERS2 0x507c20 FOLDED
int scZSpanList::CanCollide(scNodePtr* p_a, scNodePtr* p_b)
{
	return ENTRY(p_a)->CanCollide(ENTRY(p_b));
}

// FUNCTION: LEGORACERS2 0x507cf0
float scZSpanList::GetZmax(scNodePtr* p_node)
{
	return ENTRY(p_node)->m_maxZ;
}

// FUNCTION: LEGORACERS2 0x507d00 FOLDED
int scZSpanList::GetInfoTag(scNodePtr* p_node)
{
	return ENTRY(p_node)->m_Index;
}

// FUNCTION: LEGORACERS2 0x507d10
scPartitionerMobile::scPartitionerMobile(int p_capacity, scNodeBuffer* p_pool, scInfoList* p_list)
	: m_X(p_list, p_pool), m_Z(p_list, p_pool), m_PairsX(p_capacity, p_list), m_PairsZ(p_capacity, p_list)
{
	m_pList = p_list;
	m_pPool = p_pool;
}

// FUNCTION: LEGORACERS2 0x507d60
void scPartitionerMobile::Intersect()
{
	m_X.Intersect(&m_PairsX);
	m_Z.Intersect(&m_PairsZ);
	m_PairsX.Intersect(m_PairsZ);
}

// FUNCTION: LEGORACERS2 0x507d90
int ContainsValue(cAtomPhysics* p_value, cAtomPhysics** p_begin, cAtomPhysics** p_end)
{
	for (; p_begin != p_end; p_begin++) {
		if (*p_begin == p_value) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x507dc0
int MergeMatchingValues(
	cAtomPhysics** p_out,
	cAtomPhysics** p_begin,
	cAtomPhysics** p_end,
	cAtomPhysics** p_setBegin,
	cAtomPhysics** p_setEnd
)
{
	cAtomPhysics** out = p_out;

	for (; p_begin != p_end; p_begin++) {
		if (ContainsValue(*p_begin, p_setBegin, p_setEnd)) {
			*out++ = *p_begin;
		}
	}

	return (int) (out - p_out);
}

// FUNCTION: LEGORACERS2 0x507e10
int scPartitionerMobile::GetMobilesInArea(scPartitionerInfo* p_box, cAtomPhysics** p_buf)
{
	int max = (int) (intptr_t) *p_buf; // PORT
	int countX = m_X.Intersect(p_box, p_buf, max);
	cAtomPhysics** rest = p_buf + countX;
	int countZ = m_Z.Intersect(p_box, rest, max - countX);
	return MergeMatchingValues(p_buf, p_buf, rest, rest, rest + countZ);
}

// FUNCTION: LEGORACERS2 0x507e60
int scPartitionerMobile::RayIntersect(scPartitionerInfo* p_box, const Vector& p_start, const Vector& p_end, cCollisionInfo& p_hit)
{
	int result;
	int count;
	cAtomPhysics* shapes[0x100];

	shapes[0] = (cAtomPhysics*) 0x100;
	count = GetMobilesInArea(p_box, shapes);
	result = 0;

	if (count > 0) {
		for (int i = 0; i < count; i++) {
			if (shapes[i]->pCollObject->RayIntersect(p_start, p_end, p_hit)) {
				result = 1;
			}
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x507ef0
void scXSpanList::Intersect(scTestList* p_pairs)
{
	p_pairs->Clear();

	for (scNodePtr* node = m_pHead; node; node = node->m_pNext) {
		float max = GetXmax(node);

		for (scNodePtr* other = node->m_pNext; other && GetXmin(other) <= max; other = other->m_pNext) {
			if (CanCollide(node, other)) {
				if (!p_pairs->AddNewTest(GetInfoTag(node), GetInfoTag(other))) {
					return;
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x507f80
void scZSpanList::Intersect(scTestList* p_pairs)
{
	p_pairs->Clear();

	for (scNodePtr* node = m_pHead; node; node = node->m_pNext) {
		float max = GetZmax(node);

		for (scNodePtr* other = node->m_pNext; other && GetZmin(other) <= max; other = other->m_pNext) {
			if (CanCollide(node, other)) {
				if (!p_pairs->AddNewTest(GetInfoTag(node), GetInfoTag(other))) {
					return;
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x508010
void scXSpanList::Update(scNodePtr* p_node)
{
	scNodePtr* next = p_node->m_pNext;
	if (next && ENTRY(p_node)->m_minX > ENTRY(next)->m_minX) {
		do {
			XorSwap(p_node->m_Data, next->m_Data);
			XorSwap((intptr_t&) ENTRY(p_node)->m_pNodeX, (intptr_t&) ENTRY(next)->m_pNodeX);
			p_node = next;
			next = next->m_pNext;
		} while (next && ENTRY(p_node)->m_minX > ENTRY(next)->m_minX);
		return;
	}

	scNodePtr* prev = p_node->m_pPrev;
	if (prev && ENTRY(prev)->m_minX > ENTRY(p_node)->m_minX) {
		do {
			XorSwap(prev->m_Data, p_node->m_Data);
			XorSwap((intptr_t&) ENTRY(prev)->m_pNodeX, (intptr_t&) ENTRY(p_node)->m_pNodeX);
			p_node = prev;
			prev = prev->m_pPrev;
			if (!prev) {
				return;
			}
		} while (ENTRY(prev)->m_minX > ENTRY(p_node)->m_minX);
	}
}

// FUNCTION: LEGORACERS2 0x508100
void scZSpanList::Update(scNodePtr* p_node)
{
	scNodePtr* next = p_node->m_pNext;
	if (next && ENTRY(p_node)->m_minZ > ENTRY(next)->m_minZ) {
		do {
			XorSwap(p_node->m_Data, next->m_Data);
			XorSwap((intptr_t&) ENTRY(p_node)->m_pNodeZ, (intptr_t&) ENTRY(next)->m_pNodeZ);
			p_node = next;
			next = next->m_pNext;
		} while (next && ENTRY(p_node)->m_minZ > ENTRY(next)->m_minZ);
		return;
	}

	scNodePtr* prev = p_node->m_pPrev;
	if (prev && ENTRY(prev)->m_minZ > ENTRY(p_node)->m_minZ) {
		do {
			XorSwap(prev->m_Data, p_node->m_Data);
			XorSwap((intptr_t&) ENTRY(prev)->m_pNodeZ, (intptr_t&) ENTRY(p_node)->m_pNodeZ);
			p_node = prev;
			prev = prev->m_pPrev;
			if (!prev) {
				return;
			}
		} while (ENTRY(prev)->m_minZ > ENTRY(p_node)->m_minZ);
	}
}

// FUNCTION: LEGORACERS2 0x5081f0
int scZSpanList::Intersect(scPartitionerInfo* p_box, cAtomPhysics** p_out, int p_max)
{
	cAtomPhysics** out = p_out;
	cAtomPhysics** end = p_out + p_max;

	for (scNodePtr* node = m_pHead; node; node = node->m_pNext) {
		float min = GetZmin(node);
		float max = GetZmax(node);

		if (p_box->m_maxZ < min) {
			break;
		}

		if (p_box->m_minZ <= max) {
			if (out == end) {
				break;
			}

			*out++ = m_pOwner->GetCollisionObject(GetInfoTag(node))->m_pOwner;
		}
	}

	return (int) (out - p_out);
}

// FUNCTION: LEGORACERS2 0x508290
int scXSpanList::Intersect(scPartitionerInfo* p_box, cAtomPhysics** p_out, int p_max)
{
	cAtomPhysics** out = p_out;
	cAtomPhysics** end = p_out + p_max;

	for (scNodePtr* node = m_pHead; node; node = node->m_pNext) {
		float min = GetXmin(node);
		float max = GetXmax(node);

		if (p_box->m_maxX < min) {
			break;
		}

		if (p_box->m_minX <= max) {
			if (out == end) {
				break;
			}

			*out++ = m_pOwner->GetCollisionObject(GetInfoTag(node))->m_pOwner;
		}
	}

	return (int) (out - p_out);
}

// FUNCTION: LEGORACERS2 0x508330
scNodePtr* scXSpanList::AddInfo(scPartitionerInfo* p_entry)
{
	scNodePtr* node;
	if (!m_pHead) {
		node = m_pHead = p_entry->m_pNodeX = m_pPool->New(p_entry, m_pHead);
	} else {
		m_pHead = m_pPool->New(p_entry, m_pHead);
		p_entry->m_pNodeX = m_pHead;

		node = m_pHead;
		scNodePtr* next = node->m_pNext;
		if (ENTRY(next)->m_minX <= ENTRY(node)->m_minX) {
			do {
				XorSwap(next->m_Data, node->m_Data);
				XorSwap((intptr_t&) ENTRY(next)->m_pNodeX, (intptr_t&) ENTRY(node)->m_pNodeX);
				if (!next->m_pNext) {
					break;
				}

				node = next;
				next = next->m_pNext;
			} while (ENTRY(node)->m_minX > ENTRY(next)->m_minX);
		}
	}

	return node;
}

// FUNCTION: LEGORACERS2 0x5083e0
scNodePtr* scZSpanList::AddInfo(scPartitionerInfo* p_entry)
{
	scNodePtr* node;
	if (!m_pHead) {
		node = m_pHead = p_entry->m_pNodeZ = m_pPool->New(p_entry, m_pHead);
	} else {
		m_pHead = m_pPool->New(p_entry, m_pHead);
		p_entry->m_pNodeZ = m_pHead;

		node = m_pHead;
		scNodePtr* next = node->m_pNext;
		if (ENTRY(next)->m_minZ <= ENTRY(node)->m_minZ) {
			do {
				XorSwap(next->m_Data, node->m_Data);
				XorSwap((intptr_t&) ENTRY(next)->m_pNodeZ, (intptr_t&) ENTRY(node)->m_pNodeZ);
				if (!next->m_pNext) {
					break;
				}

				node = next;
				next = next->m_pNext;
			} while (ENTRY(node)->m_minZ > ENTRY(next)->m_minZ);
		}
	}

	return node;
}
