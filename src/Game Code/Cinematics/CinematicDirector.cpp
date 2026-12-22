#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Cinematics/CinematicDirector.h"
#include "Game Code/Cinematics/CinematicOperator.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "Engine/Core/maths.h"

#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Game Code/Cinematics/CinematicCamera.h"

// Unit 0x45b890 - 0x45c230. Static initialisers: 2 pi (0x45b890/0x45b8a0) and g_cinematicManagerInit
// (0x45b8b0/0x45b8c0).

// Scripted Event List.cpp's 0x572de0).
// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x56f950
sInitCObject g_cinematicManagerInit = sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));

// GLOBAL: LEGORACERS2 0x56f988
cCinematicDirector* cCinematicDirector::m_pInstance;

// FUNCTION: LEGORACERS2 0x45b920
cCinematicDirector::cCinematicDirector()
	: cObject(tGeneral, &g_cinematicManagerInit, 0)
{
	m_pViewportState = new cCinematicDirectorImp;
	m_pViewportState->m_pGame = 0;
	m_pViewportState->m_CameraCount = 0;
}

// SYNTHETIC: LEGORACERS2 0x45b9b0
// cCinematicDirector::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x45b9d0
cCinematicDirector::~cCinematicDirector()
{
	delete m_pViewportState;
}

// FUNCTION: LEGORACERS2 0x45ba20
cCinematicDirector* cCinematicDirector::Instance()
{
	if (!cCinematicDirector::m_pInstance) {
		cCinematicDirector::m_pInstance = new cCinematicDirector;
		cCinematicDirector::m_pInstance->InitialiseObject();
		cCinematicDirector::m_pInstance->GetControl().SetNoAutoDelete(1);
	}

	return cCinematicDirector::m_pInstance;
}

// FUNCTION: LEGORACERS2 0x45ba70
void cCinematicDirector::Delete()
{
	if (cCinematicDirector::m_pInstance) {
		cCinematicDirector::m_pInstance->ShutDownObject();
		delete cCinematicDirector::m_pInstance;
		cCinematicDirector::m_pInstance = 0;
	}
}

// FUNCTION: LEGORACERS2 0x45baa0
void cCinematicDirector::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_pViewportState->m_pGame = new cCinematicGameInterfaceLR2;
		m_pViewportState->m_pGame->InitGameInterface();
		cCinematicOperator::m_pGame = m_pViewportState->m_pGame;
	}

	cObject::InitialiseObject();
	m_pViewportState->InitOperators();
	for (int i = 0; i < 16; i++) {
		m_pViewportState->m_Sorted[i] = &m_pViewportState->m_Entries[i];
	}
}

// FUNCTION: LEGORACERS2 0x45bb20
void cCinematicDirector::ShutDownObject()
{
	cObject::ShutDownObject();
	m_pViewportState->m_pGame->ShutdownGameInterface();
	delete m_pViewportState->m_pGame;
	m_pViewportState->m_pGame = 0;
}

// FUNCTION: LEGORACERS2 0x45bb60
void cCinematicDirector::RegisterCamera(cCinematicCamera* p_camera)
{
	if (m_pViewportState->m_CameraCount < 0x40) {
		m_pViewportState->m_Cameras[m_pViewportState->m_CameraCount] = p_camera;
		m_pViewportState->m_CameraCount++;
	}
}

// FUNCTION: LEGORACERS2 0x45bb90
void cCinematicDirectorImp::InitOperators()
{
	m_SlotCount = m_pGame->GetNumViewports();
	cCinematicOperator* slot = m_Slots;
	for (int i = 0; i < m_SlotCount; i++, slot++) {
		slot->m_pCamera = m_pGame->GetViewportCamera(i);
		slot->m_Entry = cCinematicOperator::m_ClearShot;
		slot->m_State = tViewportOff;
	}
}

