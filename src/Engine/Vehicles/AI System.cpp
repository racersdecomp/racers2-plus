#include "Engine/Core/Speed Conversion.h"
#include "Game Code/AI/Berg AI.h"
#include "Engine/Vehicles/AI System.h"
#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "Engine/Render/Camera.h"

#include "Engine/Direct3D/D3D Buffers.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Core/Memory.h"

#include <math.h>
#include <stdio.h>
#include "Engine/Splines/Splines.h"

// Compilation unit 0x4b4ef0 - 0x4b7530. 0x4b4ef0 (jmp thunk) / 0x4b4f00: compiler-generated
// maths.h 2 pi initialiser (not annotated); it is also this unit's TWOPI at 0x679c04.

// The racers / other mobile objects live in these lists (Object Control.cpp).

// Rotation shared with the unit at 0x4d0c10 (stubs_u12.cpp for now).

// Default offset, defined in ControlPoints.cpp.

// Corners of the unit cube, the template of cKillBox's debug mesh. Constructed by the static
// initialiser at 0x4b4f20 (thunk 0x4b4f10).
struct sKillBoxCorners {
	sKillBoxCorners()
	{
		m_v[0] = -1.0f;
		m_v[1] = -1.0f;
		m_v[2] = -1.0f;
		m_v[3] = 1.0f;
		m_v[4] = -1.0f;
		m_v[5] = -1.0f;
		m_v[6] = 1.0f;
		m_v[7] = -1.0f;
		m_v[8] = 1.0f;
		m_v[9] = -1.0f;
		m_v[10] = -1.0f;
		m_v[11] = 1.0f;
		m_v[12] = -1.0f;
		m_v[13] = 1.0f;
		m_v[14] = -1.0f;
		m_v[15] = 1.0f;
		m_v[16] = 1.0f;
		m_v[17] = -1.0f;
		m_v[18] = 1.0f;
		m_v[19] = 1.0f;
		m_v[20] = 1.0f;
		m_v[21] = -1.0f;
		m_v[22] = 1.0f;
		m_v[23] = 1.0f;
	}

	float m_v[24];
};

// GLOBAL: LEGORACERS2 0x679cc8
sKillBoxCorners pBaseVerts;

// Triangle indices of the box (12 triangles).
// GLOBAL: LEGORACERS2 0x54a14c
static unsigned short pIndices[36] = {0, 1, 2, 2, 3, 0, 6, 5, 4, 7, 6, 4, 2, 6, 7, 2, 7, 3,
											 4, 5, 1, 0, 4, 1, 5, 6, 2, 5, 2, 1, 4, 3, 7, 0, 3, 4};


// Turn angle of FindQuadrant, in degrees.

// Defined further down, where the original has its initialiser 0x4b6dd0: its name string follows the
// strings of the functions before it (D14).

// Defined further down, where the original has its initialiser 0x4b6e80: its name string follows the
// strings of the functions before it (D14).

// Defined further down, where the original has its initialiser 0x4b6f50: its name string follows the
// strings of the functions before it (D14).

// Defined further down, where the original has its initialiser 0x4b6d00: its name string follows the
// strings of the functions before it (D14).

// Defined further down, where the original has its initialiser 0x4b6c60: its name string follows the
// strings of the functions before it (D14).

// The development-build sphere / box volumes register with this by name.
#define FIND_KILL_SUPERVISOR() ((cKillSphereSupervisor*) cObject::GetcObject(String24("KillSphereSupervisor"), 0, 0))

// ---------------------------------------------------------------------------
// cKillSphere
// ---------------------------------------------------------------------------

