#ifndef LEGOCAR_H
#define LEGOCAR_H

#include "Game Code/Game Control/Game Data.h"
#include "Engine/Vehicles/Car.h"
#include "Engine/Render/Models.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Lego Car Bricks.h"

class cLegoWheel;

// Declared before Race Start.h's constants in Lego Car.cpp's .rdata, so they come from a header.
// GLOBAL: LEGORACERS2 0x531580
const float g_turboDrainRate = 0.1f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x531584
const float g_boostForceScale = 25.0f; // UNSURE-NAME

struct cCollisionInfo;
class cPhysicsCollInfo;

// Unit 0x440610 - 0x445bd0: cLegoCar (factory name "cLegoCar"), a cCar (Car.h) with four wheel
// objects and a sub-object; the static wheel model names; and the car shell manager.

// The handling values a car description points at (12 bytes on PS2). CreateALegoCar's other four statics fix its
// signature, and with it the type cannot be Vector; the real type name is unknown, this one keys into the right place.
// SIZE 0xc
// UNSURE-NAME (type name chosen by .bss order; the namefit registry holds functions and variables only)
struct sHandlingValues {
	sHandlingValues(float p_x, float p_y, float p_z) : m_x(p_x), m_y(p_y), m_z(p_z) {}

	float m_x; // 0x00 UNSURE-NAME
	float m_y; // 0x04 UNSURE-NAME
	float m_z; // 0x08 UNSURE-NAME
};

// Description of a cLegoCar (PS2 sInitLegoCar): sInitCar plus the driver, the brick set and the handling values.
class cLegoRacer;
// SIZE 0x110
struct sInitLegoCar : public sInitCar {
	sInitLegoCar(const sInitCar& p_car, cLegoRacer* p_driver, sBrickCreationWrapper* p_bricks, sHandlingValues* p_handling)
		: sInitCar(p_car), m_pRacer(p_driver), m_pBricks(p_bricks), m_Handling(p_handling)
	{
	}

	cLegoRacer* m_pRacer; // 0x104 the driver. UNSURE-NAME
	sBrickCreationWrapper* m_pBricks; // 0x108 the car's brick set. UNSURE-NAME
	sHandlingValues* m_Handling;  // 0x10c. UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x5315a4
class cRegisterLegoCar : public cObjectFactory {
public:
	cRegisterLegoCar(const char* p_name) : cObjectFactory(p_name) {}

	cObject* MakeGameObj(int p_unused, void* p_desc);
};

// The car's driver is Lego Racer.h cLegoRacer.

// A wheel (cLegoWheel, Lego Wheel.h): a cWheel of 0x2c8 bytes, constructor 0x44b2f0.

class cBonusGameManager;
// UNSURE-NAME: invented helper name.
inline cBonusGameManager* GetBonusGameManager() { return gTheGameManager.pBonusGameManager; }
struct cRaceManager;

// Name strings in the table at 0x576f50: Lego Object Messages.h.

class cLegoCar;

// A brick object handed to the shell manager: a cLegoCarBrick (Lego Car Bricks.h).
typedef cLegoCarBrick cLegoShellBrick;

// Collision shell of a car, built from its bricks (cLegoCar::m_shellManager). The name is from the assertion strings.
// SIZE 0x34
class cCarShellManager {
public:
	cCarShellManager(); // 0x4451b0, out of line
	~cCarShellManager(); // 0x4451d0, out of line (a tail jump to FatalIfInitialised)

	void FatalIfInitialised() const;
	void ShutDownObject();
	void SetBricks(cLegoShellBrick** p_bricks, int p_count); // PS2 name
	void FatalIfShutdown();
	void InitialiseObject(cLegoCar* p_car);
	void DeleteBricks();
	void DetachBrick(int p_index);
	void AttachBrick(int p_index, cLegoShellBrick* p_brick);
	void SetShellSize();

