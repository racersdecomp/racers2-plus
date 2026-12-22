#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Bonus Games/Bonus Game Pickups.h"
#include "Engine/Core/Description Init.h"

#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Terrain/Terrain.h"

#include <math.h>

// Unit 0x495a10-0x4964d0. 0x495a10/0x495a20 are the maths.h initialiser; the following
// 5-byte-thunk + initialiser pairs (0x495a30 ... 0x495af0) are dynamic initialisers of the globals
// below (not annotated). 0x495b90 + 0x495ba0 is the dynamic initialiser of myGenMobInit.

// The description of the pickup's child objects (the model name is set when it is used).

// GLOBAL: LEGORACERS2 0x534480
static const float k_bobPeriod = 0.75f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x534484
static const float k_bobHeight = 0.2f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x534488
static const float k_flightDuration = 1.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53448c
static const float k_flightArcHeight = 3.0f; // UNSURE-NAME

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x5781f0
static float s_bobFrequency = 1.0f / k_bobPeriod;

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x5780d0
static float s_spinFrequency = 1.0f / k_flightDuration;

// FUNCTION: LEGORACERS2 0x495b10
cBonusPickup::cBonusPickup(sInitGeneralMobile* p_desc)
	: cGeneralMobile(10, p_desc)
{
	m_PickupState = tBonusPickupStateHidden;
	m_pPickupModel = 0;
}

// The deleting destructor 0x495b50 is compiler-generated.
// SYNTHETIC: LEGORACERS2 0x495b50
// cBonusPickup::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x495b70
cBonusPickup::~cBonusPickup()
{
}

// GLOBAL: LEGORACERS2 0x5780e0
sInitGeneralMobile myGenMobInit = sInitGeneralMobile(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
	sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
		0.5f, 0.5f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
	"", 0, 0, 0);

// FUNCTION: LEGORACERS2 0x495d30
void cBonusPickup::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		sFileName name(gTheGameManager.pBonusGameManager->m_PickupModel);
		myGenMobInit.m_Model = name;

		cGeneralMobile* child = new cGeneralMobile(8, &myGenMobInit);
		m_pPickupModel = child;
		child->GetControl().SetNoAutoDelete(1);

		Vector tmp = *GetPosition();
		tmp.y += 0.5f;
		SetPosition(tmp);
	}

	m_pPickupModel->InitialiseObject();
	cCollisionSystem::DisableCollisions((cCollisionObject*) m_pPickupModel->GetCollisionObject());
	m_FlightTime = 0;
	m_IgnoreRacerTime = 0;
	m_BobTime = 0;
	m_PickupState = tBonusPickupStateHidden;
	cGeneralMobile::InitialiseObject();

	cTerrain2* bounds = gpRaceData->m_pBaseTerrain;
	m_BoundsMin = bounds->GetPmin();
	m_BoundsMax = bounds->GetPmax();
}

// FUNCTION: LEGORACERS2 0x495e80
void cBonusPickup::ShutDownObject()
{
	cGeneralMobile::ShutDownObject();
	m_pPickupModel->ShutDownObject();
	delete m_pPickupModel;
}

// FUNCTION: LEGORACERS2 0x495eb0
int cBonusPickup::UpdateObject(float p_time)
{
	switch (m_PickupState) {
	case tBonusPickupStateActive:
	case tBonusPickupStateDropped:
		StateActive(p_time);
		return 1;
	case tBonusPickupStateInAir:
		StateInAir(p_time);
		return 1;
	default:
		return 0;
	}
}

// FUNCTION: LEGORACERS2 0x495ef0
void cBonusPickup::StateActive(float p_time)
{
	if (m_IgnoreRacerTime > 0.0f) {
		m_IgnoreRacerTime -= p_time;
		if (m_IgnoreRacerTime < 0.0f) {
			m_IgnoreRacerTime = 0;
			SetState(tBonusPickupStateActive, 0, 0);
		}
	}

	m_FlightTime += p_time;
	if (m_FlightTime > 0.05f) {
		m_FlightTime -= 0.05f;
	}

	m_BobTime += p_time;
	if (m_BobTime > k_bobPeriod) {
		m_BobTime -= k_bobPeriod;
	}

	Vector pos = Pos;
	pos.y = sinf(((s_bobFrequency * g_pi) * m_BobTime) * 2.0f) * k_bobHeight + pos.y;
	m_pPickupModel->SetPosition(pos);
}

// FUNCTION: LEGORACERS2 0x495ff0
void cBonusPickup::StateInAir(float p_time)
{
	m_FlightTime = p_time + m_FlightTime;

	if (m_FlightTime > k_flightDuration) {
		SetState(tBonusPickupStateHidden, 0, 0);
		gTheGameManager.GetEffectsManager()->GetExplosionManager()->InitiateHotFragments(*m_pPickupModel->GetPosition(), 0.75f, 3.0f, 0x50, 0xffff00, 1.0f);
		return;
	}

	float t = m_FlightTime * s_spinFrequency;
	Vector pos = m_FlightStart;
	Vector vel = m_FlightDelta;
	vel.x = vel.x * t;
	vel.y = vel.y * t;
	vel.z = vel.z * t;
	vel.y = sinf(t * g_pi) * k_flightArcHeight + vel.y;
	pos += vel;
	m_pPickupModel->SetPosition(pos);
}

