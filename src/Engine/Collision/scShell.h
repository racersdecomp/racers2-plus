#ifndef COLLISIONBODY_H
#define COLLISIONBODY_H

#include "Engine/Core/maths.h"
#include "Engine/Collision/scPartitionerMobile.h"

#include <math.h>

// Collision models and the bodies placed in the world from them. The collision interface
// (ciCollisionSystem) creates a model from a terrain or from a box, and a body from a model.

class cAtomPhysics;
class cCollisionObject;
struct cCollisionInfo;
struct scSphere;
class scPhysics;
class cTerrain2;
class Quaternion;
class Matrix;

// Oriented box: centre, axes, half extents.
// SIZE 0x3c
class scOBox {
public:
	scOBox(); // 0x505300
	scOBox(const Vector& p_centre, const Vector& p_half, const Matrix& p_axes); // PS2, unreferenced (no PC code)

	void FindMin(const Vector& p_dir, Vector* p_out) const;        // support point: centre + sign-selected half-axes
	void FindMax(const Vector& p_dir, Vector* p_out) const;        // the opposite corner
	int Intersect(scSphere& p_sphere, int p_flag);        // box vs sphere (x, y, z, radius, radius^2): adds a contact
	int Overlap(const scOBox& p_other, Vector& p_rel, Vector* p_axes, float* p_depths) const; // box vs box SAT, 15 axes
	int FindMinBoxOverlap(const scOBox& p_other, Vector& p_rel, Vector& p_axis, float& p_depth, int& p_index) const;
	int Intersect(scOBox& p_other);              // box vs box: adds a contact
	Vector GetPmin() const;                                // minimum corner of the axis-aligned bounds
	Vector GetPmax() const;                                // maximum corner
	float FindCollisionDepth(const Vector& p_origin, const Vector& p_dir) const; // ray distance to the box faces (PS2 signature)
	void BuildBoundingBox(cCollisionObject** p_a, int p_b, const Vector* p_c, const Vector* p_d); // bounds of a list of bodies (list, count, min, max)
	void GetBoundingSphere(scSphere& p_sphere) const;      // centre, radius = |half extents|
	// The collision library's debug drawing, compiled out of the release build. Left as an empty inline: its
	// dead call sites still count toward the caller's inline budget.
	void Draw(const scPhysics* p_physics) const {}

	Vector m_Centre;  // 0x00
	Vector m_Axis[3]; // 0x0c
	Vector m_Half;    // 0x30
};

// Position and orientation.
// SIZE 0x30
class scPhysics {
public:
	scPhysics(); // 0x4f50e0
	// PS2 scPhysics members, unreferenced (no PC code):
	scPhysics(const Vector& p_pos);
	scPhysics(const Vector& p_pos, const Matrix& p_rot);
	int PositionHasChanged(const Vector& p_pos, const Matrix& p_rot) const;

	// UNSURE-NAME: invented helper name.
	void Set(const Vector& p_pos, const Matrix& p_rot)
	{
		m_Pos = p_pos;
		m_Rot = p_rot;
	}

	// this = inverse(p_other)
	// UNSURE-NAME: invented helper name.
	void Invert(const scPhysics& p_other)
	{
		m_Rot.Transpose(p_other.m_Rot);
		m_Pos = p_other.m_Pos;
		m_Pos *= m_Rot;
		m_Pos *= -1.0f;
	}

	// UNSURE-NAME: invented helper name.
	void Transform(Vector& p_v) const
	{
		p_v *= m_Rot;
		p_v += m_Pos;
	}

	// this = parent * local
	// UNSURE-NAME: invented helper name.
	void Combine(const scPhysics& p_parent, const scPhysics& p_local)
	{
		m_Pos = p_local.m_Pos;
		m_Pos *= p_parent.m_Rot;
		m_Rot.GetMatMul(p_parent.m_Rot, p_local.m_Rot);
		m_Pos += p_parent.m_Pos;
	}

	Vector m_Pos;     // 0x00
	Matrix m_Rot; // 0x0c
};

// Debug-draw hooks (PS2 scDebug Output.cpp .sbss, in this order): the pair scCollisionManager::Intersect is testing
// (defined in scPartitionerStatic.cpp). Types from the PS2 stores: the objects, and &object->m_placement (scPhysics). Only
// the compiled-out debug drawing reads them.


// Collision geometry of a model.
// SIZE 0x18
struct scAABBtree;
struct scTerrain;

class scShape {
public:
	scShape();               // 0x4f9100
	scShape(cTerrain2* p_source);   // 0x4f9110
	~scShape() { Delete(); } // PS2: never out of line (unreferenced); ~cCollisionShell calls Delete
	void Delete();           // 0x4f9640 (PS2 name; Allocate calls it first)
	int ByteAlloc();         // PS2, unreferenced (no PC code)