	int m_Count;           // 0x00 number of entries in m_items
	cCollisionObject** m_ppItems; // 0x04
	cCollisionObject* m_pCarCollObject; // 0x08 the car's collision object. UNSURE-NAME
	cCollisionShell* m_pCarShell; // 0x0c the car model's collision shell, restored on delete. UNSURE-NAME
	cCollisionObject* m_pChassisCollObject; // 0x10 object made from m_carShell, last entry of m_items. UNSURE-NAME
	cCollisionShell* m_pBoundsShell; // 0x14 bounding shell of m_items, put on the car. UNSURE-NAME
	Vector m_minBounds; // 0x18 lower limit for the bounding box. UNSURE-NAME
	Vector m_maxBounds; // 0x24 upper limit for the bounding box. UNSURE-NAME
	float m_Radius; // 0x30 distance of the farthest box corner; scales collision impulses. UNSURE-NAME
	float m_plusHalfWidth; // PLUS: of the pieces, uncapped
	float m_plusSeatRise;  // PLUS: how much higher than the figure's the eyes are, to see over what is before it (port/cockpit.h)
};

// SIZE 0x2d0
// VTABLE: LEGORACERS2 0x531604 cObject
// VTABLE: LEGORACERS2 0x5315b4 cMobilePhysics
class cLegoCar : public cCar {
public:
	// The engine sound set (m_engineSound), chosen from the wheel type; named from the looped engine samples each
	// value loads. UNSURE-NAME.
	enum eEngineSound {
		eEngineTwoStroke = 0,   // 2strrev / 2stidle
		eEngineSmallDiesel = 1, // smaldrev / smaldidl
		eEngineBigDiesel = 2,   // bigdrev / bigdidle (also the default)
		eEnginePetrol1 = 3,     // revpet1 / idlepet2
		eEnginePetrol2 = 4,     // revpet2 / idlepet2
		eEngineUfo = 5,         // mars ufo02 / blueeng
		eEngineLandYacht = 6,   // landyat / gravel
		eEngineHelicopter, eEngineBoat, eEngineSubmarine, eEnginePlane // PLUS
	};
	static cLegoCar* CreateALegoCar(cLegoRacer* p_params, char* p_name, const Vector& p_pos); // 0x443360 (PS2 cLegoCar::CreateALegoCar)
	static const float m_CloseCamDist; // PS2 cLegoCar::m_CloseCamDist (0x531590)
	static const float m_TurboCamDist; // PS2 cLegoCar::m_TurboCamDist (0x531594)
	static const float m_CMaxPitTimer; // PS2 cLegoCar::m_cMaxPitTimer (0x531598)
	static const float m_CMaxPitHumVol; // PS2 cLegoCar::m_cMaxPitHumVol (0x53159c)
	static const float m_MinCollisionVelThreshold; // PS2 cLegoCar::m_MinCollisionVelThreshold (0x5315a0)
	cLegoCar(sInitLegoCar* p_desc); // 0x4408a0, out of line
	~cLegoCar(); // 0x440980, out of line (PS2 cLegoCar::~cLegoCar is global in Lego Car.cpp)

	void InitialiseObject(); // slot 4: 0x4409a0
	int UpdateObject(float p_time); // VTable0x18: slot 6: 0x442730
	int PreparePhysics(); // slot 9: 0x442f20 (STUB, 628 bytes)
	void SendThatCarToTheFudgeFactory();  // STUB, 1456 bytes
	void ProcessSounds();  // STUB, 943 bytes
	void FXSmoke(); // empty on PC (Lego Car.cpp; folded into the shared ret 0x479030)
	void SetFeedback(float p_a); // 0x445640
	// cMobilePhysics-only slots (vtable 0x5315b4): `this` is the body at +0x58, adjusted inside.
	virtual void CollisionEffectCallBack(cCollisionInfo* p_a);            // slot 4: 0x445990, contact response
	virtual int PreventCollisionImpulse(cCollisionInfo* p_contact); // slot 13: 0x444d30
	virtual void CollisionCallBack(cCollisionInfo* p_info, cPhysicsCollInfo& p_phys);     // slot 15: 0x444a00, collision callback
	virtual void ZeroKineticEnergy();                   // slot 19: 0x4449a0
	void RequestKillMotion(float p_value);   // 0x4449e0
	// FUNCTION: LEGORACERS2 0x440950
	int GetObjectSize() { return sizeof(*this); }

	void StoreSubFrameState(const Vector& p_pos, const Quaternion& p_rot); // slot 1: 0x4436e0
	void ShutDownObject(); // slot 7: 0x4425a0
	int UpdatePhysics(); // slot 8: 0x4431a0
	void ProcessMessage(String24& p_name, void* p_data); // slot 15: 0x4439f0 (cObject's event slot)
	void ManageTextureAnimation(int p_a, cRenderObject* p_model);
	void PutWheelsBackOn(); // slot 0x34 of the object at 0x284 (original 0x4447d0)
	void PlayDetatchBrickSound(); // slot 0x34 of the object at 0x288 (original 0x4447e0)
	void SpeedBoost(float p_a);
	void GetBackWheelPos(Vector* p_out);
	void GetBackWheelOffset(Vector* p_out);
	void CalcWheeliePosOffset(Vector& p_out, Quaternion& p_rot);
	int SpecialCameraControl(cCamera* p_camera, int& p_result); // VTable0x44: slot 17: 0x443c00
	void DisableCar();
	void EnableCar();
	void SndCalcBestWheelSpeed();
	void SndCalcBestWheelSlip();
	void StopSounds();
	float GetSurfaceGrip();
	void DamageChassis(float p_a); // PS2 name
	void RepairTheCarTotally();
	void NotifyPitFix(float p_a);
	void RepairChassis(float p_a);
	void FixCar(float p_a);
	void DamageCar(float p_a);
	void PinkEffectRepair();

