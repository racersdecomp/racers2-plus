#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Animation/Anim Master.h"
#include "Game Code/Bonus Games/Sandy Bonus Game.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Scripting/Script Trigger.h"

#include "Engine/Core/maths.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Render/Models.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Effects/Secondary Effects Manager.h"

#include <float.h>
#include <math.h>
#include <stdio.h>


// Unit 0x498540-0x4994e0. 0x498540/0x498550 are the maths.h initialiser; 0x498560/0x498570
// (NoName), 0x498580/0x498590 and 0x4985b0/0x4985c0 are further dynamic initialisers.

// GLOBAL: LEGORACERS2 0x53474c
static const float k_stopRadiusSq = 250.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x534750
static const float k_passengerEventDelay = 0.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x534754
static const float k_targetBlinkInterval = 0.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x534758
static const float g_passengerPickupTextTime = 7.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53475c
static const float g_passengerDropTextTime = 4.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x534760
static const int MyNPCs[7] = {30, 18, 23, 12, 14, 29, 26};

// GLOBAL: LEGORACERS2 0x53477c
static const float k_targetMarkerHeight = 3.0f; // UNSURE-NAME

// Indexed by m_timeGate: TimeGateValues (Bonus Games Common.cpp).

// FUNCTION: LEGORACERS2 0x4985e0
cSandyBonusGame::cSandyBonusGame()
{
	m_PickupModel = 0;
	m_NearestPerson = -1;
}

// The deleting destructor 0x498610 is compiler-generated.
// SYNTHETIC: LEGORACERS2 0x498610
// cSandyBonusGame::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x498630
cSandyBonusGame::~cSandyBonusGame()
{
}

// FUNCTION: LEGORACERS2 0x498640
void cSandyBonusGame::Begin(int p_flag)
{
	cBonusGameManager::Begin(p_flag);

	if (p_flag) {
		m_StartTime = 240.0f;
		m_TargetScore = 5;
	}
	else {
		m_StartTime = 300.0f;
		m_TargetScore = 3;
	}

	m_maxCarriedItems = 1;
	m_GameTimer = m_StartTime;
	m_bShowTarget = 0;
	m_PassengerCount = 0;
	m_Passenger = -1;
	m_BlinkTime = 0;
	m_TaxiState = tTaxiStateDrivingSolo;
	m_EjectedTime = 0;
}

// FUNCTION: LEGORACERS2 0x4986b0
void cSandyBonusGame::Restart()
{
	cBonusGameManager::Restart();

	if (m_Difficulty) {
		m_StartTime = 240.0f;
		m_TargetScore = 5;
	}
	else {
		m_StartTime = 300.0f;
		m_TargetScore = 3;
	}

	m_maxCarriedItems = 1;
	m_GameTimer = m_StartTime;
	m_bShowTarget = 0;
	m_PassengerCount = 0;
	m_Passenger = -1;
	m_BlinkTime = 0;
	m_TaxiState = tTaxiStateDrivingSolo;
	m_EjectedTime = 0;
}

// FUNCTION: LEGORACERS2 0x498720
void cSandyBonusGame::LoadTextures()
{
	cBonusGameManager::LoadTextures();

	m_PickupIconOn = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\people full.tga", tMapTypeBase, -1, 1, 1);
	m_PickupIconOff = gpRenderer->LoadTexture("Game Data\\HUD\\Bonus Games\\PC\\people grey.tga", tMapTypeBase, -1, 1, 1);
}

