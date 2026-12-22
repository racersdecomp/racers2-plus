#ifndef PTRLIST_H
#define PTRLIST_H

#include <stdint.h> // PORT

// Doubly linked list of pointers whose nodes come from a fixed pool (0x5072f0 - 0x507790).
// Names are guesses: the unit references no strings. Used by the collision code
// (scPartitionerMobile.cpp, scPartitionerStatic.cpp and the unit at 0x4f5120).

// SIZE 0x0c
struct scNodePtr {
	scNodePtr();                                          // 0x507310
	void Set(intptr_t p_data, scNodePtr* p_next);   // 0x507320
	void SetAfter(intptr_t p_data, scNodePtr* p_prev);    // 0x507350
	void Delete();                                        // 0x507380

	// Swap places with the neighbour; the second fix-up writes the wrong node (original bug).
	// UNSURE-NAME: invented helper name.
	void SwapWithNext(scNodePtr* p_next)
	{
		p_next->m_pPrev = m_pPrev;
		m_pNext = p_next->m_pNext;
		p_next->m_pNext = this;
		m_pPrev = p_next;

		if (m_pPrev) {
			m_pPrev->m_pNext = p_next;
		}
	}

	// UNSURE-NAME: invented helper name.
	void SwapWithPrev(scNodePtr* p_prev)
	{
		m_pPrev = p_prev->m_pPrev;
		p_prev->m_pNext = m_pNext;
		p_prev->m_pPrev = this;
		m_pNext = p_prev;

		if (m_pNext) {
			m_pNext->m_pPrev = p_prev;
		}
	}

	intptr_t m_Data;    // 0x00 the payload, usually a pointer // PORT: pointer-sized, as are its users
	scNodePtr* m_pPrev;  // 0x04
	scNodePtr* m_pNext;  // 0x08
};

// Fixed pool of list nodes with a free list.
// SIZE 0x10
class scNodeBuffer {
public:
	scNodeBuffer(int p_capacity);                                      // 0x5073a0
	void Reset();                                                   // 0x507410
	scNodePtr* New(void* p_data, scNodePtr* p_next);      // 0x507420
	int Delete(void* p_data, scNodePtr*& p_head);                   // 0x507470
	int Delete(scNodePtr*& p_node);                                   // 0x5074b0
	int GetTag(scNodePtr* p_node);                                 // 0x5074f0
	scNodePtr* GetNode(int p_index);                                // 0x507510
	intptr_t GetItem(int p_index);                                // 0x507520
	scNodePtr* Find(intptr_t p_data, scNodePtr* p_node);               // 0x507530
	scNodePtr* NewAfter(intptr_t p_data, scNodePtr* p_prev);         // 0x507550
	// PS2 members, dead-stripped there; STAND-IN bodies:
	int CheckDeletedNode(scNodePtr* p_node) const;
	int CheckValidNode(scNodePtr* p_node) const;

	scNodePtr* m_pNodes;  // 0x00
	scNodePtr* m_pFree;   // 0x04
	int m_Used;          // 0x08
	int m_Capacity;      // 0x0c
};

// Returns non-zero when p_b belongs before p_a.
typedef int (*tListCompare)(intptr_t p_a, intptr_t p_b);

// List head; kept sorted when it has a compare function.
// SIZE 0x10
// VTABLE: LEGORACERS2 0x537528
class scListPtr {
public:
	scListPtr(scNodeBuffer* p_pool, tListCompare p_compare); // 0x5075a0
	void Reset();                                         // 0x5075d0
	virtual scNodePtr* Add(void* p_data);             // 0x5075e0
	virtual void Update(scNodePtr* p_node);              // 0x507670
	int Remove(intptr_t p_data);                       // 0x507720
	int RemoveNode(scNodePtr* p_node);                   // 0x507740
	int GetTag(scNodePtr* p_node);                      // 0x507770
	intptr_t GetItem(int p_index);                     // 0x507780
	// PS2 members, dead-stripped there; STAND-IN bodies:
	int* BuildPointerList(int& p_count) const;
	scNodePtr* GetNode(int p_index) const;

	scNodePtr* m_pHead;       // 0x04
	scNodeBuffer* m_pPool;       // 0x08
	tListCompare m_Compare;  // 0x0c
};

#endif // PTRLIST_H