	char m_pad0x1b8[4];       // 0x1b8
	cLegoRacer* m_pRacer; // 0x1bc the driver. UNSURE-NAME
	cLegoWheel* m_Wheels[4];  // 0x1c0
	sCarBuilderEntry* m_pWheelData; // 0x1d0 the chassis entry of WheelData. UNSURE-NAME
	sPhysicalSurfaceProps* m_pSurface; // 0x1d4 the driver's surface record. UNSURE-NAME
	int m_WheelsOnGround; // 0x1d8 UNSURE-NAME
	int m_UprightState; // 0x1dc -1 unset, 0 recovering, 1 upright. UNSURE-NAME
	int m_UprightStateFrames;           // 0x1e0 frames in the current upright state. UNSURE-NAME
	Quaternion m_UprightRotation;    // 0x1e4 rotation saved by the upright recovery. UNSURE-NAME
	float m_TurboBoost; // 0x1f4 0 - 1, raises the torque limit and decays. UNSURE-NAME
	Vector m_RecoveryDirection; // 0x1f8 heading saved by the upright recovery. UNSURE-NAME
	int m_WheelSoundsMuted;           // 0x204 UNSURE-NAME
	Vector m_RenderOffset; // 0x208 body-local offset of the drawn car from its physics body. UNSURE-NAME
	unsigned int m_CarFlags; // 0x214 1 terrain surface read, 2 object surface read, 4 boosting, 8 last step had 1. UNSURE-NAME
	float m_TorqueBonus; // 0x218 twice the driver's 0x7c; adds to engine torque. UNSURE-NAME
	float m_GripBonus; // 0x21c the racer's m_wheelUpgrade; half of it adds to surface grip. UNSURE-NAME
	float m_DamageResistance; // 0x220 the driver's 0x78; reduces hit strength in adventure races. UNSURE-NAME
	float m_EngineTime; // 0x224 rises from 0.3 to 5 after the start; scales some engine volumes. UNSURE-NAME
	int m_EngineSound; // 0x228 eEngineSound. UNSURE-NAME
	float m_HitCooldown; // 0x22c while above 0, no new hit is taken. UNSURE-NAME
	float m_HitStrength; // 0x230 pending hit, applied to the chassis as damage. UNSURE-NAME
	Vector m_CollisionNormal;        // 0x234 collision normal. UNSURE-NAME
	float m_CamDistance; // 0x240 UNSURE-NAME
	float m_CamScale; // 0x244 camera distance factor from the car length. UNSURE-NAME
	int m_HasWheelSpheres; // 0x248 UNSURE-NAME
	void* m_WheelSpheres[4]; // 0x24c collision sphere memory lent to the wheel shells. UNSURE-NAME
	float m_SndWheelSpeed; // 0x25c UNSURE-NAME
	float m_SndWheelSlip; // 0x260 UNSURE-NAME
	float m_SkidFade; // 0x264 skid sound fade. UNSURE-NAME
	float m_BoostSoundLevel; // 0x268 0 - 1. UNSURE-NAME
	cSoundVoice* m_Voices[9]; // 0x26c
	unsigned int m_LastImpactSoundFrame; // 0x290 UNSURE-NAME
	sBrickCreationWrapper* m_pBricks; // 0x294 the brick set. UNSURE-NAME
	cCarBrickManager* m_pBrickManager; // 0x298 UNSURE-NAME
	cCarShellManager* m_pShellManager; // 0x29c UNSURE-NAME
	float m_PitFixTotal;         // 0x2a0 UNSURE-NAME
	float m_PitFixAmount;         // 0x2a4 UNSURE-NAME
	float m_PitFixCooldown; // 0x2a8 time until the next pit fix; no damage meanwhile. UNSURE-NAME
	float m_PitTimer; // 0x2ac pit hum time left. UNSURE-NAME
	float m_maxHealth; // 0x2b0 full chassis health. UNSURE-NAME
	float m_BricksHealth;         // 0x2b4 UNSURE-NAME
	float m_BareChassisHealth; // 0x2b8 health at or below this has no bricks left. UNSURE-NAME
	float m_Health; // 0x2bc chassis health. UNSURE-NAME
	float m_HealthPerBrick; // 0x2c0 UNSURE-NAME
	float m_JoltImpact; // 0x2c4 impact since the last feedback update, weighted by mass. UNSURE-NAME
	float m_SfxImpact; // 0x2c8 impact since the last feedback update, sizes the sound. UNSURE-NAME
	int m_ImpactSfx; // 0x2cc surface type whose impact sound is pending. UNSURE-NAME
	void PlayAttatchBrickSound(); // PS2 (no PC body; return type assumed)
	void RemoveTheWheels(); // PS2, dead-stripped; STAND-IN body
};

// FUNCTION: LEGORACERS2 0x440830
inline cObject* cRegisterLegoCar::MakeGameObj(int p_unused, void* p_desc)
{
	sInitLegoCar* desc = (sInitLegoCar*) p_desc;
	desc->m_Body.UnitInvIBody = MatDiag(0.44036695f, 0.35294116f, 1.0666666f);
	desc->m_DriveValues.m_maxSteerAngle = 0.5f;
	return new cLegoCar(desc);
}

extern sFileName gLegoWheelModelFileNames[14];

#endif // LEGOCAR_H
