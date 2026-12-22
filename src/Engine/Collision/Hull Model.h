#ifndef HULLMODEL_H
#define HULLMODEL_H

#include "Engine/Collision/scShell.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Core/Vec2.h"
#include "Engine/Core/Vec3.h"

// Collision geometry that is loaded from a packed, relocatable block ("pack" at 0x4fab00 writes
// it out, the unpack at 0x4fa930 / 0x4fa790 patches the pointers in place). The names below are
// all guesses from the code: the data are a tree of nodes (scChilds -> cCollisionShell ->
// scShape + a nested scChilds), each with a convex hull of triangles.

struct scAABBtree;
struct scAABBox; // PS2 type (scAABBtree::SubdivideBox)
struct scColl; // Hull Hits.h
struct scTerrain;
struct sSatAxis;     // Hull Hits.h


// SIZE 0x18
// UNSURE-NAME: m_position, m_normal.
struct scVertex {
	// PS2 scVertex::__defctor zeroes both (either form). Assigned in the body, not an init list: with no user
	// Vector copy the init list is a free bitwise copy, and the original's budget at scTriangle::Intersect(OBox)
	// needs the assigns' cost to call Interpolate out of line (0x50c9b0).
	scVertex(const Vector& p_pos = Vector(0, 0, 0), const Vector& p_normal = Vector(0, 0, 0))
	{
		m_Position = p_pos;
		m_Normal = p_normal;
	}
	int Interpolate(scVertex* p_a, scVertex* p_b, float p_t); // PS2 scVertex::Interpolate(const scVertex&, const scVertex&, float) (pointers kept: PC passes the same addresses); this = a * (1 - t) + b * t

	Vector m_Position; // 0x00
	Vector m_Normal; // 0x0c
};

// A triangle: pointers to three vertices and the plane through them (n . p - d = 0). SIZE 0x1c
struct scTriangle {
	scTriangle() {}
	void ResetIndices(scVertex* p_new, scVertex* p_old);
	int Intersect(const scSphere& p_sphere, float p_dist, scColl& p_coll) const; // PS2 Intersect(const scSphere&, float, scColl&) const
	int Intersect(const scOBox& p_box, scColl& p_coll) const; // PS2 Intersect(const scOBox&, scColl&) const
	int RayIntersect(const Vector& p_origin, const Vector& p_dir, cCollisionInfo& p_out) const;
	scVertex* FindMin(const Vector& p_dir) const; // PS2 FindMin(const Vector&) const: the corner with the smallest dot product
	int FastMinAxisOverlap(const scOBox& p_box, Vector& p_axis, float& p_depth, int& p_index) const; // least penetration axis
	int FastOverlap(const scOBox& p_box, sSatAxis* p_out) const; // PS2 FastOverlap(const scOBox&, sTriBoxOverlapData*) const                  // the 13 axis box vs triangle test
	void Draw(const scPhysics* p_physics) const {} // PS2 scDebug Output.cpp; compiled out (see scOBox::Draw)
	// PS2 members with no PC code (the PS2 link map lists them as unreferenced; this is their declaration):
	void ComputePlane();
	void Reset(scVertex* p_verts, int p_a, int p_b, int p_c);
	void ResetTerrain(scVertex* p_a, scVertex* p_b, scVertex* p_c);
	int FindMinBoxOverlap(const scOBox& p_box, Vector& p_axis, float& p_depth, int& p_index) const;
	int Overlap(const scOBox& p_box, Vector* p_axis, float* p_min, float* p_max, float* p_depth) const;

	scVertex* m_Verts[3]; // 0x00
	Vector m_Normal;          // 0x0c
	float m_D;               // 0x18
};

// Ring list of u16 (triangle index, next offset) pairs used to visit the triangles of one cell.
// SIZE 0x18. The single instance (0x6fdfd8) is built and torn down by scAABBtree.cpp.
// One node of scList16's pool: a triangle id and the offset of the next node. A cursor of the inserts points at
// the node whose link is rewritten next; it starts at the list itself, whose first two words are laid out like a
// node (m_first is the head link).
struct sTriNode {
	unsigned short m_Id;
	unsigned short m_Next;
};