// FUNCTION: LEGORACERS2 0x498770
int cSandyBonusGame::StateActive(float p_time)
{
	float time = p_time + m_BlinkTime;
	m_NearestPerson = -1;
	m_BlinkTime = time;

	if (time > k_targetBlinkInterval) {
		time = time - k_targetBlinkInterval;
		m_bShowTarget = (m_bShowTarget == 0);
		m_BlinkTime = time;
	}

	float r = m_GameTimer - p_time;
	m_GameTimer = r;

	if (r < TimeGateValues[m_TimeGate]) {
		m_pTimerSound->SetPitch(2.0f);
		m_pTimerSound->StartSound();
		m_TimeGate++;
	}

	if (m_GameTimer < 0.0f) {
		m_GameTimer = 0;
		m_bSuccess = 0;
		PrepareEndState(0x8b);
	}

	if (m_Score == m_TargetScore) {
		m_bSuccess = 1;
		PrepareEndState(0x23);
	}

	switch (m_TaxiState) {
	case tTaxiStateDrivingSolo:
		StateDrivingSolo(p_time);
		return 1;
	case tTaxiStateDrivingWithPassenger:
		StateDrivingWithPassenger(p_time);
		return 1;
	case tTaxiStatePickingUp:
		StatePickingUp(p_time);
		m_GameTimer = p_time + m_GameTimer;
		return 1;
	case tTaxiStateDroppingOff:
		StateDroppingOff(p_time);
		m_GameTimer = p_time + m_GameTimer;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4988d0
void cSandyBonusGame::StateDrivingSolo(float p_time)
{
	int i;

	if (m_EjectedTime > 0.0f) {
		p_time = m_EjectedTime - p_time;
		m_EjectedTime = p_time;

		if (p_time < 0.0f) {
			MakeThePassengerStandUpAgain();
			m_PersonState[m_Passenger] = 1;
			return;
		}
	}
	else {
		i = 0;
		p_time = FLT_MAX;

		if (0 < m_numPickups) {
			for (; i < m_numPickups; i++) {
				if (m_PersonState[i] == 0 || m_PersonState[i] == 1) {
					Vector pos = *m_pRacer->GetPosition();
					Vector* personPos = m_Pickups[i]->GetPosition();
					Vector delta;
					delta.x = pos.x - personPos->x;
					delta.y = pos.y - personPos->y;
					delta.z = pos.z - personPos->z;
					float dist = delta.GetLengthSquared();

					if (dist < p_time && dist < k_stopRadiusSq) {
						m_NearestPerson = i;
						p_time = dist;
					}
				}
			}
		}

		if (m_NearestPerson != -1 && (m_pRacer->GetControlData(1)->m_Buttons[1] & 0x20)) {
			char name[16];

			m_Passenger = m_NearestPerson;
			m_TaxiState = tTaxiStatePickingUp;
			sprintf(name, "pickup%i", m_NearestPerson);
			m_pPickupEvents = (cBonusSound*) cEventList::GetEventList(name);
			m_StateTime = 0;
			m_StateStep = 0;
			m_numCarriedItems = 1;
			m_PersonState[i] = 2;
		}
	}
}

// FUNCTION: LEGORACERS2 0x498a70
void cSandyBonusGame::StateDrivingWithPassenger(float p_time)
{
	PutThePassengerInTheTaxi();

	Vector target = *m_Targets[m_Passenger]->GetPosition();
	Vector* taxiPos = m_pRacer->GetPosition();
	Vector delta;
	delta.x = target.x - taxiPos->x;
	delta.y = target.y - taxiPos->y;
	delta.z = target.z - taxiPos->z;

	if (delta.GetLengthSquared() < k_stopRadiusSq) {
		char name[16];

		m_TaxiState = tTaxiStateDroppingOff;
		m_PersonState[m_Passenger] = 3;
		m_pRacer->SetIgnoreControllerInputs(1);
		m_pRacer->StopPlayerMoving(1);
		sprintf(name, "dropoff%i", m_Passenger);
		m_pDropoffEvents = (cBonusSound*) cEventList::GetEventList(name);
		m_StateTime = 0;
		m_StateStep = 0;
	}
}

// FUNCTION: LEGORACERS2 0x498b60
void cSandyBonusGame::StatePickingUp(float p_time)
{
	switch (m_StateStep) {
	case 1:
		if (!m_pPickupEvents->IsRunning()) {
			m_pRacer->FreezePlayer(0);
			m_TaxiState = tTaxiStateDrivingWithPassenger;
			gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeIn, 0);
			return;
		}

		PutThePassengerInTheTaxi();
		return;
	case 0:
		p_time = p_time + m_StateTime;
		m_StateTime = p_time;

		if (p_time > k_passengerEventDelay) {
			if (m_pPickupEvents) {
				m_pPickupEvents->Activate(m_pRacer, 1);
				gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeBlack, 0);
				gTheGameManager.pNPCTextManager->StartNPCText((eNPCType) MyNPCs[m_Passenger], m_Passenger + 0x121, g_passengerPickupTextTime, 0);
				MakeThePassengerSitDown();
				m_pRacer->FreezePlayer(1);
				m_StateStep = 1;
				return;
			}

			m_PassengerCount = 0;
			m_pRacer->FreezePlayer(0);
			MakeThePassengerSitDown();
		}
	}
}

