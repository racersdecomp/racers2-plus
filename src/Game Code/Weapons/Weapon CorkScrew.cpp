#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Weapons/Weapon CorkScrew.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Effects/Skidmark.h"

#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/Random.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Core/Description Init.h"
#include "Engine/Input/Control Generic.h"
#include "Game Code/Effects/Dust Puffs.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Objects/cSpinner.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Objects/Plus Brick Walker.h" // PLUS

#include <stdlib.h>
#include <string.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 4 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03;
};

// Unit 0x483530 - 0x485a10. 0x483530 / 0x483540 is the 2 pi initialiser pair (maths.h). The jmp
// thunk + initialiser pairs 0x483550 / 0x483560 (NoName), 0x483570 / 0x483580,
// 0x4835a0 / 0x4835b0, 0x4835d0 / 0x4835e0 (MyInitSpinnerCO), 0x4836d0 / 0x4836e0 (MyInitDrillTipGM) and
// 0x483870 / 0x483880 (DefaultLWCorkScrewInit) belong to the globals below (compiler-generated, not
// annotated). The empty functions 0x484530 - 0x4845a0 are the atexit destructors of the function
// statics of 0x483b20 (shared empty ret; not annotated).


// GLOBAL: LEGORACERS2 0x53365c
const float cWeaponCorkScrew::m_CorkBuildTime = 4.5f;

// GLOBAL: LEGORACERS2 0x533660
const float cWeaponCorkScrew::m_CorkFireTime = 0.0f;

// Static description of the spinner that rides along (0x573a80).
// GLOBAL: LEGORACERS2 0x573a80
sInitSpinner MyInitSpinnerCO = sInitSpinner(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
	Vector(0.0f, 0.0f, 1.0f), 600.0f, Vector(0.0f, 0.0f, 0.0f), 0.0f, 0.0f, 0.0f);

// Static description of the drill model (0x573eb8).
// GLOBAL: LEGORACERS2 0x573eb8
sInitGeneralMobile MyInitDrillTipGM = sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
	sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 2.67f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
		0.0f, 0.5f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
	"game data\\common\\weapons\\corkscrew\\models\\corkscrew_drill.md2", 0, 0, 0);

// The description the weapon pool creates the corkscrews from (0x573fb0).
// GLOBAL: LEGORACERS2 0x573fb0
sInitWeaponSlizer DefaultLWCorkScrewInit = sInitLegoWeapon(sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
	sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
		0.0f, 1.0f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
	sFileName("game data\\common\\weapons\\corkscrew\\models\\corkscrew_rocket.md2"), 0), "Weapon slizer");

// FUNCTION: LEGORACERS2 0x483a50
cWeaponCorkScrew::cWeaponCorkScrew(sInitLegoWeapon* p_desc) : cWeapon(p_desc)
{
	m_Kind = tWeaponCorkscrew;
	m_TrailTextures[0] = -1;
}

// SYNTHETIC: LEGORACERS2 0x483ae0
// cWeaponCorkScrew::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x483b00
cWeaponCorkScrew::~cWeaponCorkScrew()
{
}

