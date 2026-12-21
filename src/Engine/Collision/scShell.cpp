#include "Engine/Core/Speed Conversion.h"
#include "Engine/Collision/scShell.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/scSphere.h"
#include "Engine/Collision/Hull Model.h"
// LIB-PULL-PAD (track LIB-LINK; temporary scaffolding): the original pulls physglobals.obj from the engine library at
// this point of the undefined-symbol walk (original order gridtrace, physglobals, hullgeom), so one of this unit's ORIGINAL references (discarded by /OPT:REF) named a
// symbol of it. Which one is not recoverable yet; this directive stands in for it. Delete it when the real reference lands.
#ifndef __clang__ // PORT: VC6 link-order scaffolding
#pragma comment(linker, "/include:?g_unitCube@@3UsUnk0x4f8f30@@A")
#endif

#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Collision/scInterface.h"

// The unit starts with the maths.h initialiser (0x4d7890 thunk, 0x4d78a0).

// FUNCTION: LEGORACERS2 0x4d78b0
cCollisionShell::cCollisionShell(const scOBox& p_box)
	: m_Type(0x82), m_unk0x4c(0)
{
	m_Shape.Reset();
	m_Shape.Allocate(0, 1, 0, 0);
	ResetBoundingBox(p_box);
}

// STAND-IN: PS2 cCollisionObject::GetPosition is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Name and parameters are PS2's, the body is a reconstruction. Its place agrees with the order of PS2's list of
// unreferenced symbols; within that it is fitted to the ICF fold survivors, which is not evidence
// (layout rules section 12).
// Size evidence: none.
const Vector& cCollisionObject::GetPosition() const
{
	return m_Placement.m_Pos;
}

// FUNCTION: LEGORACERS2 0x4d7910
void cCollisionShell::ResetBoundingBox(const scOBox& p_box)
{
	m_Shape.m_numBoxes = 1;
	*m_Shape.m_pBoxes = p_box;
	m_Bounds = scBoundingVolume(m_Shape.GetPmin(), m_Shape.GetPmax());
}

// FUNCTION: LEGORACERS2 0x4d7bc0
cCollisionShell::~cCollisionShell()
{
}

// FUNCTION: LEGORACERS2 0x4d7be0
cCollisionShell::cCollisionShell(cTerrain2* p_source)
	: m_Type(0x82), m_Shape(p_source), m_unk0x4c(0)
{
	m_Bounds = scBoundingVolume(m_Shape.GetPmin(), m_Shape.GetPmax());
	// match-only DEAD-DEBUG-PAD (RECONSTRUCTION, B16): the PS2 constructor (scShell.cpp, 260 B) has no such
	// block and nothing in the PS2 build reads these hooks, so the statements are NOT evidenced; they model
	// compiled-out collision debug code (it points the debug physics hooks at the matching part of this shell).
	// It emits nothing but counts toward the inline budget of the bounds constructor, so it must contain no calls.
	if (0) {
		for (int i = 0; i < m_Childs.m_numChildren; i++) {
			cCollisionShell* child = m_Childs.m_ppShells[m_Childs.m_pShellIndices[i]];
			if (pDebugStaticObject && pDebugStaticObject->m_pModel == child) {
				pDebugStaticPhysics = &m_Childs.m_pPhysics[i];
			}
			if (pDebugMobileObject && pDebugMobileObject->m_pModel == child) {
				pDebugMobilePhysics = &m_Childs.m_pPhysics[i];
			}
		}
		if (pDebugStaticObject) {
			if (pDebugStaticObject->m_pModel == this) {
				pDebugStaticPhysics = &pDebugStaticObject->m_Placement;
			}
			else if (pDebugStaticObject->m_pParent && pDebugStaticObject->m_pParent->m_pModel == this) {
				pDebugStaticPhysics = &pDebugStaticObject->m_pParent->m_Placement;
			}
			for (int j = 0; j < pDebugStaticObject->m_numChildren; j++) {
				if (pDebugStaticObject->m_ppChildren[j]->m_pModel == this) {
					pDebugStaticPhysics = &pDebugStaticObject->m_ppChildren[j]->m_Placement;
				}
			}
		}
		if (pDebugMobileObject) {
			if (pDebugMobileObject->m_pModel == this) {
				pDebugMobilePhysics = &pDebugMobileObject->m_Placement;
			}
			else if (pDebugMobileObject->m_pParent && pDebugMobileObject->m_pParent->m_pModel == this) {
				pDebugMobilePhysics = &pDebugMobileObject->m_pParent->m_Placement;
			}
			for (int j = 0; j < pDebugMobileObject->m_numChildren; j++) {
				if (pDebugMobileObject->m_ppChildren[j]->m_pModel == this) {
					pDebugMobilePhysics = &pDebugMobileObject->m_ppChildren[j]->m_Placement;
				}
			}
		}
	}
}

