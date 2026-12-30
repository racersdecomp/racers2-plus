#ifndef MINIFIG_H
#define MINIFIG_H

#include "Game Code/Game Control/Game Data.h"
#include "Engine/Objects/Object Control.h"
#include "Game Code/Game Objects/Walker Skeleton.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Render/BGRA.h"

// Character database (gTheGameManager.m_pBodypartManager, a cGameManager member, Game Data.h): Minifig Bodyparts.h.

// Description of a cLegoMiniFig (PS2 sInitLegoMiniFig, Minifigs.cpp): an sInitCObject head (cObjectControl(1, 0, ...))
// followed by the figure's owner, start mode and body parts.
// SIZE 0x64
struct sInitLegoMiniFig : public sInitCObject {
	sInitLegoMiniFig(cLegoRacer* p_a, int p_b, int p_c, int p_d, int p_e, const String24& p_name);

	cLegoRacer* m_pRacer;        // 0x34 the car the figure drives, or 0. UNSURE-NAME
	int m_Mode;                 // 0x38 start mode (eMiniFigMode). UNSURE-NAME
	int m_HeadID;               // 0x3c UNSURE-NAME
	int m_FaceID;               // 0x40 -1 alien, -2 rama. UNSURE-NAME
	int m_TorsoID;              // 0x44 UNSURE-NAME
	int m_LegsID;               // 0x48 UNSURE-NAME
	String24 m_SkeletonName;    // 0x4c name given to the body's skeleton. UNSURE-NAME
};


class cLegoMiniFig;

// Contact record passed to a collision effect callback.
struct sMiniFigContact {
	Vector m_RelPos;                // 0x00 contact point relative to m_mobileA. UNSURE-NAME
	Vector m_Normal;               // 0x0c UNSURE-NAME
	char m_pad0x18[0x28 - 0x18];    // 0x18
	cMobilePhysics* m_pMobileA;      // 0x28 UNSURE-NAME
	cMobilePhysics* m_pMobileB;      // 0x2c UNSURE-NAME
	Vector m_Impact;                // 0x30 its length is the strength of the hit. UNSURE-NAME
};

// PS2 cLegoCollisionEffects (gLegoCollisionEffects, Minifigs.cpp): the sparks made by collisions. Not polymorphic: the
// cAtomPhysics is a member at offset 0, not a base.
class cLegoCollisionEffects {
public:
	void SpawnSparks(const Vector* p_pos, float p_strength, cBGRA p_colour, float p_scale); // 0x4403f0. UNSURE-NAME

	cAtomPhysics m_pAtomPhysics; // 0x00 UNSURE-NAME: never read on PC
};

extern cLegoCollisionEffects* gpLegoCollisionEffects;

// The body of a character: a cWalkerSkeleton plus the figure that owns it. The head is a cGeneralMobileFadable, which
// cLegoMiniFig also holds as a cLegoSkeleton (provisional).
// SIZE 0x3a0
// VTABLE: LEGORACERS2 0x531b90 cObject
// VTABLE: LEGORACERS2 0x531b40 cMobilePhysics
class cLegoSkeleton : public cWalkerSkeleton {
public:
	void SetRenderCamera(cCamera* p_camera) // render in this camera only. UNSURE-NAME
	{
		m_pRenderCam = p_camera;
		m_RenderInAllCameras = 0;
	}
	cLegoSkeleton(sInitSkeleton& p_desc); // 0x44ec20

	virtual int UpdatePhysics();                         // 0x4518d0 (and 0x451a80, the thunk for the body's slot)
	virtual void ProcessMessage(String24& p_name, void* p_value); // 0x451960 (cObject slot 15)
	// FUNCTION: LEGORACERS2 0x445ee0 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50: 0x445ee0

	// Sparks, hit reactions and the foot contact point (0x451640).
	virtual void CollisionEffectCallBack(cCollisionInfo* p_contact);

	void SetFeedback(float p_speed); // PS2 name: spring / engine rumble on the driver's controller

	cLegoMiniFig* m_pMiniFig;               // 0x39c UNSURE-NAME
};

// Members of cLegoMiniFig that construct themselves to a zero vector and the identity rotation.
struct sMiniFigVec3 : public Vector {
	sMiniFigVec3()
	{
		x = 0.0f;
		y = 0.0f;
		z = 0.0f;
	}
	sMiniFigVec3& operator=(const Vector& p_v)
	{
		Vector::operator=(p_v);
		return *this;
	}
};

struct sMiniFigQuat : public Quaternion {
	sMiniFigQuat()
	{
		Vector v = Vector(0.0f, 0.0f, 0.0f);
		V = v;
		R = 1.0f;
	}
	sMiniFigQuat& operator=(const Quaternion& p_q)
	{
		Quaternion::operator=(p_q);
		return *this;
	}
};