// FUNCTION: LEGORACERS2 0x483b20
void cWeaponCorkScrew::InitialiseObject()
{
	// The drill and the spinner are named after the weapon.
	strcpy(MyInitDrillTipGM.ParentName.Name, Name.Name);
	strcpy(MyInitDrillTipGM.ObjName.Name, Name.Name);
	strcat(MyInitDrillTipGM.ObjName.Name, "Drill");
	strcpy(MyInitSpinnerCO.ParentName.Name, MyInitDrillTipGM.ObjName.Name);
	strcpy(MyInitSpinnerCO.ObjName.Name, MyInitDrillTipGM.ObjName.Name);
	strcat(MyInitSpinnerCO.ObjName.Name, "SPN");

	if (!(GetControl().GetMemAlloced())) {
		cSoundInterface* sound = cSoundInterface::GetSoundSystem(1);
		String24 launch("Launch");
		String24 flyLoop("FlyLoop");
		String24 explode("Explode");
		String24 drill("Drill");

		static sFileName SFXFile1("Game Data\\sounds\\weapons\\csfire.vag");
		static sFileName SFXFile2("Game Data\\sounds\\weapons\\loops\\CSfly.vag");
		static sFileName SFXFile3("Game Data\\sounds\\weapons\\bhhit.vag");
		static sFileName SFXFile4("Game Data\\sounds\\weapons\\loops\\CSDrill.vag");
		static sInitSoundEffect SFXLaunch(launch, SFXFile1, GetName());
		static sInitSoundEffect SFXFire(flyLoop, SFXFile2, GetName());
		static sInitSoundEffect SFXExplode(explode, SFXFile3, GetName());
		static sInitSoundEffect SFXDrill(drill, SFXFile4, GetName());

		sound->SfxAddSound(&SFXLaunch, this, 0);
		sound->SfxAddSound(&SFXFire, this, 0);
		sound->SfxAddSound(&SFXExplode, this, 0);
		sound->SfxAddSound(&SFXDrill, this, 0);

		m_Sounds[0] = sound->SfxGetSound(this, &launch);
		m_Sounds[0]->SetVol(1.0f, 1.0f);
		m_Sounds[0]->SetPitch(1.0f);
		m_Sounds[0]->SetFlags(0x1c0);
		m_Sounds[0]->StopSound();

		m_Sounds[1] = sound->SfxGetSound(this, &flyLoop);
		m_Sounds[1]->SetVol(1.0f, 1.0f);
		m_Sounds[1]->SetPitch(1.0f);
		m_Sounds[1]->SetFlags(0x5c0);
		m_Sounds[1]->StopSound();

		m_Sounds[2] = sound->SfxGetSound(this, &explode);
		m_Sounds[2]->SetVol(1.0f, 1.0f);
		m_Sounds[2]->SetPitch(1.0f);
		m_Sounds[2]->SetFlags(0x1c0);
		m_Sounds[2]->StopSound();

		m_Sounds[3] = sound->SfxGetSound(this, &drill);
		m_Sounds[3]->SetVol(1.0f, 1.0f);
		m_Sounds[3]->SetPitch(1.0f);
		m_Sounds[3]->SetFlags(0x5c0);
		m_Sounds[3]->StopSound();

		m_pDrill = new cGeneralMobile(12, &MyInitDrillTipGM);
		m_pDrill->GetControl().SetNoAutoDelete(1);

		m_pSpinner = new cSpinner(&MyInitSpinnerCO);
		m_pSpinner->GetControl().SetNoAutoDelete(1);

		if (m_TrailTextures[0] == -1) {
			m_TrailTextures[0] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_01.tga", tMapTypeBase, -1, 1, 1);
			m_TrailTextures[1] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_02.tga", tMapTypeBase, -1, 1, 1);
			m_TrailTextures[2] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_03.tga", tMapTypeBase, -1, 1, 1);
			m_TrailTextures[3] = gpRenderer->LoadTexture("Game data\\common\\textures\\corkscrew_trail_04.tga", tMapTypeBase, -1, 1, 1);
		}

		m_pSensor = new cCorkscrewSensor;
		m_pSensor->GetControl().SetNoAutoDelete(1);
	}

	cWeapon::InitialiseObject();
	m_pSensor->InitialiseObject();

	GetControl().SetRenderSleep(1);

	GetControl().SetUpdateSleep(1);

	GetControl().SetPhysicsSleep(1);

	cCollisionSystem::DisableCollisions(GetCollisionObject());
	cCollisionSystem::DisableCollisions(m_pSensor->GetCollisionObject());
	cObjectControl& flags = GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	flags.SetAIData(tAIDataWeapon);
	m_pDrill->InitialiseObject();
	m_pSpinner->InitialiseObject();

	{
		cObjectControl& flags = m_pDrill->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		if (flags.GetRenderSleep() != 1) {
			flags.RenderSleep = 1;

			if (!(flags.GetRenderSleep())) {
				flags.NoRenderInterp = 1;
			}
		}
	}
	{
		cObjectControl& flags = m_pDrill->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetUpdateSleep(1);
	}
	{
		cObjectControl& flags = m_pDrill->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetPhysicsSleep(1);
	}
	{
		cObjectControl& flags = m_pSensor->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetPhysicsSleep(1);
	}
	{
		cObjectControl& flags = m_pSensor->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetUpdateSleep(1);
	}

	Vector up;
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	m_TrailDir = up;
	m_Skidmark = -1;
	InitEngineEffect();
}

