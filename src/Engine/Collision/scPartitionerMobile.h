#ifndef SCLIST32_H
#define SCLIST32_H

#include "Engine/Core/maths.h"
#include "Engine/Collision/scPartitionerList.h"

// Collision broad phase (0x507790 - 0x508490): sweep-and-prune lists sorted along x and z and the
// overlapping-pair lists (scTestList, PS2 name; its constructor tags the entry block "New scList32."). Other names
// are guesses.

class cCollisionObject; // collision body (scShell.h)
class scInfoList; // scPartitioner.h

class cAtomPhysics; // Atom Physics.h: what a collision body's m_owner (0x34) points at; the mobile queries collect these

// UNSURE-NAME: the special values of scPartitionerInfo::m_type (the body's physics group). Positive values are
// mobile group ids. Frozen / Pathed are set by cObject::UpdateCollObjectPosition, Wheel by the car; no setter of -3 is
// decompiled: a pair with it reports a contact without a shape test (scCollisionManager::Intersect).
enum ePhysicsGroup {
	tPhysicsGroupWheel = -4,
	tPhysicsGroupAlwaysHit = -3,
	tPhysicsGroupPathed = -2,
	tPhysicsGroupFrozen = -1,
	tPhysicsGroupStatic = 0
};

// Entry kept in the collision lists (the data of their nodes): a body's link into the collision
// world (cCollisionObject::m_PartitionerInfo), or a query volume (0x4fb4d0 - 0x4fb7d0).
// SIZE 0x34
struct scPartitionerInfo {
	scPartitionerInfo(cCollisionObject* p_owner);                 // 0x4fb4f0
	scPartitionerInfo(const Vector& p_a, const Vector& p_b);     // 0x4fb550 (box from two corners?)
	scPartitionerInfo(const Vector& p_centre, float p_radius);  // 0x4fb610 (sphere)
	~scPartitionerInfo();                                      // 0x4fb680 (jmp to 0x4fb690)

	void Disable(); // remove
	void CalculateBoundingSquare(); // bounds from the body
	void Enable(); // insert
	void SetGroup(const int* p_flag); // PS2? scPartitionerInfo::Update
	void Update();

	// Which entry types may collide, indexed by m_type + 4 (types outside -4..1 are clamped).
	int CanCollide(scPartitionerInfo* p_other) const
	{
		static const int CollideTable[6][6] = {
			{0, 0, 1, 0, 1, 0},
			{0, 0, 0, 1, 0, 1},
			{1, 0, 0, 1, 0, 1},
			{0, 1, 1, 0, 0, 1},
			{1, 0, 0, 0, 0, 1},
			{0, 1, 1, 1, 1, 1},
		};

		if (m_Type == p_other->m_Type) {
			return 0;
		}

		int a = m_Type;
		int b = p_other->m_Type;
		if (a < -4) {
			a = -4;
		}
		else if (a > 1) {
			a = 1;
		}

		if (b < -4) {
			b = -4;
		}
		else if (b > 1) {
			b = 1;
		}

		return CollideTable[a + 4][b + 4];
	}

	cCollisionObject* m_pBody;   // 0x00
	int m_Type;             // 0x04 -4..1 index the pair table; -1, -2 and -3 are not put in the grid
	int m_Index;            // 0x08 index in the owning list's pool
	int m_CellX0;           // 0x0c grid cells covered, set by scPartitionerStatic
	int m_CellX1;           // 0x10
	int m_CellZ0;           // 0x14
	int m_CellZ1;           // 0x18
	float m_minX;           // 0x1c
	float m_minZ;           // 0x20
	float m_maxX;           // 0x24
	float m_maxZ;           // 0x28
	scNodePtr* m_pNodeX;     // 0x2c node in scXSpanList
	scNodePtr* m_pNodeZ;     // 0x30 node in scZSpanList
	void Map(const Vector&, float, int); // PS2 (no PC body; return type assumed)
};