// FUNCTION: LEGORACERS2 0x498c80
void cSandyBonusGame::StateDroppingOff(float p_time)
{
	switch (m_StateStep) {
	case 1:
		if (!m_pDropoffEvents->IsRunning()) {
			m_pRacer->FreezePlayer(0);
			m_TaxiState = tTaxiStateDrivingSolo;
			RemoveMinifigAndUpdateScore();
			gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeIn, 0);
			return;
		}

		PutThePassengerByTheStopSign();
		return;
	case 0:
		p_time = p_time + m_StateTime;
		m_StateTime = p_time;

		if (p_time > k_passengerEventDelay) {
			if (m_pDropoffEvents) {
				m_pDropoffEvents->Activate(m_pRacer, 1);
				gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(tScreenFadeBlack, 0);
				gTheGameManager.pNPCTextManager->StartNPCText((eNPCType) MyNPCs[m_Passenger], 0x128, g_passengerDropTextTime, 0);
				MakeThePassengerStandUpAgain();
				PutThePassengerByTheStopSign();
				m_pRacer->FreezePlayer(1);
				m_StateStep = 1;
				return;
			}

			m_pRacer->FreezePlayer(0);
			m_TaxiState = tTaxiStateDrivingSolo;
			RemoveMinifigAndUpdateScore();
			return;
		}

		PutThePassengerInTheTaxi();
	}
}

