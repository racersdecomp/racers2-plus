#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Overlay/hud.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Front End/Secondary Manager.h"
#include "Game Code/Front End/Menu Manager.h"
#include "Game Code/Scripting/Scripted Events.h"
#include "Game Code/Foyer/foyer.h"
#include "Engine/Animation/Anim Master.h"
#include "Game Code/Foyer/Hotspots.h"
#include "Game Code/Scripting/Script Trigger Manager.h"

#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Scripting/Script Parsing.h"
#include "Engine/Splines/SplineLinker.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Objects/GenMobile.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Engine/Core/Vec2.h"

#include <string.h>

// Views of other units forward inline to the real classes.
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Core/Memory.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Effects/Secondary Effects Manager.h"

// match-only GUARD-PAD (rules D35, D37): 18 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17;
};



// Compiler-generated: the maths.h 2 pi initialiser (0x47ee30/0x47ee40, 0x572f24), a "noname"
// String24 global (0x47ee50/0x47ee60), four float globals computed at start-up (0x47ee70 -
// 0x47ef10) and the static description below (0x47ef30/0x47ef40).

// Description the object is constructed with. (A macro only so that reccmp's GLOBAL parser sees
// the variable name last on the line.)
// GLOBAL: LEGORACERS2 0x572de0
static sInitCObject init = sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));

// GLOBAL: LEGORACERS2 0x5332d8
extern const float g_eventPreRollTime = 0.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5332dc
extern const float g_fastForwardDelay = 0.25f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5332e0
extern const float g_ffRampTime = 1.25f; // fast forward speed-up time. UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5332e4
extern const float g_ffMaxSpeed = 3.0f; // fast forward top speed. UNSURE-NAME

// At most 64 entries: this unit's start-up globals follow at 0x572f1c (Race Start.h RS_PowerOptimumTime), 0x572f20 and
// 0x572f24 (2 pi).
// GLOBAL: LEGORACERS2 0x572e1c
cEventList* cEventList::m_pEventTable[64];

// PS2 cEventList statics of Scripted Event List.cpp.
// GLOBAL: LEGORACERS2 0x572f28
char cEventList::m_Keyword[0x40]; // PS2 cEventList::m_Keyword; 0x572f68 is this unit's NoName

// The explicitly zero-initialised statics: they follow the hashed .bss walk in declaration order (rule D10).
// GLOBAL: LEGORACERS2 0x572f80
int cEventList::m_numLoaded = 0;

// GLOBAL: LEGORACERS2 0x572f84
char* cEventList::m_pBuffer = 0;

// GLOBAL: LEGORACERS2 0x572f88
char* cEventList::m_pCurrent = 0;

// GLOBAL: LEGORACERS2 0x572f8c
char* cEventList::m_pEnd = 0;

// GLOBAL: LEGORACERS2 0x572f90
float cEventList::m_TimeStamp = 0.0f;

// GLOBAL: LEGORACERS2 0x572f94
int cEventList::m_bAnyScriptActive = 0;

// FUNCTION: LEGORACERS2 0x47efa0
cEventList::cEventList(sFileName& p_name)
	: cObject(tGeneralM2, &init, 0), m_State(tEventListStateInactive), m_ValidTriggerObject(0), m_ActorCount(0), m_SoundCount(0),
	  m_numEvents(0), m_EndTime(0), m_CanCancel(1), m_FadeIn(1), m_HasCarPosition(0), m_HasFigPosition(0), m_SavePositions(0),
	  m_LinkerData(), m_Name(p_name), m_ScriptName("noname"), m_StoryScript(0), m_JumpPointWorld(0)
{
}

// SYNTHETIC: LEGORACERS2 0x47f080
// cEventList::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x47f0a0
cEventList::~cEventList()
{
}