// Two 16-bit indices packed into one key, the smaller one in the low half.
// SIZE 0x04
struct scTest {
	scTest();                         // 0x5077b0
	scTest(int p_key);                // 0x5077c0
	scTest(int p_a, int p_b);         // 0x5077e0
	int operator<(const scTest& p_other);   // 0x507800
	int operator>=(const scTest& p_other);  // 0x507830
	int operator==(const scTest& p_other);  // 0x507860
	int GetObj0();                       // 0x507890
	int GetObj1();                       // 0x5078a0
	int GetTest() const;                // 0x5078b0
	void Reset(int p_key);            // folded into 0x47c260 (cScriptActor::SetSkeleton), see scPartitionerMobile.cpp

	union {
		struct {
			unsigned short m_Lo; // 0x00
			unsigned short m_Hi; // 0x02
		};
		int m_Key; // 0x00 both halves as one key
	};
};

// SIZE 0x08
struct sScEntry {
	int m_Value; // 0x00
	int m_Next;  // 0x04 index of the next entry; 0xffff ends the list
};

// Sorted list of 32-bit values in a fixed array, linked by index. The head link is the m_next of
// the dummy entry at offset 0, so the list itself can serve as the "previous entry" of the first.
// SIZE 0x20
class scTestList {
public:
	scTestList(int p_capacity, scInfoList* p_owner);   // 0x5078c0
	~scTestList(); // PS2 (scPartitionerMobile.cpp, dropped inline): frees the "New scList32." array; no PC body (unreferenced)
	int AddNewTest(int p_a, int p_b);                            // 0x507910
	int CanCollide(int p_a, int p_b); // may the two entries collide. UNSURE-NAME
	void Intersect(const scTestList& p_other) const;                 // contacts for pairs in both lists
	cCollisionObject* GetBody(int p_index) const;           // 0x507bc0
	scPartitionerInfo* GetInfo(int p_index);               // 0x507bd0
	int InsertItem(int p_key, sScEntry*& p_node); // PS2 only (no PC body); returns 0/1; scNode32 = sScEntry (same 8-byte layout) HDR-4

	// Add p_key in order; returns 0 when full (or a duplicate in a unique list). PS2 InsertItem below is this body
	// with the walk cursor passed by reference. Each arm (empty list / walk)
	// stores the key and returns by itself.
	// UNSURE-NAME: invented helper name.
	int Insert(int p_key)
	{
		int value;
		int count = m_Count;
		sScEntry* prev = &m_Head;

		if (count == 0) {
			if (m_Capacity <= 0) {
				return 0;
			}

			int next = m_Head.m_Next;
			m_Head.m_Next = 0;
			m_pEntries[0].m_Next = next;
			m_pEntries[m_Count].m_Value = p_key;
			m_Count++;
			return 1;
		}
		else {
			sScEntry* entry = &m_pEntries[m_Head.m_Next];
			while (entry != m_pEnd) {
				value = entry->m_Value;
				if (value >= p_key) {
					break;
				}

				entry = &m_pEntries[entry->m_Next];
				prev = &m_pEntries[prev->m_Next];
			}

			if (value == p_key && m_Unique) {
				return 0;
			}

			if (count >= m_Capacity) {
				return 0;
			}

			int next = prev->m_Next;
			prev->m_Next = count;
			m_pEntries[m_Count].m_Next = next;
			m_pEntries[m_Count].m_Value = p_key;
			m_Count++;
			return 1;
		}
	}

	void Clear()
	{
		m_Count = 0;
		m_Head.m_Next = 0xffff;
	}

	sScEntry m_Head;           // 0x00 only m_next is used
	sScEntry* m_pEntries;       // 0x08
	sScEntry* m_pEnd;           // 0x0c &m_entries[0xffff]
	int m_Count;               // 0x10
	int m_Capacity;            // 0x14
	int m_Unique;              // 0x18 reject duplicates
	scInfoList* m_pOwner;   // 0x1c
};

