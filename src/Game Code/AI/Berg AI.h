#ifndef AICONTROLLER_H
#define AICONTROLLER_H

#include "Engine/Objects/GenMobile.h"

#include "Engine/Core/ClassRegister.h"
#include "Game Code/Front End/Secondary Controls.h"

class cCheckPointSupervisor;

// The racing AI controller object. The factory registers it as "cBergAIObject", the name the game uses;
// it is called cAIController here. The Berg character (Lego Berg Racer.h cLegoBergRacer) is a different class,
// although it names its objects "cBergAIObject" too.
//
// It drives one car: every few frames it looks at the AI track (cAISupervisor, parent of the cAISection /
// cAIQuad description), picks the other objects close to its car, decides whether to steer around the most
// important one, and writes steering and button state into m_input, which the car reads. It,
// cMechAIObject (Mech AI.h), cCarAIObject (Car AI.h) and cBonusAIObject (Bonusgame AI.h) derive from cLegoAIObject.
//
// cAISupervisor::RegisterObject creates one of these by class name and then fills in m_supervisor, m_car
// and m_RegisterFlag. The supervisor keeps its agents as cAIObject.

class cAISupervisor;
class cAISection;
struct cRaceManager;

// One object near an AI car, see cAIController::PerceiveEnvironment.
struct sAINear {
	float m_Dist;       // 0x00 distance to the car
	float m_Dot;        // 0x04 cosine of the angle to the car's forward vector
	cAtomPhysics* m_pBody;   // 0x08 the other object's body
};

// The car's control state is Secondary Controls.h cControlData (PS2 cControlData). Button bits the AI writes: 0
// accelerate, 1 brake / reverse, 2 set while the car is being reset, 3 fire (cAIController only clears it,
// when m_FireTimer runs out).

// Pair passed as the data of the "PLAYER DEMANDS WEAPON" event.
struct sAIEventData {
	cObject* m_pRacer;
	int m_WeaponType;
};

// cObjectControl AIData (the object class the AI sees): 3 is set on a racer's car (Lego Normal Racer.cpp),
// 5 by CheckPoint.cpp; 0 is the default, avoided as an obstacle; 1 (bricks, wheels, the HUD arrow) is
// left out of the AI's perception; 2 weapon pickups (Weapon Pickups.cpp); 4 weapons in flight (corkscrew,
// slizer disk, tornado); 6 figures and walkers (minifig, mech, berg). UNSURE-NAME
enum eAIData {
	tAIDataObstacle = 0,
	tAIDataIgnored = 1,
	tAIDataPickup = 2,
	tAIDataRacerCar = 3,
	tAIDataWeapon = 4,
	tAIDataCheckpoint = 5,
	tAIDataWalker = 6
};

// What the car is doing: cCarAIObject::m_state and cLegoAIObject::m_carState (cBonusAIObject uses 0, 1,
// 3 and 7). Named from the handlers UpdateObject runs and the input bits it sets. No PS2 enum. UNSURE-NAME
enum eCarAIState {
	tCarAIStateWaiting = 0,         // before the start
	tCarAIStateDriving = 1,         // following the track
	tCarAIStateAvoiding = 2,        // timed obstacle avoidance
	tCarAIStateFollowing = 3,       // Following()
	tCarAIStateStopping = 5,        // braking before backing out
	tCarAIStateReversing = 6,       // backing out of a stuck position
	tCarAIStateRecovering = 7,      // steering back to the quad
	tCarAIStateMovingToPoint = 9,   // DoMoveToPoint()
	tCarAIStateAvoidingToPoint = 10 // timed avoidance, then back to the point
};

// cAIObject::FindQuadrant's result: where a direction lies about a reference, in 90 degree sectors (names after
// the function's rotated left / right vectors). UNSURE-NAME
enum eAIQuadrant {
	tAIQuadrantAhead = 0,
	tAIQuadrantLeft = 1,
	tAIQuadrantBehind = 2,
	tAIQuadrantRight = 3,
	tAIQuadrantNone = 4
};

// cAIController / cMechAIObject::m_state (the values 5 and 6 are only read, so they stay numbers). UNSURE-NAME
enum eAIState {
	tAIStateWaiting = 0,    // counting down to the start
	tAIStateDriving = 1,    // following the track
	tAIStateAvoiding = 2,   // timed avoidance manoeuvre
	tAIStateRecovering = 7  // steering back to the quad
};

// The AI driver classes:
//   cObject -> cAIObject -> cLegoAIObject -> cAIController (PS2 cBergAIObject), cMechAIObject, cCarAIObject,
//   cBonusAIObject.
// cMechAIObject and cAIController are siblings: each has its own InitialiseObject and state-7 handler, with
// identical bodies. Neither cAIObject nor cLegoAIObject is constructed on its own. PerceiveEnvironment,
// ApproxCollisionPredict and FindQuadrant are cAIObject members defined in AI System.cpp.
class cAIObject : public cObject {
public:
	cAIObject(sObjectDesc* p_desc) : cObject(tGeneral, p_desc, 0) {}

