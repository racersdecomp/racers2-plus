#include "Engine/Collision/Hull Model.h"

#include "Engine/Core/Asm Memory.h"
#include "Engine/Core/maths.h"
#include "Engine/Collision/scSphere.h" // PORT

// Compilation unit 0x4faae0 - 0x4fae00: writing a node of the collision geometry tree out as a
// packed block (the inverse of scFile Read.cpp). Starts with the compiler-generated initialiser of
// this unit's TWOPI (0x6f9970) at 0x4faae0 / 0x4faaf0.

// FUNCTION: LEGORACERS2 0x4fab00
char* cCollisionShell::Write(char* p_dst, int& p_size, int p_arg)
{
	void* dst;
	int count;

	p_size = 0;
	dst = p_dst;
	count = sizeof(cCollisionShell); // PORT: sizes by sizeof (scFile Read.cpp)
	COPY_VARS(dst, this, count, copy);
	((cCollisionShell*) p_dst)->m_pUserData = 0;
	p_size += sizeof(cCollisionShell);
	char* next = m_Shape.Write(p_dst + sizeof(cCollisionShell), p_size, p_arg);
	return m_Childs.Write(next, p_size, p_arg);
}

// FUNCTION: LEGORACERS2 0x4fab80
char* scShape::Write(char* p_dst, int& p_size, int p_arg)
{
	char* dst = p_dst;
	int count;
	const void* src;

	if (m_pTree) {
		const void* src0;
		count = sizeof(scAABBtree); src0 = m_pTree;
		COPY_VARS(dst, src0, count, copy0);
		dst += sizeof(scAABBtree);
		p_size += sizeof(scAABBtree);
	}

	if (m_pTerrain) {
		count = sizeof(scTerrain); src = m_pTerrain;
		COPY_VARS(dst, src, count, copy1);
		dst += sizeof(scTerrain);
		p_size += sizeof(scTerrain);
	}

	count = m_numSpheres * sizeof(scSphere);
	src = m_pSpheres;
	COPY_VARS(dst, src, count, copy2);
	dst += count;
	p_size += count;

	count = m_numBoxes * sizeof(scOBox);
	src = m_pBoxes;
	COPY_VARS(dst, src, count, copy3);
	dst += count;
	p_size += count;

	if (m_pTree) {
		dst = m_pTree->Write(dst, p_size, p_arg);
	}

	if (m_pTerrain) {
		dst = m_pTerrain->Write(dst, p_size, p_arg);
	}

	return dst;
}

// FUNCTION: LEGORACERS2 0x4facd0
char* scAABBtree::Write(char* p_dst, int& p_size, int p_arg)
{
	char* dst = p_dst;
	int count = m_numNodeWords * 2;
	COPY_ASM(dst, m_pNodes, count, copy);
	p_size += count;
	return m_Mesh.Write(p_dst + count, p_size, p_arg);
}

// FUNCTION: LEGORACERS2 0x4fad30
char* scTerrain::Read(char* p_base)
{
	return m_Mesh.Read(p_base);
}

// FUNCTION: LEGORACERS2 0x4fad40
char* scMesh::Write(char* p_dst, int& p_size, int p_arg)
{
	char* dst = p_dst;
	int count = m_numTris * sizeof(scTriangle);
	const void* src = m_pTris;
	COPY_VARS(dst, src, count, copy0);
	dst += count;
	p_size += count;

	count = m_numVerts * sizeof(scVertex);
	p_dst = (char*) m_pVerts;
	COPY_VARS(dst, p_dst, count, copy1);
	p_size += count;
	return dst + count;
}

// FUNCTION: LEGORACERS2 0x4fade0
char* scTerrain::Write(char* p_dst, int& p_size, int p_arg)
{
	return m_Mesh.Write(p_dst, p_size, p_arg);
}