// UNSURE-NAME: cLegoMiniFig::m_state (ChangeMiniFigMode), named after the ModeInit* / Mode* function each value runs.
enum eMiniFigMode {
	tMiniFigModeDriving = 1,
	tMiniFigModeOnFoot = 2,
	tMiniFigModeBuilder = 3,
	tMiniFigModeCarBuilder = 4,
	tMiniFigModeNoAnimation = 5,
	tMiniFigModeStanding = 6
};

// UNSURE-NAME: cLegoMiniFig::m_runState (ModeOnFoot), named after the animation each step plays.
enum eMiniFigRunState {
	tMiniFigRunInAir = 1,  // "INAIR_LOOP" until the skeleton reaches the ground
	tMiniFigRunBlend = 2,  // blending into the run animations
	tMiniFigRunRunning = 3
};

// A LEGO character: body and head models, driving, walking or building.
// SIZE 0x198
// VTABLE: LEGORACERS2 0x531be4
class cLegoMiniFig : public cObject {
public:
	static const float m_FigRunSpeedDefault; // PS2 cLegoMiniFig::m_FigRunSpeedDefault (0x531b30)
	static const float m_FigRunSpeedHigh; // PS2 cLegoMiniFig::m_FigRunSpeedHigh (0x531b34)
	static const float m_FigRunSpeedHighest; // PS2 cLegoMiniFig::m_FigRunSpeedHighest (0x531b38)
	void ModeNoAnimation(float p_time); // PS2 name (no PC body; return type not attested)
	cLegoMiniFig(sInitLegoMiniFig& p_desc); // 0x44f450
	~cLegoMiniFig();                    // 0x44f560
	int UpdateObject(float p_time);   // VTable0x18: vtable+0x18 (0x44f250)
	void InitialiseObject();            // vtable+0x10 (0x44ec50)
	void ShutDownObject();            // vtable+0x1c (0x44f0d0)
	void SetupLegodudeFootsteps();
	void InitialiseShield();
	int SpecialCameraControl(cCamera* p_camera, int& p_result); // VTable0x44: vtable+0x44 (0x450e40)
	// FUNCTION: LEGORACERS2 0x44f530
	virtual int GetObjectSize() { return sizeof(*this); } // vtable+0x50

	void PickHead(int p_a);
	void PickTorso(int p_a, int p_b);
	void PickLegs(int p_a);
	void PickExpression(int p_a);
	void PickFace(int p_a);
	void SetNextBuilderAnim(char* p_name, float p_a, int p_b);
	void ChangeMiniFigMode(int p_state);
	void ForceMinifigPosition(const Vector& p_pos);
	void DoSeatPositionThing(Vector* p_pos);
	// PLUS: where the figure sits in a car that is at p_base (0: where its racer is), and how
	void GetSeat(const Vector* p_base, Vector& p_pos, Quaternion& p_rot);
	void PositionFigHead();
	void ModeInitDriving();
	void ModeDriving(float p_time);
	void ModeBuilder(float p_time);
	void ModeOnFoot(float p_time);
	void ModeInitBuilder();
	void ModeInitCarBuilder();
	void ModeInitOnFoot();
	void ModeInitStanding();
	void TellMiniFigAboutCarHit(Vector* p_vec);
	void ModeInitNoAnimation();
	void ModeStanding(float p_time);
	void MakeTheMiniFigLookSomewhereInteresting();
	void UpdateShield();
	void ModeCarBuilder(float p_time);
	void ShutdownShield();
	void TriggerShield(float p_duration); // PS2 name: raise the shield for p_duration seconds
	void ShutdownFootsteps();

	void SetForcedTexture(cTextureBlend& p_texture); // PS2 name: texture forced onto the figure
	void SetForcedMaterial(int p_material); // PS2 name: material forced onto the figure
	void ResetForcedTexture();
	void ResetForcedMaterial();

