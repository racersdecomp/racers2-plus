#include "port/cockpit.h" // PLUS
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Game Objects/Plus Brick Walker.h" // PLUS
#include "Game Code/Game Objects/Plus Chop.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Control/Race Start.h"
#include "Engine/Core/Math Macros.h"
#include <math.h>
#include <string.h>
// UNSURE-NAME: a max() whose expansion is (a) < (b) ? (b) : (a); the windows.h form (a > b ? a : b) measured 98.33 / 99.74 here.
#define LR2MAX(a, b) ((a) < (b) ? (b) : (a))
#include "Engine/Render/Camera.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/Description Init.h"
#include "Engine/Physics/Collision Physics.h"
#include "Engine/Physics/Physical Surface Properties.h"
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Engine/Core/Random.h"
#include "Game Code/Game Objects/Collision SFX Holder.h"
#include "Engine/Physics/Base Force Objects.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Engine/Collision/scShell.h"
#include "Engine/Collision/scSphere.h"
#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Core/Debug Handling.h"
#include "Game Code/Game Control/Tour Control.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 21 unused class-static declarations move 3 of 3 guards of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20;
};


// The unit starts with its static initialisers: 2 pi (maths.h), NoName, float constants, wheel model names and
// the factory.

// GLOBAL: LEGORACERS2 0x531590
const float cLegoCar::m_CloseCamDist = 5.0f;
// GLOBAL: LEGORACERS2 0x531594
const float cLegoCar::m_TurboCamDist = 8.0f;
// GLOBAL: LEGORACERS2 0x531598
const float cLegoCar::m_CMaxPitTimer = 0.3f;

// GLOBAL: LEGORACERS2 0x56d998
sFileName gLegoWheelModelFileNames[14] = {
	sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
	sFileName("Game Data\\objects\\bricks\\adventures\\wheel jeep.MD2"),
	sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\chill_wheel.MD2"),
	sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\freeze_wheel.MD2"),
	sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\lightor_wheel.MD2"),
	sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\warrior_wheel.MD2"),
	sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\duster_wheel.MD2"),
	sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\ghost_wheel.MD2"),
	sFileName("Game Data\\objects\\bricks\\car_craze\\wheels\\snake_wheel.MD2"),
	sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
	sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
	sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
	sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2"),
	sFileName("Game Data\\Arctic\\Cars\\Models\\buggy_wheel.MD2")};

// GLOBAL: LEGORACERS2 0x56d6b8
cRegisterLegoCar RegisterLegoCar = cRegisterLegoCar("cLegoCar");