// Shared part of the two sweep lists (no vtable of its own).
class __declspec(novtable) cAxisList : public scListPtr {
public:
	cAxisList(scNodeBuffer* p_pool) : scListPtr(p_pool, 0) {}

	scInfoList* m_pOwner; // 0x10
};

// Entries sorted by m_minX.
// SIZE 0x14
// VTABLE: LEGORACERS2 0x5375cc
class scXSpanList : public cAxisList {
public:
	scXSpanList(scInfoList* p_owner, scNodeBuffer* p_pool); // 0x507be0
	float GetXmin(scNodePtr* p_node); // PS2 names of this and the next three (dead there: inlined); X and Z
	int CanCollide(scNodePtr* p_a, scNodePtr* p_b); // copies of CanCollide and GetInfoTag are folded together
	float GetXmax(scNodePtr* p_node);
	int GetInfoTag(scNodePtr* p_node);
	void Intersect(scTestList* p_pairs); // PS2 name: collect overlapping pairs
	void Update(scNodePtr* p_node);                      // 0x508010
	int Intersect(scPartitionerInfo* p_box, cAtomPhysics** p_out, int p_max); // 0x508290
	scNodePtr* AddInfo(scPartitionerInfo* p_entry);            // 0x508330
	int Remove(scNodePtr* p_node); // 0x507ca0 (folded); PS2 tail-calls scListPtr::Remove(scNodePtr*), our RemoveNode
};

// Entries sorted by m_minZ.
// SIZE 0x14
// VTABLE: LEGORACERS2 0x5375d4
class scZSpanList : public cAxisList {
public:
	scZSpanList(scInfoList* p_owner, scNodeBuffer* p_pool); // 0x507cb0
	float GetZmin(scNodePtr* p_node); // PS2 names of this and the next three (dead there: inlined); X and Z
	int CanCollide(scNodePtr* p_a, scNodePtr* p_b); // copies of CanCollide and GetInfoTag are folded together
	float GetZmax(scNodePtr* p_node);
	int GetInfoTag(scNodePtr* p_node);
	void Intersect(scTestList* p_pairs); // PS2 name: collect overlapping pairs
	void Update(scNodePtr* p_node);                      // 0x508100
	int Intersect(scPartitionerInfo* p_box, cAtomPhysics** p_out, int p_max); // 0x5081f0
	scNodePtr* AddInfo(scPartitionerInfo* p_entry);            // 0x5083e0
	int Remove(scNodePtr* p_node); // 0x507ca0 (folded); PS2 tail-calls scListPtr::Remove(scNodePtr*), our RemoveNode
};

// SIZE 0x70
struct cCollisionInfo;
class scPartitionerMobile {
public:
	scPartitionerMobile(int p_capacity, scNodeBuffer* p_pool, scInfoList* p_list); // 0x507d10
	void Intersect();                                                       // 0x507d60
	int GetMobilesInArea(scPartitionerInfo* p_box, cAtomPhysics** p_buf); // 0x507e10
	int RayIntersect(scPartitionerInfo* p_box, const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c); // segment query
	~scPartitionerMobile(); // PS2, unreferenced (no PC code)

	scXSpanList m_X;              // 0x00
	scZSpanList m_Z;              // 0x14
	scTestList m_PairsX;       // 0x28
	scTestList m_PairsZ;       // 0x48
	scNodeBuffer* m_pPool;       // 0x68
	scInfoList* m_pList;  // 0x6c
};

int ContainsValue(cAtomPhysics* p_value, cAtomPhysics** p_begin, cAtomPhysics** p_end); // UNSURE-NAME
int MergeMatchingValues(
	cAtomPhysics** p_out,
	cAtomPhysics** p_begin,
	cAtomPhysics** p_end,
	cAtomPhysics** p_setBegin,
	cAtomPhysics** p_setEnd
);

#endif // SCLIST32_H
