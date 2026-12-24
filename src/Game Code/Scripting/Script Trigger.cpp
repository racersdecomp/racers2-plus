#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Objects/Plus Plane.h" // PLUS
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Scripting/Script Trigger.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Scripting/Scripted Events.h"
#include "Engine/Input/Control Generic.h"
#include "Game Code/Front End/Secondary Manager.h"
#include "Game Code/Front End/Secondaries.h"

// Static initialisers: 0x47e7e0 (2 pi, maths.h), 0x47e800 (NoName), 0x47e820, 0x47e850,
// 0x47e880 and 0x47e8b0 (the derived floats below), 0x47ede0 (the factory).

// GLOBAL: LEGORACERS2 0x533258
const float g_triggerCoolDownTime = 3.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53325c
const float g_triggerMarkerHeight = 3.0f; // UNSURE-NAME

// FUNCTION: LEGORACERS2 0x47e8d0
cScriptTrigger::cScriptTrigger(sInitScriptTrigger* p_desc)
	: cObject(tGeneralP2, p_desc, 0), m_Pos(p_desc->m_Pos), m_RadiusSq(p_desc->m_Radius * p_desc->m_Radius),
	  m_Name1(p_desc->m_Name1), m_Name2(p_desc->m_Name2), m_pActive(0), m_State(tTriggerStateWaiting), m_Enabled(p_desc->m_Enabled),
	  m_ShowMarker(0)
{
	GetControl().SetRenderSleep(0);
	GetControl().SetPhysicsSleep(1);

	if (m_RadiusSq < 0.1f) {
		m_Enabled = 0;
	}

	GetControl().SetUpdateSleep(m_Enabled == 0);
}

// FUNCTION: LEGORACERS2 0x47e9d0
void cScriptTrigger::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_pCutscene1 = cEventList::Create(m_Name1);
		if (!m_pCutscene1->HasValidTriggerObject()) {
			m_Enabled = 0;
		}

		m_pCutscene2 = cEventList::Create(m_Name2);
	}

	cObject::InitialiseObject();
	GetControl().SetPhysicsSleep(1);

	GetControl().SetRenderSleep(0);
	GetControl().SetUpdateSleep(m_Enabled == 0);
}

// FUNCTION: LEGORACERS2 0x47ea80
void cScriptTrigger::ShutDownObject()
{
	cObject::ShutDownObject();
	cEventList::Destroy(m_Name2);
	cEventList::Destroy(m_Name1);
}

// FUNCTION: LEGORACERS2 0x47eab0
int cScriptTrigger::UpdateObject(float p_dt)
{
	int result = 0;
	cTriggerManager* marker = cTriggerManager::Instance();
	if (marker->m_PlayerActive != 0 && cEventList::m_bAnyScriptActive == 0 && GetSecondaryManager()->SecState == tSSSleep) {
		cLegoRacer* player = (cLegoRacer*) marker->m_pPlayer;
		int inside = 1;
		if (player->m_RacerControl != tRacerControlHuman) {
			return 0;
		}

		if (player->m_RacerType != tRacerTypeNormal) {
			return 0;
		}

		cGeneralMobile* object = player->m_pCurrentMobile;
		Vector mine = m_Pos;
		Vector* pos = object->GetPosition();
		float dx = mine.x - pos->x;
		float dy = mine.y - pos->y;
		float dz = mine.z - pos->z;
		if (!(((dy * dy) + (dz * dz)) + (dx * dx) < m_RadiusSq) || PlusPlane::Flying()) { // PORT: grouped as the original. PLUS: the talk button is the pilot's
			inside = 0;
		}

		cObject* target;
		switch (m_State) {
		case tTriggerStateWaiting:
			m_ShowMarker = 0;
			target = (cObject*) m_pCutscene1->GetTriggerObject();
			if (inside != 0 && target->IsVisible() != 0) {
				cControlData input;
				gpControlInterface->ReadController((cObject*) player, input, 0, 1);
				if (input.m_Buttons[1] & 0x20) {
					Activate();
					result = 1;
				}
				else {
					m_ShowMarker = 1;
				}
			}

			break;
		case tTriggerStateRunning:
			if (m_pActive->IsRunning() == 0) {
				m_State = tTriggerStateCoolingDown;
				result = 1;
				m_Timer = 0;
			}

			break;
		case tTriggerStateCoolingDown:
			m_Timer = p_dt + m_Timer;
			if (m_Timer > g_triggerCoolDownTime) {
				m_State = tTriggerStateWaiting;
			}

			result = 1;
			break;
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x47ec70
void cScriptTrigger::Activate()
{
	cStoryManager* checker = gTheGameManager.pStoryManager;
	int arg = m_pCutscene1->m_StoryScript;
	void* player = cTriggerManager::Instance()->m_pPlayer;
	if (arg != 0) {
		if (checker->PlayStoryContinuationScript((eStoryScript) arg) != 0) {
			m_pCutscene1->Activate((cLegoRacer*) player, 1);
			m_State = tTriggerStateRunning;
			m_pActive = m_pCutscene1;
			return;
		}

		if (m_pCutscene2 != 0) {
			m_pCutscene2->Activate((cLegoRacer*) player, 1);
			m_State = tTriggerStateRunning;
			m_pActive = m_pCutscene2;
			return;
		}
	} else {
		m_pCutscene1->Activate((cLegoRacer*) player, 1);
		m_State = tTriggerStateRunning;
		m_pActive = m_pCutscene1;
	}
}

// FUNCTION: LEGORACERS2 0x47ed20
void cScriptTrigger::Render()
{
	if (m_ShowMarker != 0) {
		cTriggerManager* marker = cTriggerManager::Instance();
		cObjectControl& flags = marker->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		if ((flags.RenderSleep | flags.EditorSleepAll) == 0) {
			cObject* object = (cObject*) m_pCutscene1->GetTriggerObject();
			Vector pos = *object->pPhysicsObject->GetPosition();
			pos.y = g_triggerMarkerHeight + pos.y;
			cParticle* node = cTriggerManager::Instance()->m_pNode;
			node->GetPosition() = pos;
			cRenderer* renderer = gpRenderer;
			int light = renderer->GetZOrder(&pos);
			renderer = gpRenderer;
			renderer->Caches[1]->Add(tParticle, 0, node, light);
		}
	}
}

// GLOBAL: LEGORACERS2 0x572d20
cRegisterScriptTrigger gRegisterTrigger = cRegisterScriptTrigger("cScriptTrigger");

// GLOBAL: LEGORACERS2 0x54868c
cObjectFactory* pRegisterScriptTrigger = &gRegisterTrigger;

