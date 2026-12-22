#include "Engine/Collision/Hull Model.h"

#include "Engine/Core/Asm Memory.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"

// Compilation unit 0x4fa5c0 - 0x4fa8d0: the node list of the collision geometry tree. Starts with
// the compiler-generated initialiser of this unit's TWOPI (0x6f9968) at 0x4fa5c0 / 0x4fa5d0.

// FUNCTION: LEGORACERS2 0x4fa5e0
scChilds::scChilds()
{
	m_pPhysics = 0;
	m_pShellIndices = 0;
	m_numChildren = 0;
	m_ppShells = 0;
	m_numShells = 0;
}

// FUNCTION: LEGORACERS2 0x4fa600
scChilds::~scChilds()
{
	if (m_ppShells) {
		for (int i = 0; i < m_numShells; i++) {
			cCollisionSystem::FreeMemory(m_ppShells[i]);
		}
		delete m_ppShells;
	}

	if (m_pPhysics) {
		delete m_pPhysics;
	}

	if (m_pShellIndices) {
		delete m_pShellIndices;
	}

	m_numChildren = 0;
	m_numShells = 0;
}

// FUNCTION: LEGORACERS2 0x4fa670
char* scChilds::Write(char* p_dst, int& p_size, int p_arg)
{
	char* dst = p_dst;

	if (!m_numShells) {
		return dst;
	}

	int count;
	const void* src;
	count = m_numChildren * sizeof(scPhysics); // PORT: sizes by sizeof (scFile Read.cpp)
	src = m_pPhysics;
	COPY_VARS(dst, src, count, copy0);
	dst += count;
	p_size += count;

	count = m_numChildren * sizeof(int);
	src = m_pShellIndices;
	COPY_VARS(dst, src, count, copy1);
	dst += count;
	p_size += count;

	count = m_numShells * sizeof(cCollisionShell*);
	src = m_ppShells;
	COPY_VARS(dst, src, count, copy2);
	dst += count;
	p_size += count;

	for (int i = 0; i < m_numShells; i++) {
		dst = m_ppShells[i]->Write(dst, count, p_arg);
		p_size += count;
	}

	return dst;
}

// FUNCTION: LEGORACERS2 0x4fa790
char* scChilds::Read(char* p_base)
{
	if (!m_numShells) {
		return p_base;
	}

	char* base = p_base;
	m_pPhysics = (scPhysics*) base;
	base += m_numChildren * sizeof(scPhysics);
	m_pShellIndices = (int*) base;
	base += m_numChildren * sizeof(int);
	m_ppShells = (cCollisionShell**) base;
	base += m_numShells * sizeof(cCollisionShell*);
	for (int i = 0; i < m_numShells; i++) {
		m_ppShells[i] = (cCollisionShell*) base;
		base = m_ppShells[i]->Read(base);
	}

	return base;
}

// FUNCTION: LEGORACERS2 0x4fa7f0
cCollisionObject** scChilds::AddCollisionObjects(cCollisionObject* p_owner, int& p_count)
{
	if (!m_numChildren) {
		p_count = 0;
		return 0;
	}

	int count = m_numChildren;
	p_count = count;
	cCollisionObject** objects = (cCollisionObject**) operator new(count * sizeof(cCollisionObject*));
	for (int i = 0; i < m_numChildren; i++) {
		cAtomPhysics* owner = p_owner->m_pOwner;
		cCollisionObject* object = cCollisionSystem::Add(m_ppShells[m_pShellIndices[i]], owner);
		objects[i] = object;
		object->m_pParent = p_owner;
		object->m_Index = i;
		int local = p_owner->m_PartitionerInfo.m_Type;
		objects[i]->Update(p_owner->m_Placement, m_pPhysics[i], local);
	}

	return objects;
}

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN, size fitted: PS2 scChilds::ByteAlloc is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int scChilds::ByteAlloc()
{
	rand();

	return 0;
}

// STAND-IN, size fitted: PS2 scChilds::HasATerrain is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int scChilds::HasATerrain()
{
	volatile int fill;

	fill++; fill++;

	return 0;
}

// STAND-IN, size fitted: PS2 scChilds::IsEmpty is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction.
int scChilds::IsEmpty()
{
	return m_numChildren == 0;
}

// FUNCTION: LEGORACERS2 0x4fa8b0
scPhysics* scChilds::GetPhysics(int p_index) const
{
	return m_pPhysics + p_index;
}