// FUNCTION: LEGORACERS2 0x498db0
void cSandyBonusGame::LoadPickups()
{
	m_numPickups = 0;

	while (1) {
		char name[16];
		cObject* obj;

		sprintf(name, "pickup%i", m_numPickups);
		obj = cObject::GetcObject(*(&(const String24&) String24(name)), 0, 0);

		if (obj) {
			m_Pickups[m_numPickups] = (cBonusPerson*) obj;
			sprintf(name, "target%i", m_numPickups);
			obj = cObject::GetcObject(*(&(const String24&) String24(name)), 0, 0);
			m_Targets[m_numPickups] = (cBonusPerson*) obj;
			m_PersonState[m_numPickups] = 0;
			m_numPickups++;
		}
		else {
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x498e70
void cSandyBonusGame::UpdateMapHUDItems()
{
	int i = 0;
	float posBuf[2];
	sPoint* pos = (sPoint*) posBuf;
	Matrix rot;

	if (0 < m_numPickups) {
		for (; i < m_numPickups; i++) {
			cOverlay* marker = m_ppPickupOverlays[i];

			if (m_PersonState[i] == 0 || m_PersonState[i] == 1) {
				GetMapDotPosition(*pos, *m_Pickups[i]->GetPosition());
				marker->SetPosition(*pos);
				marker->SetVisibility(1);
			}
			else {
				marker->SetVisibility(0);
			}
		}
	}

	GetMapDotPosition(*pos, *m_pRacer->GetPosition());
	rot = *m_pRacer->GetOrientation();
	m_pPlayerOverlay->SetAngle((float) (atan2(rot.m[0][2], -rot.m[2][2]) - g_pi * 0.5f));
	m_pPlayerOverlay->SetPosition(*pos);
	m_pPlayerOverlay->SetVisibility(1);

	if (m_Passenger != -1 && m_TaxiState == tTaxiStateDrivingWithPassenger) {
		GetMapDotPosition(*pos, *m_Targets[m_Passenger]->GetPosition());
		m_pTargetOverlay->SetPosition(*pos);
		m_pTargetOverlay->SetVisibility(m_bShowTarget);
	}
	else {
		m_pTargetOverlay->SetVisibility(0);
	}

	m_pMapOverlay->SetVisibility(1);
}

// FUNCTION: LEGORACERS2 0x498fe0
void cSandyBonusGame::PutThePassengerInTheTaxi()
{
	cBonusPerson* person = (cBonusPerson*) m_Pickups[m_Passenger];
	Quaternion* rot = ((cBonusPerson*) m_pRacer->m_pCar)->GetQuaternion();
	sInitRacerData* slot = &gpRaceData->RacerData[m_pRacer->m_RacerID];
	Vector seat = slot->SeatPos;
	Matrix m;

	seat.x = seat.x + 1.2f;
	seat.y = seat.y + 0.2f;
	seat.z = seat.z - 0.1f;
	m = *rot;
	seat *= m;

	Vector* pos = ((cBonusPerson*) m_pRacer->m_pCar)->GetPosition();
	seat.x = seat.x + pos->x;
	seat.y = seat.y + pos->y;
	seat.z = seat.z + pos->z;
	person->SetPosition(seat);
	person->SetOrientation(*rot);
	person->SetForwardDirFromQuat(*rot);
	person->m_AlignRotation = 0;
	cCollisionSystem::DisableCollisions((cCollisionObject*) person->GetCollisionObject());
}

// FUNCTION: LEGORACERS2 0x499100
void cSandyBonusGame::MakeThePassengerSitDown()
{
	cBonusLoops* loops = ((cBonusPerson*) m_Pickups[m_Passenger])->m_pAnimMaster;

	loops->InitAnimIntoSlot("DRIVE_CENTRE", 0);
	loops->InitAnimIntoSlot("DRIVE_CENTRE", 1);
	loops->InitAnimIntoSlot("DRIVE_CENTRE", 2);
}

// FUNCTION: LEGORACERS2 0x499140
void cSandyBonusGame::MakeThePassengerStandUpAgain()
{
	cBonusPerson* person = (cBonusPerson*) m_Pickups[m_Passenger];

	cMobilePhysics* body = person->FUN_inline_MobileBody();
	int on;

	person->m_AlignRotation = 1;
	on = 1;

	if (!body->IsMobile(0)) {
		on = 0;
	}

	body->PathedMobile = on;
	cCollisionSystem::EnableCollisions(person->cMobilePhysics::GetCollisionObject());

	cBonusLoops* loops = person->m_pAnimMaster;

	loops->InitAnimIntoSlot("IDLE_LOOP", 0);
	loops->InitAnimIntoSlot("IDLE_LOOP", 1);
	loops->InitAnimIntoSlot("IDLE_LOOP", 2);
}

// FUNCTION: LEGORACERS2 0x4991c0
void cSandyBonusGame::PutThePassengerByTheStopSign()
{
	cBonusPerson* target = m_Targets[m_Passenger];
	Vector v;
	Matrix rot;

	v.x = 0.5f;
	v.y = -0.2f;
	v.z = 1.5f;
	rot = *target->GetQuaternion();
	v *= rot;

	Vector* pos = target->GetPosition();
	v.x = v.x + pos->x;
	v.y = v.y + pos->y;
	v.z = v.z + pos->z;

	cBonusPerson* person = (cBonusPerson*) m_Pickups[m_Passenger];

	person->SetPosition(v);
	person->SetOrientation(*target->GetQuaternion());
	person->SetForwardDirFromQuat(*target->GetQuaternion());
}

// FUNCTION: LEGORACERS2 0x499280
void cSandyBonusGame::RemoveMinifigAndUpdateScore()
{
	Vector origin;

	origin.x = 0;
	origin.y = 0;
	origin.z = 0;
	m_Pickups[m_Passenger]->SetPosition(origin);
	m_Passenger = -1;
	m_numCarriedItems = 0;
	m_Score++;
}

// FUNCTION: LEGORACERS2 0x4992e0
void cSandyBonusGame::PingThePassengerOutOfTheTaxi()
{
	cBonusPerson* person = (cBonusPerson*) m_Pickups[m_Passenger];
	cBonusLoops* loops = person->m_pAnimMaster;

	cCollisionSystem::EnableCollisions(person->cMobilePhysics::GetCollisionObject());

	person->GetControl().SetPhysicsSleep(0);

	cMobilePhysics* body = person->FUN_inline_MobileBody();

	person->m_AlignRotation = 1;
	body->SetPathedMobile(0);

	Matrix* m = ((cBonusPerson*) m_pRacer->m_pCar)->GetRotationMat();
	Vector t;
	Vector v;

	float fx = m->m[0][1];
	float fy = m->m[1][1];
	float fz = m->m[2][1];

	t.y = fy;
	t.z = fz;
	person->m_SkeletonDisplayOff |= 0x40000;
	v.x = 0;
	v.y = 2000.0f;
	v.z = 0;
	t.x = fx + fx;
	t.y = t.y + t.y;
	t.z = t.z + t.z;
	person->SetExternalForce(v);

	Vector w = *body->GetPosition();

	w += t;
	body->SetPosition(w);
	loops->InitAnimIntoSlot("INAIR_LOOP", 0);
	loops->InitAnimIntoSlot("INAIR_LOOP", 1);
}

// FUNCTION: LEGORACERS2 0x499410
void cSandyBonusGame::DropAllPickups()
{
	if (m_TaxiState == tTaxiStateDrivingWithPassenger) {
		m_pGuardSound->StartSound();
		PingThePassengerOutOfTheTaxi();
		m_EjectedTime = 3.0f;
		m_TaxiState = tTaxiStateDrivingSolo;
		m_numCarriedItems = 0;
	}
}

// FUNCTION: LEGORACERS2 0x499450
void cSandyBonusGame::Render()
{
	if (m_NearestPerson != -1) {
		Vector pos = *m_Pickups[m_NearestPerson]->cObject::pPhysicsObject->GetPosition();

		pos.y = k_targetMarkerHeight + pos.y;

		sBonusListener* listener = (sBonusListener*) cTriggerManager::Instance()->m_pNode;

		listener->m_Position = pos;
		int h = gpRenderer->GetZOrder(&pos);

		gpRenderer->Caches[1]->Add(tParticle, 0, listener, h);
	}
}