// Initialise: create the 12 camera rigs and the two overlays, build the event list and prepare
// the events (events of type 2 after the others).
// FUNCTION: LEGORACERS2 0x47f0b0
void cEventList::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_pActors = new cScriptActor[12];

		// The guard of init.
		// static local at 0x572ddc (not a reccmp GLOBAL: D8)
		// ?$S23@?4??InitialiseObject@cEventList@@UAEXXZ@4EA

		// static local at 0x572d58 (not a reccmp GLOBAL: D8)
		// ?init@?4??InitialiseObject@cEventList@@UAEXXZ@4UsInitSplineLinker@@A
		static sInitSplineLinker init(sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
										String24(""), String24(""));

		int i;
		for (i = 0; i < 2; i++) {
			m_Overlays[i] = new cSplineLinker(&init);
			m_Overlays[i]->InitialiseObject();
			m_Overlays[i]->GetControl().SetUpdateSleep(1);
		}

		if (gpRaceData->AdventureMode != 0 || gTheGameManager.GetGameState() == tGSBonus) {
			Build();
		}

		for (i = 0; i < m_numEvents; i++) {
			if (m_Events[i]->m_Type != tEventTextBox) {
				m_Events[i]->Initialise();
			}
		}

		for (i = 0; i < m_numEvents; i++) {
			if (m_Events[i]->m_Type == tEventTextBox) {
				m_Events[i]->Initialise();
			}
		}

		cScriptActor* actor = m_pActors;
		int count = 12;
		do {
			actor->Initialise();
			actor++;
		} while (--count);
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x47f330
void cEventList::ShutDownObject()
{
	int i;

	cObject::ShutDownObject();

	for (i = 11; i >= 0; i--) {
		m_pActors[i].Shutdown();
	}

	for (i = m_numEvents - 1; i >= 0; i--) {
		m_Events[i]->Shutdown();
	}

	for (i = m_numEvents - 1; i >= 0; i--) {
		delete m_Events[i];
	}

	cSoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (i = m_SoundCount - 1; i >= 0; i--) {
		sound->SfxRemoveSound(m_Sounds[i].m_pSound);
	}

	for (i = 1; i >= 0; i--) {
		m_Overlays[i]->ShutDownObject();
		delete m_Overlays[i];
	}

	delete[] m_pActors;
}

// FUNCTION: LEGORACERS2 0x47f420
int cEventList::UpdateObject(float p_time)
{
	switch (m_State) {
	case tEventListStateStart:
		Start();
		m_State = tEventListStateActive;
		gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeIn, 0);
		return 1;
	case tEventListStateActive:
		return ProcessStateActive(p_time);
	case tEventListStateYesNo:
		return ProcessStateYesNo(p_time);
	case tEventListStateSparkyMenu:
		return ProcessStateSparkyMenu(p_time);
	default:
		return 0;
	}
}

