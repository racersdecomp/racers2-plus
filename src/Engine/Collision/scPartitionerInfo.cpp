#include "Engine/Collision/scPartitioner.h"

#include "Engine/Core/Asm Memory.h"

#include "Engine/Core/maths.h"

// Compilation unit 0x4fb4d0 - 0x4fb7d0: broad-phase grid items. Starts with the compiler-generated
// initialiser of this unit's TWOPI (0x6f997c) at 0x4fb4d0 / 0x4fb4e0. 0x4fb680 is a jmp thunk to
// 0x4fb690 that three other units call (not reproduced).

// FUNCTION: LEGORACERS2 0x4fb4f0
scPartitionerInfo::scPartitionerInfo(cCollisionObject* p_owner)
{
	FILL_MEMORY(this, 0, 0x34, fill);
	m_Index = -1;
	m_pBody = p_owner;
}

// FUNCTION: LEGORACERS2 0x4fb550
scPartitionerInfo::scPartitionerInfo(const Vector& p_a, const Vector& p_b)
{
	FILL_MEMORY(this, 0, 0x34, fill);
	m_minX = p_a.x < p_b.x ? p_a.x : p_b.x;
	m_minZ = p_a.z < p_b.z ? p_a.z : p_b.z;
	m_maxX = p_a.x > p_b.x ? p_a.x : p_b.x;
	m_maxZ = p_a.z > p_b.z ? p_a.z : p_b.z;
}

// FUNCTION: LEGORACERS2 0x4fb610
scPartitionerInfo::scPartitionerInfo(const Vector& p_centre, float p_radius)
{
	FILL_MEMORY(this, 0, 0x34, fill);
	m_minX = p_centre.x - p_radius;
	m_minX = p_centre.z - p_radius;
	m_maxX = p_radius + p_centre.x;
	m_maxZ = p_radius + p_centre.z;
}

// The destructor removes the entry from the collision world: 0x4fb680 is `jmp 0x4fb690`.
// FUNCTION: LEGORACERS2 0x4fb680
scPartitionerInfo::~scPartitionerInfo()
{
	Disable();
}

// FUNCTION: LEGORACERS2 0x4fb690
void scPartitionerInfo::Disable()
{
	if (m_Index != -1) {
		int handle;
		if (m_Type != 0) {
			handle = pPartitioner->RemoveMobile(this);
		} else {
			handle = pPartitioner->RemoveStatic(this);
		}

		m_CellX0 = 0;
		m_CellX1 = 0;
		m_CellZ0 = 0;
		m_CellZ1 = 0;
		m_minX = 0;
		m_minZ = 0;
		m_maxX = 0;
		m_maxZ = 0;
		m_pNodeX = 0;
		m_pNodeZ = 0;
		m_Index = handle;
	}
}


// FUNCTION: LEGORACERS2 0x4fb6e0
void scPartitionerInfo::CalculateBoundingSquare()
{
	cCollisionObject* o = m_pBody;
	m_minX = o->m_Placement.m_Pos.x - o->GetRadius();
	m_minZ = o->m_Placement.m_Pos.z - o->GetRadius();
	m_maxX = o->GetRadius() + o->m_Placement.m_Pos.x;
	m_maxZ = o->GetRadius() + o->m_Placement.m_Pos.z;
}

// FUNCTION: LEGORACERS2 0x4fb710
void scPartitionerInfo::Enable()
{
	if (m_Index == -1) {
		CalculateBoundingSquare();
		if (m_Type) {
			m_Index = pPartitioner->AddMobile(this);
		} else {
			m_Index = pPartitioner->AddStatic(this);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4fb740
void scPartitionerInfo::SetGroup(const int* p_flag)
{
	if (m_Index != -1) {
		if ((*p_flag == 0) ^ (m_Type == 0)) {
			Disable();
			m_Type = *p_flag;
			Enable();
		}
	}
	m_Type = *p_flag;
}

// FUNCTION: LEGORACERS2 0x4fb7a0
void scPartitionerInfo::Update()
{
	if (m_Index != -1) {
		CalculateBoundingSquare();
		if (m_Type) {
			pPartitioner->UpdateMobile(this);
		} else {
			pPartitioner->UpdateStatic(this);
		}
	}
}