	void Reset();
	Vector GetPmin() const; // minimum corner
	Vector GetPmax() const; // maximum corner
	void Allocate(int p_numSpheres, int p_numBoxes, int p_tree, int p_terrain); // UNSURE-NAME params
	int Intersect(scShape* p_other);                          // contacts with another model
	int Intersect(scSphere& p_sphere);                              // contacts with a sphere (in this model's frame)
	int Intersect(scOBox& p_box);                            // contacts with a box
	int RayIntersect(const Vector& p_start, const Vector& p_dir, cCollisionInfo& p_out); // ray test
	char* Read(char* p_base);                                    // unpack (scFile Read.cpp)
	char* Write(char* p_dst, int& p_size, int p_arg);             // pack (scFile Write.cpp)
	int ShapeBoxRayIntersect(scOBox& p_box, cCollisionInfo& p_out);           // contacts with a box

	// UNSURE-NAME
	scAABBtree* m_pTree;    // 0x00 the hull (Allocate p_tree)
	scTerrain* m_pTerrain;  // 0x04 the terrain hull instance (Allocate p_terrain; scShape(cTerrain2*) builds it)
	scSphere* m_pSpheres;   // 0x08 m_numSpheres spheres (PS2: scShape.cpp constructs scSphere[])
	scOBox* m_pBoxes;       // 0x0c m_numBoxes boxes
	int m_numSpheres;      // 0x10
	int m_numBoxes;        // 0x14
};

class cCollisionShell;
class cTerrain2; // PS2 cCollisionShell::Reset(cTerrain2*)

// Sub-bodies of a model: a placement and a model index per sub-body, and the child models.
// SIZE 0x14
class scChilds {
public:
	scChilds();  // 0x4fa5e0
	~scChilds(); // 0x4fa600
	// PS2 members, unreferenced (no PC code):
	scChilds(cCollisionObject** p_objects, int p_count);
	int ByteAlloc();
	int HasATerrain();
	int IsEmpty();

	char* Write(char* p_dst, int& p_size, int p_arg);                       // pack
	char* Read(char* p_base);                                       // unpack
	cCollisionObject** AddCollisionObjects(cCollisionObject* p_parent, int& p_count); // create the sub-bodies
	scPhysics* GetPhysics(int p_index) const;                   // placement of a sub-body

	scPhysics* m_pPhysics;    // 0x00 placements PS2? Physics
	int* m_pShellIndices;        // 0x04 index into m_shells of each sub-body UNSURE-NAME
	int m_numChildren;          // 0x08 number of sub-bodies UNSURE-NAME
	cCollisionShell** m_ppShells;    // 0x0c the models of the sub-bodies UNSURE-NAME
	int m_numShells;            // 0x10 UNSURE-NAME
};

// Bounding sphere radius and box corners of a model: the data of scBoundingVolume. It must be a separate
// base, not flat members. UNSURE-NAME
struct sBoundingVolumeData {
	float m_Radius; // 0x00
	Vector m_Min;    // 0x04
	Vector m_Max;    // 0x10
};

// Bounds of a collision shell, built from the box's min and max corners.
struct scBoundingVolume : public sBoundingVolumeData {
	scBoundingVolume()
	{
		m_Radius = 0;
		m_Min.x = m_Max.x = m_Min.y = m_Max.y = m_Min.z = m_Max.z = 0;
	}
	scBoundingVolume(const Vector& p_min, const Vector& p_max)
	{
		m_Max = p_max;
		m_Min = p_min;

		Vector centre = m_Max;
		centre += m_Min;
		centre *= 0.5f;

		Vector half = m_Max;
		half -= m_Min;
		half *= 0.5f;

		float maxSq = -1e6f;
		Vector corners[8] = {
			Vector(-1.0f, -1.0f, -1.0f),
			Vector(1.0f, -1.0f, -1.0f),
			Vector(-1.0f, 1.0f, -1.0f),
			Vector(1.0f, 1.0f, -1.0f),
			Vector(-1.0f, -1.0f, 1.0f),
			Vector(1.0f, -1.0f, 1.0f),
			Vector(-1.0f, 1.0f, 1.0f),
			Vector(1.0f, 1.0f, 1.0f),
		};
		for (int i = 0; i < 8; i++) {
			Vector c = centre;
			c.x += half.x * corners[i].x;
			c.y += half.y * corners[i].y;
			c.z += half.z * corners[i].z;
			float d = c.GetLengthSquared();
			if (d > maxSq) {
				maxSq = d;
			}
		}

		m_Radius = sqrtf(maxSq);
	}
};

// Collision model. Read rejects a block whose first word is not 0x82.
// SIZE 0x50
class cCollisionShell {
public:
	cCollisionShell(const scOBox& p_box); // 0x4d78b0
	~cCollisionShell();                   // 0x4d7bc0
	cCollisionShell(cTerrain2* p_source);        // 0x4d7be0
	// PS2 members, unreferenced (no PC code):
	cCollisionShell();
	cCollisionShell(scShape& p_shape);
	void Reset(cTerrain2* p_terrain);
	void Compact(cCollisionShell*& p_shell, int& p_size);