// FUNCTION: LEGORACERS2 0x47f4b0
int cEventList::ProcessStateActive(float p_time)
{
	if (m_Time < 0.0f) {
		float time = p_time + m_Time;
		m_Time = time;
		if (time >= 0.0f) {
			if (m_SavePositions != 0) {
				Vector* pos = m_pRacer->GetPosition();
				m_SavedPosition = *pos;
				Quaternion* rot = m_pRacer->GetOrientation();
				m_SavedOrientation = *rot;
			}

			m_pRacer->SetPosition(m_pCarPosition->m_Pos, 0);
			m_pRacer->SetOrientation(m_pCarPosition->m_Rot, 0);
			m_pRacer->FreezePlayer(1);
			if (m_HasFigPosition != 0) {
				if (m_RacerMode != tRacerModeOnFoot) {
					((cLegoNormalRacer*) m_pRacer)->SetModeStanding();
				}

				cGeneralMobile* node = m_pRacer->GetCurrentMobile();
				node->SetPosition(m_pFigPosition->m_Pos);
				node->SetOrientation(m_pFigPosition->m_Rot);
				node->GetControl().SetPhysicsSleep(1);
			}

			gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeBlack, 0);
			m_State = tEventListStateStart;
			return 1;
		}
	}
	else {
		ProcessFastForward(p_time);
		m_Time = p_time + m_Time;
		UpdateActors(p_time);
		ExecutePendingEvents();
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x47f630
int cEventList::ProcessStateYesNo(float p_time)
{
	UpdateActors(p_time);
	cSecondaryManager* state = FUN_inline_SecondaryManager();
	if (state->IsYesNoSubMenuActive() == 0) {
		if (state->GetLastYesNoSubMenuResult() != 0) {
			m_State = tEventListStateActive;
			m_Result = tEventListResultYes;
		}
		else {
			m_Result = tEventListResultNo;
			DeActivate();
		}

		gTheGameManager.pNPCTextManager->SetTimerSpeed(1.0f);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x47f6a0
int cEventList::ProcessStateSparkyMenu(float p_time)
{
	UpdateActors(p_time);
	cSecondaryManager* manager = FUN_inline_SecondaryManager();
	if (manager->SecState != tSSMenu && manager->SecState != tSSLoad && manager->SecState != tSSSave) {
		m_State = tEventListStateActive;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x47f6e0
void cEventList::FlushPositionEvents()
{
	while (m_NextEvent < m_numEvents) {
		cScriptedEvent* event = m_Events[m_NextEvent];
		if (event->m_Type == tEventActorPosition) {
			event->Execute();
		}

		m_NextEvent++;
	}
}

// FUNCTION: LEGORACERS2 0x47f730
void cEventList::ExecutePendingEvents()
{
	if (m_Time <= m_EndTime) {
		while (m_NextEvent < m_numEvents) {
			cScriptedEvent* event = m_Events[m_NextEvent];
			if (event->m_Time > m_Time) {
				break;
			}

			event->Execute();
			m_NextEvent++;
		}

		if (m_CanCancel) {
			unsigned int buttons = FUN_inline_SecondaryManager()->pControls->ReadButtons() & 0x202;
			if (!buttons && !m_SkipArmed) {
				m_SkipArmed = 1;
			}
			else if (buttons && m_SkipArmed) {
				if (!m_Result) {
					m_Result = tEventListResultSkipped;
				}
				DeActivate();
			}
		}
	}
	else {
		while (m_NextEvent < m_numEvents) {
			cScriptedEvent* event = m_Events[m_NextEvent];
			m_NextEvent++;
			event->Execute();
		}
		DeActivate();
	}
}

// Case-insensitive name compare: both characters are read first, then upper-cased in place (the
// original loads both bytes before either test; a by-value upper-case helper loads the second later).
static inline int NameEq(const char* p_a, const char* p_b)
{
	for (int j = 0; j < 0x80; j++) {
		char a = p_a[j];
		char b = p_b[j];
		if (a >= 'a' && a <= 'z') {
			a &= 0xdf;
		}
		if (b >= 'a' && b <= 'z') {
			b &= 0xdf;
		}
		if (a != b) {
			return 0;
		}
		if (p_a[j] == 0) {
			break;
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x47f820
cEventList* cEventList::Create(sFileName& p_name)
{
	if (p_name.Name[0] == '\0') {
		return 0;
	}

	for (int i = 0; i < cEventList::m_numLoaded; i++) {
		if (NameEq(p_name.Name, cEventList::m_pEventTable[i]->m_Name.Name)) {
			return cEventList::m_pEventTable[i];
		}
	}

	cEventList* scene = new cEventList(p_name);
	scene->GetControl().SetNoAutoDelete(1);
	scene->InitialiseObject();
	scene->GetControl().SetUpdateSleep(1);

	cEventList::m_pEventTable[cEventList::m_numLoaded] = scene;
	cEventList::m_numLoaded++;
	return scene;
}

// FUNCTION: LEGORACERS2 0x47f910
void cEventList::Destroy(sFileName& p_name)
{
	if (p_name.Name[0] != '\0') {
		cEventList* scene = cEventList::m_pEventTable[cEventList::m_numLoaded - 1];
		if (!NameEq(p_name.Name, scene->m_Name.Name) && cMemorySystem::GetMemorySys()->m_EngineShutDown == 0) {
			return;
		}

		scene->ShutDownObject();
		delete scene;
		cEventList::m_numLoaded--;
	}
}

// FUNCTION: LEGORACERS2 0x47f990
cEventList* cEventList::GetEventList(const char* p_name)
{
	for (int i = 0; i < cEventList::m_numLoaded; i++) {
		if (strcmp(cEventList::m_pEventTable[i]->m_ScriptName.Name, p_name) == 0) {
			return cEventList::m_pEventTable[i];
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x47fa00
void cEventList::Activate(cLegoRacer* p_target, int p_a)
{
	if (m_JumpPointWorld != 0) {
		gTheGameManager.pFoyerManager->ActivateJumpPointScript(m_JumpPointWorld);
		return;
	}

	if (p_target->m_RacerType == 1) {
		m_State = tEventListStateActive;
		m_pRacer = p_target;
		m_RacerMode = p_target->m_Mode;
		m_NextEvent = 0;
		m_FastForwardState = tFastForwardOff;
		m_Result = 0;
		m_SkipArmed = 0;
		SetSpeed(1.0f);
		cLegoSkeleton* model = ((cLegoNormalRacer*) p_target)->m_pMiniFig->m_pBody;
		m_pActors->SetSkeleton(model);
		model->GetControl().SetPhysicsSleep(1);
		cCinematicDirector* state = cCinematicDirector::Instance();
		int viewport = gpRaceData->RacerData[m_pRacer->m_RacerID].Camera;
		m_ViewportState = state->GetViewportState(viewport);
		if (m_HasCarPosition != 0) {
			gTheGameManager.pHUDManager->SetHUDArrowEnabled(p_target, 0);
			float startTime;
			if (p_a != 0) {
				startTime = -1.0f / 30.0f;
			}
			else {
				startTime = -g_eventPreRollTime;
			}

			m_Time = startTime;
			p_target->SetIgnoreControllerInputs(1);
			p_target->StopPlayerMoving(1);
			p_target->BeginCutScene();
		}
		else {
			m_Time = 0;
			Start();
		}

		cTriggerManager::Instance()->GetControl().SetRenderSleep(1);
		gTheGameManager.pMenuManager->FinishMenu(1);
		gTheGameManager.pNPCTextManager->RemoveNPCText();
		cEventList::m_bAnyScriptActive = 1;
		GetControl().SetUpdateSleep(0);
	}
}

// FUNCTION: LEGORACERS2 0x47fb70
void cEventList::DeActivate()
{
	FlushPositionEvents();
	int player = gpRaceData->RacerData[m_pRacer->m_RacerID].Camera;
	cCinematicDirector::Instance()->SetViewportState(player, m_ViewportState);
	gTheGameManager.pNPCTextManager->RemoveNPCText();
	End();
	cSplineLinker** overlay = m_Overlays;
	for (int i = 2; i != 0; i--, overlay++) {
		(*overlay)->StopMotion();
	}

	if (m_pRacer->m_pCamera != 0) {
		m_pRacer->m_SnapCamera = 1;
	}

	SetSpeed(1.0f);
	if (m_HasCarPosition != 0) {
		m_pRacer->SetIgnoreControllerInputs(0);
		m_pRacer->StopPlayerMoving(0);
		m_pRacer->FreezePlayer(0);
		m_pRacer->EndCutScene();
		if (m_Result == tEventListResultSkipped || m_Result == tEventListResultNo || m_FadeIn != 0) {
			gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeIn, 0);
		}

		if (m_HasFigPosition != 0) {
			m_pRacer->GetCurrentMobile()->GetControl().SetPhysicsSleep(0);
			if (m_RacerMode != tRacerModeOnFoot) {
				((cLegoNormalRacer*) m_pRacer)->SetModeDriving();
			}
			else {
				OnFootHack(m_pRacer);
			}

			if (m_SavePositions != 0) {
				m_pRacer->SetPosition(m_SavedPosition, 1);
				m_pRacer->SetOrientation(m_SavedOrientation, 1);
			}
		}
	}

	gTheGameManager.pHUDManager->SetHUDArrowEnabled(m_pRacer, 1);
	cTriggerManager::Instance()->SetFFEffectEnabled(0);
	m_State = tEventListStateInactive;
	cTriggerManager::Instance()->GetControl().SetRenderSleep(0);
	cEventList::m_bAnyScriptActive = 0;
	GetControl().SetUpdateSleep(1);
}

// FUNCTION: LEGORACERS2 0x47fd10
void cEventList::Start()
{
	int i;
	cScriptActor* actor = m_pActors;
	for (i = 0; i < m_ActorCount; i++, actor++) {
		actor->StartScript();
	}

	int id = gpRaceData->RacerData[m_pRacer->m_RacerID].Camera;
	cCinematicDirector::Instance()->SetViewportState(id, tViewportExternal);
	for (i = 0; i < 2; i++) {
		m_LinkerSpeeds[i] = 0.0f;
	}
	for (i = 0; i < 2; i++) {
		m_Overlays[i]->GetControl().SetUpdateSleep(0);
	}
}

// FUNCTION: LEGORACERS2 0x47fda0
void cEventList::End()
{
	int i;
	cScriptActor* actor = &m_pActors[m_ActorCount - 1];
	for (i = 0; i < m_ActorCount; i++, actor--) {
		actor->EndScript();
	}

	for (i = 0; i < 2; i++) {
		m_Overlays[i]->GetControl().SetUpdateSleep(1);
	}
}

// FUNCTION: LEGORACERS2 0x47fe00
void cEventList::UpdateActors(float p_time)
{
	cScriptActor* actor = m_pActors;
	for (int i = 0; i < m_ActorCount; i++, actor++) {
		actor->Update(p_time);
	}
}

// FUNCTION: LEGORACERS2 0x47fe40
void cEventList::StartSound(int p_slot) const
{
	m_Sounds[p_slot].m_pSound->StartSound();
}

// FUNCTION: LEGORACERS2 0x47fe60
void cEventList::ProcessFastForward(float& p_time)
{
	float f;
	int bit = (unsigned char) (FUN_inline_SecondaryManager()->pControls->ReadButtons() & 1); // UNSURE-FORM: a (bool) cast gives the same code
	switch (m_FastForwardState) {
	case tFastForwardOff:
		if (bit != 0) {
			m_FastForwardState = tFastForwardPressed;
			m_FastForwardTime = 0;
		}

		break;
	case tFastForwardPressed:
		if (bit == 0) {
			m_FastForwardState = tFastForwardOff;
			return;
		}

		m_FastForwardTime += p_time;
		if (m_FastForwardTime > g_fastForwardDelay) {
			m_FastForwardState = tFastForwardOn;
			m_FastForwardTime = 0;
			cTriggerManager::Instance()->SetFFEffectEnabled(1);
		}

		break;
	case tFastForwardOn:
		if (bit == 0) {
			m_FastForwardState = tFastForwardOff;
			cTriggerManager::Instance()->SetFFEffectEnabled(0);
			SetSpeed(1.0f);
			return;
		}

		m_FastForwardTime += p_time;
		if (m_FastForwardTime < g_ffRampTime) {
			f = m_FastForwardTime / g_ffRampTime * (g_ffMaxSpeed - 1.0f) + 1.0f;
		}
		else {
			f = g_ffMaxSpeed;
		}

		p_time = f * p_time;
		SetSpeed(f);
		break;
	}
}

// FUNCTION: LEGORACERS2 0x47ff90
void cEventList::SetSpeed(float p_speed)
{
	int i;
	m_Speed = p_speed;
	int id = gpRaceData->RacerData[m_pRacer->m_RacerID].Camera;
	cCinematicDirector::Instance()->SetViewportReplaySpeed(id, p_speed);
	cScriptActor::m_Speed = p_speed;
	for (i = 0; i < m_SoundCount; i++) {
		m_Sounds[i].m_pSound->SetPitch(p_speed);
	}

	cTriggerManager::Instance()->SetFFSoundPitch(p_speed);
	gTheGameManager.pNPCTextManager->SetTimerSpeed(p_speed);
	for (i = 0; i < 2; i++) {
		m_Overlays[i]->SetVelocity(m_LinkerSpeeds[i] * m_Speed);
	}

	gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->m_Speed = p_speed;
}

// FUNCTION: LEGORACERS2 0x480060
void cEventList::EnterYesNoState()
{
	sPoint pos;
	pos.Set(0.5f, 0.65f);
	FUN_inline_SecondaryManager()->StartYesNoSubMenu(pos, 0, -1, -1, -1, -1);
	m_State = tEventListStateYesNo;
	m_LinkerData.FUN_inline_Clear();
	cTriggerManager::Instance()->SetFFEffectEnabled(0);
	m_FastForwardState = tFastForwardOff;
	SetSpeed(1.0f);
	gTheGameManager.pNPCTextManager->SetTimerSpeed(0.0f);
}

// FUNCTION: LEGORACERS2 0x4800f0
void cEventList::EnterSparkyMenuState()
{
	FUN_inline_SecondaryManager()->StartMenu(tMenuSparkyFoyer);
	m_State = tEventListStateSparkyMenu;
	cTriggerManager::Instance()->SetFFEffectEnabled(0);
	m_FastForwardState = tFastForwardOff;
	SetSpeed(1.0f);
	gTheGameManager.pNPCTextManager->SetTimerSpeed(0.0f);
}

// FUNCTION: LEGORACERS2 0x480140
void cEventList::StartSplineLinker(int p_index, cGeneralMobile* p_a, cSpline* p_b, int p_c, float p_duration)
{
	if (p_duration != 0.0f) {
		m_LinkerSpeeds[p_index] = p_duration;
		m_Overlays[p_index]->StartMotion(p_b, p_a, p_c, p_duration * m_Speed);
	}
	else {
		m_Overlays[p_index]->StopMotion();
	}
}

// FUNCTION: LEGORACERS2 0x4801a0
cObject* cEventList::GetActorSkeleton(int p_actor) const
{
	return (cObject*) m_pActors[p_actor].m_pOwner;
}

// FUNCTION: LEGORACERS2 0x4801c0
int cEventList::IsRunning() const
{
	if (m_State == tEventListStateStart || m_State == tEventListStateActive || m_State == tEventListStateYesNo
		|| m_State == tEventListStateSparkyMenu) {
		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4801e0
uintptr_t cEventList::GetTriggerObject()
{
	uintptr_t index = m_ValidTriggerObject;
	if (index <= 12) {
		return (uintptr_t) m_pActors[index].m_pOwner;
	}

	return index;
}

// FUNCTION: LEGORACERS2 0x480200
int cEventList::HasValidTriggerObject() const
{
	return m_ValidTriggerObject != 0;
}

// FUNCTION: LEGORACERS2 0x480210
void cEventList::PushEvents(float p_after, float p_delta)
{
	int i = FindEventWithTime(p_after);
	if (i != -1) {
		int j = i;
		if (i < m_numEvents) {
			cScriptedEvent** event = &m_Events[i];
			do {
				cScriptedEvent* entry = *event;
				j++;
				event++;
				float time = entry->m_Time;
				entry->SetTime(time + p_delta);
			} while (j < m_numEvents);
		}
	}

	m_EndTime = p_delta + m_EndTime;
}

// The event time is written through cScriptedEvent's setter: the vtable load for Stretch stays below the store
// (a direct member store lets the compiler hoist it above).
// FUNCTION: LEGORACERS2 0x480270
void cEventList::StretchEvents(float p_from, float p_to, float p_new)
{
	int i = FindEventWithTime(p_from);
	if (i != -1) {
		cScriptedEvent* event = m_Events[i];
		cScriptedEvent** slot = &m_Events[i];
		float scale = (p_new - p_from) / (p_to - p_from);
		float time = event->m_Time;
		while (time < p_to) {
			event->SetTime((time - p_from) * scale + p_from);
			event->Stretch(scale);
			i++;
			slot++;
			if (i >= m_numEvents) {
				return;
			}

			event = *slot;
			time = event->m_Time;
		}
	}
}

// FUNCTION: LEGORACERS2 0x480300
int cEventList::FindEventWithTime(float p_time)
{
	int n = m_numEvents;
	int i;
	for (i = 0; i < n; i++) {
		if (m_Events[i]->m_Time >= p_time) {
			return i;
		}
	}

	return -1;
}

// FUNCTION: LEGORACERS2 0x480340
void OnFootHack(cLegoRacer* p_target)
{
	((cLegoNormalRacer*) p_target)->m_pMiniFig->m_pBody->m_pAnimMaster->InitAnimIntoSlot("RUN_LOOP", 1);
}