// PS2 name scList16.
// Member names (count, capacity, unique) and the method names: UNSURE-NAME.
struct scList16 {
	scList16();  // inline in scAABBtree.cpp (the dynamic initialiser 0x508da0)
	~scList16(); // inline in scAABBtree.cpp (the atexit function 0x508e10)
	inline void InsertSortedArray(const unsigned short* p_items, int p_count);    // sorted insert of p_count ids (scAABBtree AABBox Intersection.cpp)
	inline int InsertSortedId(int p_id, sTriNode** p_cursor);                 // sorted insert of one id, from the cursor (scAABBtree AABBox Intersection.h)
	inline void AppendToEmpty(const unsigned short* p_src, int p_count, sTriNode** p_cursor); // append p_count ids to an empty list

	unsigned short m_Head;      // 0x00 not initialised UNSURE-NAME
	unsigned short m_First;        // 0x02
	unsigned int* m_pPool;          // 0x04 500 * 4 bytes
	unsigned short* m_pEnd;         // 0x08 0x3fffc bytes past m_pool
	int m_Count; // 0x0c ids in the list
	int m_Capacity; // 0x10
	int m_Unique; // 0x14 skip ids already in the list
};
inline void InsertSortedLeaf(unsigned short* p_items, scList16* p_cell); // as scList16::InsertSortedArray, the count is the first word (scAABBtree AABBox Intersection.h)

// One entry of the node queues the hull cell search walks: a node offset into the packed tree, the
// size of the node (2 per level), and the node's position on up to three axes. SIZE 0x10
struct sNodeEntry {
	unsigned short m_Node;  // 0x00
	unsigned short m_Scale; // 0x02
	sVec3 m_Pos;             // 0x04 ctor-free: the queue globals need no dynamic initialiser (UNSURE-TYPE)
};

// Ring queue of 256 entries (0x1014 bytes). Each search function keeps its own static one (StackSpace).
// UNSURE-NAME: Reset, Pop, Advance, IsEmpty, IsFull, GetCurrent, Push.
struct sNodeQueue {
	inline void Reset(float p_a, float p_b, float p_c); // reset and push the root entry (scAABBtree AABBox Intersection.h; PS2 scStack, always inlined there)
	int IsEmpty() const { return m_Head == m_Tail; }
	int IsFull() const { return (m_Tail - m_Head) + 8 > 0x100; }
	sNodeEntry* GetCurrent() const { return m_pCur; }
	inline void Push(unsigned short p_node, int p_scale, float p_x, float p_y, float p_z);
	inline sNodeEntry* Pop();                  // pop: the next entry becomes the current one (returned)
	inline sNodeEntry* Advance();                  // the entry just written is complete: advance (returns m_next)

	sNodeEntry m_Ring[256]; // 0x0000
	sNodeEntry* m_pCur;      // 0x1000 entry being expanded
	sNodeEntry* m_pNext;     // 0x1004 entry to write next
	int m_Head;             // 0x1008
	int m_Tail;             // 0x100c
	int m_Overflowed;        // 0x1010 UNSURE-NAME
};

// The terrain a terrain hull is built from (Terrain Generic.h).
class cTerrain2;

extern scTriangle* pTrianglesArray;

// SIZE 0x10
struct scMesh {
	// PS2 inline (scShape::Allocate's new hull and terrain call Reset for it).
	scMesh() { Reset(); }
	// PS2 has no out-of-line ~scMesh: ~scTerrain and ~scAABBtree each call Delete() twice (their own + this one).
	~scMesh() { Delete(); }
	void Reset();
	void Delete(); // 0x4fb050 (PS2 name)
	void Allocate(int p_numVerts, int p_numTris);
	int Intersect(scSphere& p_sphere, const scList16& p_cell, scColl& p_coll);
	int Intersect(scOBox& p_box, const scList16& p_cell, scColl& p_coll);
	int Intersect(scSphere& p_sphere, scColl& p_coll);
	int Intersect(scOBox& p_box, scColl& p_coll); // PS2 Intersect(scOBox&, scColl&)
	int RayIntersect(const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c, const scList16& p_cell);
	int RayIntersect(const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c);
	void ResetTriangleIndices(scVertex* p_old);
	char* Read(char* p_base);
	char* Write(char* p_dst, int& p_size, int p_arg);
	Vector GetPmin() const; // PS2, dead-stripped; STAND-IN body
	Vector GetPmax() const; // PS2, dead-stripped; STAND-IN body

