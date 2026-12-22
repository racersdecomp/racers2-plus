// One compilation unit (0x5072f0 - 0x507790): pooled pointer lists. It opens with the
// compiler-generated dynamic initialiser of maths.h's TWOPI (0x5072f0 jmp -> 0x507300, this
// unit's copy at 0x6fc5b4, pi at 0x537524), so the unit includes maths.h first.
#include "Engine/Core/maths.h"
#include "Engine/Collision/scPartitionerList.h"

#include "Engine/Core/Memory.h"

// FUNCTION: LEGORACERS2 0x507310
scNodePtr::scNodePtr()
{
	m_Data = 0;
	m_pNext = 0;
	m_pPrev = 0;
}

// FUNCTION: LEGORACERS2 0x507320
void scNodePtr::Set(intptr_t p_data, scNodePtr* p_next)
{
	m_Data = p_data;
	scNodePtr* prev = !p_next ? 0 : p_next->m_pPrev;
	m_pNext = p_next;
	m_pPrev = prev;

	if (p_next) {
		p_next->m_pPrev = this;
	}

	if (prev) {
		prev->m_pNext = this;
	}
}

// FUNCTION: LEGORACERS2 0x507350
void scNodePtr::SetAfter(intptr_t p_data, scNodePtr* p_prev)
{
	m_Data = p_data;
	scNodePtr* next = !p_prev ? 0 : p_prev->m_pNext;
	m_pNext = next;
	m_pPrev = p_prev;

	if (next) {
		next->m_pPrev = this;
	}

	if (p_prev) {
		p_prev->m_pNext = this;
	}
}

// FUNCTION: LEGORACERS2 0x507380
void scNodePtr::Delete()
{
	if (m_pPrev) {
		m_pPrev->m_pNext = m_pNext;
	}

	if (m_pNext) {
		m_pNext->m_pPrev = m_pPrev;
	}
}

// FUNCTION: LEGORACERS2 0x5073a0
scNodeBuffer::scNodeBuffer(int p_capacity)
{
	m_Capacity = p_capacity;
	m_pNodes = new scNodePtr[p_capacity];
	Reset();
}

// FUNCTION: LEGORACERS2 0x507410
void scNodeBuffer::Reset()
{
	m_pFree = 0;
	m_Used = 0;
}

// FUNCTION: LEGORACERS2 0x507420
scNodePtr* scNodeBuffer::New(void* p_data, scNodePtr* p_next)
{
	scNodePtr* node = m_pFree;

	if (node) {
		m_pFree = node->m_pNext;
	}
	else {
		if (m_Used >= m_Capacity) {
			return 0;
		}

		node = &m_pNodes[m_Used];
	}

	m_Used++;
	node->Set((intptr_t) p_data, p_next);
	return node;
}

// FUNCTION: LEGORACERS2 0x507470
int scNodeBuffer::Delete(void* p_data, scNodePtr*& p_head)
{
	scNodePtr* node = Find((intptr_t) p_data, p_head);
	if (!node) {
		return 0;
	}

	if (node == p_head) {
		p_head = p_head->m_pNext;
	}

	return Delete(node);
}