// PS2 scShell.cpp names (dead-stripped on PS2 too): Compact and Reset(cTerrain2*). Nothing calls them, so the link
// drops their code, but their references stay in this object and pull hullnode / hullpack (Read, Write) and
// hullinst / hullmesh (scTerrain::Build, scMesh::Reset) out of the engine library at this point of the walk - the
// original's object order gridtrace, physglobals, hullgeom, hullnodelist, hullnode, hullpack, hullinst, hullmesh,
// broadphaseitem. The bodies are modelled on ciCollisionSystem::GenerateBoundingBoxInternal
// (pack into one block, unpack in place) and on scShape(cTerrain2*); only the referenced symbols are evidenced.
void cCollisionShell::Compact(cCollisionShell*& p_shell, int& p_size)
{
	cCollisionShell* buffer = (cCollisionShell*) operator new(p_size);
	int size = 0;
	Write((char*) buffer, size, p_size);
	buffer->Read((char*) buffer);
	p_shell = buffer;
	p_size = size;
}

void cCollisionShell::Reset(cTerrain2* p_terrain)
{
	m_Shape.Delete();
	m_Shape.Allocate(0, 0, 0, 1);
	scTerrain* terrain = m_Shape.m_pTerrain;
	terrain->m_Mesh.Reset();
	terrain->m_pTerrain = 0;
	terrain->Build(p_terrain);
	m_Bounds = scBoundingVolume(m_Shape.GetPmin(), m_Shape.GetPmax());
}

// FUNCTION: LEGORACERS2 0x4d7eb0
cCollisionObject::cCollisionObject(cCollisionShell* p_model, cAtomPhysics* p_owner)
	: m_pModel(p_model), m_unk0x38(0), m_PartitionerInfo(this)
{
	m_pOwner = p_owner;
	if (m_pModel) {
		m_ppChildren = m_pModel->m_Childs.AddCollisionObjects(this, m_numChildren);
		m_pParent = 0;
		m_Index = 0;
		m_Fixed = 0;
		FUN_inline_UpdatePriority();
	}
}