// FUNCTION: LEGORACERS2 0x4845b0
void cWeaponCorkScrew::ShutDownObject()
{
	cCollisionSystem::DisableCollisions(GetCollisionObject());
	cCollisionSystem::DisableCollisions(m_pSensor->GetCollisionObject());
	m_pSpinner->ShutDownObject();
	m_pDrill->ShutDownObject();
	m_pSensor->ShutDownObject();
	cWeapon::ShutDownObject();
	gpRenderer->UnloadTexture(m_TrailTextures[3], 1);
	gpRenderer->UnloadTexture(m_TrailTextures[2], 1);
	gpRenderer->UnloadTexture(m_TrailTextures[1], 1);
	gpRenderer->UnloadTexture(m_TrailTextures[0], 1);

	if (m_pSensor) {
		delete m_pSensor;
	}

	if (m_pSpinner) {
		delete m_pSpinner;
	}

	if (m_pDrill) {
		delete m_pDrill;
	}

	cSoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sound->SfxRemoveSound(m_Sounds[3]);
	sound->SfxRemoveSound(m_Sounds[2]);
	sound->SfxRemoveSound(m_Sounds[1]);
	sound->SfxRemoveSound(m_Sounds[0]);
}

// FUNCTION: LEGORACERS2 0x4846c0
void cWeaponCorkScrew::ActivateWeapon(cLegoRacer* p_owner)
{
	cWeapon::ActivateWeapon(p_owner);
	cMobilePhysics::PhysicsGroup = m_pOwnerRacer->m_PhysicsGroup;
	cCollisionSystem::DisableCollisions(GetCollisionObject());
	cCollisionSystem::DisableCollisions(m_pDrill->GetCollisionObject());
	cCollisionSystem::DisableCollisions(m_pSensor->GetCollisionObject());
	cBGRA colour;
	colour.Blue = 0xff;
	colour.Green = 0xff;
	colour.Red = 0x80;
	colour.Alpha = 0x80;
	m_RingColour1 = colour;
	colour.Blue = 0xff;
	colour.Green = 0xff;
	colour.Red = 0x10;
	colour.Alpha = 0x80;
	m_RingColour2 = colour;
	m_CorkState = tCorkScrewStateIdle;
}

// FUNCTION: LEGORACERS2 0x484750
void cWeaponCorkScrew::UseWeapon()
{
	m_State = tWeaponStateReleased;
	m_FlightTime = 0.0f;
	m_Speed = 50.0f;
	m_CorkState = tCorkScrewStateLaunch;

	GetControl().SetRenderSleep(0);
	GetControl().SetPhysicsSleep(0);
	m_pDrill->GetControl().SetRenderSleep(0);
	m_pDrill->GetControl().SetPhysicsSleep(0);
	m_pSensor->GetControl().SetPhysicsSleep(0);
	m_pSensor->GetControl().SetUpdateSleep(0);

	m_KartOffset.z = 0.0f;
	m_KartOffset.x = 0.0f;
	m_KartOffset.y = 2.0f;

	Matrix mat;
	mat = *m_pOwnerRacer->GetOrientation();
	// Heading and thrust come from columns 1 and 2 of the kart's orientation.
	m_Heading.Set(mat.m[0][1], mat.m[1][1], mat.m[2][1]);
	m_Thrust.Set(mat.m[0][2], mat.m[1][2], mat.m[2][2]);
	m_Thrust *= 1500.0f;

	// The kart's velocity, scaled, becomes ours.
	Vector* kartVel = &m_pOwnerRacer->GetCurrentMobile()->GetVel();
	*kartVel *= Mass;
	GetMobilePhysics()->P = *kartVel;

	cCollisionSystem::EnableCollisions(GetCollisionObject());
	cCollisionSystem::EnableCollisions(m_pSensor->GetCollisionObject());
	m_SteerTime = 0;
	m_WantedHeading = m_Heading;
	m_Sounds[0]->StartSound();
	m_Sounds[1]->StartSound();
	m_Sounds[1]->SetVol(0.0f, 0.0f);
	m_TrailFrame = 0;
	m_FireReleased = 0;
}