// FUNCTION: LEGORACERS2 0x4408a0
cLegoCar::cLegoCar(sInitLegoCar* p_desc)
	: cCar(p_desc), m_pRacer(p_desc->m_pRacer), m_pSurface(0), m_TurboBoost(0), m_WheelSoundsMuted(0),
	  m_CarFlags(0), m_TorqueBonus(0), m_GripBonus(0), m_SndWheelSpeed(0), m_SndWheelSlip(0), m_SkidFade(0),
	  m_BoostSoundLevel(0), m_LastImpactSoundFrame(0), m_pBricks(p_desc->m_pBricks), m_pShellManager(0), m_JoltImpact(0),
	  m_SfxImpact(0), m_ImpactSfx(0)
{
	for (int i = 0; i < 4; i++) {
		m_Wheels[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x440960
// cLegoCar::`scalar deleting destructor'

// Out of line; the body is the inlined ~cGeneralMobileFadable.
// FUNCTION: LEGORACERS2 0x440980
cLegoCar::~cLegoCar()
{
}

// cGeneralMobileFadable::`scalar deleting destructor' (0x42f3a0) is an ICF fold group: paired through the fold pin in
// third_party/strmbase/library_folds.txt (tools/foldsyms.py), whichever copy the linker keeps.








// FUNCTION: LEGORACERS2 0x4409a0
void cLegoCar::InitialiseObject()
{
	int created = 0;
	static sInitWheel WheelIniter(sInitGeneralMobile(
		sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.1f, 0), 10.0f,
					 MatDiag(1.0f, 1.0f, 1.0f)),
		gLegoWheelModelFileNames[0]
	), Vector(0.0f, 1.0f, 0.0f), Vector(1.0f, 0.0f, 0.0f));
	if (!GetControl().GetMemAlloced()) {
		created = 1;
		m_pWheelData = gpRaceData->RacerData[m_pRacer->m_RacerID].pWheelData;
		m_HasWheelSpheres = 0;
		for (unsigned int i = 0; i < 4; i++) {
			switch (i) {
			case 1:
				WheelIniter.m_WheelBit = 0x20;
				break;
			case 2:
				WheelIniter.m_WheelBit = 0x40;
				break;
			case 3:
				WheelIniter.m_WheelBit = 0x80;
				break;
			default:
				WheelIniter.m_WheelBit = 0x10;
				break;
			}
			if (i < 2) {
				WheelIniter.m_ControlFactors.z = 4.0f;
				WheelIniter.m_ControlFactors.x = 1.0f;
				WheelIniter.m_ControlFactors.y = 1.0f;
			}
			else {
				WheelIniter.m_ControlFactors.y = 4.0f;
				WheelIniter.m_ControlFactors.x = 0.0f;
				WheelIniter.m_ControlFactors.z = 6.0f;
			}
			WheelIniter.m_Friction = 2.4f;
			WheelIniter.m_InverseSpinInertia = 0.02f;
			WheelIniter.m_ContactHeightScale = 0.15f;
			WheelIniter.m_SpringStiffness = 30000.0f;
			WheelIniter.m_Damping = 4000.0f;
			WheelIniter.m_RestCompression = 0.6f;
			WheelIniter.m_Radius = 0.45f;
			WheelIniter.ObjName = String24("Car x Wheel x");
			int digit = m_pRacer->m_RacerID + '0';
			WheelIniter.ObjName.Name[4] = (char) digit;
			WheelIniter.ObjName.Name[0xc] = (char) i + '0';
			WheelIniter.m_Model = gLegoWheelModelFileNames[gpRaceData->RacerData[m_pRacer->m_RacerID].pWheelData->m_Type];
			m_Wheels[i] = new cLegoWheel(&WheelIniter);
			if (m_pWheelData->m_Type != 0 && m_pWheelData->m_Type <= 8) {
				m_WheelSpheres[i] = operator new(0x14);
				m_HasWheelSpheres = 1;
			}
			if (i == 0) {
				switch (m_pWheelData->m_Type) {
				case 1: {
					m_EngineSound = eEnginePetrol2;
					break;
				}
				case 2:
				case 3:
				case 4:
				case 5:
				case 6:
				case 7: {
					m_EngineSound = eEnginePetrol1;
					break;
				}
				case 9:
				case 11: {
					m_EngineSound = eEngineTwoStroke;
					break;
				}
				case 10: {
					m_EngineSound = eEngineLandYacht;
					break;
				}
				case 13: {
					m_EngineSound = eEngineUfo;
					break;
				}
				case 12: {
					m_EngineSound = eEngineBigDiesel;
					break;
				}
				default: {
					m_EngineSound = eEngineSmallDiesel;
					break;
				}
				}
			}
		}
		m_EngineSound = PlusChop::Engine(*m_pBricks, m_EngineSound); // PLUS
		// the brick sub-object (m_brickManager)
		sInitCarBrickManager bricksDesc(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")), m_pBricks, this);
		m_pBrickManager = new cCarBrickManager(&bricksDesc);
		m_pBrickManager->GetControl().SetNoAutoDelete(1);
		// sounds
		cPS2SoundInterface* snd = cSoundInterface::GetSoundSystem(1);
		String24 nameRev("Rev");
		String24 nameIdle("Idle");
		String24 nameSkid("Skid");
		String24 nameWhoosh("Whoosh");
		String24 nameBoom("Boom");
		String24 namePitHum("PitHum");
		String24 namePitAdd("PitAddBrick");
		String24 nameLost("BrickLost");
		String24 nameBroken("ChassisBroken");
		// Each case of the two engine switches is its own scope: the scope numbers are part of these statics' names
		// and decide their order in .bss.
		static sFileName Filename1;
		static sFileName Filename2;
		switch (m_EngineSound) {
		case eEngineTwoStroke: {
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\2strrev.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\2stidle.vag");
			break;
		}
		case eEngineSmallDiesel: {
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\smaldrev.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\smaldidl.vag");
			break;
		}
		case eEnginePetrol1: {
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\revpet1.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\idlepet2.vag");
			break;
		}
		case eEnginePetrol2: {
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\revpet2.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\idlepet2.vag");
			break;
		}
		case eEngineUfo: {
			Filename1 = sFileName("Game Data\\sounds\\mars\\ufo02.vag");
			Filename2 = sFileName("Game Data\\sounds\\mars\\blueeng.vag");
			break;
		}
		case eEngineLandYacht: {
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\landyat.vag");
			Filename2 = sFileName("Game Data\\sounds\\car effects\\looped\\gravel.vag");
			break;
		}
		case eEngineHelicopter: { // PLUS
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\chopper.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\planeidl.vag");
			break;
		}
		case eEngineBoat: { // PLUS
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\boatlrg.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\smaldidl.vag");
			break;
		}
		case eEngineSubmarine: { // PLUS
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\subloop.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\subloop.vag");
			break;
		}
		case eEnginePlane: { // PLUS
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\planfly2.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\planeidl.vag");
			break;
		}
		default: {
			Filename1 = sFileName("Game Data\\sounds\\engines\\looped\\bigdrev.vag");
			Filename2 = sFileName("Game Data\\sounds\\engines\\looped\\bigdidle.vag");
			break;
		}
		}
		static sFileName Filename3("Game Data\\sounds\\car effects\\looped\\gravel.vag");
		static sFileName Filename4("Game Data\\sounds\\engines\\looped\\rageloop.vag");
		static sFileName Filename5("Game Data\\sounds\\engines\\looped\\rageboom.vag");
		static sFileName Filename6("Game Data\\sounds\\common\\pitshum.vag");
		static sFileName Filename7("Game Data\\sounds\\front end\\newbrick.vag");
		static sFileName Filename8("Game Data\\sounds\\front end\\newbrick.vag");
		static sFileName Filename9("Game Data\\sounds\\front end\\delete.vag");
		sInitSoundEffect descRev(nameRev, Filename1, GetName());
		sInitSoundEffect descIdle(nameIdle, Filename2, GetName());
		sInitSoundEffect descSkid(nameSkid, Filename3, GetName());
		sInitSoundEffect descWhoosh(nameWhoosh, Filename4, GetName());
		sInitSoundEffect descBoom(nameBoom, Filename5, GetName());
		sInitSoundEffect descPitHum(namePitHum, Filename6, GetName());
		sInitSoundEffect descPitAdd(namePitAdd, Filename7, GetName());
		sInitSoundEffect descLost(nameLost, Filename8, GetName());
		sInitSoundEffect descBroken(nameBroken, Filename9, GetName());
		snd->SfxAddSound(&descRev, this, 0);
		snd->SfxAddSound(&descIdle, this, 0);
		snd->SfxAddSound(&descSkid, this, 0);
		snd->SfxAddSound(&descWhoosh, this, 0);
		snd->SfxAddSound(&descBoom, this, 0);
		snd->SfxAddSound(&descPitHum, this, 0);
		snd->SfxAddSound(&descPitAdd, this, 0);
		snd->SfxAddSound(&descLost, this, 0);
		snd->SfxAddSound(&descBroken, this, 0);
		m_Voices[1] = snd->SfxGetSound(this, &nameRev);
		m_Voices[0] = snd->SfxGetSound(this, &nameIdle);
		m_Voices[2] = snd->SfxGetSound(this, &nameSkid);
		m_Voices[3] = snd->SfxGetSound(this, &nameWhoosh);
		m_Voices[4] = snd->SfxGetSound(this, &nameBoom);
		m_Voices[5] = snd->SfxGetSound(this, &namePitHum);
		m_Voices[6] = snd->SfxGetSound(this, &namePitAdd);
		m_Voices[7] = snd->SfxGetSound(this, &nameLost);
		m_Voices[8] = snd->SfxGetSound(this, &nameBroken);
		m_Voices[0]->SetVol(0.0f, 0.0f);
		m_Voices[0]->SetPitch(0.0f);
		m_Voices[0]->SetFlags(0x5c0);
		m_Voices[1]->SetVol(0.0f, 0.0f);
		m_Voices[1]->SetPitch(0.0f);
		m_Voices[1]->SetFlags(0x5c0);
		m_Voices[2]->SetVol(0.0f, 0.0f);
		m_Voices[2]->SetPitch(0.0f);
		m_Voices[2]->SetFlags(0x580);
		m_Voices[2]->StopSound();
		m_Voices[3]->SetVol(0.7f, 0.7f);
		m_Voices[3]->SetPitch(1.0f);
		m_Voices[3]->SetFlags(0x5c0);
		m_Voices[3]->StopSound();
		m_Voices[4]->SetVol(0.7f, 0.7f);
		m_Voices[4]->SetPitch(1.0f);
		m_Voices[4]->SetFlags(0x1c0);
		m_Voices[4]->StopSound();
		m_Voices[5]->SetVol(0.7f, 0.7f);
		m_Voices[5]->SetPitch(1.0f);
		m_Voices[5]->SetFlags(0x580);
		m_Voices[5]->StopSound();
		m_Voices[6]->SetVol(0.9f, 0.9f);
		m_Voices[6]->SetPitch(1.0f);
		m_Voices[6]->SetFlags(0x180);
		m_Voices[6]->StopSound();
		m_Voices[7]->SetVol(0.9f, 0.9f);
		m_Voices[7]->SetPitch(1.0f);
		m_Voices[7]->SetFlags(0x180);
		m_Voices[7]->StopSound();
		m_Voices[8]->SetVol(0.9f, 0.9f);
		m_Voices[8]->SetPitch(1.0f);
		m_Voices[8]->SetFlags(0x180);
		m_Voices[8]->StopSound();
	}
	cCar::InitialiseObject();
	if (created == 1 && m_pRacer->CanHaveShield() == 1) {
		gTheGameManager.AddToShieldAnimator(pRenderObject, 0);
	}
	m_pBrickManager->InitialiseObject();
	// Named locals, not argument temporaries: that sets the frame size.
	Vector origin(0.0f, 0.0f, 0.0f);
	Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	SetPosition(origin);
	SetOrientation(rot);
	GetMobilePhysics()->PhysicsGroup = m_pRacer->m_PhysicsGroup; // through the body accessor, so that m_racer is reloaded
	m_pWheelData = gpRaceData->RacerData[m_pRacer->m_RacerID].pWheelData;
	m_EngineTime = 0.3f;
	m_RenderOffset = m_pWheelData->m_C;
	Vector pos;
	for (unsigned int i = 0; i < 4; i++) {
		cLegoWheel* w = m_Wheels[i];
		sCarBuilderEntry* layout = m_pWheelData;
		if (layout->m_Type >= 2 && layout->m_Type <= 8) {
			switch (i) {
			case 0:
				pos.x = layout->m_A.x + layout->m_B.x;
				pos.z = layout->m_A.z + layout->m_B.z;
				break;
			case 2:
				pos.x = layout->m_A.x + layout->m_B.x;
				pos.z = layout->m_A.z - layout->m_B.z;
				break;
			case 3:
				pos.x = layout->m_A.x - layout->m_B.x;
				pos.z = layout->m_A.z - layout->m_B.z;
				break;
			default:
				pos.x = layout->m_A.x - layout->m_B.x;
				pos.z = layout->m_A.z + layout->m_B.z;
				break;
			}
		}
		else {
			switch (i) {
			case 1:
				pos.x = layout->m_A.x + layout->m_B.x;
				pos.z = layout->m_A.z + layout->m_B.z;
				break;
			case 2:
				pos.x = layout->m_A.x - layout->m_B.x;
				pos.z = layout->m_A.z - layout->m_B.z;
				break;
			case 3:
				pos.x = layout->m_A.x + layout->m_B.x;
				pos.z = layout->m_A.z - layout->m_B.z;
				break;
			default:
				pos.x = layout->m_A.x - layout->m_B.x;
				pos.z = layout->m_A.z + layout->m_B.z;
				break;
			}
		}
		pos.y = layout->m_A.y;
		Vector dir;
		switch (i) {
		case 1:
			dir = Vector(0.8f, 0.0f, 1.5f);
			break;
		case 2:
			dir = Vector(-0.8f, 0.0f, -1.5f);
			break;
		case 3:
			dir = Vector(0.8f, 0.0f, -1.5f);
			break;
		default:
			dir = Vector(-0.8f, 0.0f, 1.5f);
			break;
		}
		w->m_LayoutOffsetSub = dir;
		w->m_LayoutOffsetAdd = pos;
		WheelIniter.m_Body.InitAtomPhys.Pos = dir;
		w->InitialiseObject();
		w->LinkToParent(this, 0);
		if (m_HasWheelSpheres != 0) {
			cCollisionShell* shell = ((cCollisionObject*) w->GetCollisionObject())->m_pModel;
			if (shell->m_Shape.m_numSpheres < 1) {
				shell->m_Shape.m_pSpheres = (scSphere*) m_WheelSpheres[i];
				shell->m_Shape.m_numSpheres = 1;
			}
			shell->m_Shape.m_pSpheres->m_Centre = Vector(0.0f, 0.0f, 0.0f);
			shell->m_Shape.m_pSpheres->m_Radius = 0.5f;
			shell->m_Shape.m_pSpheres->m_RadiusSq = 0.2f;
		}
		if (created == 1) {
			if (m_pWheelData->m_Type <= 8 && gpRenderer->UsesShadowVolumes() == 1) {
				w->pRenderObject->SetShadowable(1, 0, 1);
			}
			if (m_pRacer->CanHaveShield() == 1) {
				gTheGameManager.AddToShieldAnimator(w->pRenderObject, 0);
			}
		}
		w->PhysicsGroup = tPhysicsGroupWheel;
		if (m_pWheelData->m_Type <= 8) {
			w->GetControl().SetRenderSleep(0);
		}
		else {
			w->GetControl().SetRenderSleep(1);
		}
	}
	if (created == 1) {
		ManageTextureAnimation(1, pRenderObject);
	}
	m_Wheels[0]->m_pPartner = m_Wheels[1];
	m_Wheels[1]->m_pPartner = m_Wheels[0];
	m_Wheels[2]->m_pPartner = m_Wheels[3];
	m_Wheels[3]->m_pPartner = m_Wheels[2];
	cLegoRacer* params = m_pRacer;
	m_UprightState = -1;
	m_WheelsOnGround = 0;
	m_UprightStateFrames = 0;
	m_TorqueBonus = params->m_EngineUpgrade + params->m_EngineUpgrade;
	float f74 = params->m_WheelUpgrade;
	m_GripBonus = f74;
	float f78 = params->m_ShieldUpgrade;
	m_DamageResistance = f78;
	m_BareChassisHealth = 3.0f;
	m_BricksHealth = 12.0f;
	m_maxHealth = 15.0f;
	m_Health = 15.0f;
	m_CamDistance = cLegoCar::m_CloseCamDist;
	int count = m_pBrickManager->m_numBricks;
	if (count == 0) {
		count = 1;
	}
	m_PitFixAmount = 0.0f;
	m_pSurface = &params->m_Surface;
	m_HealthPerBrick = 12.0f / (float) count;
	m_PitFixCooldown = 0.0f;
	m_PitTimer = 0.0f;
	m_HitStrength = 0.0f;
	m_HitCooldown = 0.0f;
	sBrickCreationWrapper* bricks = m_pBricks;
	m_CamScale = (bricks->CarMaxBound.z - bricks->CarMinBound.z) * 0.15f;
	if (m_CamScale < 1.0f) {
		m_CamScale = 1.0f;
	}
	PlusSpecial::Load(this); // PLUS
}

// FUNCTION: LEGORACERS2 0x4425a0
void cLegoCar::ShutDownObject()
{
	PlusSpecial::Unload(this); // PLUS
	ManageTextureAnimation(0, pRenderObject);
	int i;
	for (i = 3; i >= 0; i--) {
		cLegoWheel* wheel = m_Wheels[i];
		if (m_HasWheelSpheres) { // PORT: the original does this after the wheels are gone, in deleted memory
			cCollisionShell* shell = wheel->pCollObject->m_pModel;
			shell->m_Shape.m_pSpheres = 0;
			shell->m_Shape.m_numSpheres = 0;
		}
		if (m_pRacer->CanHaveShield() == 1) {
			gTheGameManager.RemoveFromShieldAnimator(wheel->pRenderObject);
		}
		if (m_pWheelData->m_Type <= 8) {
			if (gpRenderer->UsesShadowVolumes() == 1) {
				wheel->pRenderObject->SetShadowable(0, 0, 1);
			}
		}
		wheel->ShutDownObject();
	}
	m_pBrickManager->ShutDownObject();
	if (m_pRacer->CanHaveShield() == 1) {
		gTheGameManager.RemoveFromShieldAnimator(pRenderObject);
	}
	cGeneralMobile::ShutDownObject();
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sound->SfxRemoveSound(m_Voices[8]);
	sound->SfxRemoveSound(m_Voices[7]);
	sound->SfxRemoveSound(m_Voices[6]);
	sound->SfxRemoveSound(m_Voices[5]);
	sound->SfxRemoveSound(m_Voices[4]);
	sound->SfxRemoveSound(m_Voices[3]);
	sound->SfxRemoveSound(m_Voices[2]);
	sound->SfxRemoveSound(m_Voices[1]);
	sound->SfxRemoveSound(m_Voices[0]);
	if (m_pBrickManager) {
		delete m_pBrickManager;
	}
	for (i = 3; i >= 0; i--) {
		if (m_HasWheelSpheres) {
			delete m_WheelSpheres[i];
		}
		if (m_Wheels[i]) {
			delete m_Wheels[i];
		}
	}
}

// GLOBAL: LEGORACERS2 0x53159c
const float cLegoCar::m_CMaxPitHumVol = 0.7f;


// Runs a timer down to zero.
// UNSURE-NAME: invented helper name.
inline void CountDownTimer(float& p_timer, float p_time)
{
	if (p_timer > 0.0f) {
		p_timer = p_timer - p_time;
		if (p_timer < 0.0f) {
			p_timer = 0.0f;
		}
	}
}

// FUNCTION: LEGORACERS2 0x442730
int cLegoCar::UpdateObject(float p_time)
{
	float f13;
	if (m_CarFlags & 1) {
		m_CarFlags |= 8;
	}
	else {
		m_CarFlags &= ~8;
	}
	m_CarFlags &= 0xfffffffc;
	int changed = 0;
	// The engine timer is spelled at each use: a `float&` local would change the order of the compare and stores.
	if (m_EngineTime >= 4.0f || m_pRacer->GetRacerControl() != tRacerControlComputer
		|| gTheGameManager.pRaceManager == 0) {
		m_EngineTime = 5.0f;
	}
	else if (gTheGameManager.pRaceManager->m_State >= tRaceManagerStateRacing) {
		m_EngineTime = p_time + m_EngineTime;
	}
	cLegoRacer* params = m_pRacer;
	if (params) {
		m_FadeValue = params->GetFadeValue();
		int follow = params->m_RenderInAllCameras;
		cCamera* camera = params->m_pRenderCamera;
		if (follow != 0) {
			m_RenderInAllCameras = 1;
		}
		else {
			m_pRenderCam = camera;
			m_RenderInAllCameras = 0;
		}
		if (params->CanHaveShield() == 1) {
			pRenderObject->SetForcedMaterial(m_pRacer->m_ForcedMaterial);
			pRenderObject->SetForcedTexture(m_pRacer->m_ForcedTexture);
			pRenderObject->SetOverrideType(1);
			params = m_pRacer;
			if (params->m_ShieldDuration > 0.0f) {
				gTheGameManager.SetShieldAnimator(pRenderObject, params->GetShieldFade());
			}
		}
		cLegoWheel** wheel = m_Wheels;
		int n = 4;
		do {
			cLegoWheel* w = *wheel;
			w->m_FadeValue = m_pRacer->GetFadeValue();
			cLegoRacer* p = m_pRacer;
			int wfollow = p->m_RenderInAllCameras;
			cCamera* wcamera = p->m_pRenderCamera;
			if (wfollow != 0) {
				w->m_RenderInAllCameras = 1;
			}
			else {
				w->m_pRenderCam = wcamera;
				w->m_RenderInAllCameras = 0;
			}
			if (m_pRacer->CanHaveShield() == 1) {
				w->pRenderObject->SetForcedMaterial(m_pRacer->m_ForcedMaterial);
				w->pRenderObject->SetForcedTexture(m_pRacer->m_ForcedTexture);
				w->pRenderObject->SetOverrideType(1);
				params = m_pRacer;
				if (params->m_ShieldDuration > 0.0f) {
					gTheGameManager.SetShieldAnimator(w->pRenderObject, params->GetShieldFade());
				}
			}
			wheel++;
			n--;
		} while (n != 0);
	}
	cRacerGhostCar* sub = m_pRacer->GetGhostCar();
	if (sub != 0) {
		if (sub->m_GhostMode == 1) {
			ProcessSounds();
		}
	}
	else {
		ProcessSounds();
	}
	if (m_KillMotionTime > 0.0f) {
		m_KillMotionTime = m_KillMotionTime - p_time;
	}
	else {
		m_KillMotionTime = 0.0f;
	}
	if (m_KillMotionTime > 0.0f) {
		if (m_SteerAngle != 0.0f) {
			changed = 1;
		}
		if (m_EngineTorque != 0.0f) {
			changed = 1;
		}
		if (m_TurboBoost != 0.0f) {
			changed = 1;
		}
		ZeroKineticEnergy();
		return changed;
	}
	cControlData input = *m_pRacer->GetControlData(0);
	float speed = sqrtf(Vel.DotXYZ(Vel)); // PORT: grouped as the original
	float s = 0.0f;
	if (speed < 28.0f) {
		s = (28.0f - speed) * 0.035714287f;
	}
	float oldSteer = m_SteerAngle;
	// PORT: grouped as the original: GetAxis would multiply the stick by 1/127 first
	m_SteerAngle = (s * 0.3f + 0.5f) * m_maxSteerAngle * (float) input.m_D[0] * 0.007874016f;
	if (m_pRacer->IgnoresController() == 1) {
		m_SteerAngle = 0.0f;
	}
	float oldSpeed = m_EngineTorque;
	if ((m_ControlFlags & 2) == 2) {
		m_EngineTorque = 0.0f;
	}
	else {
		float limit = (s * 10000.0f) + 10000.0f;
		m_maxEngineTorque = limit;
		// (forward + 1) * limit is rounded into f13 before the product with f12.
		f13 = (m_TurboBoost + 1.0f) * limit;
		// UNSURE-PAREN: FLOAT-PAREN-BARRIER grouping (likely a macro in the original).
		float f3 = (float) input.GetLowButton(2) * 0.1f + ((float) input.GetLowButton(0) * -0.1f);
		float w = m_EngineTorqueRate;
		float f1 = m_pRacer->GetRageBoost();
		float f12 = m_TorqueBonus + 1.0f;
		const float bonus = Tour::EngineBonus(m_pRacer, m_TorqueBonus); // PLUS: the cards that come and go
		if (bonus != 0.0f) {
			f12 += bonus;
		}
		if (f1 != 0.0f) {
			f12 = (f1 + f1) + f12;
			m_CarFlags |= 4;
		}
		else {
			m_CarFlags &= 0xfffffffb;
		}
		f13 = f12 * f13;
		w = w * f12 * f3 * f13;
		if ((m_EngineTorque > 0.0f && w < 0.0f) || (m_EngineTorque < 0.0f && w > 0.0f)) {
			m_EngineTorque = 0.0f;
		}
		w = w + m_EngineTorque;
		m_EngineTorque = w;
		if (f3 == 0.0f) {
			m_EngineTorque = (float) MulX87(F32(w), 0.75f); // PORT: MulX87, as the next two products of the torque
		}
		if (m_EngineTorque > f13) {
			m_EngineTorque = f13;
		}
		if (-f13 > m_EngineTorque) {
			m_EngineTorque = -f13;
		}
		if (f1 > 0.0f && m_EngineTorque != 0.0f) {
			((cLegoNormalRacer*) m_pRacer)->DoWheelie(p_time);
		}
	}
	float oldForward = m_TurboBoost;
	m_TurboBoost = m_TurboBoost - g_turboDrainRate * p_time;
	if (m_TurboBoost < 0.0f) {
		m_TurboBoost = 0.0f;
	}
	float f2 = 1.0f;
	if (speed < 28.0f) {
		f2 = speed * 0.035714287f;
	}
	m_EngineTorque = (float) MulX87(MulX87(2.0f - f2 * Tour::Drag(m_pRacer, m_pSurface->m_Drag), F32(m_EngineTorque)), 0.5f);
	if ((m_ControlFlags & 4) == 4) {
		m_BrakeTorqueMagnitude = m_maxBrakeTorque;
	}
	else {
		m_BrakeTorqueMagnitude = (float) input.GetLowButton(1) * m_maxBrakeTorque;
	}
	if (m_BrakeTorqueMagnitude != 0.0f) {
		m_EngineTorque = 0.0f;
	}
	float scale = m_pRacer->GetTorqueScale();
	float newSpeed = (float) MulX87(scale, F32(m_EngineTorque));
	m_EngineTorque = newSpeed;
	m_BrakeTorqueMagnitude = scale * m_BrakeTorqueMagnitude;
	if (newSpeed != oldSpeed) {
		changed = 1;
	}
	if (m_SteerAngle != oldSteer) {
		changed = 1;
	}
	if (oldForward != m_TurboBoost) {
		changed = 1;
	}
	SendThatCarToTheFudgeFactory();
	CountDownTimer(m_PitFixCooldown, p_time);
	if (m_PitTimer > 0.0f) {
		m_PitTimer = m_PitTimer - p_time;
		if (m_PitTimer <= 0.0f) {
			m_PitTimer = 0.0f;
			m_Voices[5]->StopSound();
		}
		float v = (cLegoCar::m_CMaxPitHumVol / cLegoCar::m_CMaxPitTimer) * m_PitTimer;
		m_Voices[5]->SetVol(v, v);
	}
	CountDownTimer(m_HitCooldown, p_time);
	SndCalcBestWheelSpeed();
	SndCalcBestWheelSlip();
	FXSmoke();
	SetFeedback(speed);
	params = m_pRacer;
	if (params->IsOnMagnaTrack() && m_WheelsOnGround != 0 && params->m_Surface.m_Type != 100) {
		params->m_MagnaTrack.Reset();
		m_pRacer->m_RacerFlags &= 0xfffffffb;
	}
	PlusSpecial::Update(this, p_time); // PLUS
	return changed;
}

// FUNCTION: LEGORACERS2 0x442f20
int cLegoCar::PreparePhysics()
{
	cLegoRacer* params = m_pRacer;
	params->m_Surface.ResetGrip();
	params = m_pRacer;
	Vector* velocity = &P;
	Vector* angular = &L;
	Vector* force = &F;
	Vector* torque = &T;
	if (params->m_RacerFlags & 4) {
		float normalShare = params->m_MagnaTrack.m_Fade;
		Vector sum;
		cLegoWheel** wheel = m_Wheels;
		sum.Set(0.0f, 1.0f, 0.0f);
		int touching = 0;
		int n = 4;
		do {
			cLegoWheel* thisWheel = *wheel;
			if (thisWheel->m_SpecialSurfaceFrames != 0) {
				sum += thisWheel->m_ContactNormal;
				touching++;
			}
			wheel++;
			n--;
		} while (n != 0);
		if (touching == 0) {
			sum = params->m_MagnaTrack.m_Up;
		}
		else if (touching > 1) {
			sum.Normalise();
		}
		params = m_pRacer;
		params->m_MagnaTrack.m_Up = sum;
		float drag = cMobilePhysics::PhysicsDampingConst;
		torque->x = drag * angular->x;
		torque->y = drag * angular->y;
		torque->z = drag * angular->z;
		drag = cMobilePhysics::PhysicsDampingConst;
		force->x = drag * velocity->x;
		force->y = drag * velocity->y;
		force->z = drag * velocity->z;
		float weight = cMobilePhysics::AccelDueToGravity * Mass;
		float scale;
		sum.x *= (scale = weight * normalShare);
		sum.y *= scale;
		sum.z *= scale;
		*force += sum;
		F.y = (1.0f - normalShare) * weight + F.y;
		return 0;
	}
	if (gTheGameManager.GetGameState() == tGSBonus && params->m_RacerID == 0) {
		float drag = cMobilePhysics::PhysicsDampingConst;
		torque->x = drag * angular->x;
		torque->y = drag * angular->y;
		torque->z = drag * angular->z;
		drag = cMobilePhysics::PhysicsDampingConst;
		force->x = drag * velocity->x;
		force->y = drag * velocity->y;
		force->z = drag * velocity->z;
		float gravity = GetBonusGameManager()->BonusGameGravity();
		force->y = gravity * Mass + force->y;
		return 0;
	}
	return StandardPreparePhysics();
}

// FUNCTION: LEGORACERS2 0x4431a0
int cLegoCar::UpdatePhysics()
{
	unsigned int& flags = m_ControlFlags; // UNSURE-REF: reference local reproduces original order; author intent unverified
	float throttle = m_EngineTorque;
	flags &= ~8;
	Vector* vel = &Vel;
	if (throttle == 0.0f && (m_ContactWheelBits & 0xf0) == 0xf0 && vel->DotXYZ(*vel) < 0.15f) { // PORT: grouped as the original
		*vel = Vector(0, 0, 0);
		P = Vector(0, 0, 0);
		F = Vector(0, 0, 0);
		T = Vector(0, 0, 0);
		L = Vector(0, 0, 0);
		w = Vector(0, 0, 0);
		flags |= 8;
	}
	return cGeneralMobile::UpdatePhysics();
}

// The default header of a description: the given flags, "NoName", the default parent name (UNSURE-NAME).
// The flags are an argument and the names are in the init list: both affect inlining and evaluation order.
struct sLcDefaultHeader : public sInitCObject {
	sLcDefaultHeader(const cObjectControl& p_state) : sInitCObject(p_state, &String24("NoName"), &String24("")) {}
};

// Creates a "cLegoCar" from the driver p_params, at p_pos, named p_name. The description lives in function-local
// statics, so the position of the FIRST call stays in them.
// FUNCTION: LEGORACERS2 0x443360
cLegoCar* cLegoCar::CreateALegoCar(cLegoRacer* p_params, char* p_name, const Vector& p_pos)
{
	static sPlacementDesc DefaultLegoCarAtomPhysics(p_pos, Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.05f, 0.0f, 0);
	static sInitMobilePhysics DefaultLegoCarPhysics(DefaultLegoCarAtomPhysics, 1000.0f, MatDiag(0.001f, 0.001f, 0.001f));
	static sInitCar CarInit(sInitGeneralMobile(
		sLcDefaultHeader(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0)), DefaultLegoCarPhysics,
		"game data\\objects\\bricks\\arctic\\Chassis\\arctic buggy chassis.MD2"
	));
	static sHandlingValues DefaultHandling(2.4f, 2.4f, 0.7f);
	static sInitLegoCar LegoCarInit(CarInit, p_params, 0, &DefaultHandling);
	sBrickCreationWrapper* entry = &gpRaceData->RacerData[p_params->m_RacerID].Bricks;
	CarInit.ObjName = String24(p_name);
	LegoCarInit.ObjName = String24(p_name);
	CarInit.m_DriveValues.m_maxEngineTorque = 10000.0f;
	LegoCarInit.m_pBricks = entry;
	LegoCarInit.m_pRacer = p_params;
	return (cLegoCar*) g_objectFactoryList.ObjectFactory(String24("cLegoCar"), sizeof(sInitLegoCar), &LegoCarInit, 1);
}

// FUNCTION: LEGORACERS2 0x4436e0
void cLegoCar::StoreSubFrameState(const Vector& p_pos, const Quaternion& p_rot)
{
	Vector pos = p_pos;
	cLegoRacer* params = m_pRacer;
	Vector offset = params->m_PositionOffset;
	pos += offset;
	Quaternion rot = p_rot;
	rot *= params->GetTilt();
	cObject::StoreSubFrameState(pos, rot);
}

// FUNCTION: LEGORACERS2 0x443790
void cLegoCar::SpeedBoost(float p_boost)
{
	p_boost = (g_boostForceScale * p_boost) * Mass;
	Matrix mat = *GetRotationMat();
	Vector dir;
	dir.x = mat.Get(2);
	dir.y = mat.Get(5);
	dir.z = mat.Get(8);
	dir *= p_boost;
	P += dir;
}

// FUNCTION: LEGORACERS2 0x443830
void cLegoCar::GetBackWheelPos(Vector* p_out)
{
	*p_out = *m_Wheels[2]->GetPosition();
	Vector* wheelPos = m_Wheels[3]->GetPosition();
	p_out->x = wheelPos->x + p_out->x;
	p_out->y = wheelPos->y + p_out->y;
	p_out->z = wheelPos->z + p_out->z;
	p_out->x = p_out->x * 0.5f;
	p_out->y = p_out->y * 0.5f;
	p_out->z = p_out->z * 0.5f;
}

// FUNCTION: LEGORACERS2 0x4438b0
void cLegoCar::GetBackWheelOffset(Vector* p_out)
{
	*p_out = m_Wheels[2]->OffsetPos;
	Vector offset = m_Wheels[3]->OffsetPos;
	*p_out += offset;
	*p_out *= 0.5f;
}

// FUNCTION: LEGORACERS2 0x443930
void cLegoCar::CalcWheeliePosOffset(Vector& p_out, Quaternion& p_rot)
{
	Vector mid;
	Vector offset;
	Matrix rotMat;
	Matrix bodyMat;
	GetBackWheelOffset(&offset);
	rotMat = p_rot;
	offset *= rotMat;
	bodyMat = *(GetQuaternion());
	offset *= bodyMat;
	GetBackWheelPos(&mid);
	mid -= *GetPosition();
	mid -= offset;
	p_out += mid;
}

// FUNCTION: LEGORACERS2 0x4439f0
void cLegoCar::ProcessMessage(String24& p_name, void* p_data)
{
	intptr_t p_value = (intptr_t) p_data; // PORT
	String24* name = &p_name;
	if (*name == LRMSG_HitPickup) {
		m_pRacer->ProcessMessage(LRMSG_HitPickup, (void*) p_value);
		return;
	}
	if (*name == LRMSG_HitRacer) {
		m_pRacer->ProcessMessage(LRMSG_HitRacer, (void*) p_value);
		return;
	}
	if (*name == LRMSG_HitGoldenBrick) {
		m_pRacer->ProcessMessage(LRMSG_HitGoldenBrick, (void*) p_value);
		return;
	}
	if (*name == LRMSG_HitBonusVortex) {
		m_pRacer->ProcessMessage(LRMSG_HitBonusVortex, (void*) p_value);
		return;
	}
	if (*name == LRMSG_HitByCorkScrew) {
		m_pRacer->ProcessMessage(LRMSG_HitByCorkScrew, (void*) p_value);
	}
	if (*name == LRMSG_HitBySlizer) {
		m_pRacer->ProcessMessage(LRMSG_HitBySlizer, (void*) p_value);
	}
	if (*name == LRMSG_HitByBloodhound) {
		m_pRacer->ProcessMessage(LRMSG_HitByBloodhound, (void*) p_value);
	}
	if (*name == LRMSG_HitBonusPickup) {
		m_pRacer->ProcessMessage(LRMSG_HitBonusPickup, (void*) p_value);
	}
	if (*name == LRMSG_HitIceSpike) {
		m_pRacer->ProcessMessage(LRMSG_HitIceSpike, (void*) p_value);
	}
	if (*name == LRMSG_HitPits) {
		NotifyPitFix(*(float*) p_value);
	}
}

// FUNCTION: LEGORACERS2 0x443c00
int cLegoCar::SpecialCameraControl(cCamera* p_camera, int& p_result)
{
	float limit = cLegoCar::m_CloseCamDist;
	if (m_CarFlags & 4) {
		limit = cLegoCar::m_TurboCamDist;
	}
	limit = limit * m_CamScale;
	float scale = m_CamScale;
	if (limit > m_CamDistance) {
		m_CamDistance = cMobilePhysics::DeltaTime * 10.0f + m_CamDistance;
		if (m_CamDistance > limit) {
			m_CamDistance = limit;
		}
	}
	else if (limit < m_CamDistance) {
		m_CamDistance = m_CamDistance - cMobilePhysics::DeltaTime * 3.0f;
		if (m_CamDistance < limit) {
			m_CamDistance = limit;
		}
	}
	float lookUp, eyeUp; // PLUS: over a walker's back
	float size = PlusSpecial::Camera(this, lookUp, eyeUp);
	m_pRacer->ProcessNormalRacerCamera(p_camera, p_result, m_CamDistance * size, scale * size, lookUp, eyeUp);
	return 1;
}


// FUNCTION: LEGORACERS2 0x443cd0
void cLegoCar::SendThatCarToTheFudgeFactory()
{
	if (m_pRacer->m_RacerFlags & 4) {
		return;
	}
	int count = 0;
	// Zeroed by the constructor.
	Vector sum(0.0f, 0.0f, 0.0f);
	for (int i = 0; i < 4; i++) {
		if (m_Wheels[i]->m_pTouchedObject != 0) {
			Vector contact = m_Wheels[i]->m_ContactNormal;
			count++;
			sum += contact;
		}
	}
	m_WheelsOnGround = count;
	Matrix* m = GetRotationMat();
	Vector fwd;
	m->Column(2, fwd);
	Quaternion target(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	Quaternion rot = *GetQuaternion();
	int backwards = 0;
	Vector from = fwd;
	Vector vel = Vel;
	if (from.Dot(vel) < 0.0f) {
		backwards = 1;
	}
	Vector up(0.0f, 1.0f, 0.0f);
	if (count == 4) {
		if (m_UprightState == 1) {
			m_UprightStateFrames++;
			return;
		}
		m_UprightState = 1;
		m_UprightStateFrames = 0;
		return;
	}
	L *= 0.8f;
	w *= 0.8f;
	T *= 0.8f;
	int state = m_UprightState;
	if (count < 2) {
		if (state == -1) {
			return;
		}
		if (state == 0) {
			m_UprightStateFrames++;
			from = m_RecoveryDirection;
		}
		else {
			m_UprightState = 0;
			m_UprightStateFrames = 0;
			m_UprightRotation = rot;
			from = Vel;
			from.y = 0.0f;
			if (from.x == 0.0f && from.z == 0.0f) {
				from = fwd;
				from.y = 0.0f;
			}
			if (backwards) {
				from.x = from.x * -1.0f;
				from.y = 0.0f;
				from.z = from.z * -1.0f;
			}
			m_RecoveryDirection = from;
		}
		cLegoRacer* params = m_pRacer;
		if (params->m_RacerFlags & 4) {
			up = params->m_MagnaTrack.m_Up;
		}
		else if (gpRaceData->m_pBaseTerrain != 0) {
			Vector pos = *GetPosition();
			Vector hit;
			Vector scratch;
			// Called on the terrain directly: the object is loaded before the arguments.
			if (gpRaceData->m_pBaseTerrain->GetSupportPoint(pos, scratch, hit) != 0) {
				up = hit;
			}
		}
		target.CreateLineOfSightOri(from, Vector(0.0f, 0.0f, 0.0f), up, 0);
		Vector col;
		m->Column(1, col);
		float d = LR2MAX(up.Dot(col), 0.0f);
		rot.LinearInterpolatation(target, rot, (1.0f - d) * 0.08f);
	}
	else {
		if (state == 1) {
			m_UprightStateFrames++;
		}
		else {
			m_UprightState = 1;
			m_UprightStateFrames = 0;
		}
		if (fwd.Dot(Vel) < 0.3f) {
			return;
		}
		float len = sqrtf(sum.DotXZY(sum)); // PORT: grouped as the original
		if (len < 0.01f) {
			return;
		}
		sum *= 1.0f / len;
		target.CreateLineOfSightOri(fwd, Vector(0.0f, 0.0f, 0.0f), sum, 0);
		rot.LinearInterpolatation(target, rot, 0.08f);
	}
	SetOrientation(rot);
}

// FUNCTION: LEGORACERS2 0x444280
void cLegoCar::SndCalcBestWheelSpeed()
{
	if (m_WheelSoundsMuted) {
		m_SndWheelSpeed = 0;
		return;
	}

	float best = 0;
	cLegoWheel** wheel = m_Wheels;
	for (int i = 0; i < 4; i++, wheel++) {
		float value = (*wheel)->m_SpinSpeed;
		float speed = AbsBits(value);
		if (speed < 12.0f) {
			speed = 12.0f;
		}
		if (speed > best) {
			best = speed;
		}
	}
	m_SndWheelSpeed = best;
}

// FUNCTION: LEGORACERS2 0x444310
void cLegoCar::SndCalcBestWheelSlip()
{
	if (m_WheelSoundsMuted) {
		m_SndWheelSlip = 0;
		return;
	}

	float best = 0.0f;
	cLegoWheel** wheel = &m_Wheels[2];
	for (int i = 0; i < 2; i++, wheel++) {
		float value = (*wheel)->m_SlipSpeed;
		if (value > best) {
			best = value;
		}
	}
	m_SndWheelSlip = best;
}

// STAND-IN, size fitted: PS2 cLegoCar::RemoveTheWheels is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLegoCar::RemoveTheWheels()
{
}

// FUNCTION: LEGORACERS2 0x444370
void cLegoCar::DisableCar()
{
	GetControl().SetRenderSleep(1);
	GetControl().SetPhysicsSleep(1);
	GetControl().SetUpdateSleep(1);
	cCollisionSystem::DisableCollisions(pCollObject);
	cLegoWheel** wheel = m_Wheels;
	for (int i = 0; i < 4; i++, wheel++) {
		cLegoWheel* thisWheel = *wheel;
		thisWheel->GetControl().SetRenderSleep(1);
		thisWheel->GetControl().SetPhysicsSleep(1);
		thisWheel->GetControl().SetUpdateSleep(1);
		cCollisionSystem::DisableCollisions(thisWheel->pCollObject);
	}
	StopSounds();
}

// FUNCTION: LEGORACERS2 0x444440
void cLegoCar::EnableCar()
{
	GetControl().SetRenderSleep(0);
	GetControl().SetPhysicsSleep(0);
	GetControl().SetUpdateSleep(0);
	cCollisionSystem::EnableCollisions(pCollObject);
	cLegoWheel** wheel = m_Wheels;
	for (int i = 0; i < 4; i++, wheel++) {
		cLegoWheel* thisWheel = *wheel;
		if (m_pWheelData->m_Type <= 8) {
			thisWheel->GetControl().SetRenderSleep(0);
		}
		thisWheel->GetControl().SetPhysicsSleep(0);
		thisWheel->GetControl().SetUpdateSleep(0);
		cCollisionSystem::EnableCollisions(thisWheel->pCollObject);
	}
	SetOrientation(*m_pRacer->GetOrientation());
	SetPosition(*m_pRacer->GetPosition());
	RequestKillMotion(cAtomPhysics::PhysicsDeltaTime * 4.0f);
}

// FUNCTION: LEGORACERS2 0x444530
void cLegoCar::DamageChassis(float p_amount)
{
	m_Health -= p_amount;
	if (m_Health <= 0.0f) {
		m_Health = 0;
		m_pBrickManager->DetatchAllBricks(5.0f);
		m_Voices[8]->StartSound();
	}
}

// FUNCTION: LEGORACERS2 0x444580
void cLegoCar::RepairChassis(float p_amount)
{
	m_Health = p_amount + m_Health;
}

// FUNCTION: LEGORACERS2 0x4445a0
void cLegoCar::RepairTheCarTotally()
{
	float delay = 3.0f;
	m_Health = m_maxHealth;
	int again;
	do {
		again = m_pBrickManager->AttatchNextBrick(delay);
		delay += 0.3f;
	} while (again);
}

// FUNCTION: LEGORACERS2 0x4445e0
void cLegoCar::NotifyPitFix(float p_amount)
{
	if (m_PitTimer == 0.0f) {
		m_Voices[5]->StartSound();
	}
	m_PitTimer = cLegoCar::m_CMaxPitTimer;
	if (m_PitFixCooldown == 0.0f) {
		m_PitFixCooldown = 0.1f;
		m_PitFixAmount = p_amount;
		FixCar(p_amount);
	}
}

// FUNCTION: LEGORACERS2 0x444650
void cLegoCar::FixCar(float p_amount)
{
	if (m_Health != m_maxHealth) {
		if (m_Health < m_BareChassisHealth) {
			float step = p_amount;
			if (m_BareChassisHealth < p_amount + m_Health) {
				step = m_BareChassisHealth - m_Health;
			}
			RepairChassis(step);
			p_amount = p_amount - step;
		}
		if (p_amount != 0.0f) {
			float cur = m_Health;
			float end = cur + p_amount;
			if (end > m_maxHealth) {
				end = m_maxHealth;
			}
			p_amount = cur - m_BareChassisHealth;
			float delay = 3.0f;
			float target = end - m_BareChassisHealth;
			float limit = (float) m_pBrickManager->m_numBricksOnCar * m_HealthPerBrick;
			while (p_amount != target) {
				float chunk = target - p_amount;
				if (m_HealthPerBrick < chunk) {
					chunk = m_HealthPerBrick;
				}
				p_amount = chunk + p_amount;
				if (p_amount > limit) {
					m_pBrickManager->AttatchNextBrick(delay);
					limit = limit + m_HealthPerBrick;
					delay = delay + 0.1f;
				}
			}
			m_Health = end;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4447d0
void cLegoCar::PutWheelsBackOn()
{
	m_Voices[6]->StartSound();
}

// FUNCTION: LEGORACERS2 0x4447e0
void cLegoCar::PlayDetatchBrickSound()
{
	m_Voices[7]->StartSound();
}

// FUNCTION: LEGORACERS2 0x4447f0
void cLegoCar::DamageCar(float p_amount)
{
	if (m_Health > 0.0f && m_PitFixCooldown == 0.0f) {
		float end = m_Health - p_amount;
		float rest = 0.0f;
		if (m_Health >= m_BareChassisHealth) {
			if (end < m_BareChassisHealth) {
				rest = m_BareChassisHealth - end;
				end = m_BareChassisHealth;
			}
			p_amount = m_Health - m_BareChassisHealth;
			float target = end - m_BareChassisHealth;
			float limit = (float) (m_pBrickManager->m_numBricksOnCar - 1) * m_HealthPerBrick;
			while (p_amount != target) {
				float chunk = p_amount - target;
				if (m_HealthPerBrick < chunk) {
					chunk = m_HealthPerBrick;
				}
				p_amount = p_amount - chunk;
				if (p_amount <= limit) {
					m_pBrickManager->DetatchNextBrick(5.0f);
					limit = limit - m_HealthPerBrick;
				}
			}
			m_Health = end;
		}
		else {
			rest = p_amount;
		}
		if (rest != 0.0f) {
			DamageChassis(rest);
		}
	}
}

// FUNCTION: LEGORACERS2 0x444960
void cLegoCar::PinkEffectRepair()
{
	if (m_Health >= m_BareChassisHealth) {
		float diff = m_Health - m_BareChassisHealth;
		DamageCar(diff);
		FixCar(diff);
	}
}

// The cMobilePhysics-only overrides of cLegoCar get the body at +0x58 as `this` and are adjusted inside (no thunks).
// FUNCTION: LEGORACERS2 0x4449a0
void cLegoCar::ZeroKineticEnergy()
{
	cCar::ZeroKineticEnergy();
	cLegoWheel** wheel = m_Wheels;
	for (int i = 0; i < 4; i++, wheel++) {
		(*wheel)->ZeroKineticEnergy();
	}
	m_TurboBoost = 0;
}

// FUNCTION: LEGORACERS2 0x4449e0
void cLegoCar::RequestKillMotion(float p_value)
{
	m_KillMotionTime = p_value;
	ZeroKineticEnergy();
}

// GLOBAL: LEGORACERS2 0x5315a0
const float cLegoCar::m_MinCollisionVelThreshold = 20.0f;

// FUNCTION: LEGORACERS2 0x444a00
void cLegoCar::CollisionCallBack(cCollisionInfo* p_info, cPhysicsCollInfo& p_phys)
{
	cPhysicsCollInfo* p_impact = &p_phys;
	int touching = 0;
	cAtomPhysics* other = p_info->m_Objects[0];
	if (other == cObject::pPhysicsObject) {
		other = p_info->m_Objects[1];
	}
	float scale = m_pShellManager->m_Radius;
	scale = 1.0f / scale;
	if (scale > 1.0f) {
		scale = 1.0f;
	}
	else if (scale < 0.2f) {
		scale = 0.2f;
	}
	p_impact->m_LinearImpulse *= scale;
	p_impact->m_AngularImpulse *= scale;
	float ratio = 1.0f;
	if (other->IsMobile(0) != 0) {
		float mine = Mass;
		float theirs = ((cMobilePhysics*) other)->Mass;
		if (mine + theirs > 0.1f) {
			ratio = theirs / (mine + theirs);
		}
	}
	float speed = p_info->m_RelVel.GetLength() * ratio;
	if (m_pRacer->m_ShieldTexture != -1 && other->IsMobile(0) != 0 && speed > cLegoCar::m_MinCollisionVelThreshold) {
		m_pRacer->TriggerShield(5.0f);
	}
	p_info->m_Objects[0]->GetPosition();
	other->GetSurfaceProps(); // Rigid Physics.cpp
	if ((gTheGameManager.GetGameState() == tGSBonus || speed >= cLegoCar::m_MinCollisionVelThreshold) && gTheGameManager.GetGameState() != tGSFoyer && m_HitCooldown == 0.0f) {
		Vector normal = p_info->m_Normal;
		Vector vel = GetMobilePhysics()->GetVel();
		float len = vel.GetLength();
		if (len >= 0.001f) {
			normal.Normalise();
			vel /= len;
			// normal.Dot(vel), in this order, to match the original summing order.
			float value = normal.Dot(vel) * speed * -1.0f;
			if (other->IsMobile(0) == 0) {
				if (value < cLegoCar::m_MinCollisionVelThreshold) {
					return;
				}
				speed = value;
			}
			else {
				if (gTheGameManager.GetGameState() != tGSBonus && speed < 30.0f) {
					return;
				}
				touching = 1;
			}
			if (gTheGameManager.GetGameState() == tGSBonus && m_pRacer->GetRacerControl() == tRacerControlHuman) {
				if (touching) {
					other->pOwner->ProcessMessage(LRMSG_HitRacer, 0);
				}
				else {
					GetBonusGameManager()->StaticCollision(speed);
				}
				return;
			}
			// No stun in the bonus game. A switch: an `if` would be merged with the test above.
			switch (gTheGameManager.GetGameState()) {
			case tGSBonus:
				break;
			default: {
				int type = gpRaceData->RaceType; // int, not eRaceType: the generated code depends on it
				if (type != tRaceTypeTimeAttack) {
					float f = (1.0f / cLegoCar::m_MinCollisionVelThreshold) * speed;
					if (type == tRaceTypeAdventureRace || type == tRaceTypeFoyer || Tour::Active()) { // PLUS: the tour
						f = (1.0f - m_DamageResistance * 0.9f) * f;
					}
					m_HitStrength = f;
					m_HitCooldown = 0.2f;
					m_CollisionNormal = p_info->m_Normal;
					{ // PLUS: which side it was
						Vector side = p_info->m_PointA;
						side += *p_info->m_Objects[0]->GetPosition();
						side -= *GetPosition();
						PlusSpecial::HitFrom(this, side);
					}
				}
			}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x444d30
int cLegoCar::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	intptr_t params = (intptr_t) m_pRacer; // PORT
	cObject* other = p_contact->m_Objects[0]->pOwner;
	if (this == other) {
		other = p_contact->m_Objects[1]->pOwner;
	}
	other->ProcessMessage(LRMSG_HitRacer, (void*) params);
	return 0;
}

// FUNCTION: LEGORACERS2 0x444d70
float cLegoCar::GetSurfaceGrip()
{
	float cutoff = m_pRacer->m_GripLoss;
	float grip = (1.0f - cutoff) * m_pSurface->m_Grip + m_GripBonus * 0.5f;
	if (grip > 1.2f) {
		grip = 1.2f;
	}
	return grip;
}

// Empty on PC (PS2 has a body); the linker shared it with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLegoCar::FXSmoke()
{
}

// The sound factors are literals multiplied after the local (a const float global would be loaded first).
// FUNCTION: LEGORACERS2 0x444db0
void cLegoCar::ProcessSounds()
{
	float engineVolume1 = 0.8f;
	float speed = m_SndWheelSpeed;
	float slip = m_SndWheelSlip;
	float fade = m_SkidFade;
	int mode = m_EngineSound;
	float pitchBase = speed * 0.0125f;
	float engineVolume0 = 0.8f - pitchBase;
	if (mode == eEngineSmallDiesel || mode == eEngineBigDiesel) {
		float pitch = speed * 0.011764706f;
		m_Voices[0]->SetPitch(pitch + 0.75f);
		m_Voices[1]->SetPitch(pitchBase + 0.6f);
	}
	else if (mode == eEngineTwoStroke) {
		// The product is stored back into pitchBase, so voice 1 uses the new value.
		pitchBase = speed * 0.011111111f;
		m_Voices[0]->SetPitch(pitchBase + 0.7f);
		m_Voices[1]->SetPitch(pitchBase + 0.3f);
	}
	else if (mode == eEngineLandYacht) {
		// This is voice 1's volume.
		engineVolume1 = (m_EngineTime * 0.1f) * (1.0f / 5.0f) + speed * (1.0f / 60.0f); // PORT: times the reciprocal, as VC6 compiled the division
		engineVolume0 = 0.0f;
		m_Voices[0]->SetPitch(speed * 0.011764706f + 0.8f);
		m_Voices[1]->SetPitch(speed * 0.011111111f + 0.5f);
	}
	else {
		if (mode == eEngineUfo) {
			engineVolume0 = (m_EngineTime * 0.2f) * (1.0f / 5.0f) + speed * (1.0f / 200.0f); // PORT: times the reciprocal, as VC6 compiled the division
			engineVolume1 = (m_EngineTime * 0.1f) * (1.0f / 5.0f) + speed / 128.0f; // PORT: times the reciprocal, as VC6 compiled the division
		}
		float pitch = speed * 0.011764706f;
		m_Voices[0]->SetPitch(pitch + 0.8f);
		m_Voices[1]->SetPitch(pitchBase + 0.5f);
	}
	m_Voices[0]->SetVol(engineVolume0, engineVolume0);
	m_Voices[1]->SetVol(engineVolume1, engineVolume1);
	if (PlusSpecial::Walks(this)) {
		slip = 0.0f; // PLUS: no engine and no tyres
		PlusBrickWalker::EngineSounds(this, speed);
		PlusChop::RollSounds(this, speed);
	}
	else {
		slip = PlusChop::Hovers(this) ? 0.0f : slip; // PLUS
		m_Voices[0]->StartSound();
		m_Voices[1]->StartSound();
	}
	if (m_pWheelData->m_Type != 0xd) {
		if (slip >= 3.0f) {
			if (fade < 0.6f) {
				fade = fade + 0.1f;
			}
			else {
				fade = 0.6f;
			}
			float rev = (slip - 3.0f) * 0.0009765625f;
			m_Voices[2]->SetPitch(rev + 0.8f);
			float volume = fade + 0.4f;
			m_Voices[2]->SetVol(volume, volume);
			m_Voices[2]->StartSound();
		}
		else {
			if (fade <= 0.0f) {
				m_Voices[2]->StopSound();
			}
			else {
				fade = fade - 0.2f;
			}
		}
	}
	m_SkidFade = fade;
	float boost = m_pRacer->m_RageBoost;
	if (boost > 0.0f) {
		if (m_BoostSoundLevel == 0.0f && boost > 0.25f) {
			m_Voices[4]->StartSound();
		}
		m_BoostSoundLevel = m_BoostSoundLevel + 0.1f;
		if (m_BoostSoundLevel > 1.0f) {
			m_BoostSoundLevel = 1.0f;
		}
	}
	else {
		m_BoostSoundLevel = m_BoostSoundLevel - 0.1f;
		if (m_BoostSoundLevel < 0.0f) {
			m_BoostSoundLevel = 0.0f;
		}
	}
	if (m_BoostSoundLevel > 0.0f) {
		m_Voices[3]->StartSound();
		float gain = m_BoostSoundLevel * 0.7f;
		m_Voices[3]->SetVol(gain, gain);
	}
	else {
		m_Voices[3]->StopSound();
	}
}

// FUNCTION: LEGORACERS2 0x445160
void cLegoCar::StopSounds()
{
	m_Voices[0]->StopSound();
	m_Voices[1]->StopSound();
	m_Voices[2]->StopSound();
	m_Voices[3]->StopSound();
	m_Voices[5]->StopSound();
	PlusBrickWalker::StopSounds(this); // PLUS
	PlusChop::StopSounds(this); // PLUS
	m_SkidFade = 0;
}

// FUNCTION: LEGORACERS2 0x4451b0
cCarShellManager::cCarShellManager()
	: m_Count(0), m_ppItems(0), m_pCarCollObject(0), m_pCarShell(0), m_pChassisCollObject(0), m_pBoundsShell(0), m_Radius(0)
{
}

// FUNCTION: LEGORACERS2 0x4451d0
cCarShellManager::~cCarShellManager()
{
	FatalIfInitialised();
}

// FUNCTION: LEGORACERS2 0x4451e0
void cCarShellManager::FatalIfInitialised() const
{
	if (m_ppItems || m_Count || m_pBoundsShell || m_pCarShell) {
		Fatal("cCarShellManager Is Not Shutdown.");
	}
}

// FUNCTION: LEGORACERS2 0x445210
void cCarShellManager::ShutDownObject()
{
	if (!m_ppItems && !m_Count && !m_pBoundsShell && !m_pCarShell) {
		Fatal("cCarShellManager Is Not Initialised.");
	}
}

// FUNCTION: LEGORACERS2 0x445240
void cCarShellManager::SetBricks(cLegoShellBrick** p_bricks, int p_count)
{
	m_Count = p_count + 1;
	m_ppItems = (cCollisionObject**) operator new(m_Count * sizeof(cCollisionObject*)); // PORT
	m_ppItems[p_count] = m_pChassisCollObject;
	for (int i = 0; i < p_count; i++) {
		Matrix rotMat;
		rotMat = p_bricks[i]->GetInitOrientation();
		cLegoShellBrick* brick = p_bricks[i];
		pCollisionSystem->UpdatePosition(brick->pCollObject, *brick->GetInitPosition(), rotMat, 1);
		m_ppItems[i] = p_bricks[i]->pCollObject;
	}
}

// FUNCTION: LEGORACERS2 0x4452e0
void cCarShellManager::FatalIfShutdown()
{
	delete m_ppItems;
}

// FUNCTION: LEGORACERS2 0x4452f0
void cCarShellManager::InitialiseObject(cLegoCar* p_car)
{
	FatalIfInitialised();
	m_plusSeatRise = 0.0f; // PLUS
	m_minBounds = Vector(-2.0f, 0.0f, -2.0f);
	m_maxBounds = Vector(2.0f, 3.0f, 2.0f);
	m_pCarCollObject = p_car->pCollObject;
	m_pCarShell = p_car->pRenderObject->pModel->pCollData;
	m_pChassisCollObject = cCollisionSystem::Add(m_pCarShell, 0);
	cCollisionSystem::DisableCollisions((cCollisionObject*) m_pChassisCollObject);
	cCarBrickManager* sub = p_car->m_pBrickManager;
	SetBricks(sub->m_ppBricks, sub->m_numBricks);
	cCollisionSystem::GenerateBoundingBox(m_pBoundsShell, m_ppItems, m_Count, &m_minBounds, &m_maxBounds);
	SetShellSize();
	{
		// PLUS: the width without the box's cap, for what is docked beside the car; measured now, while the pieces are
		// placed about the car
		const Vector low(-8.0f, -8.0f, -8.0f), high(8.0f, 8.0f, 8.0f);
		scOBox box;
		box.BuildBoundingBox(m_ppItems, m_Count, &low, &high);
		m_plusHalfWidth = box.m_Half.x + (box.m_Centre.x < 0.0f ? -box.m_Centre.x : box.m_Centre.x);
	}
	if (p_car->m_pRacer) {
		// PLUS: a closed cab has no window to look out of: the eyes go up till nothing stands before them
		Vector seat = gpRaceData->RacerData[p_car->m_pRacer->m_RacerID].SeatPos;
		seat += Vector(0.0f, 0.2f, -0.1f);
		const float usual = seat.y + Cockpit::c_eyes;
		float eyes = usual;
		for (int pass = 0; pass < 4; pass++) {
			for (int i = 0; i < m_Count; i++) {
				if (!m_ppItems[i] || !m_ppItems[i]->m_pModel) {
					continue;
				}
				scOBox piece;
				m_ppItems[i]->GetOBox(piece);
				const Vector low = piece.GetPmin(), high = piece.GetPmax();
				if (low.x < seat.x + 0.4f && high.x > seat.x - 0.4f && low.z < seat.z + 3.0f && high.z > seat.z - 0.2f &&
					low.y < eyes + 0.2f && high.y > eyes - 0.2f) {
					eyes = high.y + 0.35f;
				}
			}
		}
		m_plusSeatRise = eyes - usual > 3.0f ? 3.0f : eyes - usual;
	}
	pCollisionSystem->ChangeShell(m_pCarCollObject, m_pBoundsShell);
	cCollisionSystem::DisableCollisions((cCollisionObject*) m_pCarCollObject);
	cCollisionSystem::EnableCollisions(m_pCarCollObject);
}

// FUNCTION: LEGORACERS2 0x4453f0
void cCarShellManager::DeleteBricks()
{
	ShutDownObject();
	cCollisionSystem::FreeMemory(m_pBoundsShell);
	FatalIfShutdown();
	cCollisionSystem::Delete(m_pChassisCollObject);
	pCollisionSystem->ChangeShell(m_pCarCollObject, m_pCarShell);
	m_pBoundsShell = 0;
	m_ppItems = 0;
	m_Count = 0;
	m_pCarCollObject = 0;
	m_pCarShell = 0;
	m_pChassisCollObject = 0;
}

// FUNCTION: LEGORACERS2 0x445450
void cCarShellManager::DetachBrick(int p_index)
{
	if (p_index < 0 || p_index > m_Count + 1) {
		Fatal("Bad Brick Index.");
	}
	m_ppItems[p_index] = 0;
	cCollisionSystem::GenerateBoundingBox(m_pBoundsShell, m_ppItems, m_Count, &m_minBounds, &m_maxBounds);
	SetShellSize();
}

// FUNCTION: LEGORACERS2 0x4454b0
void cCarShellManager::AttachBrick(int p_index, cLegoShellBrick* p_brick)
{
	if (p_index < 0 || p_index > m_Count + 1) {
		Fatal("Bad Brick Index.");
	}
	m_ppItems[p_index] = p_brick->pCollObject;
	Matrix rotMat;
	const Quaternion& rot = p_brick->GetInitOrientation(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	rotMat = rot;
	pCollisionSystem->UpdatePosition(m_ppItems[p_index], *p_brick->GetInitPosition(), rotMat, 1);
	cCollisionSystem::GenerateBoundingBox(m_pBoundsShell, m_ppItems, m_Count, &m_minBounds, &m_maxBounds);
	SetShellSize();
	cCollisionSystem::DisableCollisions((cCollisionObject*) m_pCarCollObject);
	cCollisionSystem::EnableCollisions(m_pCarCollObject);
}

// FUNCTION: LEGORACERS2 0x445560
void cCarShellManager::SetShellSize()
{
	scOBox* box = m_pBoundsShell->m_Shape.m_pBoxes;
	Vector ext = box->m_Half;
	Vector lo = box->m_Centre;
	lo -= ext;
	Vector hi = box->m_Centre;
	hi += ext;
	float loLenSq = lo.GetLengthSquared();
	float hiLenSq = hi.GetLengthSquared();
	if (loLenSq > hiLenSq) {
		hiLenSq = loLenSq;
	}
	m_Radius = sqrtf(hiLenSq);
}

// Clamps through a reference.
// UNSURE-NAME: the helper boundary is a reconstruction (file-local helper with a real body).
inline void ClampFloat(float& p_value, float p_min, float p_max)
{
	if (p_value > p_max) {
		p_value = p_max;
	}
	else if (p_value < p_min) {
		p_value = p_min;
	}
}

// The force-feedback record of the driver (cLegoRacer::m_forceFeedback, Lego Racer.h); its inline members live here,
// in the only unit that uses them.
// UNSURE-NAME: the two inline members and their names are reconstructions (real bodies).
// Friction from the engine load and the speed.
inline void sLegoCarForceFeedback::SetLoad(float p_load, float p_speed)
{
	if (m_pDevice) {
		if (p_load < 0.2f) {
			p_load = 0.2f;
		}
		float f = (p_speed / p_load - 100.0f) * (-1.0f / 99.0f);
		ClampFloat(f, 0.0f, 0.5f);
		m_pDevice->ApplyFriction(f);
	}
}

// Spring from the gearing and the speed.
inline void sLegoCarForceFeedback::SetRevs(float p_gear, float p_speed)
{
	if (m_pDevice) {
		if (p_gear < 0.1f) {
			p_gear = 0.1f;
		}
		float f = (p_gear * p_speed - 1.0f) * (1.0f / 19.0f);
		ClampFloat(f, 0.0f, 1.0f);
		m_pDevice->ApplySpring(f);
	}
}

// FUNCTION: LEGORACERS2 0x445640
void cLegoCar::SetFeedback(float p_feedback)
{
	cLegoRacer* params = m_pRacer;
	float* tuning = &params->m_Surface.m_Grip;
	float acc = 0.0f;
	if (m_UprightState == 0) {
		tuning = 0;
	}
	else {
		cLegoWheel** wheel = m_Wheels;
		for (int i = 2; i != 0; i--, wheel++) {
			cLegoWheel* thisWheel = *wheel;
			if (thisWheel && thisWheel->m_InContact == 1) {
				acc = acc + 0.5f;
			}
		}
	}
	float load = 0.0f;
	float revs = 0.0f;
	if (tuning) {
		load = acc * tuning[1];
		revs = acc * tuning[0];
	}
	if ((cAtomPhysics::UniqueFrameID & 3) == 0) {
		if (m_JoltImpact > 0.0f) {
			float boost = m_JoltImpact;
			if (params->m_ForceFeedback.m_pDevice != 0 && boost >= 5.0f) {
				boost = (boost - 5.0f) * (1.0f / 45.0f);
				if (boost > 1.0f) {
					boost = 1.0f;
				}
				// PLUS: not from the game's random numbers (Next01() > 0.5): the devices at hand must not change the race
				if ((cAtomPhysics::UniqueFrameID >> 2) & 1) {
					boost = boost * -1.0f;
				}
				params->m_ForceFeedback.m_pDevice->ApplyJolt(boost);
			}
			if (m_ImpactSfx != 0) {
				unsigned int last = m_LastImpactSoundFrame;
				if (cAtomPhysics::UniqueFrameID - last > 3) {
					float size = m_SfxImpact;
					gTheGameManager.pCollSFXManager->StartCollSFX(m_ImpactSfx, &Pos, size, m_pRacer->m_RacerID);
					last = cAtomPhysics::UniqueFrameID;
				}
				m_LastImpactSoundFrame = last;
				m_ImpactSfx = 0;
			}
		}
		m_JoltImpact = 0.0f;
		m_SfxImpact = 0.0f;
	}
	params = m_pRacer;
	cInputDevice* device = params->m_ForceFeedback.m_pDevice;
	if (device) {
		float boost = params->m_RageBoost;
		if (boost <= 0.0f) {
			device->RemoveSinePeriodic();
			params->m_ForceFeedback.m_SinePlaying = 0;
		}
		else if (params->m_ForceFeedback.m_SinePlaying == 0) {
			device->ApplySinePeriodic(100.0f, 0.5f);
			params->m_ForceFeedback.m_SinePlaying = 1;
		}
	}
	if ((cAtomPhysics::UniqueFrameID & 3) == 0) {
		m_pRacer->m_ForceFeedback.SetLoad(load, p_feedback);
	}
	if ((cAtomPhysics::UniqueFrameID & 3) == 0) {
		m_pRacer->m_ForceFeedback.SetRevs(revs, p_feedback);
	}
}

// FUNCTION: LEGORACERS2 0x445990
void cLegoCar::CollisionEffectCallBack(cCollisionInfo* p_a)
{
	cAtomPhysics* other = p_a->m_Objects[1];
	if (other == cObject::pPhysicsObject) {
		other = p_a->m_Objects[0];
	}
	float impact = -p_a->m_RelVel.Dot(p_a->m_Normal);
	m_SfxImpact = impact + m_SfxImpact;
	if (other->IsMobile(0) != 0) {
		float otherMass = ((cMobilePhysics*) other)->Mass;
		float myMass = Mass;
		impact = (otherMass / (myMass + otherMass)) * impact;
	}
	m_JoltImpact = impact + m_JoltImpact;
	sPhysicalSurfaceProps rec;
	other->GetSurfacePropsAtPos(rec, Pos, 1.0f);
	if (rec.m_Type > 0) {
		m_ImpactSfx = rec.m_Type;
	}
}

// FUNCTION: LEGORACERS2 0x445a80
void cLegoCar::ManageTextureAnimation(int p_enable, cRenderObject* p_model)
{
	int count;
	cModel* base = p_model->pModel;
	count = p_model->pModel->NumDetailLevels;
	char tracks[] = "TRACKS";
	for (int i = 0; i < count; i++) {
		sModelGroup* group = &base->pDetailLevels[i];
		int numEntries = group->NumRenderGroups;
		cRenderGroup* entry = group->pRenderGroups;
		for (; numEntries > 0; numEntries--, entry++) {
			cMaterial* material = gpRenderer->GetMaterial(entry->Material);
			if (material && !strcmp(material->m_AnimName, tracks)) {
				if (p_enable == 1) {
					gTheGameManager.AddToTankTrackAnimator((cRenderObject*) p_model, this ? (cMobilePhysics*) this : 0, entry->TextureBlends.Blends[0].TextureIndex);
				}
				else {
					gTheGameManager.RemoveFromTankTrackAnimator((cRenderObject*) p_model);
				}
				return;
			}
		}
	}
}
