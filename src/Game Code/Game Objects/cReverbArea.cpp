#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/cReverbArea.h"
#include "Engine/Render/Camera.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Objects/CheckPoint.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Game Control/Game Data.h"

// One bit, or all bits for 0xfc. PS2 multidef (cReverbArea.cpp); the call in cReverbGateway's constructor is a refused inline.
// FUNCTION: LEGORACERS2 0x43d260
inline cLayerMask::cLayerMask(unsigned char p_layer)
{
	unsigned int fill = 0;
	if (p_layer == 0xfc) {
		fill = 0xffffffff;
	}

	for (int i = 0; i < 8; i++) {
		Bits[i] = fill;
	}

	if (p_layer != 0xfc) {
		FlipLayer(p_layer);
	}
}

// The quad set-up is written in the constructor (PS2 inlines the constructor into MakeGameObj with no helper).
// The original inlines the three column Sets and both half-size scalings, and calls the normal's `*=` and every corner
// operator after it.

inline cReverbGateway::cReverbGateway(sObjectDesc* p_desc)
	: cObject(tGeneral, p_desc, 0), m_Pos(p_desc->m_Placement.Pos),
	  m_Mode(p_desc->m_Placement.SurfaceIndex),
	  m_RadiusSq(-1.0f)
{
	Matrix m;
	m = p_desc->m_Placement.Q;

	Vector c0;
	c0.Set(m.m[0][0], m.m[1][0], m.m[2][0]);
	float halfWidth = p_desc->m_Placement.CoF * 0.5f;
	c0.SetScaled(c0, halfWidth);
	Vector c1;
	c1.Set(m.m[0][1], m.m[1][1], m.m[2][1]);
	float halfHeight = p_desc->m_Placement.CoR * 0.5f;
	c1.SetScaled(c1, halfHeight);

	m_Normal.Set(m.m[0][2], m.m[1][2], m.m[2][2]);
	m_Normal *= -1.0f;

	m_Corners[0] = m_Pos;
	m_Corners[0] += c1;
	m_Corners[1] = m_Corners[0];
	m_Corners[0] -= c0;
	m_Corners[1] += c0;
	m_Corners[2] = m_Pos;
	m_Corners[2] -= c1;
	m_Corners[3] = m_Corners[2];
	m_Corners[2] += c0;
	m_Corners[3] -= c0;

	Vector t = m_Corners[0];
	t -= m_Pos;
	t *= 1.5f;
	m_RadiusSq = t.GetLengthSquared() + 5.0f;

	if (p_desc->ParentName.Name[0]) {
		unsigned char group = p_desc->State.LayerNumber;
		cReverbArea* area = (cReverbArea*) cObject::GetcObject(p_desc->ParentName, 1, &cLayerMask(group));
		area->m_Gateways[area->m_numGateways] = this;
		area->m_numGateways++;
	}
}

// VTABLE: LEGORACERS2 0x5311e8
class cRegisterReverbGateway : public cObjectFactory {
public:
	cRegisterReverbGateway(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43cf40
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sObjectDesc*) p_desc)->State.SetUpdateSleep(1);

		return new cReverbGateway((sObjectDesc*) p_desc);
	}
};


// Static initialisers: 0x43cd60/0x43cd70 (2 pi, from maths.h), 0x43cd80/0x43cd90, 0x43cda0/0x43cdb0
// and 0x43cdd0/0x43cde0 (Game Statics.h), 0x43cea0/0x43ceb0 (cReverbArea factory), 0x43cf10/0x43cf20
// (cReverbGateway factory), 0x43dcf0/0x43dd00 (cReverbInit factory).

// GLOBAL: LEGORACERS2 0x54225c
int gDefaultReverb = 1; // the default reverb effect

// FUNCTION: LEGORACERS2 0x43ce00
cReverbArea::cReverbArea(sInitReverbArea* p_desc)
	: cObject(tGeneral, p_desc, 0), m_ReverbParam0(p_desc->m_unk0x34), m_ReverbParam1(p_desc->m_unk0x38), m_Effect(p_desc->m_Effect),
	  m_BelowGroundFlag(p_desc->m_unk0x40), m_numGateways(0)
{
	cReverbAreaManager* manager = gTheGameManager.pReverbAreaManager;
	manager->m_Areas[manager->m_numAreas] = this;
	manager->m_numAreas++;
}

// SYNTHETIC: LEGORACERS2 0x43ce60
// cReverbArea::`scalar deleting destructor'

// GLOBAL: LEGORACERS2 0x56cd58
cRegisterReverbArea gRegisterReverbArea = cRegisterReverbArea("cReverbArea");
// GLOBAL: LEGORACERS2 0x542260
cObjectFactory* pRegisterReverbArea = &gRegisterReverbArea;

// GLOBAL: LEGORACERS2 0x56cd38
cRegisterReverbGateway gRegisterReverbGateway = cRegisterReverbGateway("cReverbGateway");
// GLOBAL: LEGORACERS2 0x542264
cObjectFactory* pRegisterReverbGateway = &gRegisterReverbGateway;