// FUNCTION: LEGORACERS2 0x5074b0
int scNodeBuffer::Delete(scNodePtr*& p_node)
{
	if (p_node) {
		(p_node)->Delete();
	}

	(p_node)->m_pNext = m_pFree;
	m_pFree = p_node;
	m_Used--;

	if (m_Used == 0) {
		m_pFree = 0;
	}

	p_node = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x5074f0
int scNodeBuffer::GetTag(scNodePtr* p_node)
{
	return (int) (p_node - m_pNodes);
}

// FUNCTION: LEGORACERS2 0x507510
scNodePtr* scNodeBuffer::GetNode(int p_index)
{
	return &m_pNodes[p_index];
}

// FUNCTION: LEGORACERS2 0x507520
intptr_t scNodeBuffer::GetItem(int p_index)
{
	return GetNode(p_index)->m_Data;
}

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN, size fitted: PS2 scNodeBuffer::CheckValidNode is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
int scNodeBuffer::CheckValidNode(scNodePtr* p_node) const
{
	volatile int fill;

	rand(); rand(); rand();
	fill++; fill++; fill++; fill++;

	if (p_node < m_pNodes || p_node >= m_pNodes + m_Capacity) {
		return 0;
	}

	return !CheckDeletedNode(p_node);
}

// STAND-IN, size fitted: PS2 scNodeBuffer::CheckDeletedNode is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int scNodeBuffer::CheckDeletedNode(scNodePtr* p_node) const
{
	volatile int fill;

	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++;

	return 0;
}

// FUNCTION: LEGORACERS2 0x507530
scNodePtr* scNodeBuffer::Find(intptr_t p_data, scNodePtr* p_node)
{
	for (; p_node; p_node = p_node->m_pNext) {
		if (p_node->m_Data == p_data) {
			return p_node;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x507550
scNodePtr* scNodeBuffer::NewAfter(intptr_t p_data, scNodePtr* p_prev)
{
	scNodePtr* node = m_pFree;

	if (node) {
		m_pFree = node->m_pNext;
	}
	else {
		if (m_Used >= m_Capacity) {
			return 0;
		}

		node = &m_pNodes[m_Used];
	}

	m_Used++;
	node->SetAfter(p_data, p_prev);
	return node;
}

// FUNCTION: LEGORACERS2 0x5075a0
scListPtr::scListPtr(scNodeBuffer* p_pool, tListCompare p_compare) : m_pPool(p_pool), m_Compare(p_compare)
{
	Reset();
}

// FUNCTION: LEGORACERS2 0x5075d0 FOLDED
void scListPtr::Reset()
{
	m_pHead = 0;
}

// FUNCTION: LEGORACERS2 0x5075e0
scNodePtr* scListPtr::Add(void* p_data)
{
	if (!m_Compare || !m_pHead) {
		m_pHead = m_pPool->New(p_data, m_pHead);
		return m_pHead;
	}

	if (m_Compare(m_pHead->m_Data, (intptr_t) p_data)) {
		m_pHead = m_pPool->New(p_data, m_pHead);
		return m_pHead;
	}

	scNodePtr* prev = m_pHead;
	for (scNodePtr* node = prev->m_pNext; node; node = node->m_pNext) {
		if (m_Compare(node->m_Data, (intptr_t) p_data)) {
			break;
		}

		prev = node;
	}

	return m_pPool->NewAfter((intptr_t) p_data, prev);
}

// FUNCTION: LEGORACERS2 0x507670
void scListPtr::Update(scNodePtr* p_node)
{
	if (!m_Compare) {
		return;
	}

	scNodePtr* next = p_node->m_pNext;
	if (next && m_Compare(next->m_Data, p_node->m_Data)) {
		do {
			p_node->FUN_inline_SwapWithNext(next);

			scNodePtr* after = p_node->m_pNext;
			if (!after) {
				return;
			}

			after->m_pPrev = p_node;
			next = after;
		} while (m_Compare(next->m_Data, p_node->m_Data));
	}
	else {
		scNodePtr* prev = p_node->m_pPrev;
		if (prev && m_Compare(p_node->m_Data, prev->m_Data)) {
			do {
				p_node->FUN_inline_SwapWithPrev(prev);

				scNodePtr* before = p_node->m_pPrev;
				if (!before) {
					return;
				}

				before->m_pNext = p_node;
				prev = before;
			} while (m_Compare(p_node->m_Data, prev->m_Data));
		}
	}
}

// FUNCTION: LEGORACERS2 0x507720
int scListPtr::Remove(intptr_t p_data)
{
	return m_pPool->Delete((void*) p_data, m_pHead);
}

// FUNCTION: LEGORACERS2 0x507740
int scListPtr::RemoveNode(scNodePtr* p_node)
{
	if (!m_pHead) {
		return 0;
	}

	if (p_node == m_pHead) {
		m_pHead = m_pHead->m_pNext;
	}

	return m_pPool->Delete(p_node);
}

// FUNCTION: LEGORACERS2 0x507770
int scListPtr::GetTag(scNodePtr* p_node)
{
	return m_pPool->GetTag(p_node);
}

// FUNCTION: LEGORACERS2 0x507780
intptr_t scListPtr::GetItem(int p_index)
{
	return m_pPool->GetItem(p_index);
}

// UNVERIFIED owner: an unreferenced 0x1000-byte file-scope object. In the original it sits at 0x6fc5b8 right after
// TWOPI (0x6fc5b4) of this unit and before the next unit's TWOPI (0x6fd5b8); nothing in .text or .data refers to
// it and nothing writes it at runtime. It could equally be the next unit's (hashed
// before its TWOPI); only the size and position are reproduced.
// UNSURE-NAME
char g_nodePoolData[0x1000];

// STAND-IN, size fitted: PS2 scListPtr::BuildPointerList is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (208 bytes, 9 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int* scListPtr::BuildPointerList(int& p_count) const
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++; fill++;

	return 0;
}

// STAND-IN, size fitted: PS2 scListPtr::GetNode is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
scNodePtr* scListPtr::GetNode(int p_index) const
{
	volatile int fill;

	rand();
	fill++;

	return 0;
}
