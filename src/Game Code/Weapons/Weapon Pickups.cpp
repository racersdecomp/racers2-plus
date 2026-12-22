#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Engine/Objects/GenMobile.h"
#include "Game Code/Weapons/Weapon Pickups.h"
#include "Engine/Core/Description Init.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/AI/Berg AI.h"
#include <math.h>

// match-only GUARD-PAD (rules D35, D37): 22 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20, s_pad21;
};

// Static initialisers: 0x489070 (2 pi, from maths.h), 0x489090 (builds the brick's description
// MyInitSpinBrickGM, Description Init.h), 0x4899b0 (the factory),
// 0x489a20 (a second copy of the 2 pi initialiser).
// 0x489590 / 0x4895a0 are the atexit destructors of InitialiseObject's two function-local statics.

// Seconds spent in states 1 and 3.
// GLOBAL: LEGORACERS2 0x5339e0
const float cWeaponPickup::m_SpawnTime = 2.0f;
// GLOBAL: LEGORACERS2 0x5339e4
const float cWeaponPickup::m_WaitTime = 10.0f;

// 0x577078: LRMSG_HitPickup (Lego Object Messages.cpp).

// Defined further down, where the original has its initialiser 0x4899b0: its name string follows the
// strings of the functions before it.

// GLOBAL: LEGORACERS2 0x575920
sInitGeneralMobile MyInitSpinBrickGM = sInitGeneralMobile(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("PowerupBrick"), &String24("")),
	sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
		0.5f, 0.5f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
	"game data\\common\\models\\pickups\\yellow_brick.md2", 0, 0, 0);

// FUNCTION: LEGORACERS2 0x489220
cWeaponPickup::cWeaponPickup(sInitGeneralStatic* p_desc)
	: cGeneralStatic(9, p_desc)
{
}

// SYNTHETIC: LEGORACERS2 0x489260
// cWeaponPickup::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x489280
cWeaponPickup::~cWeaponPickup()
{
}

// Creates the brick model (a cGeneralMobile made from the description above) and the pickup sound
// the first time, registers the pickup with the pickup manager, and starts it available, or disabled
// in time attack.
// FUNCTION: LEGORACERS2 0x4892a0
void cWeaponPickup::InitialiseObject()
{
	int zero = 0;
	if (!(GetControl().GetMemAlloced())) {
		m_pChild = new cGeneralMobile(8, &MyInitSpinBrickGM);
		m_pChild->GetControl().SetNoAutoDelete(1);
		cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
		static String24 String1 = String24("Rev");
		static sFileName Filename1 = sFileName("Game Data\\sounds\\common\\weppick.vag");
		sInitSoundEffect desc(String1, Filename1, GetName());
		sound->SfxAddSound(&desc, this, zero);
		m_pSound = sound->SfxGetSound(this, &String1);
		m_pSound->SetVol(1.0f, 1.0f);
		m_pSound->SetPitch(1.0f);
		m_pSound->SetFlags(0x80);
		m_pSound->StopSound();
		Vector* p = GetPosition();
		Vector pos;
		pos.x = p->x;
		pos.y = p->y;
		pos.z = p->z;
		pos.y = pos.y + 0.5f;
		SetPosition(pos);
	}

	cGeneralStatic::InitialiseObject();
	cObject::Radius = 1.0f;
	gTheGameManager.pWeaponsManager->RegisterPickup(this);
	GetControl().SetAIData(tAIDataPickup);
	m_pChild->InitialiseObject();
	cCollisionSystem::DisableCollisions(m_pChild->pCollObject);
	m_PickupType = zero;
	m_SpinAngle = (float) zero;
	m_BobTime = (float) zero;
	if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
		SetStatus(zero);
	}
	else {
		SetStatus(tWeaponPickupAvailable);
	}
}

// FUNCTION: LEGORACERS2 0x4895b0
void cWeaponPickup::ShutDownObject()
{
	cCollisionSystem::DisableCollisions((cCollisionObject*) GetCollisionObject());
	m_pChild->ShutDownObject();
	cGeneralStatic::ShutDownObject(); // folded with cGeneralMobile::ShutDownObject at 0x4bcef0
	cSoundInterface::GetSoundSystem(1)->SfxRemoveSound(m_pSound);
	if (m_pChild) {
		delete m_pChild;
	}
}