// 0x43d230 is maths.h's Vector::operator-= (its out-of-line copy lands here after its first caller above, like
// operator*= 0x43d1d0 and operator+= 0x43d200).

// SYNTHETIC: LEGORACERS2 0x43d290
// cReverbGateway::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x43d2d0
int cReverbGateway::IsCrossed(const Vector* p_start, const Vector* p_dir, const Vector* p_end, float* p_t)
{
	Vector d;

	if (m_Mode != tReverbGatewayNeverCrossed) {
		d = *p_start;
		d -= m_Pos;
		if (d.GetLengthSquared() <= m_RadiusSq) {
			Vector q;
			Vector e;
			Vector e1;

			e = m_Pos;
			e -= *p_start;
			float t0 = e.Dot(m_Normal);
			*p_t = t0;

			e1 = m_Pos;
			e1 -= *p_end;
			float t1 = e1.Dot(m_Normal);
			if (t1 != 0.0f) {
				int crossing = 1;
				if (t0 == 0.0f) {
					q = *p_start;
					*p_t = -t1;
				}
				else if ((t0 < 0.0f && t1 > 0.0f) || (t0 > 0.0f && t1 < 0.0f)) {
					t1 = t0 / p_dir->Dot(m_Normal);
					q = *p_start;
					q.AddScaled(*p_dir, t1);
				}
				else {
					crossing = 0;
				}

				if (crossing) {
					Vector* cur = &m_Corners[0];
					Vector* prev = &m_Corners[3];
					for (int i = 0; i < 4; prev = cur, i++, cur++) {
						Vector a;
						Vector b;
						Vector cross;
						a = *prev;
						a -= q;
						b = *cur;
						b -= q;
						cross.Cross(a, b);
						float side = cross.Dot(m_Normal);
						if (side < 0.0f) {
							return 0;
						}
					}

					return 1;
				}
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x43d5d0
int cReverbGateway::Contains(const Vector* p_pos)
{
	if (m_Mode == tReverbGatewayAlwaysInside) {
		return 1;
	}

	Vector offset = m_Pos;
	offset -= *p_pos;
	if (offset.Dot(m_Normal) < 0.0f) {
		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x43d660
int cReverbArea::Contains(const Vector* p_pos, int p_flag)
{
	if (m_BelowGroundFlag != p_flag) {
		return 0;
	}

	if (m_numGateways == 0) {
		return 0;
	}

	for (int i = 0; i < m_numGateways; i++) {
		if (!m_Gateways[i]->Contains(p_pos)) {
			return 0;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x43d6c0
int cReverbArea::IsCrossed(const Vector* p_start, const Vector* p_dir, const Vector* p_end, float* p_t)
{
	for (int i = 0; i < m_numGateways; i++) {
		if (m_Gateways[i]->IsCrossed(p_start, p_dir, p_end, p_t)) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x43d720
cReverbAreaManager::cReverbAreaManager(sInitCObject* p_desc) : cObject(tGeneralP4, p_desc, 0)
{
	Reset();
}

// FUNCTION: LEGORACERS2 0x43d750
void cReverbAreaManager::Reset()
{
	m_numAreas = 0;
	m_DefaultReverbParam0 = 0.0f;
	m_DefaultReverbParam1 = 0.0f;
	m_DefaultEffect = gDefaultReverb;

	for (int i = 0; i < 2; i++) {
		m_Current[i] = 0;
		m_Listeners[i] = 0;
	}

	m_CurrentEffect = gDefaultReverb;
	m_ListenerCut = 1;
	m_GraceFrames = 8;
}

// FUNCTION: LEGORACERS2 0x43d7b0
void cReverbAreaManager::SetDefaultsAndInitialise(int p_effect, float p_a, float p_b)
{
	m_DefaultEffect = p_effect;
	m_DefaultReverbParam0 = p_a;
	m_DefaultReverbParam1 = p_b;

	int count = cObjectList::GetpObjList()->GetNumWorldCameras();
	int i; // PORT: for-scope
	for (i = 0; i < count; i++) {
		m_Listeners[i] = cObjectList::GetpObjList()->GetWorldCamera(i);
	}

	for (i = 0; i < 2; i++) {
		m_Current[i] = 0;
	}

	m_GraceFrames = 8;
	m_ListenerCut = 1;
}

// FUNCTION: LEGORACERS2 0x43d830
int cReverbAreaManager::IsOutsideAllAreas(cCamera* p_listener)
{
	for (int i = 0; i < 2; i++) {
		if (!m_Listeners[i]) {
			return 0;
		}

		if (m_Listeners[i] == p_listener) {
			return m_Current[i] == 0;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x43d870
int cReverbAreaManager::CameraHasJumped(int p_index, Vector p_pos)
{
	p_pos -= m_LastPos[p_index];

	if (p_pos.GetLengthSquared() > 4.0f) {
		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x43d8d0
int cReverbAreaManager::UpdateObject(float p_time)
{
	if (gTheGameManager.GetGameState() < tGSFoyer) {
		return 0;
	}

	if (m_GraceFrames > 0) {
		m_GraceFrames--;
		if (m_GraceFrames != 0) {
			return 1;
		}

		m_ListenerCut = 1;
	}

	int count = cObjectList::GetpObjList()->GetNumWorldCameras();
	for (int i = 0; i < count; i++) {
		cCamera* listener = cObjectList::GetpObjList()->GetWorldCamera(i);
		const Vector* src = listener->GetPos();
		Vector pos = *src;
		if (m_ListenerCut == 0 && CameraHasJumped(i, *src) == 0) {
			Vector movement = pos;
			movement -= m_LastPos[i];
			int index = -1;
			float crossing = 0.0f;
			if (m_Current[i] != 0) {
				if (m_Current[i]->IsCrossed(&m_LastPos[i], &movement, &pos, &crossing)) {
				found:
					if (crossing > 0.0f) {
						if (index >= 0) {
							EnterArea(i, m_Areas[index]);
						}
					}
					else {
						LeaveArea(i, 0);
					}
				}
			}
			else {
				for (index = 0; index < m_numAreas; index++) {
					if (m_Areas[index]->IsCrossed(&m_LastPos[i], &movement, &pos, &crossing)) {
						goto found;
					}
				}
			}
		}
		else {
			SetReverbArea(i, pos);
		}

		m_LastPos[i] = pos;
	}

	m_ListenerCut = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x43dad0
void cReverbAreaManager::EnterArea(int p_index, cReverbArea* p_area)
{
	if (m_Current[p_index] != p_area) {
		m_Current[p_index] = p_area;

		if (p_index == 0 && gpRaceData->GameType != tGameTypeSplitScreen) {
			m_CurrentEffect = p_area->m_Effect;
			cSoundInterface::GetSoundSystem(1)->MasterSetReverb(m_Current[0]->m_ReverbParam0, m_Current[0]->m_ReverbParam1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x43db30
void cReverbAreaManager::LeaveArea(int p_index, int p_flag)
{
	if (p_flag != 0 || m_Current[p_index] != 0) {
		m_Current[p_index] = 0;

		if (p_flag != 0 || (p_index == 0 && gpRaceData->GameType != tGameTypeSplitScreen)) {
			m_CurrentEffect = m_DefaultEffect;
			cSoundInterface::GetSoundSystem(1)->MasterSetReverb(m_DefaultReverbParam0, m_DefaultReverbParam1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x43dba0
void cReverbAreaManager::EnterPauseMode()
{
	m_CurrentEffect = 1;
	cSoundInterface::GetSoundSystem(1)->MasterSetReverb(0, 0);
}

// FUNCTION: LEGORACERS2 0x43dbc0
void cReverbAreaManager::ExitPauseMode()
{
	cReverbArea* area = m_Current[0];
	if (area != 0) {
		m_Current[0] = 0;
		EnterArea(0, area);
	}
	else {
		LeaveArea(0, 1);
	}
}

// FUNCTION: LEGORACERS2 0x43dbf0
void cReverbAreaManager::SetReverbArea(int p_index, const Vector& p_pos)
{
	cReverbArea* area = GetReverbArea(p_pos);
	if (area == 0) {
		LeaveArea(p_index, 0);
		return;
	}

	EnterArea(p_index, area);
}

// FUNCTION: LEGORACERS2 0x43dc30
void cReverbAreaManager::ListenerHasCutToNewPosition()
{
	m_ListenerCut = 1;
}

// FUNCTION: LEGORACERS2 0x43dc40
cReverbArea* cReverbAreaManager::GetReverbArea(const Vector& p_pos)
{
	int flag;
	cTerrain2* partition = gpRaceData->m_pBaseTerrain;
	if (partition) {
		Vector support;
		Vector normal;
		partition->GetSupportPoint(p_pos, support, normal);
		if (p_pos.y < support.y) {
			flag = 1;
		}
		else {
			flag = 0;
		}
	}
	else {
		flag = 0;
	}

	cReverbArea* found = 0;
	for (int i = 0; i < m_numAreas; i++) {
		if (m_Areas[i]->Contains(&p_pos, flag)) {
			found = m_Areas[i];
			break;
		}
	}

	return found;
}

// FUNCTION: LEGORACERS2 0x43dcd0
int cSoundInterface::GetReverbType()
{
	if (gTheGameManager.pReverbAreaManager != 0) {
		return gTheGameManager.pReverbAreaManager->m_CurrentEffect;
	}

	return gDefaultReverb;
}

// GLOBAL: LEGORACERS2 0x56cd98
cRegisterReverbInit gRegisterReverbInit = cRegisterReverbInit("cReverbInit");
// GLOBAL: LEGORACERS2 0x542268
cObjectFactory* pRegisterReverbInit = &gRegisterReverbInit;