// FUNCTION: LEGORACERS2 0x4b5020
void cKillSphere::InitialiseObject()
{
	if (!GetControl().GetMemAlloced()) {
		if (!cApplication::GetApp()->IsEditor()) {
			GetControl().SetUpdateSleep(1);

			cKillSphereSupervisor* sup = FIND_KILL_SUPERVISOR();
			sup->AddSphere(this);
			cObject::InitialiseObject();
			return;
		}

		GetControl().SetUpdateSleep(0);
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x4b50a0
void cKillSphere::ShutDownObject()
{
	cObject::ShutDownObject();
	if (!cApplication::GetApp()->IsEditor()) {
		cKillSphereSupervisor* supervisor = FIND_KILL_SUPERVISOR();
		if (supervisor) {
			supervisor->RemoveSphere(this);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b50f0
int cKillSphere::UpdateObject(float p_time)
{
	if (cApplication::GetApp()->IsEditor()) {
		if (!GetControl().GetEditorSleepAll()) {
			vizSetOutline(0);
			cRGBA colour(0x80, 0xc8, 0xff, 0x80);
			vizSetColour(colour);
			vizAddSphere(m_Pos, m_Radius);
		}
	}

	return 0;
}

// ---------------------------------------------------------------------------
// cKillBox
// ---------------------------------------------------------------------------

// FUNCTION: LEGORACERS2 0x4b5150
void cKillBox::InitialiseObject()
{
	if (!GetControl().GetMemAlloced()) {
		if (cApplication::GetApp()->IsEditor()) {
			// UNSURE-FORM: one vertex count for the allocation, the copy and the loop; PS2 has the folded values
			int numVerts = 8;
			m_pVerts = (Vector*) cMemorySystem::GetMemorySys()->GetMemory(numVerts * sizeof(Vector), "KillBox Vis Mesh vertices");
			memcpy(m_pVerts, pBaseVerts.m_v, numVerts * sizeof(Vector));

			for (int i = 0; i < numVerts; i++) {
				// DOUBLE-PAREN: the bracketed products give the original's operand order in the += below
				m_pVerts[i].x = (m_pVerts[i].x * (m_Size.x / 2.0f));
				m_pVerts[i].y = (m_pVerts[i].y * (m_Size.y / 2.0f));
				m_pVerts[i].z = (m_pVerts[i].z * (m_Size.z / 2.0f));
				Vector* v = &m_pVerts[i];
				*v += m_Pos;
			}

			GetControl().SetUpdateSleep(0);
		}

		if (!cApplication::GetApp()->IsEditor()) {
			GetControl().SetUpdateSleep(1);

			cKillSphereSupervisor* supervisor = FIND_KILL_SUPERVISOR();
			supervisor->AddBox(this);
		}
	}

	cObject::InitialiseObject();
	m_HalfSize = m_Size;
	m_HalfSize *= 0.5f;
}

// FUNCTION: LEGORACERS2 0x4b52b0
void cKillBox::ShutDownObject()
{
	cObject::ShutDownObject();
	if (!cApplication::GetApp()->IsEditor()) {
		cKillSphereSupervisor* supervisor = FIND_KILL_SUPERVISOR();
		if (supervisor) {
			supervisor->RemoveBox(this);
		}
	}

	if (cApplication::GetApp()->IsEditor() && m_pVerts) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pVerts);
	}
}

// FUNCTION: LEGORACERS2 0x4b5330
int cKillBox::UpdateObject(float p_time)
{
	if (cApplication::GetApp()->IsEditor()) {
		if (!GetControl().GetEditorSleepAll()) {
			vizSetOutline(0);
			cRGBA colour(0x80, 0xc8, 0xff, 0x80);
			vizSetColour(colour);
			vizAddMesh(m_pVerts, (unsigned short*) pIndices, 8, 12);
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4b53a0
int cKillBox::PointInBox(const Vector& p_pos)
{
	Vector offset = p_pos;
	offset.x -= m_Pos.x;
	offset.y -= m_Pos.y;
	offset.z -= m_Pos.z;
	if (offset.x < 0.0f) {
		offset.x = -offset.x;
	}

	if (offset.y < 0.0f) {
		offset.y = -offset.y;
	}

	if (offset.z < 0.0f) {
		offset.z = -offset.z;
	}

	if (offset.x < m_HalfSize.x && offset.y < m_HalfSize.y && offset.z < m_HalfSize.z) {
		return 1;
	}

	return 0;
}

// ---------------------------------------------------------------------------
// cKillSphereSupervisor
// ---------------------------------------------------------------------------

// FUNCTION: LEGORACERS2 0x4b5460
cKillSphereSupervisor::cKillSphereSupervisor(sInitCObject& p_desc) : cObject(tGeneralM1, &p_desc, 0)
{
}

// FUNCTION: LEGORACERS2 0x4b5490
void cKillSphereSupervisor::InitialiseObject()
{
	int i;
	for (i = 0; i < 0x40; i++) {
		m_Spheres[i] = 0;
	}

	for (i = 0; i < 0x40; i++) {
		m_Boxes[i] = 0;
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x4b54c0
void cKillSphereSupervisor::ShutDownObject()
{
	int i;
	for (i = 0; i < 0x40; i++) {
		if (m_Spheres[i]) {
			m_Spheres[i]->ShutDownObject();
		}
	}

	for (i = 0; i < 0x40; i++) {
		if (m_Boxes[i]) {
			m_Boxes[i]->ShutDownObject();
		}
	}

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4b5510
void cKillSphereSupervisor::AddSphere(cKillSphere* p_sphere)
{
	for (int i = 0; i < 0x40; i++) {
		if (!m_Spheres[i]) {
			m_Spheres[i] = p_sphere;
			i = 0x40;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b5540
void cKillSphereSupervisor::AddBox(cKillBox* p_box)
{
	for (int i = 0; i < 0x40; i++) {
		if (!m_Boxes[i]) {
			m_Boxes[i] = p_box;
			i = 0x40;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b5570
void cKillSphereSupervisor::RemoveSphere(cKillSphere* p_sphere)
{
	for (int i = 0; i < 0x40; i++) {
		if (m_Spheres[i] == p_sphere) {
			m_Spheres[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b5590
void cKillSphereSupervisor::RemoveBox(cKillBox* p_box)
{
	for (int i = 0; i < 0x40; i++) {
		if (m_Boxes[i] == p_box) {
			m_Boxes[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b55c0
int cKillSphereSupervisor::TestPosition(const Vector& p_pos)
{
	int found = 0;
	int i;
	for (i = 0; i < 0x40 && !found; i++) {
		cKillSphere* sphere = m_Spheres[i];
		if (sphere) {
			Vector offset = p_pos;
			offset -= sphere->m_Pos;
			float distSq = offset.GetLengthSquared();
			if (distSq < sphere->m_RadiusSq) {
				found = 1;
			}
		}

	}

	for (i = 0; i < 0x40 && !found; i++) {
		if (m_Boxes[i] && m_Boxes[i]->PointInBox(p_pos)) {
			found = 1;
		}
	}

	return found;
}

// ---------------------------------------------------------------------------
// cAISection
// ---------------------------------------------------------------------------

// FUNCTION: LEGORACERS2 0x4b5680
cAISection::cAISection(sInitAISection* p_desc) : cObject(tGeneral, p_desc, 0), m_Index(p_desc->m_Index), m_Shortcut(p_desc->m_Shortcut), m_Priority(p_desc->m_Priority), m_SpeedLimit(p_desc->m_SpeedLimit)
{
}

// FUNCTION: LEGORACERS2 0x4b56e0
void cAISection::InitialiseObject()
{
	cObject::InitialiseObject();
	sInitAISection* desc = (sInitAISection*) pDesc;
	m_Index = desc->m_Index;
	m_Shortcut = desc->m_Shortcut;
	m_Priority = desc->m_Priority;
	m_SpeedLimit = desc->m_SpeedLimit;

	int i;
	for (i = 0; i < 8; i++) {
		m_Next[i] = desc->m_Next[i];
		m_Prev[i] = desc->m_Prev[i];
	}

	for (i = 0; i < 8; i++) {
		m_Quads[i] = desc->m_Quads[i];
	}

	if (Tour::Reversed()) { // PLUS: the same road, driven the other way
		for (i = 0; i < 8; i++) {
			int next = m_Next[i];
			m_Next[i] = m_Prev[i];
			m_Prev[i] = next;
			sAIQuadRec& quad = m_Quads[i];
			quad = desc->m_Quads[7 - i];
			quad.m_Dir *= -1.0f;
			float width = quad.m_Width0;
			quad.m_Width0 = quad.m_Width1;
			quad.m_Width1 = width;
		}
	}

	if (!cApplication::GetApp()->IsEditor()) {
		unsigned char group = desc->State.LayerNumber;
		cLayerMask mask;
		unsigned int fill = 0;
		if (group == 0xfc) {
			fill = 0xffffffff;
		}

		for (i = 0; i < 8; i++) {
			mask.Bits[i] = fill;
		}

		if (group != 0xfc) {
			mask.FlipLayer(group);
		}

		m_pSupervisor = (cAISupervisor*) cObject::GetcObject(desc->ParentName, 1, &mask);
		m_pSupervisor->RegisterAISection(this);
	}
}

// ---------------------------------------------------------------------------
// cAIQuad
// ---------------------------------------------------------------------------

// The model of the quad (a diamond that is replaced by the quad mesh). Constructed by the static
// initialiser at 0x4b57e0 (thunk 0x4b57d0).
// GLOBAL: LEGORACERS2 0x679c48
sFileName DummyFilename2 = sFileName("Game Data\\Editor Only\\Control Point\\Models\\1 meter white diamond.MD2");

// Material and texture ids of the quad (created by cAIQuad::MakeModel, freed by ShutDownObject).
// GLOBAL: LEGORACERS2 0x679bc4
short cAIQuad::MaterialIndex;

// GLOBAL: LEGORACERS2 0x679c44
short cAIQuad::BitMapNum;

// FUNCTION: LEGORACERS2 0x4b57f0
cAIQuad::cAIQuad(sInitAIQuad* p_desc) : cObject(tGeneral, p_desc, 0), m_pModel(0)
{
}

// FUNCTION: LEGORACERS2 0x4b5880
void cAIQuad::InitialiseObject()
{
	if (cApplication::GetApp()->IsEditor()) {
		sInitAIQuad* desc = (sInitAIQuad*) pDesc;
		for (int i = 0; i < 4; i++) {
			(Vector&) m_Corners[i] = desc->m_Corners[i];
		}

		m_Centre = desc->m_Centre;
		m_pModel = 0;
		CreateRenderObject(DummyFilename2, &Vector(0.0f, 0.0f, 0.0f), &DefaultOrientation, 1);
		m_pModel = new cModel;
		MakeModel();
		pRenderObject->pModel = m_pModel;
	}

	cObject::InitialiseObject();

	sInitAIQuad* desc = (sInitAIQuad*) pDesc;
	for (int i = 0; i < 4; i++) {
		(Vector&) m_Corners[i] = desc->m_Corners[i];
	}

	m_Centre = desc->m_Centre;
	if (desc->m_SpeedPercent == 1) {
		desc->m_SpeedPercent = 100;
	}
}

// FUNCTION: LEGORACERS2 0x4b59f0
void cAIQuad::ShutDownObject()
{
	if (cApplication::GetApp()->IsEditor() && pRenderObject) {
		pRenderObject->ShutDown();
		DeleteRenderObject();
		gpRenderer->UnloadMaterial(cAIQuad::MaterialIndex);
		gpRenderer->UnloadTexture(cAIQuad::BitMapNum, 1);
	}

	cObject::ShutDownObject();
}

// SYNTHETIC: LEGORACERS2 0x4b5860
// cAIQuad::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4b5a50
cAIQuad::~cAIQuad()
{
}

// 10000.0f, the radius of the generated models (also Splines.cpp); defined after its users so that
// it is loaded, not folded, as in the original.

// FUNCTION: LEGORACERS2 0x4b5a60
void cAIQuad::MakeModel()
{
	cShadeProps material;
	material.m_Diffuse = cRGBA(255, 255, 255, 255);
	material.m_Ambient = cRGBA(255, 255, 255, 255);
	material.m_Specular = cRGBA(255, 255, 255, 255);
	material.m_Emissive = 0.8f;
	material.m_Power = 0.2f;
	material.m_Opacity = 0.0f;
	material.m_Blend = tNotTransparent;
	cAIQuad::MaterialIndex = gpRenderer->LoadMaterial(material, 1);
	cAIQuad::BitMapNum = gpRenderer->LoadTexture("Game Data\\Editor Only\\Common\\Textures\\AI.tga", tMapTypeBase, -1, 1, 1);

	m_pModel->ModelID = 0x314c444d; // "MDL1"
	m_pModel->SetNumGroups(1);
	m_pModel->pDetailLevels[0].NumRenderGroups = 1;
	m_pModel->pDetailLevels[0].pRenderGroups = new cRenderGroup[1];
	m_pModel->pDetailLevels[0].pRenderGroups[0].SetMaterial(cAIQuad::MaterialIndex);
	m_pModel->pDetailLevels[0].pRenderGroups[0].GetTextureBlends()->Reset(1);
	m_pModel->pDetailLevels[0].pRenderGroups[0].GetTextureBlends()->AddLayer(0, cAIQuad::BitMapNum, 0, 0);
	m_pModel->pDetailLevels[0].pRenderGroups[0].SetNumPrims(4);
	m_pModel->pDetailLevels[0].pRenderGroups[0].SetNumVertices(4);
	cRenderGroup* mesh = m_pModel->pDetailLevels[0].pRenderGroups;
	mesh->SetVertices(gpRenderer->CreateVertexBuffer(0xb, mesh->GetNumVertices(), 1, 0));

	cSourceVertexBuffer source(0xb, 4, 1, 4);

	Vector up;
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;

	source.SetVector(0, m_Corners[0]);
	source.SetNormal(0, up);
	source.SetTextureCoord(0, sPoint(0.0f, 0.0f));

	source.SetVector(1, m_Corners[1]);
	source.SetNormal(1, up);
	source.SetTextureCoord(1, sPoint(1.0f, 0.0f));

	source.SetVector(2, m_Corners[2]);
	source.SetNormal(2, up);
	source.SetTextureCoord(2, sPoint(1.0f, 1.0f));

	source.SetVector(3, m_Corners[3]);
	source.SetNormal(3, up);
	source.SetTextureCoord(3, sPoint(0.0f, 1.0f));

	(m_pModel->pDetailLevels[0].pRenderGroups[0].GetVertices())->AddVertices(source, 0);
	m_pModel->SetRadius(cModel::MAX_RADIUS);

	cRenderGroup* mesh2 = m_pModel->pDetailLevels[0].pRenderGroups;
	int numIndices = mesh2->GetNumIndices(tTriangleListPrimitive);
	mesh2->SetIndices(gpRenderer->CreatePrimitiveBuffer(tTriangleListPrimitive, numIndices));
	if (m_pModel->pDetailLevels[0].pRenderGroups[0].OpenIndices(m_pModel->pDetailLevels[0].pRenderGroups[0].GetNumIndices(tTriangleListPrimitive), 1) == 1) {
		// Four triangles: both windings of the two triangles of the quad.
		unsigned short indices[12] = {0, 1, 2, 0, 2, 1, 0, 2, 3, 0, 3, 2};
		m_pModel->pDetailLevels[0].pRenderGroups[0].GetIndices()->AddIndices(indices, 12);
		m_pModel->pDetailLevels[0].pRenderGroups[0].GetIndices()->Close(1, 1);
	}
}

// ---------------------------------------------------------------------------
// cAISupervisor
// ---------------------------------------------------------------------------

// FUNCTION: LEGORACERS2 0x4b5ff0
cAISupervisor::cAISupervisor(sInitAISupervisor* p_desc)
	: cObject(tGeneralM1, p_desc, 0), m_Count(p_desc->m_Count), m_TrackMode(p_desc->m_TrackMode), m_Difficulty(p_desc->m_Difficulty), m_AgentLimit(p_desc->m_AgentLimit), m_AgentCount(0)
{
}

// FUNCTION: LEGORACERS2 0x4b6060
void cAISupervisor::InitialiseObject()
{
	cObject::InitialiseObject();
	sInitAISupervisor* desc = (sInitAISupervisor*) pDesc;
	m_Count = desc->m_Count;
	m_TrackMode = desc->m_TrackMode;
	m_Difficulty = desc->m_Difficulty;
	m_AgentLimit = desc->m_AgentLimit;
	m_AgentCount = 0;

	int i;
	for (i = 0; i < 0x20; i++) {
		m_Agents[i] = 0;
	}

	for (i = 0; i < 0x100; i++) {
		m_Sections[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4047a0 FOLDED
int cAISupervisor::UpdateObject(float p_time)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x4b60c0
void cAISupervisor::RegisterAISection(cAISection* p_section)
{
	m_Sections[p_section->m_Index - 1] = p_section;
}

// FUNCTION: LEGORACERS2 0x4b60d0
cObject* cAISupervisor::RegisterObject(cGeneralMobile* p_car, String24 p_className, int p_extra)
{
	sInitCObject desc(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
	desc.ObjName = p_className;
	cObject* object = g_objectFactoryList.ObjectFactory(p_className, 0x34, &desc, 1);
	m_Agents[m_AgentCount] = (cAIObject*) object;
	m_Agents[m_AgentCount]->m_pSupervisor = this;
	m_Agents[m_AgentCount]->m_pCar = p_car;
	m_Agents[m_AgentCount]->m_RegisterFlag = p_extra;
	m_AgentCount++;
	return m_Agents[m_AgentCount - 1];
}

// FUNCTION: LEGORACERS2 0x4b61b0
void cAISupervisor::ChangeRegisteredObject(cGeneralMobile* p_car, cGeneralMobile* p_newCar)
{
	cAIObject* agent = GetAIObject(p_car);
	if (agent) {
		agent->m_pCar = p_newCar;
		sAINear* entry = agent->m_Near;
		for (; entry != &agent->m_Near[32]; entry++) {
			entry->m_Dist = 0.0f;
			entry->m_Dot = 0.0f;
			entry->m_pBody = 0;
		}

		agent->m_NearCount = 0;
	}
}

// Empty in the PC build. The linker kept one copy of this `ret 8` body for every identical function; that copy sits
// in the weapon pickup unit (also cGeneralMobileReplayChecker::DoMobileReplayCheck and two ProcessMessage slots).
// FUNCTION: LEGORACERS2 0x489970 FOLDED
void cAISupervisor::SetAIObjectSleeping(cGeneralMobile*, int)
{
}

// FUNCTION: LEGORACERS2 0x4b61f0
cAIObject* cAISupervisor::GetAIObject(cGeneralMobile* p_car)
{
	cAIObject* result = 0;
	int i = 0;
	cAIObject** agent = m_Agents;
	for (; i < 0x20; i++, agent++) {
		cAIObject* candidate = *agent;
		if (candidate && candidate->m_pCar == p_car) {
			result = m_Agents[i];
			break;
		}
	}

	return result;
}

// Each difference is an in-place `-=` on a named copy: that keeps the original's store of the last component.
// FUNCTION: LEGORACERS2 0x4b6230
void cAISupervisor::FindNextPoint(cAISection** p_section, int* p_quad, const Vector& p_pos, Vector& p_dir, int p_forward, int p_a6, cGeneralMobile* p_a7)
{
	int quad = *p_quad;
	cAISection* section = *p_section;
	int steps = 0;
	cAISection* lastSection;
	int lastQuad;

	do {
		lastQuad = quad;
		lastSection = section;
		if (p_forward) {
			if (quad == 7) {
				AdvanceSection(section, p_pos, p_dir, 1, p_a6, p_a7);
				quad = 0;
			}
			else {
				quad++;
			}
		}
		else if (quad == 0) {
			AdvanceSection(section, p_pos, p_dir, 0, p_a6, p_a7);
			quad = 7;
		}
		else {
			quad--;
		}

		sAIQuadRec* rec = &lastSection->m_Quads[lastQuad];
		float width = rec->m_Width0;
		if (width > rec->m_Width1) {
			width = rec->m_Width1;
		}

		Vector d = p_pos;
		d -= rec->m_Pos;
		float distSq = d.GetLengthSquared();
		if (distSq > width * width + 40.0f) {
			// past the quad's reach: stop stepping once the next quad is no nearer
			sAIQuadRec* next = &section->m_Quads[quad];
			Vector e = p_pos;
			e -= next->m_Pos;
			float nextSq = e.GetLengthSquared();
			if (nextSq < distSq) {
				continue;
			}
		}

		Vector t = rec->m_Dir;
		if (!p_forward) {
			t *= -1.0f;
		}

		// written out: the x87 term order depends on these operand orders
		if ((t.y * d.y + t.z * d.z) + d.x * t.x < 0.0f) { // PORT: grouped as the original
			break;
		}

		steps++;
	} while (steps < 100);

	*p_section = lastSection;
	*p_quad = lastQuad;
}

// FUNCTION: LEGORACERS2 0x4b6450
void cAISupervisor::AdvanceSection(cAISection*& p_section, const Vector& p_pos, Vector& p_dir, int p_forward, int p_flag, cGeneralMobile* p_agent)
{
	int agentSection = 0;
	int* list;
	int n;
	int i;

	if (p_forward != 0) {
		list = p_section->m_Next;
		for (n = 0; n < 8; n++) {
			if (p_section->m_Next[n] == 0) {
				break;
			}
		}

		if (n < 2) {
			p_section = m_Sections[list[0] - 1];
			return;
		}
	}
	else {
		list = p_section->m_Prev;
		for (n = 0; n < 8; n++) {
			if (p_section->m_Prev[n] == 0) {
				break;
			}
		}

		if (n < 2) {
			p_section = m_Sections[list[0] - 1];
			return;
		}
	}

	for (i = 0; i < 8; i++) {
		m_Scratch[i] = -1.0f;
	}

	if (p_agent == 0) {
		for (i = 0; i < 8; i++) {
			if (list[i] != 0) {
				cAISection* candidate = m_Sections[list[i] - 1];
				p_dir.Normalise();
				Vector dir;
				float x;
				float z;
				if (p_forward != 0) {
					dir = candidate->m_Quads[0].m_Dir;
					x = dir.x;
					z = dir.z;
				}
				else {
					dir = candidate->m_Quads[7].m_Dir;
					x = -dir.x;
					z = -dir.z;
				}

				float dot = x * p_dir.x + (dir.y * p_dir.y + z * p_dir.z);
				if (dot < 0.0f) {
					dot = 0.0f;
				}

				dot = 1.0f - dot;
				if (dot < 0.0f) {
					dot = 0.0f;
				}
				else if (dot > 1.0f) {
					dot = 1.0f;
				}

				m_Scratch[i] = dot;
				if (candidate->m_Shortcut != 0 && agentSection == 0) {
					agentSection = list[i];
					m_Scratch[i] = 10000.0f;
				}
			}
		}
	}
	else {
		cAIObject* agent = GetAIObject(p_agent);
		if (agent) {
			cAISection* target = agent->m_pSection;
			for (i = 0; i < 8; i++) {
				if (list[i] != 0) {
					cAISection* candidate = m_Sections[list[i] - 1];
					m_Scratch[i] = (float) RecurseDistToSection(candidate, target, 0, 0);
				}
			}
		}
	}

	int bestIndex;
	if (agentSection != 0 && p_flag != 0) {
		bestIndex = agentSection;
	}
	else {
		float best = m_Scratch[0];
		bestIndex = list[0];
		for (i = 1; i < 8; i++) {
			if (m_Scratch[i] >= 0.0f && m_Scratch[i] < best) {
				best = m_Scratch[i];
				bestIndex = list[i];
			}
		}
	}

	p_section = m_Sections[bestIndex - 1];
}

// FUNCTION: LEGORACERS2 0x4b66f0
int cAISupervisor::RecurseDistToSection(cAISection* p_from, cAISection* p_to, int p_dist, int p_depth)
{
	if (p_from == p_to) {
		return p_dist;
	}

	int scores[8];
	cAISection* section = p_from;
	int dist = p_dist;
	while (1) {
		int n;
		for (n = 0; n < 8; n++) {
			if (section->m_Next[n] == 0) {
				break;
			}
		}

		if (n < 2) {
			dist++;
			if (section == p_to) {
				return dist;
			}

			section = m_Sections[section->m_Next[0] - 1];
			if (section == p_from) {
				return 10000;
			}
		}
		else {
			if (dist > 10 || p_depth > 2) {
				return 10000;
			}

			int i;
			for (i = 0; i < 8; i++) {
				int index = section->m_Next[i] - 1;
				if (index >= 0) {
					scores[i] = RecurseDistToSection(m_Sections[index], p_to, dist, p_depth + 1);
				}
				else {
					scores[i] = 10000;
				}
			}

			int best = 10000;
			for (i = 0; i < 8; i++) {
				if (scores[i] < best) {
					best = scores[i];
				}
			}

			return best;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b67f0
void cAISupervisor::GetAverageCurve(cAISection** p_section, int* p_quad, const Vector& p_pos, int p_forward, Vector& p_out, int p_a6, Vector p_dir)
{
	cAISection* section = *p_section;
	int quad = *p_quad;
	Vector sum(0.0f, 0.0f, 0.0f);
	sum += section->m_Quads[quad].m_Dir;
	for (int i = 4; i != 0; i--) {
		if (p_forward != 0) {
			if (quad == 7) {
				AdvanceSection(section, p_pos, p_dir, 1, p_a6, 0);
				quad = 0;
			}
			else {
				quad++;
			}
		}
		else {
			if (quad == 0) {
				AdvanceSection(section, p_pos, p_dir, 0, p_a6, 0);
				quad = 7;
			}
			else {
				quad--;
			}
		}

		Vector dir = section->m_Quads[quad].m_Dir;
		sum += dir;
	}

	sum *= 1.0f / 5.0f; // PORT: times the reciprocal, as VC6 compiled the division
	if (p_forward == 0) {
		sum.x = -sum.x;
		sum.z = -sum.z;
	}

	p_out = sum;
}

// FUNCTION: LEGORACERS2 0x4b6930
void cAISupervisor::FindWhereIAm(cAISection** p_section, int* p_quad, const Vector& p_pos)
{
	cAISection* section = *p_section;
	int quad = *p_quad;
	float bestDistSq = p_pos.DistanceSquared(section->m_Quads[quad].m_Pos);
	for (int i = 0; i < m_Count; i++) {
		cAISection* candidate = m_Sections[i];
		for (int j = 0; j < 8; j++) {
			float distSq = p_pos.DistanceSquared(candidate->m_Quads[j].m_Pos);
			if (distSq < bestDistSq) {
				bestDistSq = distSq;
				quad = j;
				section = candidate;
			}
		}
	}

	*p_section = section;
	*p_quad = quad;
}

// FUNCTION: LEGORACERS2 0x4b6a60
int cAISupervisor::IsPointInFront(cAISection* p_fromSection, int p_quadA, cAISection* p_toSection, int p_quadB, int p_unused, int p_flag)
{
	if (m_Count <= 2) {
		return 1;
	}

	if (p_fromSection == p_toSection) {
		return p_quadB >= p_quadA;
	}

	int relation = -1;
	int* link = p_fromSection->m_Next;
	int i = 8;
	do {
		if (*link == p_toSection->m_Index) {
			relation = 0;
		}

		link++;
		i--;
	} while (i != 0);

	link = p_fromSection->m_Prev;
	i = 8;
	do {
		if (*link == p_toSection->m_Index) {
			relation = 1;
		}

		link++;
		i--;
	} while (i != 0);

	if (relation != -1) {
		return relation == 0;
	}

	int forward = RecurseIPIFForward(p_fromSection, p_toSection, 0);
	int backward = RecurseIPIFBackward(p_fromSection, p_toSection, 0);
	if (forward == 9 && backward == 9) {
		return p_flag == 0;
	}

	return forward <= backward;
}

// FUNCTION: LEGORACERS2 0x4b6b30
int cAISupervisor::RecurseIPIFForward(cAISection* p_from, cAISection* p_to, int p_depth)
{
	int result = -1;
	int* list = p_from->m_Next;
	int i;
	for (i = 0; i < 8; i++) {
		if (list[i] == p_to->m_Index) {
			result = 0;
		}
	}

	if (result == 0) {
		return p_depth;
	}

	if (p_depth == 5) {
		return 9;
	}

	for (i = 0; i < 8; i++) {
		if (list[i] != 0) {
			cAISection* section = m_Sections[list[i] - 1];
			result = RecurseIPIFForward(section, p_to, p_depth + 1);
			if (result != 9) {
				break;
			}
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x4b6bc0
int cAISupervisor::RecurseIPIFBackward(cAISection* p_from, cAISection* p_to, int p_depth)
{
	int result = -1;
	int* list = p_from->m_Prev;
	int i;
	for (i = 0; i < 8; i++) {
		if (list[i] == p_to->m_Index) {
			result = 1;
		}
	}

	if (result == 1) {
		return p_depth;
	}

	if (p_depth == 5) {
		return 9;
	}

	for (i = 0; i < 8; i++) {
		if (list[i] != 0) {
			cAISection* section = m_Sections[list[i] - 1];
			result = RecurseIPIFBackward(section, p_to, p_depth + 1);
			if (result != 9) {
				break;
			}
		}
	}

	return result;
}

// ---------------------------------------------------------------------------
// Factories (static initialisers 0x4b6c50 / 0x4b6c60 ...: see the globals above)
// ---------------------------------------------------------------------------

// GLOBAL: LEGORACERS2 0x679c28
cRegisterAISupervisor RegisterAISupervisor = cRegisterAISupervisor("cAISupervisor");

// GLOBAL: LEGORACERS2 0x679c08
cRegisterAISection RegisterAISection = cRegisterAISection("cAISection");

// GLOBAL: LEGORACERS2 0x679ba8
cRegisterAIQuad RegisterAIQuad = cRegisterAIQuad("cAIQuad");

// GLOBAL: LEGORACERS2 0x679bc8
cRegisterKillSphere RegisterKillSphere = cRegisterKillSphere("cKillSphere");

// GLOBAL: LEGORACERS2 0x679b88
cRegisterKillBox RegisterKillBox = cRegisterKillBox("cKillBox");

// GLOBAL: LEGORACERS2 0x679be8
cRegisterKillSphereSupervisor RegisterKillSphereSupervisor = cRegisterKillSphereSupervisor("cKillSphereSupervisor");

// ---------------------------------------------------------------------------
// AI agent helpers (methods of the controller object, compiled in this unit)
// ---------------------------------------------------------------------------

// FUNCTION: LEGORACERS2 0x4b6fa0
void cAIObject::PerceiveEnvironment()
{
	Vector carPos = *m_pCar->GetPosition();
	cAtomPhysics* carBody = m_pCar->cObject::pPhysicsObject;

	sAINear* end = &m_Near[32];
	sAINear* entry = m_Near;
	for (; entry != end; entry++) {
		entry->m_Dist = 0.0f;
		entry->m_Dot = 0.0f;
		entry->m_pBody = 0;
	}

	m_NearCount = 0;
	cObjectList::GetpObjList();
	entry = m_Near;
	cObject** list = cObjectList::ppMainpCollidableList;
	for (int n = cObjectList::NumCollidableObjects; n > 0; n--, list++) {
		cObject* object = *list;
		cAtomPhysics* body = object->pPhysicsObject;
		if (body && (unsigned char) object->GetControl().GetAIData() != tAIDataIgnored && object->pRenderObject && body != carBody &&
			body->GetpParentPhysics() != carBody) {
			Vector offset = *body->GetPosition();
			offset -= carPos;
			float distSq = offset.GetLengthSquared();
			if (distSq <= m_RadiusSq) {
				entry->m_pBody = body;
				entry->m_Dist = sqrtf(distSq);
				m_NearCount++;
				entry++;
				if (m_NearCount >= 0x20) {
					break;
				}
			}
		}
	}

	Matrix* matrix = m_pCar->GetRotationMat();
	Vector forward;
	forward.x = matrix->Get(2);
	forward.y = matrix->Get(5);
	forward.z = matrix->Get(8);
	if (forward.x == 0.0f && forward.z == 0.0f) {
		forward = Vector(0.0f, 0.0f, 1.0f);
	}
	else {
		forward.Normalise();
	}

	int count = m_NearCount;
	if (count > 0) {
		sAINear* nearCar = m_Near;
		do {
			cAtomPhysics* body = nearCar->m_pBody;
			Vector offset = *body->GetPosition();
			offset -= carPos;
			if (offset.x == 0.0f && offset.z == 0.0f) {
				nearCar->m_Dot = 0.0f;
			}
			else {
				float dot = (offset.y * forward.y + offset.z * forward.z) + offset.x * forward.x;
				float length = sqrtf(offset.GetLengthSquared());
				dot = dot / length;
				if (dot > 1.0f) {
					dot = 1.0f;
				}
				else if (dot < -1.0f) {
					dot = -1.0f;
				}

				nearCar->m_Dot = dot;
			}

			nearCar++;
			count--;
		} while (count != 0);
	}
}

// FUNCTION: LEGORACERS2 0x4b7250
float cAIObject::ApproxCollisionPredict(Vector& p_target, float p_radius)
{
	float rhalf = p_radius * 0.5f;
	float chalf = m_pCar->cObject::Radius * 0.5f;
	float radius = rhalf + chalf;
	Vector offset = p_target;
	Vector* pos = m_pCar->GetPosition();
	offset.x = offset.x - pos->x;
	offset.y = offset.y - pos->y;
	offset.z = offset.z - pos->z;
	if (offset.x == 0.0f && offset.z == 0.0f) {
		return 255.0f;
	}

	Vector velocity = m_pCar->GetVel();
	if ((velocity.x == 0.0f && velocity.z == 0.0f) || velocity.Normalise() < 1.0f) {
		return 255.0f;
	}

	float dot = velocity.y * offset.y + velocity.z * offset.z + velocity.x * offset.x;
	float length = offset.Normalise();
	if (dot < 0.0f) {
		return 255.0f;
	}

	float lateralSq = length * length - dot * dot;
	if (lateralSq < 0.01f) {
		return 0.0f / radius;
	}

	return sqrtf(lateralSq) / radius;
}

// FUNCTION: LEGORACERS2 0x4b73d0
int cAIObject::FindQuadrant(const Vector& p_pos, const Vector& p_dir, const Vector& p_axis)
{
	float angle = g_pi * 0.0055555557f;
	angle *= 45.0f;
	Vector direction = p_pos;
	direction.Normalise();
	Vector left;
	Vector right;
	right = direction;
	left = direction;
	RotVectorAroundAnAxis(left, p_axis, angle, 0);
	RotVectorAroundAnAxis(right, p_axis, -angle, 0);
	float dotLeft = left.z * p_dir.z + left.y * p_dir.y + left.x * p_dir.x;
	float dotRight = right.z * p_dir.z + right.y * p_dir.y + right.x * p_dir.x;
	if (dotLeft > 0.0f) {
		if (dotRight > 0.0f) {
			return tAIQuadrantAhead;
		}

		if (dotRight < 0.0f) {
			return tAIQuadrantLeft;
		}
	}

	if (dotLeft < 0.0f) {
		if (dotRight < 0.0f) {
			return tAIQuadrantBehind;
		}

		if (dotRight > 0.0f) {
			return tAIQuadrantRight;
		}
	}

	return tAIQuadrantNone;
}

// STAND-IN, size fitted: PS2 cAISupervisor::ResetObject is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cAISupervisor::ResetObject(cGeneralMobile* p_object)
{
}