	virtual int UpdateObject(float p_time) = 0; // VTable0x18: slot 6: the per-frame update
	// New slots (PS2 cAIObject vtable).
	virtual void ResetObject() = 0;        // slot 20 (VTable0x50)
	virtual int GetObjectSize() = 0;       // slot 21 (VTable0x54)

	// Compiled into the AI supervisor unit (AI System.cpp).
	void PerceiveEnvironment();                                 // collect the objects near the car
	float ApproxCollisionPredict(Vector& p_target, float p_radius); // lateral distance / width
	int FindQuadrant(const Vector& p_pos, const Vector& p_dir, const Vector& p_axis); // region 0 - 4 of p_dir about p_pos +- 45 degrees

	// Vector helpers shared by the AI classes. Dot adds z first, unlike Vector::Dot.
	// UNSURE-NAME: invented helper name.
	static float Dot(const Vector& p_a, const Vector& p_b)
	{
		return ((p_a.z * p_b.z) + (p_a.x * p_b.x)) + (p_a.y * p_b.y);
	}
	// UNSURE-NAME: invented helper name.
	static float LengthSqXZ(const Vector& p_v)
	{
		return p_v.z * p_v.z + p_v.x * p_v.x;
	}
	// Cross product with the up axis (0, 1, 0).
	// UNSURE-NAME: invented helper name.
	static void CrossUp(Vector& p_out, Vector p_dir)
	{
		Vector up;
		up.x = 0.0f;
		up.y = 1.0f;
		up.z = 0.0f;
		p_out.z = -(up.y * p_dir.x) + up.x * p_dir.y;
		p_out.y = up.z * p_dir.x - up.x * p_dir.z;
		p_out.x = up.y * p_dir.z - up.z * p_dir.y;
	}
	// An element of a rotation matrix, returned as a float.
	// UNSURE-NAME: invented helper name.
	static float GetMatrixElement(Matrix* p_m, int p_r, int p_c)
	{
		return p_m->m[p_r][p_c];
	}

	cGeneralMobile* m_pCar;       // 0x58 the controlled car
	cControlData m_Input;            // 0x5c the output: steering and buttons
	cAISupervisor* m_pSupervisor; // 0x60
	int m_RegisterFlag;               // 0x64 (the last argument of RegisterObject) UNSURE-NAME
	cAISection* m_pSection;       // 0x68 the section the car is in (0 = none)
	int m_Quad;                  // 0x6c the quad of that section
	float m_RadiusSq;            // 0x70 squared search radius of PerceiveEnvironment (1400.0)
	sAINear m_Near[32];          // 0x74 sorted by m_dot, largest first
	int m_NearCount;             // 0x1f4
};

// SIZE 0x2a8
class cLegoAIObject : public cAIObject {
public:
	cLegoAIObject(sObjectDesc* p_desc) : cAIObject(p_desc) {}

	// New slots (PS2 cLegoAIObject vtable).
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void SwitchingToAIControl() {}                   // slot 22 (VTable0x58)
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void StartSequenceInitiated() {}                 // slot 23 (VTable0x5c)
	virtual void PinkMe() = 0;                               // slot 24 (VTable0x60): put the car back on the track
	// FUNCTION: LEGORACERS2 0x4038e0 FOLDED
	virtual void BeginCutScene(Vector& p_a, Vector& p_b) {}  // slot 25 (VTable0x64)
	// FUNCTION: LEGORACERS2 0x4534b0 FOLDED
	virtual void EndCutScene()
	{
		m_CarState = tCarAIStateDriving;
		m_Locked = 0;
	}
	// FUNCTION: LEGORACERS2 0x455d10 FOLDED
	virtual int HasAIReachedTarget() { return m_AiReachedTarget; } // 0x455d10 (folded with cCarAIObject's)