// FUNCTION: LEGORACERS2 0x4d7fa0
cCollisionObject::~cCollisionObject()
{
	if (m_ppChildren) {
		for (int i = m_numChildren - 1; i >= 0; i--) {
			cCollisionSystem::Delete(m_ppChildren[i]);
		}

		delete m_ppChildren;
		m_numChildren = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4d7ff0
void cCollisionObject::Update(const Vector& p_pos, const Matrix& p_rot, const int& p_c)
{
	m_Placement.FUN_inline_Set(p_pos, p_rot);
	m_PartitionerInfo.SetGroup(&p_c);
	m_PartitionerInfo.Update();
	if (m_numChildren) {
		for (int i = 0; i < m_numChildren; i++) {
			m_ppChildren[i]->Update(
				m_Placement,
				*m_pModel->m_Childs.GetPhysics(m_ppChildren[i]->m_IndexAndFlags & 0x7fffffff),
				p_c
			);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4d8090
void cCollisionObject::Update(const scPhysics& p_parent, const scPhysics& p_local, const int& p_c)
{
	m_Placement.FUN_inline_Combine(p_parent, p_local);
	m_PartitionerInfo.SetGroup(&p_c);
	m_PartitionerInfo.Update();
}

// FUNCTION: LEGORACERS2 0x4d8110
void cCollisionObject::Disable()
{
	m_PartitionerInfo.Disable();
	if (m_numChildren) {
		for (int i = 0; i < m_numChildren; i++) {
			m_ppChildren[i]->Disable();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4d8150
void cCollisionObject::Enable()
{
	m_PartitionerInfo.Enable();
	if (m_numChildren) {
		for (int i = 0; i < m_numChildren; i++) {
			m_ppChildren[i]->Enable();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4d8190
int cCollisionShell::RayIntersect(Vector* p_start, Vector* p_dir, cCollisionInfo* p_out)
{
	return m_Shape.RayIntersect(*p_start, *p_dir, *p_out);
}

// FUNCTION: LEGORACERS2 0x4d81b0
int cCollisionObject::RayIntersect(const Vector& p_start, const Vector& p_dir, cCollisionInfo& p_out)
{
	scPhysics inv;
	inv.FUN_inline_Invert(m_Placement);

	Vector start = p_start;
	Vector dir = p_dir;
	inv.FUN_inline_Transform(start);
	dir *= inv.m_Rot;

	int result;

	if (!m_pModel->RayIntersect(&start, &dir, &p_out)) {
		result = 0;
	}
	else {
		m_Placement.FUN_inline_Transform(p_out.m_PointA);
		p_out.m_Normal *= m_Placement.m_Rot;
		p_out.m_Objects[0] = m_pOwner;
		p_out.m_Objects[1] = m_pOwner;
		result = 1;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x4d8300
void cCollisionObject::UpdateBox(int p_index, const Vector& p_pos, const Quaternion& p_rot)
{
	if (p_index >= 0 && p_index <= m_pModel->m_Shape.m_numSpheres) {
		m_pModel->m_Shape.m_pSpheres[p_index].m_Centre = p_pos;
	}
}

// FUNCTION: LEGORACERS2 0x4d8330
void cCollisionObject::GetOBox(scOBox& p_box) const
{
	cCollisionShell* model = m_pModel;
	if (!model) {
		return;
	}
	p_box.m_Centre = model->m_Bounds.m_Max;
	p_box.m_Centre.x += model->m_Bounds.m_Min.x;
	p_box.m_Centre.y += model->m_Bounds.m_Min.y;
	p_box.m_Centre.z += model->m_Bounds.m_Min.z;
	p_box.m_Centre *= 0.5f;

	Vector* half = &p_box.m_Half;
	*half = model->m_Bounds.m_Max;
	*half -= model->m_Bounds.m_Min;
	*half *= 0.5f;

	Matrix* axes = (Matrix*) p_box.m_Axis;
	for (unsigned int i = 0; i < 3; i++) {
		for (unsigned int j = 0; j < 3; j++) {
			if (i == j) {
				axes->m[i][j] = 1.0f;
			}
			else {
				axes->m[i][j] = 0.0f;
			}
		}
	}

	p_box.m_Centre *= m_Placement.m_Rot;
	p_box.m_Centre += m_Placement.m_Pos;
	p_box.m_Axis[0] *= m_Placement.m_Rot;
	p_box.m_Axis[1] *= m_Placement.m_Rot;
	p_box.m_Axis[2] *= m_Placement.m_Rot;
}


// Place the body: the box gets the rotation that takes the x axis to p_axis, the centre p_pos and
// half extents (p_scale, 0, 0); the model bounds are recomputed and the body re-inserted.
// FUNCTION: LEGORACERS2 0x4d8460
void cCollisionObject::SetupAsRay(const Vector& p_pos, const Vector& p_axis, float p_scale)
{
	scOBox* box = m_pModel->m_Shape.m_pBoxes;
	Matrix rot;
	rot.CreateReorientationMatrix(Vector(1.0f, 0.0f, 0.0f), p_axis);

	box->m_Axis[0].x = rot.Get(0);
	box->m_Axis[0].y = rot.Get(3);
	box->m_Axis[0].z = rot.Get(6);
	box->m_Axis[1].x = rot.Get(1);
	box->m_Axis[1].y = rot.Get(4);
	box->m_Axis[1].z = rot.Get(7);
	box->m_Axis[2].x = rot.Get(2);
	box->m_Axis[2].y = rot.Get(5);
	box->m_Axis[2].z = rot.Get(8);
	box->m_Centre = p_pos;
	box->m_Half = Vector(p_scale, 0.0f, 0.0f);

	FUN_inline_UpdatePriority();
	m_pModel->m_Bounds = scBoundingVolume(m_pModel->m_Shape.GetPmin(), m_pModel->m_Shape.GetPmax());

	if (IsLinked()) {
		Disable();
		Enable();
	}

	SetFixed();
}

