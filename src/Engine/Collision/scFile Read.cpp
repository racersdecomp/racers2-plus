#include "Engine/Collision/Hull Model.h"

#include "Engine/Core/maths.h"
#include "Engine/Collision/scSphere.h" // PORT

#include <string.h> // PORT

// Compilation unit 0x4fa8d0 - 0x4faae0: unpacking of one node of the collision geometry tree.
// Starts with the compiler-generated initialiser of this unit's TWOPI (0x6f996c) at 0x4fa8d0 /
// 0x4fa8e0.

// FUNCTION: LEGORACERS2 0x4fa8f0
char* cCollisionShell::Read(char* p_base)
{
	((cCollisionShell*) p_base)->m_pUserData = 0;
	if (m_Type != 0x82) {
		return 0;
	}

	char* end = m_Shape.Read(p_base + sizeof(cCollisionShell));
	return m_Childs.Read(end);
}

// FUNCTION: LEGORACERS2 0x4fa930
char* scShape::Read(char* p_base)
{
	if (m_pTree) {
		m_pTree = (scAABBtree*) p_base;
		p_base += sizeof(scAABBtree); // PORT: sizes by sizeof here and in scHierarchy / scFile Write
	}

	if (m_pTerrain) {
		m_pTerrain = (scTerrain*) p_base;
		p_base += sizeof(scTerrain);
	}

	m_pSpheres = (scSphere*) (m_numSpheres ? p_base : 0);
	char* next = p_base + m_numSpheres * sizeof(scSphere);
	m_pBoxes = (scOBox*) (m_numBoxes ? next : 0);
	char* end = next + m_numBoxes * sizeof(scOBox);
	if (m_pTree) {
		end = m_pTree->Read(end);
	}

	if (m_pTerrain) {
		end = m_pTerrain->Read(end);
	}

	return end;
}

// FUNCTION: LEGORACERS2 0x4fa9a0
char* scAABBtree::Read(char* p_base)
{
	m_pNodes = (unsigned short*) (m_numNodeWords ? p_base : 0);
	char* end = m_Mesh.Read(p_base + m_numNodeWords * 2);
	GetSubdivisionInfo();
	return end;
}

// FUNCTION: LEGORACERS2 0x4fa9e0
void scTriangle::ResetIndices(scVertex* p_new, scVertex* p_old)
{
	m_Verts[0] = p_new + (m_Verts[0] - p_old);
	m_Verts[1] = p_new + (m_Verts[1] - p_old);
	m_Verts[2] = p_new + (m_Verts[2] - p_old);
}

// FUNCTION: LEGORACERS2 0x4faa50
void scMesh::ResetTriangleIndices(scVertex* p_old)
{
	for (int i = 0; i < m_numTris; i++) {
		m_pTris[i].ResetIndices(m_pVerts, p_old);
	}
}

// FUNCTION: LEGORACERS2 0x4faa90
char* scMesh::Read(char* p_base)
{
	m_pTris = (scTriangle*) (m_numTris ? p_base : 0);
	char* next = p_base + m_numTris * sizeof(scTriangle);
	scVertex* old = m_pVerts;
	m_pVerts = (scVertex*) (m_numVerts ? next : 0);
	int size = m_numVerts * sizeof(scVertex);
	ResetTriangleIndices(old);
	return size + next;
}