	scTriangle* m_pTris; // 0x00
	scVertex* m_pVerts;  // 0x04
	int m_numVerts;        // 0x08
	int m_numTris;         // 0x0c
};

// SIZE 0x14
// Read and Write: PS2 names. UNSURE-NAME: m_terrain.
struct scTerrain {
	// Inline (expanded in scShape::Allocate): the member mesh, then cleared again with the owner.
	scTerrain()
	{
		m_Mesh.Reset();
		m_pTerrain = 0;
	}
	~scTerrain(); // 0x4fae20
	int Intersect(const scSphere& p_sphere);
	int Intersect(scSphere& p_sphere, scColl& p_coll);
	int Intersect(scOBox& p_box, scColl& p_coll);
	void Build(cTerrain2* p_owner);
	Vector GetPmin() const; // 0x4faf20
	Vector GetPmax() const; // 0x4faf40
	int RayIntersect(const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c);
	char* Read(char* p_base);
	char* Write(char* p_dst, int& p_size, int p_arg);

	cTerrain2* m_pTerrain; // 0x00
	scMesh m_Mesh;          // 0x04
};

// PS2 type (scAABBtree::SubdivideBox(const scAABBox&, scAABBox*)): a box as centre and half extents. SIZE 0x18
// UNSURE-TYPE: PS2 gives the name; that the tree's 0x18 pair is one is read from the constructor code.
struct scAABBox {
	scAABBox() { m_Center = m_HalfExtents = Vector(0.0f, 0.0f, 0.0f); }

	Vector m_Center;      // 0x00
	Vector m_HalfExtents; // 0x0c
	static const float threshold; // PS2 scAABBox::threshold (dead-stripped there; never defined here). UNSURE-TYPE
};

// A corner of a flat box in its plane; starts at 0, 0 (sPoint itself has the empty constructor). SIZE 0x08
// UNSURE-NAME
struct scFlatCorner : sPoint {
	scFlatCorner() { Set(0, 0); }
	scFlatCorner(float p_x, float p_y) : sPoint(p_x, p_y) {}
};