// FUNCTION: LEGORACERS2 0x484960
void cWeaponCorkScrew::DeactivateWeapon()
{
	cCollisionSystem::DisableCollisions(GetCollisionObject());
	cCollisionSystem::DisableCollisions(m_pSensor->GetCollisionObject());

	GetControl().SetRenderSleep(1);

	GetControl().SetPhysicsSleep(1);

	cObjectControl* drillFlags = &m_pDrill->GetControl();
	if (drillFlags->GetRenderSleep() != 1) {
		drillFlags->RenderSleep = 1;

		if (!(drillFlags->GetRenderSleep())) {
			drillFlags->NoRenderInterp = 1;
		}
	}

	drillFlags = &m_pDrill->GetControl();
	drillFlags->SetPhysicsSleep(1);

	cObjectControl* sensorFlags = &m_pSensor->GetControl();
	if (sensorFlags->GetRenderSleep() != 1) {
		sensorFlags->RenderSleep = 1;

		if (!(sensorFlags->GetRenderSleep())) {
			sensorFlags->NoRenderInterp = 1;
		}
	}

	sensorFlags = &m_pSensor->GetControl();
	sensorFlags->SetPhysicsSleep(1);

	cWeapon::DeactivateWeapon();
	m_Sounds[1]->StopSound();
	m_Sounds[3]->StopSound();
	m_CorkState = tCorkScrewStateIdle;
}