// FUNCTION: LEGORACERS2 0x45bc10
void cCinematicDirector::SetViewportState(int p_slot, int p_mode)
{
	cCinematicOperator* slot = &m_pViewportState->m_Slots[p_slot];
	if (slot->m_State != p_mode) {
		slot->m_State = p_mode;
		if (!p_mode) {
			cObjectControl& flags = slot->m_pCamera->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
			flags.SetUpdateSleep(0);
			SetCameraFov(slot->m_pCamera, slot->m_BaseFov);
		}
		else {
			cObjectControl& flags = slot->m_pCamera->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
			slot->m_BaseFov = 100.0f;
			flags.SetUpdateSleep(1);
			slot->m_Entry = cCinematicOperator::m_ClearShot;
			slot->m_Entry.m_Kind = tShotNone;
			slot->m_FirstUpdate = 1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x45bca0
void cCinematicDirector::SetViewportReplaySpeed(int p_slot, float p_value)
{
	m_pViewportState->m_Slots[p_slot].m_ReplaySpeed = p_value;
}

// FUNCTION: LEGORACERS2 0x45bcc0
void cCinematicDirector::SetViewportShot(int p_slot, sCinematicShot& p_entry)
{
	m_pViewportState->m_Slots[p_slot].m_Entry = p_entry;
	m_pViewportState->m_Slots[p_slot].InitializeShot();
}

// FUNCTION: LEGORACERS2 0x45bcf0
int cCinematicDirector::UpdateObject(float p_time)
{
	cLocalView view; // PLUS
	int i;
	int result = 0;
	for (i = 0; i < m_pViewportState->m_SlotCount; i++) {
		switch (m_pViewportState->m_Slots[i].m_State) {
		case tViewportDirected:
			m_pViewportState->m_OnlyHigherPriority = 0;
			result = 1;
			switch (m_pViewportState->m_Slots[i].UpdateShot(p_time)) {
			case tShotMayChange:
				m_pViewportState->m_OnlyHigherPriority = 1;
			case tShotMustChange:
				m_pViewportState->SelectShot(i);
			}
			break;
		case tViewportExternal:
			result = 1;
			m_pViewportState->m_Slots[i].UpdateShot(p_time);
			break;
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x45bda0
int cCinematicDirectorImp::VerifyProposedShot(int p_slot, sCinematicShot* p_entry)
{
	if (m_Slots[p_slot].m_Entry.m_pCamera && m_Slots[p_slot].m_Entry.m_pCamera == p_entry->m_pCamera) {
		return 0;
	}

	return 1;
}

// Pick the camera that can see the followed object (and, when it moves, the point 1.5 s ahead of
// it) and is nearest to it. Stores the quantised distances of the winner (to the object / to the
// look-ahead point) in m_targetRange / m_aheadRange.
// FUNCTION: LEGORACERS2 0x45bdd0
cCinematicCamera* cCinematicDirectorImp::FindCameraForShot(sCinematicShot* p_entry)
{
	float bestDist = cCinematicCamera::MAX_DISTANCE_TO_CAMERA;
	float bestAhead = cCinematicCamera::MAX_DISTANCE_TO_CAMERA;
	cCinematicCamera* best = 0;
	cAtomPhysics* target = p_entry->m_pFollowTarget;

	for (int i = 0; i < m_CameraCount; i++) {
		Vector pos = *target->GetPosition();
		cCinematicCamera* camera = m_Cameras[i];
		if (!camera->CanFilmPosition(pos)) {
			continue;
		}
		Vector ahead;
		ahead.x = pos.x;
		ahead.y = pos.y;
		ahead.z = pos.z;
		if (target->IsMobile(0)) {
			// a mobile body is a cMobilePhysics
			ahead.x = ((cMobilePhysics*) target)->Vel.x * 1.5f + ahead.x;
			ahead.y = ((cMobilePhysics*) target)->Vel.y * 1.5f + ahead.y;
			ahead.z = ((cMobilePhysics*) target)->Vel.z * 1.5f + ahead.z;
			if (!camera->CanFilmPosition(ahead)) {
				continue;
			}
		}

		Vector c = camera->m_Position;
		float dx = c.x - pos.x;
		float dy = c.y - pos.y;
		float dz = c.z - pos.z;
		float dist = (dy * dy + dz * dz) + dx * dx; // PORT: grouped as the original
		if (dist < bestDist) {
			bestDist = dist;
			c = camera->m_Position;
			dx = c.x - ahead.x;
			dy = c.y - ahead.y;
			dz = c.z - ahead.z;
			best = camera;
			bestAhead = dx * dx + dy * dy + dz * dz;
		}
	}
	m_TargetRange = RangeForDistanceSquared(bestDist);
	m_AheadRange = RangeForDistanceSquared(bestAhead);
	return best;
}

// FUNCTION: LEGORACERS2 0x45bfb0
void cCinematicDirectorImp::SortShotList()
{
	if (m_SortedCount > 1) {
		for (int i = 1; i < m_SortedCount; i++) {
			sCinematicShot* key = m_Sorted[i];
			int j = i;
			for (; j > 0; j--) {
				if (key->m_Priority > m_Sorted[j - 1]->m_Priority) {
					m_Sorted[j] = m_Sorted[j - 1];
				}
				else {
					break;
				}
			}
			m_Sorted[j] = key;
		}
	}
}

// FUNCTION: LEGORACERS2 0x45c010
void cCinematicDirectorImp::SelectShot(int p_slot)
{
	m_SortedCount = m_pGame->BuildShotList(p_slot, 0x10, m_Entries);
	SortShotList();
	for (int i = 0; i < m_SortedCount; i++) {
		sCinematicShot* entry = m_Sorted[i];
		if (m_OnlyHigherPriority == 1 && entry->m_Priority <= m_Slots[p_slot].m_Entry.m_Priority) {
			return;
		}

		cCinematicCamera* camera = entry->m_pCamera;
		if (!camera) {
			camera = FindCameraForShot(entry);
		}
		if (camera) {
			entry->m_pCamera = camera;
			SetShotParameters(entry);
			if (VerifyProposedShot(p_slot, entry)) {
				m_Slots[p_slot].m_Entry = *entry;
				m_Slots[p_slot].InitializeShot();
				return;
			}
		}

		if (entry->m_Priority == 10 || entry->m_Priority == 8) {
			break;
		}
	}

	if (!m_OnlyHigherPriority || m_Sorted[0]->m_Priority == 10) {
		SelectObjectBoundShot(p_slot);
	}
}

// FUNCTION: LEGORACERS2 0x45c100
void cCinematicDirectorImp::SelectObjectBoundShot(int p_slot)
{
	sCinematicShot* entry = &m_Slots[p_slot].m_Entry;
	if (entry->m_Kind != tShotObjectStatic) {
		*entry = cCinematicOperator::m_ClearShot;
		entry->m_pLookAtTarget = m_Sorted[0]->m_pFollowTarget;
		entry->m_Kind = tShotObjectStatic;
		entry->m_ZoomMode = tZoomDefault;
		entry->m_minDuration = 1.5f;
		entry->m_maxDuration = 3.4028235e38f;
		m_Slots[p_slot].InitializeShot();
	}
}

// FUNCTION: LEGORACERS2 0x45c160
void cCinematicDirectorImp::SetShotParameters(sCinematicShot* p_entry)
{
	static int s_table[3][3] = {{tZoomFixedSize, tZoomFixedSize, tZoomFixedSize},
		{tZoomFixedSize, tZoomFixedSize, tZoomFixedSize}, {tZoomFixedSize, tZoomFixedSize, tZoomFixedSize}};

	if (p_entry->m_Kind != tShotNone) {
		if (p_entry->m_Kind == tShotPathObject) {
			p_entry->m_ZoomMode = tZoomDefault;
		}
		return;
	}

	cCinematicSpline* spline = p_entry->m_pCamera->GetSpline();
	if (spline) {
		p_entry->m_pSpline = spline;
		p_entry->m_Kind = tShotPathObject;
		p_entry->m_ZoomMode = tZoomDefault;
		return;
	}

	p_entry->m_Kind = tShotFixedObject;
	if (p_entry->m_ZoomMode == tZoomNone) {
		p_entry->m_ZoomMode = s_table[m_TargetRange][m_AheadRange];
	}
}

// FUNCTION: LEGORACERS2 0x45c1d0
int cCinematicDirectorImp::RangeForDistanceSquared(float p_value)
{
	if (cCinematicCamera::MAX_DISTANCE_TO_CAMERA * 0.6f > p_value) {
		return 0;
	}

	float range = cCinematicCamera::MAX_DISTANCE_TO_CAMERA;
	if (range * 0.85f > p_value) {
		return 1;
	}

	return 2;
}

// FUNCTION: LEGORACERS2 0x45c210
int cCinematicDirector::GetViewportState(int p_slot) const
{
	return m_pViewportState->m_Slots[p_slot].m_State;
}