// PORT: the block of a model file has 32-bit pointer slots on every system. ConvertHullBlock builds this build's
// layout from it, which Read above then patches; in a 32-bit build the two layouts are the same. A slot's value only
// matters as "this part is there", and for a triangle's corners as an offset from its mesh's vertex slot.
namespace
{

struct sMeshFile {
	unsigned int m_pTris, m_pVerts;
	int m_numVerts, m_numTris;
};

struct sShellFile {
	int m_Type;
	unsigned int m_pTree, m_pTerrain, m_pSpheres, m_pBoxes;
	int m_numSpheres, m_numBoxes;
	char m_Bounds[0x1c];
	unsigned int m_pPhysics, m_pShellIndices;
	int m_numChildren;
	unsigned int m_ppShells;
	int m_numShells;
	int m_pUserData;
};

struct sTreeFile {
	unsigned int m_pNodes;
	int m_numNodeWords;
	sMeshFile m_Mesh;
	char m_Rest[0xe8]; // m_Box to the end: no pointers
};

struct sTerrainFile {
	unsigned int m_pTerrain;
	sMeshFile m_Mesh;
};

struct sTriangleFile {
	unsigned int m_Verts[3];
	char m_Plane[0x10];
};

typedef char sShellFileSize[sizeof(sShellFile) == 0x50 ? 1 : -1];
typedef char sTreeFileSize[sizeof(sTreeFile) == 0x100 ? 1 : -1];
typedef char sTerrainFileSize[sizeof(sTerrainFile) == 0x14 ? 1 : -1];
typedef char sTriangleFileSize[sizeof(sTriangleFile) == 0x1c ? 1 : -1];
typedef char sHullBoundsSize[sizeof(scBoundingVolume) == 0x1c ? 1 : -1];
typedef char sHullPartSizes[sizeof(scSphere) == 0x14 && sizeof(scOBox) == 0x3c && sizeof(scVertex) == 0x18 && sizeof(scPhysics) == 0x30 ? 1 : -1];

// Walks the file's block and, if m_pOut is set, writes the native one; without it only the sizes are counted. The counts
// are the file's: the walk stops (m_Bad) where they lead out of the block.
struct sHullConverter {
	const char* m_pIn;
	size_t m_Length;
	char* m_pOut;
	size_t m_In;
	size_t m_Out;
	int m_Depth;
	bool m_Bad;

	bool Room(int p_count, size_t p_size)
	{
		if (p_count < 0 || (unsigned long long) p_count * p_size > m_Length - m_In) {
			m_Bad = true;
		}
		return !m_Bad;
	}

	void Raw(int p_count, size_t p_each)
	{
		if (!Room(p_count, p_each)) {
			return;
		}
		size_t p_size = p_count * p_each;
		if (m_pOut) {
			memcpy(m_pOut + m_Out, m_pIn + m_In, p_size);
		}
		m_In += p_size;
		m_Out += p_size;
	}

	static void* Slot(unsigned int p_value) { return (void*) (size_t) p_value; }

	static void Mesh(const sMeshFile& p_from, scMesh* p_to)
	{
		p_to->m_pTris = (scTriangle*) Slot(p_from.m_pTris);
		p_to->m_pVerts = (scVertex*) Slot(p_from.m_pVerts);
		p_to->m_numVerts = p_from.m_numVerts;
		p_to->m_numTris = p_from.m_numTris;
	}

	// The triangles and vertices of a mesh. p_to (the native mesh, if written) gets the vertex array's address, so
	// that Read's rebasing leaves the corners where they are put here.
	void MeshData(const sMeshFile& p_from, scMesh* p_to)
	{
		if (!Room(p_from.m_numTris, sizeof(sTriangleFile))) {
			return;
		}
		size_t verts = m_Out + p_from.m_numTris * sizeof(scTriangle);
		if (p_to) {
			p_to->m_pVerts = (scVertex*) (m_pOut + verts);
		}
		for (int i = 0; i < p_from.m_numTris; i++) {
			sTriangleFile from;
			memcpy(&from, m_pIn + m_In, sizeof(from));
			unsigned int corner[3];
			for (int k = 0; k < 3; k++) {
				corner[k] = (from.m_Verts[k] - p_from.m_pVerts) / 0x18;
				if (corner[k] >= (unsigned int) p_from.m_numVerts) {
					m_Bad = true;
					return;
				}
			}
			if (m_pOut) {
				scTriangle* to = (scTriangle*) (m_pOut + m_Out);
				for (int k = 0; k < 3; k++) {
					to->m_Verts[k] = (scVertex*) (m_pOut + verts) + corner[k];
				}
				memcpy((void*) &to->m_Normal, from.m_Plane, sizeof(from.m_Plane));
			}
			m_In += sizeof(sTriangleFile);
			m_Out += sizeof(scTriangle);
		}
		Raw(p_from.m_numVerts, sizeof(scVertex));
	}