	int m_Tick;                  // 0x1f8 frame counter; the work is spread over it
	Vector m_SavedPos;           // 0x1fc car position saved every 2 s
	Quaternion m_SavedRot;       // 0x208 car orientation saved every 2 s
	int m_HasSaved2;             // 0x218 nonzero: use m_savedPos2 / m_savedRot2 to respawn
	Vector m_SavedPos2;          // 0x21c
	Quaternion m_SavedRot2;      // 0x228
	int m_ReverseCount;          // 0x238 times it has started reversing; too many means stuck. UNSURE-NAME
	float m_SaveTimer;           // 0x23c countdown to the next position save. UNSURE-NAME
	float m_Skill;               // 0x240 skill, scaled by difficulty; chance of acting on a car. UNSURE-NAME
	float m_CorneringSkill;            // 0x244 UNSURE-NAME
	float m_BrakingSkill;            // 0x248 UNSURE-NAME
	float m_PowerSkill;          // 0x24c skill at power start, rage and weapons. UNSURE-NAME
	float m_AwarenessSkill;            // 0x250 UNSURE-NAME
	float m_maxSpeed;            // 0x254 above this the car stops accelerating or brakes. UNSURE-NAME
	float m_BonusStateTimer;     // 0x258 bonus AI: countdown that ends waiting / following. UNSURE-NAME
	float m_LastTargetDist;      // 0x25c distance to the followed target last update. UNSURE-NAME
	int m_CarState;              // 0x260 eCarAIState. UNSURE-NAME
	float m_CarSpeed;            // 0x264 bonus AI: length of the car's velocity. UNSURE-NAME
	float m_AirTime;             // 0x268 bonus AI: time with no wheel on the ground. UNSURE-NAME
	int m_Locked;                // 0x26c nonzero: no obstacle avoidance (waiting, respawning, backing out). UNSURE-NAME
	cAISection* m_pLastSection;   // 0x270 section of the previous update
	int m_LastQuad;              // 0x274
	Vector m_Dir;                // 0x278 the direction to steer to (avoidance manoeuvre / track)
	cAtomPhysics* m_pTarget;          // 0x284 body of the object being avoided
	Vector m_CutScenePoint;      // 0x288 cut scene: where to drive to. UNSURE-NAME
	Vector m_CutSceneApproachPoint; // 0x294 cut scene: point to pass before it. UNSURE-NAME
	int m_ToApproachPoint;       // 0x2a0 nonzero: still heading for the approach point. UNSURE-NAME
	int m_AiReachedTarget;              // 0x2a4 nonzero: the AI reached its target
};

// SIZE 0x2e8
// VTABLE: LEGORACERS2 0x531f30
class cAIController : public cLegoAIObject {
public:
	cAIController(sObjectDesc* p_desc); // 0x453480

	virtual void InitialiseObject();       // slot 4: the same body as cMechAIObject's (folded into 0x459950)
	virtual int UpdateObject(float p_time);  // VTable0x18: slot 6: the per-frame update, returns 1 (0x453640)
	virtual void ResetObject();            // 0x453500: reset the controller state
	// FUNCTION: LEGORACERS2 0x4534d0
	virtual int GetObjectSize() { return sizeof(*this); }
	virtual void StartSequenceInitiated(); // 0x453620
	virtual void PinkMe();                 // 0x454790: put the car back on the track (respawn)

	void Recovering();                   // state 7 handling: the same body as cMechAIObject's (folded)
	void DecideWhereToGo(float p_time);       // steering decision, writes m_input
	void ExaminePerception();                   // choose the object to steer around
	int DoObstacleAvoid();                    // avoid a car (class 0): 1 = a manoeuvre was started
	int DoCheckpointInteraction();                    // avoid a bonus object (class 5)
	void CheckpointTest(float p_time);       // choose the driving direction along the track
	void BergSMASH();                        // PS2 name: fire a weapon for the car's racer

	// The same layout as cMechAIObject's members (Mech AI.h).
	float m_StateTimer;          // 0x2a8 times the start delay, manoeuvres and time off line. UNSURE-NAME
	int m_ManoeuvreCount;              // 0x2ac UNSURE-NAME
	int m_State;                 // 0x2b0 1 = following the track, 2/5/6 = timed manoeuvre, 7 = recovering
	float m_Speed;               // 0x2b4 length of the car's velocity
	float m_WrongWayTime;        // 0x2b8 time the next checkpoint has been behind the car. UNSURE-NAME
	float m_CheckpointTestTime;  // 0x2bc time since the last CheckpointTest. UNSURE-NAME
	float m_SameQuadTime;        // 0x2c0 time spent in the same quad. UNSURE-NAME
	int m_StuckCount;              // 0x2c4 UNSURE-NAME
	Vector m_Vel;                // 0x2c8 the car's velocity, normalised
	int m_Forward;               // 0x2d4 nonzero: driving along the track direction
	float m_FireTimer;            // 0x2d8. UNSURE-NAME
	float m_WeaponDelay;            // 0x2dc UNSURE-NAME
	float m_WeaponTimer;         // 0x2e0 time since the last weapon use. UNSURE-NAME
	float m_WeaponInterval;      // 0x2e4 weapon timer value that triggers a use. UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x531f20
class cRegisterBergAIObject : public cObjectFactory {
public:
	cRegisterBergAIObject(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x453450
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cAIController((sObjectDesc*) p_desc); }
};

extern cObjectFactory* pBergAIObj;

#endif // AICONTROLLER_H