// FUNCTION: LEGORACERS2 0x489600
int cWeaponPickup::UpdateObject(float p_time)
{
	switch (m_State) {
	case tWeaponPickupDisabled:
		return 0;
	case tWeaponPickupRespawning:
		p_time = m_Timer - p_time;
		m_Timer = p_time;
		if (p_time < 0.0f) {
			m_Timer = 0.0f;
			SetStatus(tWeaponPickupAvailable);
			return 0;
		}
		break;
	case tWeaponPickupAvailable:
		UpdateFloatingBrick(p_time);
		p_time = p_time + m_Timer;
		m_Timer = p_time;
		if (p_time > 0.05f) {
			m_Timer = p_time - 0.05f;
			return 0;
		}
		break;
	case tWeaponPickupCollected:
		p_time = m_Timer - p_time;
		m_Timer = p_time;
		if (p_time < 0.0f) {
			SetStatus(tWeaponPickupRespawning);
			return 0;
		}
		break;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4896e0
void cWeaponPickup::SetStatus(int p_state)
{
	cCollisionObject* handle = pCollObject;
	switch (p_state) {
	default:
		m_State = tWeaponPickupDisabled;
		m_Timer = 0.0f;
		GetControl().SetRenderSleep(1);
		m_pChild->GetControl().SetRenderSleep(1);
		cCollisionSystem::DisableCollisions((cCollisionObject*) handle);
		return;
	case tWeaponPickupCollected:
		GetControl().SetRenderSleep(1);
		m_pChild->GetControl().SetRenderSleep(1);
		m_Timer = cWeaponPickup::m_WaitTime;
		m_State = tWeaponPickupCollected;
		cCollisionSystem::DisableCollisions((cCollisionObject*) handle);
		return;
	case tWeaponPickupAvailable:
		GetControl().SetRenderSleep(0);
		m_pChild->GetControl().SetRenderSleep(0);
		m_Timer = 0.0f;
		m_State = tWeaponPickupAvailable;
		cCollisionSystem::EnableCollisions(handle);
		UpdateFloatingBrick(0.0f);
		return;
	case tWeaponPickupRespawning:
		m_State = tWeaponPickupRespawning;
		m_Timer = cWeaponPickup::m_SpawnTime;
		return;
	}
}

// FUNCTION: LEGORACERS2 0x489850
void cWeaponPickup::PlayPickupSound()
{
	m_pSound->StartSound();
}

#ifndef FUN_INLINE_QUAT4
#define FUN_INLINE_QUAT4 // also in Actor Factory.h / Lego Normal Racer.h
#endif

struct sPickupRot {
	float m_a;
	float m_b;
	float m_c;
	float m_d;
};

// Tells the other party of a collision about the pickup (an override from the second base).
// FUNCTION: LEGORACERS2 0x489860
int cWeaponPickup::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	sHitInfo* hit = (sHitInfo*) p_contact;
	cObject* other = hit->m_pA->m_pOwner;
	if (this == other) {
		other = hit->m_pB->m_pOwner;
	}
	other->ProcessMessage(LRMSG_HitPickup, this);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4898a0
void cWeaponPickup::UpdateFloatingBrick(float p_dt)
{
	Vector pos = *GetPosition();
	float t = p_dt + m_BobTime;
	m_BobTime = t;
	p_dt = p_dt + m_SpinAngle;
	m_SpinAngle = p_dt;
	pos.y = sinf(t * 3.0f) * 0.2f + pos.y;
	Quaternion rot;
	rot.V = Vector(0.0f, F32(cosf(p_dt)), 0.0f); // PORT: rounded, as in the original
	rot.R = F32(sinf(p_dt));
	m_pChild->SetPosition(pos);
	m_pChild->SetOrientation(rot);
}

// FUNCTION: LEGORACERS2 0x489970 FOLDED
void cWeaponPickup::ProcessMessage(String24& p_event, void* p_data)
{
}

// FUNCTION: LEGORACERS2 0x489980
void cWeaponPickup::Render()
{
	if (IsVisible() != 0) {
		gTheGameManager.pWeaponsManager->RenderPickupBand(this);
	}
}

// GLOBAL: LEGORACERS2 0x575900
cRegisterWeaponPickup RegisterWeaponPickup = cRegisterWeaponPickup("cWeaponPickup");