// Inline, defined after its one caller (0x495ff0), so that caller keeps the call and the body is a
// COMDAT the link folds with cMobilePhysics::GetpParentPhysics (the original's cMobilePhysics slot 0x28 is 0x496120).
// FUNCTION: LEGORACERS2 0x496120 FOLDED
inline cEffectsManager* cGameManager::GetEffectsManager()
{
	return pEffectsManager; // the "Effects Manager"
}

// FUNCTION: LEGORACERS2 0x496130
cExplosionManager* cEffectsManager::GetExplosionManager()
{
	return m_pExplosionManager;
}

// FUNCTION: LEGORACERS2 0x496140
void cBonusPickup::Render()
{
	if (IsVisible()) {
		gTheGameManager.pWeaponsManager->RenderBonusPickup(this);
	}
}

// FUNCTION: LEGORACERS2 0x496160
int cBonusPickup::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	cObject* other = p_contact->m_Objects[0]->pOwner;
	if (this == other) {
		other = p_contact->m_Objects[1]->pOwner;
	}

	if (other->pPhysicsObject->IsMobile(0)) {
		other->ProcessMessage(LRMSG_HitBonusPickup, this);
		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4961b0
int cBonusPickup::UpdatePhysics()
{
	int result = cMobilePhysics::StandardUpdatePhysics();

	float lo = m_BoundsMin.x + 3.0f;
	if (lo > Pos.x) {
		Pos.x = lo;
	}
	else {
		float hi = m_BoundsMax.x - 3.0f;
		if (hi < Pos.x) {
			Pos.x = hi;
		}
	}

	lo = m_BoundsMin.z + 3.0f;
	if (lo > Pos.z) {
		Pos.z = lo;
	}
	else {
		float hi = m_BoundsMax.z - 3.0f;
		if (hi < Pos.z) {
			Pos.z = hi;
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x496250
void cBonusPickup::SetState(int p_mode, Vector* p_a, Vector* p_b)
{
	switch (p_mode) {
	case tBonusPickupStateHidden:
	case tBonusPickupStateCarried:
		GetControl().SetRenderSleep(1);
		GetControl().SetPhysicsSleep(1);
		cCollisionSystem::DisableCollisions((cCollisionObject*) GetCollisionObject());
		m_pPickupModel->GetControl().SetRenderSleep(1);
		break;
	case tBonusPickupStateActive:
		GetControl().SetRenderSleep(0);
		GetControl().SetPhysicsSleep(0);
		cCollisionSystem::EnableCollisions(GetCollisionObject());
		m_pPickupModel->GetControl().SetRenderSleep(0);
		break;
	case tBonusPickupStateInAir:
		m_FlightStart = *p_a;
		m_FlightDelta = *p_b;
		m_FlightDelta -= m_FlightStart;
		GetControl().SetRenderSleep(1);
		GetControl().SetPhysicsSleep(1);
		cCollisionSystem::DisableCollisions((cCollisionObject*) GetCollisionObject());
		m_pPickupModel->GetControl().SetRenderSleep(0);
		break;
	case tBonusPickupStateDropped:
		GetControl().SetRenderSleep(1);
		GetControl().SetPhysicsSleep(0);
		cCollisionSystem::EnableCollisions(GetCollisionObject());
		m_pPickupModel->GetControl().SetRenderSleep(0);
		m_IgnoreRacerTime = 2.0f;
		break;
	}

	m_PickupState = p_mode;
}

// FUNCTION: LEGORACERS2 0x496430
int cBonusPickup::IgnoreRacerCollision()
{
	return m_IgnoreRacerTime > 0.0f;
}

// Object factory registered under the class name; the compiler-generated dynamic initialiser
// (0x496480 thunk, 0x496490) constructs it.
// VTABLE: LEGORACERS2 0x534530
class cRegisterBonusPickup : public cObjectFactory {
public:
	cRegisterBonusPickup() : cObjectFactory("cBonusPickup") {}
	virtual cObject* MakeGameObj(int p_unused, void* p_desc);
};

// FUNCTION: LEGORACERS2 0x496450
cObject* cRegisterBonusPickup::MakeGameObj(int p_unused, void* p_desc)
{
	return new cBonusPickup((sInitGeneralMobile*) p_desc);
}

// GLOBAL: LEGORACERS2 0x5781f8
static cRegisterBonusPickup theBonusPickupRegistration;

// GLOBAL: LEGORACERS2 0x549334
cObjectFactory* pRegisterBonusPickup = &theBonusPickupRegistration;