	int m_State;                  // 0x58 eMiniFigMode
	cLegoRacer* m_pRacer;          // 0x5c UNSURE-NAME
	int m_PreviousState;                // 0x60 UNSURE-NAME
	cLegoSkeleton* m_pBody;        // 0x64 UNSURE-NAME
	cLegoSkeleton* m_pHead;        // 0x68 UNSURE-NAME
	cModel* m_pOriginalHeadModel;  // 0x6c saved before PickHead swaps the model. UNSURE-NAME
	int m_DescHeadID;             // 0x70 from the description; used when there is no racer. UNSURE-NAME
	int m_DescFaceID;             // 0x74 UNSURE-NAME
	int m_DescTorsoID;            // 0x78 UNSURE-NAME
	int m_DescLegsID;             // 0x7c UNSURE-NAME
	int m_RaceType;               // 0x80 tRaceHuman / tRaceAlien / tRaceRama. UNSURE-NAME
	int m_HeadID;                 // 0x84 UNSURE-NAME
	int m_TorsoID;                // 0x88 UNSURE-NAME
	int m_LegsID;                 // 0x8c UNSURE-NAME
	int m_FaceID;                 // 0x90 UNSURE-NAME
	int m_IsHeadSwapped;                // 0x94 UNSURE-NAME
	int m_TorsoTexture;           // 0x98 texture now on the model. UNSURE-NAME
	int m_LegsTexture;            // 0x9c UNSURE-NAME
	int m_FaceTexture;            // 0xa0 UNSURE-NAME
	String24 m_SkeletonName;      // 0xa4 UNSURE-NAME
	sMiniFigVec3 m_StartPos;      // 0xbc UNSURE-NAME
	sMiniFigQuat m_StartRot;      // 0xc8 UNSURE-NAME
	int m_DefaultBodyTexture;     // 0xd8 the model's own texture id, replaced by PickTorso. UNSURE-NAME
	int m_DefaultFaceTexture;     // 0xdc UNSURE-NAME
	int m_DefaultLegsTexture;     // 0xe0 UNSURE-NAME
	float m_SteerBlend;           // 0xe4 driving lean, -1..1. UNSURE-NAME
	float m_CrashBlend;           // 0xe8 crash reaction, -1 rear .. 1 front. UNSURE-NAME
	int m_DrivingAnimState;                // 0xec UNSURE-NAME
	int m_CrashSlotAnim;          // 0xf0 animation in slot 2: 0 rear, 1 front, -1 none. UNSURE-NAME
	int m_SteerSlotAnim;          // 0xf4 animation in slot 1: 0 left, 1 right, -1 none. UNSURE-NAME
	int m_CrashFrontAnim;         // 0xf8 animation IDs. UNSURE-NAME
	int m_CrashRearAnim;          // 0xfc UNSURE-NAME
	int m_DriveLeftAnim;          // 0x100 UNSURE-NAME
	int m_DriveRightAnim;         // 0x104 UNSURE-NAME
	float m_CrashBlendStep;       // 0x108 added to m_crashBlend each frame of a hit. UNSURE-NAME
	float m_CrashTime;            // 0x10c time the hit still pushes. UNSURE-NAME
	int m_RunLeftAnim;            // 0x110 UNSURE-NAME
	int m_RunRightAnim;           // 0x114 UNSURE-NAME
	int m_RunLoopAnim;            // 0x118 UNSURE-NAME
	int m_RunState;               // 0x11c eMiniFigRunState. UNSURE-NAME
	float m_RunBlend;             // 0x120 blend into the run animations. UNSURE-NAME
	float m_RunAmount;            // 0x124 0 standing .. 1 running, from the accelerate button. UNSURE-NAME
	float m_TurnAmount;           // 0x128 -1..1, from steering. UNSURE-NAME
	float m_RunAnimSpeed;         // 0x12c UNSURE-NAME
	char m_pad0x130[0x138 - 0x130]; // 0x130
	float m_BuilderAnimTime;      // 0x138 time since the builder animation changed. UNSURE-NAME
	float m_BuilderAnimEnd;       // 0x13c UNSURE-NAME
	char* m_pQueuedBuilderAnim;    // 0x140 played after the current cross-fade. UNSURE-NAME
	int m_BuilderAnimSlot;        // 0x144 slot for the next builder animation, 0 or 1. UNSURE-NAME
	int m_BuilderAnimState;               // 0x148 UNSURE-NAME
	int m_Expression;             // 0x14c UNSURE-NAME
	float m_ExpressionTime;       // 0x150 UNSURE-NAME
	float m_ExpressionDelay;      // 0x154 UNSURE-NAME
	char m_pad0x158[0x164 - 0x158]; // 0x158
	float m_LookTime;             // 0x164 UNSURE-NAME
	float m_LookDelay;            // 0x168 time until the next random head target. UNSURE-NAME
	int m_HeadOverride;           // 0x16c last value passed to HeadOverride. UNSURE-NAME
	float m_ShieldTime;           // 0x170 time left on the shield. UNSURE-NAME
	float m_ShieldDuration;       // 0x174 UNSURE-NAME
	int m_ShieldTexture;          // 0x178 UNSURE-NAME
	int m_ShieldMaterial;         // 0x17c UNSURE-NAME
	cTextureBlend m_ForcedTexture;          // 0x180
	int m_ForcedMaterial;               // 0x188
	Vector m_FootContactPos;       // 0x18c last ground contact of the body; flame trails start here. UNSURE-NAME
};

#endif // MINIFIG_H
