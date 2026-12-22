#ifndef SCINTERFACE_H
#define SCINTERFACE_H

#include "Engine/Core/maths.h"

// The collision library as the game sees it: PS2 scInterface.cpp. The implementation class ciCollisionSystem and the
// partitioner / manager types (PS2 scInterface Implementation.cpp and the sc* files) are in scInterface Implementation.h; only the few
// units that call through pCollisionSystem include that.

class cAtomPhysics;
class cCollisionObject;
class cCollisionShell;
class cTerrain2;
struct cCollisionInfo;

void InitCollisionSystem(); // create the singletons

// PORT: a model file's collision block (32-bit slots) as this build's block, not yet patched (scFile Read.cpp).
// -> the native block's length; p_out 0: only that.
unsigned int ConvertHullBlock(const char* p_file, unsigned int p_length, char* p_out);

// ---------------------------------------------------------------------------
// The collision interface (PS2 cCollisionSystem, scInterface.cpp: the same destructor + seven pure slots). One
// 8-byte instance of the implementation ciCollisionSystem, created by InitCollisionSystem (0x4b95e0) and kept in
// pCollisionSystem. The static members are the game's entry points; they forward to pCollisionSystem
// (0x4b97f0 - 0x4b98d0, scInterface.cpp).
// ---------------------------------------------------------------------------

// VTABLE: LEGORACERS2 0x535fc0
// SIZE 0x08
class cCollisionSystem {
public:
	virtual ~cCollisionSystem() {} // 0x4b96d0 (scalar deleting destructor)
	virtual int FindCollision(cCollisionInfo*& p_out) = 0;
	virtual int GetClosestMobiles(const Vector& p_centre, float p_radius, void* p_a) = 0;
	virtual int RayIntersect(const Vector& p_start, const Vector& p_end, cCollisionInfo& p_result) = 0;
	virtual void UpdatePosition(cCollisionObject* p_body, const Vector& p_pos, const Matrix& p_rot, int p_c) = 0;
	virtual void UpdateBox(cCollisionObject* p_body, int p_index, const Vector& p_pos, const Quaternion& p_rot) = 0;
	virtual void ClearAll() = 0;
	virtual float RestObject(cCollisionObject* p_object, const Vector& p_dir, float p_epsilon) = 0;

	static cCollisionObject* Add(cCollisionShell* p_a, cAtomPhysics* p_b);
	static void DisableCollisions(cCollisionObject* p_body);
	static void EnableCollisions(cCollisionObject* p_a);
	static void Delete(cCollisionObject*& p_a);
	static void GenerateBoundingBox(cCollisionShell*& p_shell, cCollisionObject** p_a, int p_b, const Vector* p_c, const Vector* p_d);
	static cCollisionShell* FixUpPointers(cCollisionShell* p_shell);
	static int FreeMemory(cCollisionShell*& p_shell);
	static cCollisionShell* AddTerrain(cTerrain2* p_terrain);

	int m_SystemFlags; // 0x04 UNSURE-NAME

public: // PS2-DECL block: dead-stripped in PS2 (listed in the map, no body); void return is a placeholder, UNSURE-SIG
	void IsUpToDate(cCollisionShell*); // stripped on PS2, absent from PS2 function list (unused in LR2.MAP): cCollisionSystem::IsUpToDate(cCollisionShell*)
	void NewZone(float, cAtomPhysics*); // stripped on PS2, absent from PS2 function list (unused in LR2.MAP): cCollisionSystem::NewZone(float,cAtomPhysics*)
	void DeleteZone(cCollisionObject*&); // stripped on PS2, absent from PS2 function list (unused in LR2.MAP): cCollisionSystem::DeleteZone(cCollisionObject*&)
	void UpdateZone(cCollisionObject*, const Vector&); // stripped on PS2, absent from PS2 function list (unused in LR2.MAP): cCollisionSystem::UpdateZone(cCollisionObject*,const Vector&)
	void GetBoundingRadius(cCollisionShell*); // stripped on PS2, absent from PS2 function list (unused in LR2.MAP): cCollisionSystem::GetBoundingRadius(cCollisionShell*)
	void GetBoundingSphere(cCollisionObject*, Vector&, float&); // stripped on PS2, absent from PS2 function list (unused in LR2.MAP): cCollisionSystem::GetBoundingSphere(cCollisionObject*,Vector&,float&)
	void Visualise(cCollisionObject*); // stripped on PS2, absent from PS2 function list (unused in LR2.MAP): cCollisionSystem::Visualise(cCollisionObject*)
};

#endif // SCINTERFACE_H