	void ResetBoundingBox(const scOBox& p_box); // set the box and recompute the bounds
	char* Read(char* p_base);                         // unpack in place (scFile Read.cpp)
	char* Write(char* p_dst, int& p_size, int p_arg);  // pack (scFile Write.cpp)
	int RayIntersect(Vector* p_start, Vector* p_dir, cCollisionInfo* p_out);

	int m_Type;                   // 0x00 0x82 UNSURE-NAME
	scShape m_Shape;         // 0x04 UNSURE-NAME
	scBoundingVolume m_Bounds;  // 0x1c
	scChilds m_Childs;        // 0x38 UNSURE-NAME
	int m_pUserData;                // 0x4c UNSURE-NAME
};

// scPartitionerInfo, a body's link into the collision world, is in scPartitionerMobile.h.

// HELPER-FIT: returns a Vector by value so that a temporary is copied into the member; Vector(x, y, z)
// would construct in place. UNSURE-NAME
inline Vector MakeVector(float p_x, float p_y, float p_z)
{
	Vector v;
	v.x = p_x;
	v.y = p_y;
	v.z = p_z;
	return v;
}

struct sCollisionMotion { // UNSURE-NAME
	sCollisionMotion()
		: m_Velocity(MakeVector(0.0f, 0.0f, 0.0f)), m_Frame(0), m_State(0)
	{
	}

	Vector m_Velocity; // 0x00 UNSURE-NAME
	int m_Frame;   // 0x0c UNSURE-NAME
	int m_State;   // 0x10 UNSURE-NAME
};

// Collision body: a model placed in the world, with sub-bodies.
// SIZE 0x98
class cCollisionObject {
public:
	cCollisionObject(cCollisionShell* p_model, cAtomPhysics* p_owner); // 0x4d7eb0
	~cCollisionObject();                                        // 0x4d7fa0

	void Update(const Vector& p_pos, const Matrix& p_rot, const int& p_c);
	void Update(const scPhysics& p_parent, const scPhysics& p_local, const int& p_c);
	void Disable();
	void Enable();
	int RayIntersect(const Vector& p_start, const Vector& p_dir, cCollisionInfo& p_out);
	void UpdateBox(int p_index, const Vector& p_pos, const Quaternion& p_rot);
	void GetOBox(scOBox& p_box) const; // world-space bounding box
	void SetupAsRay(const Vector& p_pos, const Vector& p_axis, float p_scale);
	const Vector& GetPosition() const; // PS2, dead-stripped; STAND-IN body

	// Bounding-sphere radius of the shell.
	float GetRadius() const { return m_pModel->m_Bounds.m_Radius; }

	// UNSURE-NAME: invented helper name.
	void UpdatePriority()
	{
		m_Priority = 0;
		if (m_pModel) {
			if (m_IndexAndFlags & 0x80000000) {
				m_Priority = 0;
			}
			else {
				if (m_pModel->m_Shape.m_pTerrain) {
					m_Priority = 100000000;
				}
				if (m_pModel->m_Shape.m_pTree) {
					m_Priority += 100000;
				}
				m_Priority += m_pModel->m_Shape.m_numSpheres;
				m_Priority += m_pModel->m_Shape.m_numBoxes * 8;
			}
		}
	}

	cCollisionShell* m_pModel;          // 0x00
	scPhysics m_Placement;       // 0x04
	cAtomPhysics* m_pOwner;              // 0x34
	int m_CollisionFlags;                  // 0x38 UNSURE-NAME
	int IsLinked() const { return m_PartitionerInfo.m_Index != -1; } // UNSURE-NAME
	void SetFixed() { m_IndexAndFlags |= 0x80000000; }
	scPartitionerInfo m_PartitionerInfo; // 0x3c UNSURE-NAME
	sCollisionMotion m_Motion;             // 0x70 UNSURE-NAME
	cCollisionObject* m_pParent;         // 0x84
	union {
		union {
			unsigned int m_IndexAndFlags; // 0x88 bit 31: priority fixed; low bits: index in the parent UNSURE-NAME
			struct {                    // the same word as bit fields (scChilds::AddCollisionObjects writes the index so)
				unsigned int m_Index : 31;
				unsigned int m_Fixed : 1;
			};
		};
		// PORT: VC6 accepted a second copy of the anonymous bit-field struct here ("as the constructor writes it")
	};
	cCollisionObject** m_ppChildren;      // 0x8c
	int m_numChildren;              // 0x90
	int m_Priority;                 // 0x94
};

// The packed / unpacked model block that the model resource keeps (Models.h) and the collision
// interface builds (scInterface Implementation.cpp).

#endif // COLLISIONBODY_H
