#ifndef COLLISIONGRID_H
#define COLLISIONGRID_H

#include "Engine/Core/maths.h"
#include "Engine/Collision/scShell.h"

struct cCollisionInfo;
struct scPartitionerInfo;
class scPartitionerMobile;

// The static collision grid and the contact buffer.

// Head of the list of entries overlapping one grid cell.
// SIZE 0x04
struct sGridCell {
	sGridCell();                                          // 0x5084b0
	void Add(scPartitionerInfo* p_entry, scNodeBuffer* p_pool);    // 0x5084c0
	void Remove(scPartitionerInfo* p_entry, scNodeBuffer* p_pool); // 0x5084e0

	scNodePtr* m_pHead; // 0x00
};

// Square grid of m_cells x m_cells cells over the x/z plane.
// SIZE 0x24
class scPartitionerStatic {
public:
	scPartitionerStatic(int p_cells, const Vector& p_center, float p_halfSize, int p_unused, scNodeBuffer* p_pool); // 0x508690
	sGridCell* GetVoxel(int p_x, int p_z);                 // 0x508500
	void Intersect(scPartitionerInfo* p_entry);          // contacts with the entries in its cells
	void Add(scPartitionerInfo* p_entry);                   // 0x508740
	void Remove(scPartitionerInfo* p_entry);                // 0x508840
	void Move(scPartitionerInfo* p_entry);                  // 0x508890
	void Intersect(scPartitionerMobile* p_broadPhase);         // Intersect for every entry on the x list
	int RayIntersect(scPartitionerInfo* p_unused, const Vector* p_from, const Vector* p_to, cCollisionInfo& p_c);
	// PS2 members, unreferenced (no PC code):
	~scPartitionerStatic();
	sGridCell* GetVoxel(int p_x, int p_z) const;
	void AddUnique(int p_value, int* p_list, int& p_count);

	Vector m_Origin;        // 0x00 minimum corner (y unused)
	float m_Size;          // 0x0c
	float m_invCellSize;   // 0x10 cells per unit
	int m_Cells;           // 0x14 cells per side
	int m_Shift;           // 0x18 log2 of m_cells (FindPowerOfTwo)
	scNodeBuffer* m_pPool;     // 0x1c
	sGridCell* m_pCellArr;  // 0x20
};

int ProcessRayVoxel(int p_x, int p_z);

// The one collision / ray-query result record (contacts in scCollisionManager, every RayIntersect, the
// physics callbacks). The member names are ours (UNSURE-NAME). The two bodies are an array because they are
// read by index. scColl keeps its records in the constructor-free sCollisionInfoSlot (Hull Hits.h; UNSURE-TYPE),
// viewed as cCollisionInfo.
// SIZE 0x4c
struct cCollisionInfo {
	void SwapObjects(Vector* p_offset, cAtomPhysics* p_a, cAtomPhysics* p_b); // reverse the contact (swap the bodies)
	// PS2 cCollisionInfo members, unreferenced (no PC code):
	// PS2 scDebug Output.cpp cCollisionInfo::Draw(cCollisionInfo*, int): debug drawing, dead-stripped on PS2 too.
	void Draw(cCollisionInfo* p_info, int p_mode);
	void Inverse();
	void Transform(Matrix* p_rot, Vector* p_pos);
	Vector m_PointA;             // 0x00 contact point relative to body m_objects[0] (ray queries: the hit point)
	Vector m_Normal;             // 0x0c contact normal
	Vector m_DepthDir;           // 0x18 direction m_depth is measured along
	float m_Depth;               // 0x24 penetration depth (ray queries: hit fraction along the ray)
	cAtomPhysics* m_Objects[2];  // 0x28 the two bodies (PS2 SwapObjects swaps them as cAtomPhysics*)
	Vector m_RelVel;             // 0x30 relative velocity of the contact points
	Vector m_PointB;             // 0x3c contact point relative to body m_objects[1]
	unsigned short m_Flags;      // 0x48 response: 1 / 0x10 / 2 solve it, 0x20 both bodies are told, 0x40 ignore
	union {
		unsigned short m_FeatureFlags; // 0x4a bit 0 side, bit 1 triangle feature, bits 2+ triangle index. UNSURE-NAME
		struct {                    // the same word as bit fields (the hull tests assign them as such)
			unsigned short Side : 1;    // which side of the pair
			unsigned short m_Tri : 1;   // a triangle feature
			unsigned short m_Index : 14; // the triangle's index in pTrianglesArray
		};
	};
};

// Contact buffer (0x4c70 bytes); the instance is at *pCollisionManager, created by 0x4b95e0.
class scCollisionManager {
public:
	// Keeps the contact just written (the count saturates at 0xff). UNSURE-NAME
	void CountContact()
	{
		if (m_Count < 0xff) {
			m_Count++;
		}
	}
	scCollisionManager()
	{
		m_Count = 0;
		m_pA = 0;
		m_pB = 0;
	}

	int Intersect(cCollisionObject* p_a, cCollisionObject* p_b);
	int ShapeBoxRayIntersect(scShape* p_shape, scOBox* p_template);

	cCollisionInfo m_Contacts[256];  // 0x0000
	int m_Count;               // 0x4c00
	cCollisionObject* m_pA;         // 0x4c04
	cCollisionObject* m_pB;         // 0x4c08
	scPhysics m_Rel;        // 0x4c0c m_b relative to m_a, in m_a's frame
	scPhysics m_PrevRel;     // 0x4c3c UNSURE-NAME
	int m_PairContactCount;           // 0x4c6c UNSURE-NAME
};

extern scCollisionManager* pCollisionManager;
int FindPowerOfTwo(int p_n);
void RasteriseWorldSegment(
	float p_x0,
	float p_z0,
	float p_x1,
	float p_z1,
	float p_originX,
	float p_originZ,
	float p_sizeX,
	float p_sizeZ,
	int p_cellsX,
	int p_cellsZ,
	int (*p_callback)(int, int)
);

extern scPhysics* pDebugStaticPhysics;
extern scPhysics* pDebugMobilePhysics;
extern cCollisionObject* pDebugStaticObject;
extern cCollisionObject* pDebugMobileObject;

#endif // COLLISIONGRID_H