// FUNCTION: LEGORACERS2 0x484a60
int cWeaponCorkScrew::UpdateObject(float p_time)
{
	int result = cWeapon::UpdateObject(p_time);
	cInputDevice* device;
	Matrix ownerMat;

	m_pOwnerRacer->GetControlData(0);

	if (m_pOwnerRacer->GetRacerControl() != tRacerControlHuman) {
		device = 0;
	} else {
		cController* record = gpControlInterface->GetController(m_pOwnerRacer, 0, 0, 1);
		if (!record) {
			device = 0;
		} else {
			device = record->GetRealDevice();
			if (!device) {
				device = 0;
			} else {
				device = device->IsAForceFeedbackDevice() ? device : 0;
			}
		}
	}

	m_FlightTime = p_time + m_FlightTime;
	if (m_FlightTime <= 0.5f) {
		m_Sounds[1]->SetVol(m_FlightTime + 0.5f, m_FlightTime + 0.5f);
		m_Sounds[1]->SetPitch(1.5f - m_FlightTime);
	} else {
		m_Sounds[1]->SetVol(1.0f, 1.0f);
		m_Sounds[1]->SetPitch(1.0f);
	}

	switch (m_CorkState) {
	case tCorkScrewStateLaunch:
		this->SetOrientation(*m_pOwnerRacer->GetOrientation());
		m_CorkState = tCorkScrewStateRise;
		if (device) {
			device->ApplyJolt(1.0f);
		}
		m_pSensor->PhysicsGroup = m_pOwnerRacer->m_PhysicsGroup;
		// fall through
	case tCorkScrewStateRise: {
		Pos = m_KartOffset;

		ownerMat = *m_pOwnerRacer->GetOrientation();
		Pos *= ownerMat;

		Vector* ownerPos = m_pOwnerRacer->GetPosition();
		Pos += *ownerPos;
		m_KartOffset.y = m_KartOffset.y + 0.1f;

		result = 1;
		if (m_FlightTime < 0.5f) {
			break;
		}

		if (device) {
			device->ApplyJolt(0.5f);
		}

		P.x = p_time * m_Thrust.x + P.x;
		P.y = p_time * m_Thrust.y + P.y;
		P.z = p_time * m_Thrust.z + P.z;
		Vector* vel = &Vel;
		CorkScrewScale(vel, &P, InvMass);
		m_CorkState = tCorkScrewStateFly;
		m_WantedVel = Vel;
		m_Hit = 0;

		Vector probe = Pos;
		probe.x = p_time * vel->x + probe.x;
		probe.y = p_time * vel->y + probe.y;
		probe.z = p_time * vel->z + probe.z;
		m_pSensor->SetSensorPosition(probe, m_Heading, *vel);
	}
		// fall through
	case tCorkScrewStateFly: {
		cControlData* input = m_pOwnerRacer->GetControlData(0);
		unsigned int keys = input->m_Buttons[1] | (input->m_Buttons[0] << 8);

		m_Heading.x = (m_WantedHeading.x - m_Heading.x) * p_time * 10.0f + m_Heading.x;
		m_Heading.y = (m_WantedHeading.y - m_Heading.y) * p_time * 10.0f + m_Heading.y;
		m_Heading.z = (m_WantedHeading.z - m_Heading.z) * p_time * 10.0f + m_Heading.z;
		Vector* dir = &m_Heading;
		dir->Normalise();

		// Steer: take the heading in the body's frame without its sideways part, and rebuild the
		// orientation from it.
		Matrix mat = *this->GetRotationMat();
		dir->TransposedMatMul(mat);
		dir->x = 0.0f;
		*dir *= mat;
		dir->Normalise();

		Vector col(mat.m[0][2], mat.m[1][2], mat.m[2][2]);
		Vector side;
		side.Cross(*dir, col);
		side.Normalise();

		Vector up;
		up.Cross(side, *dir);
		CorkScrewSetColumn(mat, 0, side.x, side.y, side.z);
		CorkScrewSetColumn(mat, 1, dir->x, dir->y, dir->z);
		CorkScrewSetColumn(mat, 2, up.x, up.y, up.z);

		Quaternion rot;
		rot = mat;
		this->SetOrientation(rot);

		if (keys & 8) {
			if (m_FlightTime > 0.6 && m_FireReleased == 0) {
				Quaternion saved = *this->GetQuaternion();

				Vector back;
				back.x = 0.0f;
				back.y = 0.0f;
				back.z = -2.0f;
				back *= mat;

				Vector* pos = this->GetPosition();
				back.x = back.x + pos->x;
				back.y = back.y + pos->y;
				back.z = back.z + pos->z;
				m_pOwnerRacer->SetPosition(back, 0);
				m_pOwnerRacer->SetOrientation(saved, 0);
			}
		} else {
			m_FireReleased = 1;
			if (m_pOwnerRacer->m_Mode == tRacerModeDriving) {
				((cLegoNormalRacer*) m_pOwnerRacer)->m_pCar->m_HitCooldown = 0.5f;
			}
		}

		if (m_FlightTime > 5.0f || m_Hit) {
			StopFurrow();
			DeactivateWeapon();
			gTheGameManager.pEffectsManager->m_pExplosionManager->InitiateBlastRing(Pos, 1.0f, 15.0f, 2.65f, 0.0f, m_RingColour1, m_RingColour2, 0);
			gTheGameManager.pEffectsManager->m_pExplosionManager->InitiateFireball(Pos, 1.0f);

			if (m_Hit && gpRenderer->GetDetailLevel() >= 4) {
				gTheGameManager.pEffectsManager->m_pExplosionManager->Initiate(Vector(Pos.x, Pos.y + 1.0f, Pos.z), 1.0f, 0x10);
			}

			m_Sounds[2]->StartSound();
		}

		float capped = m_FlightTime < 4.0f ? m_FlightTime : 4.0f;
		m_Speed = 50.0f - capped * 2.5f;
		UpdateEngineEffect();
		result = 1;
	}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x485110
void cWeaponCorkScrew::Render()
{
	sCorkQuad* quad = m_TrailQuads;
	cObject::Render();

	if (m_CorkState == tCorkScrewStateFly) {

		for (int i = 8; i != 0; i--) {
			int key = gpRenderer->GetZOrder(&quad->m_Verts[0].m_Pos);
			gpRenderer->Caches[0]->Add(tPolygon, 0, quad, key);
			quad++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x485160
void cWeaponCorkScrew::AddFurrow(Vector* p_pos, int p_flag)
{
	Vector pos = *p_pos;
	cEffectSkidmarks* trails = gTheGameManager.pEffectsManager->m_pCorkFurrow;

	if (m_Skidmark == -1) {
		m_Skidmark = trails->StartSkidmark(1.5f, pos, m_TrailDir, cBGRA(0x10, 0x10, 0x10, 0x20));
	}
	else {
		// One ternary of two colour temporaries (two separate calls compile differently).
		trails->AddSkidmark(m_Skidmark, pos, m_TrailDir, p_flag ? cBGRA(0x10, 0x10, 0x10, 0x20) : cBGRA(0x80, 0x80, 0x80, 0xff));
	}
	m_Sounds[3]->StartSound();
}

// FUNCTION: LEGORACERS2 0x485240
void cWeaponCorkScrew::StopFurrow()
{
	if (m_Skidmark != -1) {
		gTheGameManager.pEffectsManager->m_pCorkFurrow->CloseSkidmark(m_Skidmark);
		m_Sounds[3]->StopSound();
	}
}

// FUNCTION: LEGORACERS2 0x485270
void cWeaponCorkScrew::InitEngineEffect()
{
	int texture = m_TrailTextures[0];
	cBGRA col;
	col.Blue = 0xff;
	col.Green = 0xff;
	col.Red = 0xff;
	col.Alpha = 0xff;
	sCorkQuad* quad = m_TrailQuads;

	for (int i = 8; i != 0; i--) {
		quad->m_Blend = 2;
		quad->m_Texture = texture;
		quad->m_Verts[0].m_U = 0.0f;
		quad->m_Verts[1].m_U = 1.0f;
		quad->m_Verts[2].m_U = 0.0f;
		quad->m_Verts[3].m_U = 1.0f;
		quad->m_Verts[0].m_V = 1.0f;
		quad->m_Verts[1].m_V = 1.0f;
		quad->m_Verts[2].m_V = 0.0f;
		quad->m_Verts[3].m_V = 0.0f;
		quad->m_Verts[0].m_Colour = col;
		quad->m_Verts[1].m_Colour = col;
		quad->m_Verts[2].m_Colour = col;
		quad->m_Verts[3].m_Colour = col;
		quad++;
	}
}

// FUNCTION: LEGORACERS2 0x4852e0
void cWeaponCorkScrew::UpdateEngineEffect()
{
	Matrix mat = *this->GetRotationMat();
	int random = (rand() & 0x1f) + 0x10;
	float half = 0.75f;
	float depth = -2.0f;
	sCorkQuad* quad = m_TrailQuads;
	for (int k = 0; k < 32; k++) {
		SubFrame::Track(&m_TrailQuads[k >> 2].m_Verts[k & 3].m_Pos.x, 3, 6.0f); // PLUS
	}

	for (int i = 0; i < 8; i++) {
		Vector corner;

		quad->m_Texture = m_TrailTextures[m_TrailFrame >> 1];

		corner.x = -half;
		corner.y = half;
		corner.z = depth;
		corner *= mat;
		corner.x = corner.x + Pos.x;
		corner.y = corner.y + Pos.y;
		corner.z = corner.z + Pos.z;
		quad->m_Verts[0].m_Pos = corner;

		corner.x = half;
		corner.y = half;
		corner.z = depth;
		corner *= mat;
		corner.x = corner.x + Pos.x;
		corner.y = corner.y + Pos.y;
		corner.z = corner.z + Pos.z;
		quad->m_Verts[1].m_Pos = corner;

		corner.x = -half;
		corner.y = -half;
		corner.z = depth;
		corner *= mat;
		corner.x = corner.x + Pos.x;
		corner.y = corner.y + Pos.y;
		corner.z = corner.z + Pos.z;
		quad->m_Verts[2].m_Pos = corner;

		corner.x = half;
		corner.y = -half;
		corner.z = depth;
		corner *= mat;
		corner.x = corner.x + Pos.x;
		corner.y = corner.y + Pos.y;
		corner.z = corner.z + Pos.z;
		quad->m_Verts[3].m_Pos = corner;

		depth -= (float) random / 32.0f / 8.0f;
		half -= 0.09f;
		quad++;
	}

	m_TrailFrame++;
	if (m_TrailFrame == 8) {
		m_TrailFrame = 0;
	}
}



// FUNCTION: LEGORACERS2 0x485520
int cWeaponCorkScrew::PreparePhysics()
{
	if (m_CorkState == tCorkScrewStateFly) {
		T = Vector(0.0f, 0.0f, 0.0f);
		w = Vector(0.0f, 0.0f, 0.0f);
		L = Vector(0.0f, 0.0f, 0.0f);
		F = Vector(0.0f, 0.0f, 0.0f);

		cCollisionInfo hit;
		if (m_pSensor->GetSensorInfo(&hit)) {
			m_WantedHeading = hit.m_Normal;
			float back = hit.m_Depth - 1.2f;

			Vector target = *m_pSensor->GetPosition();
			target.AddScaled(m_pSensor->m_SweepDir, -back);
			target -= Pos;
			target.Normalise();

			m_WantedVel.SetScaled(target, m_Speed);

			Vector trail = *m_pSensor->GetPosition();
			trail.AddScaled(m_pSensor->m_SweepDir, -hit.m_Depth);
			m_TrailDir = m_WantedHeading;
			AddFurrow(&trail, 0);
			return 0;
		}

		StopFurrow();
		m_Hit = 1;
		m_WantedVel = Vel;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4857b0
int cWeaponCorkScrew::UpdatePhysics()
{
	if (m_CorkState == tCorkScrewStateFly) {
		float jitter;
		cRandom* random = cRandom::GetRandomWrapper();
		if (random->m_CriticalEnabled == 0) {
			jitter = 0.0f;
		} else {
			jitter = random->m_Float0.GetScaledRand(0.5f);
		}

		Vector diff = m_WantedVel;
		diff -= Vel;
		float step = cMobilePhysics::DeltaTime;
		Vel.AddScaled(diff, step * 10.0f);
		Pos.AddScaled(Vel, cMobilePhysics::DeltaTime);
		P = Vel;

		Vector smoke = Pos;
		smoke.y = smoke.y - 0.5f;
		gTheGameManager.pEffectsManager->m_pDustPuffs->MakeDustParticle(smoke, cBGRA(0x80, 0x80, 0x80, 0x80), 0.5f, jitter + 0.5f);

		Vector ahead = Pos;
		ahead.AddScaled(Vel, cMobilePhysics::DeltaTime);
		m_pSensor->SetSensorPosition(ahead, m_Heading, Vel);
		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x485980
void cWeaponCorkScrew::CollisionCallBack(cCollisionInfo* p_info, cPhysicsCollInfo& p_phys)
{
	m_Hit = 1;
}

// FUNCTION: LEGORACERS2 0x485990
int cWeaponCorkScrew::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	cObject* other = p_contact->m_Objects[0]->pOwner;
	if (this == other) {
		other = p_contact->m_Objects[1]->pOwner;
	}

	PlusBrickWalker::HitAt(Pos); // PLUS
	other->ProcessMessage(LRMSG_HitByCorkScrew, this);

	if (other->pPhysicsObject->IsMobile(0)) {
		// char local + if/return (as 0x410d70): the if folds to `and 1` after the char's movsx is fixed
		int pathed = other->pPhysicsObject->PathedMobile;
		char notPathed = ~pathed;
		if (notPathed & 1) {
			return 1;
		}
		return 0;
	}

	return 0;
}