	void Shell()
	{
		sShellFile from;
		if (m_Depth > 32 || !Room(1, sizeof(from))) {
			m_Bad = true;
			return;
		}
		memcpy(&from, m_pIn + m_In, sizeof(from));
		m_In += sizeof(from);
		if (m_pOut) {
			cCollisionShell* to = (cCollisionShell*) (m_pOut + m_Out);
			to->m_Type = from.m_Type;
			to->m_Shape.m_pTree = (scAABBtree*) Slot(from.m_pTree);
			to->m_Shape.m_pTerrain = (scTerrain*) Slot(from.m_pTerrain);
			to->m_Shape.m_pSpheres = (scSphere*) Slot(from.m_pSpheres);
			to->m_Shape.m_pBoxes = (scOBox*) Slot(from.m_pBoxes);
			to->m_Shape.m_numSpheres = from.m_numSpheres;
			to->m_Shape.m_numBoxes = from.m_numBoxes;
			memcpy((void*) &to->m_Bounds, from.m_Bounds, sizeof(from.m_Bounds));
			to->m_Childs.m_pPhysics = (scPhysics*) Slot(from.m_pPhysics);
			to->m_Childs.m_pShellIndices = (int*) Slot(from.m_pShellIndices);
			to->m_Childs.m_numChildren = from.m_numChildren;
			to->m_Childs.m_ppShells = (cCollisionShell**) Slot(from.m_ppShells);
			to->m_Childs.m_numShells = from.m_numShells;
			to->m_pUserData = from.m_pUserData;
		}
		m_Out += sizeof(cCollisionShell);
		if (from.m_Type != 0x82) {
			return;
		}

		sTreeFile tree;
		scAABBtree* treeTo = 0;
		if (from.m_pTree) {
			if (!Room(1, sizeof(tree))) {
				return;
			}
			memcpy(&tree, m_pIn + m_In, sizeof(tree));
			m_In += sizeof(tree);
			if (m_pOut) {
				treeTo = (scAABBtree*) (m_pOut + m_Out);
				treeTo->m_pNodes = (unsigned short*) Slot(tree.m_pNodes);
				treeTo->m_numNodeWords = tree.m_numNodeWords;
				Mesh(tree.m_Mesh, &treeTo->m_Mesh);
				memcpy((void*) &treeTo->m_Box, tree.m_Rest, sizeof(tree.m_Rest));
			}
			m_Out += sizeof(scAABBtree);
		}

		sTerrainFile terrain;
		scTerrain* terrainTo = 0;
		if (from.m_pTerrain) {
			if (!Room(1, sizeof(terrain))) {
				return;
			}
			memcpy(&terrain, m_pIn + m_In, sizeof(terrain));
			m_In += sizeof(terrain);
			if (m_pOut) {
				terrainTo = (scTerrain*) (m_pOut + m_Out);
				terrainTo->m_pTerrain = (cTerrain2*) Slot(terrain.m_pTerrain);
				Mesh(terrain.m_Mesh, &terrainTo->m_Mesh);
			}
			m_Out += sizeof(scTerrain);
		}

		Raw(from.m_numSpheres, sizeof(scSphere));
		Raw(from.m_numBoxes, sizeof(scOBox));
		if (from.m_pTree) {
			Raw(tree.m_numNodeWords, 2);
			MeshData(tree.m_Mesh, treeTo ? &treeTo->m_Mesh : 0);
		}
		if (from.m_pTerrain) {
			MeshData(terrain.m_Mesh, terrainTo ? &terrainTo->m_Mesh : 0);
		}

		if (from.m_numShells) {
			Raw(from.m_numChildren, sizeof(scPhysics));
			Raw(from.m_numChildren, sizeof(int));
			if (!Room(from.m_numShells, sizeof(unsigned int))) {
				return;
			}
			for (int i = 0; i < from.m_numShells; i++) {
				if (m_pOut) {
					unsigned int slot;
					memcpy(&slot, m_pIn + m_In, sizeof(slot));
					void* value = Slot(slot);
					memcpy(m_pOut + m_Out, &value, sizeof(value));
				}
				m_In += sizeof(unsigned int);
				m_Out += sizeof(cCollisionShell*);
			}
			m_Depth++;
			for (int j = 0; j < from.m_numShells && !m_Bad; j++) {
				Shell();
			}
			m_Depth--;
		}
	}
};

} // namespace

unsigned int ConvertHullBlock(const char* p_file, unsigned int p_length, char* p_out)
{
	sHullConverter converter = {p_file, p_length, p_out, 0, 0, 0, false};
	converter.Shell();
	if (converter.m_Bad) {
		return 0;
	}
	if (p_length > converter.m_In) {
		converter.Raw(1, p_length - converter.m_In); // what the walk does not reach stays behind the block
	}
	return (unsigned int) converter.m_Out;
}