// SIZE 0x100
// UNSURE-NAME: the data members and Intersect2D / Intersect3D / GetOctantMask.
struct scAABBtree {
	// Inline (expanded in scShape::Allocate). The box and the flat corners zero themselves: PS2 runs the box, the
	// empty Vector[8] loop and the corner loop (member construction) before Reset.
	scAABBtree() { Reset(); }
	static scList16 TriList; // PS2 scAABBtree::TriList (.bss, 24 bytes): the triangle ids a query collects
	char* Read(char* p_base);
	void GetSubdivisionInfo();
	~scAABBtree(); // 0x508ec0: Delete, then the member ~scMesh
	void Delete(); // 0x508e50 (PS2 name; PS2 inlines it into ~scAABBtree): release the list and the mesh, Reset
	// PS2 multidef inline (scShape.cpp copy; called by scShape::Allocate's new hull and ~scAABBtree).
	void Reset()
	{
		m_pNodes = 0;
		m_numNodeWords = 0;
		m_Mesh.Reset();
		m_Subdivision[0] = 0;
		m_Subdivision[1] = 0;
		m_Subdivision[2] = 0;
		m_Subdivision[3] = 0;
		m_Subdivision[4] = 0;
		m_Subdivision[5] = 0;
		m_Subdivision[6] = 0;
		m_Subdivision[7] = 0;
	}
	char* Write(char* p_dst, int& p_size, int p_arg);
	int Intersect(scOBox& p_box, scColl& p_coll);        // box vs the hull cells (0x5095e0 unit)
	int Intersect(scSphere& p_sphere, scColl& p_coll);        // sphere vs the hull cells
	int Intersect(const Vector& p_min, const Vector& p_max) const; // bounds overlap test
	inline int OverlapsBounds(const Vector& p_min, const Vector& p_max) const;
	inline int Intersect1D(float p_min, float p_max, float p_c) const;
	inline int Intersect2D(float p_min1, float p_min2, float p_max1, float p_max2, float p_c1, float p_c2) const; // two long axes
	inline int Intersect3D(float p_minx, float p_miny, float p_minz, float p_maxx, float p_maxy, float p_maxz) const; // three long axes
	inline unsigned int GetQuadrantMask(const sVec3& p_pos, float p_x0, float p_x1, float p_y0, float p_y1) const;
	inline unsigned int GetOctantMask(const sVec3& p_pos, float p_x0, float p_x1, float p_y0, float p_y1, float p_z0, float p_z1) const;
	inline void Subdivide1D(float p_lo, float p_hi, sNodeEntry* p_entry, sNodeQueue* p_queue) const; // one long axis: expand an entry
	inline void Subdivide2D(float p_min1, float p_min2, float p_max1, float p_max2, const sNodeEntry* p_entry, sNodeQueue* p_queue) const; // two long axes (scAABBtree AABBox Intersection.h)
	inline void Subdivide3D(float p_min1, float p_min2, float p_min3, float p_max1, float p_max2, float p_max3, const sNodeEntry* p_entry, sNodeQueue* p_queue) const; // PS2 (no PC body; return type assumed) UNSURE-SIG HDR-4 (PS2 scBranch = sNodeEntry, scStack = sNodeQueue)
	int RayIntersect(const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c); // scAABBtree Ray Intersection.cpp
	void Intersect(const Vector& p_a, const Vector& p_b, cCollisionInfo& p_c); // scAABBtree Ray Intersection.cpp (stub)
	void FindBranchScale(float p_scale, Vector& p_out) const; // 0x50b380 (PS2 name): half extents of a child at p_scale
	void SubdivideBox(const scAABBox& p_box, scAABBox* p_out) const; // PS2, unreferenced (no PC code)
	// PS2 scDebug Output.cpp scAABBtree::DrawBranch(const scBranch*, const scPhysics*) const (scBranch = sNodeEntry):
	// debug drawing, no PC code.
	void DrawBranch(const sNodeEntry* p_branch, const scPhysics* p_physics) const;

	// The long axes of the box (m_longAxisMask, built by GetSubdivisionInfo in scAABBtree.cpp): one bit per axis
	// along which the cells are subdivided. UNSURE-NAME: names from behaviour (no PS2 enum found).
	enum {
		eLongAxisZ = 1,
		eLongAxisY = 2,
		eLongAxisX = 4
	};

	unsigned short* m_pNodes; // 0x00 the packed cell tree
	int m_numNodeWords; // 0x04 size of the tree in u16
	scMesh m_Mesh;       // 0x08
	scAABBox m_Box; // 0x18 box centre and half extents
	Vector m_Corners[8]; // 0x30 corners (the first four for a flat box)
	int m_numCorners; // 0x90 8, or 4 for a flat box
	// 0x94 - 0xb4 is cleared by Delete (0x508e50) and built by GetSubdivisionInfo
	union {
		int m_Subdivision[8];
		struct {
			unsigned int m_LongAxisMask; // eLongAxis* flags (x 4, y 2, z 1)
			int m_numLongAxes;               // number of long axes. UNSURE-NAME
			struct { float x, y, z; } m_Min; // box minimum // PORT: was Vector (it has a constructor)
			struct { float x, y, z; } m_Max; // box maximum
		};
	};
	scFlatCorner m_FlatCorners[4]; // 0xb4 corners of a flat box in its plane
	float m_LongAxisChildOffsets[2];        // 0xd4 child offsets for one long axis. UNSURE-NAME
	char m_SubdivisionExtra[0x24];      // 0xdc UNSURE-NAME
};

// The model (cCollisionShell), its geometry (scShape) and node list (scChilds) are declared in scShell.h.

#endif // HULLMODEL_H
