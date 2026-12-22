#ifndef BERGAI_H
#define BERGAI_H

#include "Engine/Animation/Anim Master.h"
#include "Game Code/Game Objects/Walker Skeleton.h"
#include "Game Code/Game Objects/Lego Racer.h"

// cLegoRacer::m_mode of the berg racer (cLegoBergRacer::ChangeBergMode). UNSURE-NAME (from InitModeStanding /
// ModeStanding / ModeRunning).
enum eBergMode {
	tBergModeStanding = 9,
	tBergModeRunning = 10
};

class cSoundVoice;

// Unit 0x43ddd0 - 0x43e9f0: "The Berg" (theberg.skn / .bsb / .md2, "BIG BERG RACER"), a character that
// is driven by an AI object derived from cLegoRacer (Lego Racer.h, constructor 0x4484b0, vtable 0x5318b0, 0x1f4
// bytes; 0x43e0e0 calls 0x4484b0, and its vtable 0x5313c4 keeps cLegoRacer's slots 15 and 20 - 22 like the mech
// driver cLegoMechRacer's 0x53175c). The AI object (cLegoBergRacer: 0x43e100 names the object "cBergAIObject")
// owns a body object (cBergBody, a cWalkerSkeleton, 0x3a0 bytes) that it creates, plus two animation loops (IDLE_LOOP,
// RUN_LOOP) it blends between. The factory registered under the same string creates the racing driver
// cAIController (Berg AI.h), a different class. UNSURE-NAME: the other class names.


// The animation controller at body+0x1e4 (also AI object +0x1f8) is a cAnimMaster.

// The state of the AI's controls (GetControlData returns it): Secondary Controls.h cControlData (PS2 cControlData).

// The position / rotation part of a body (+0x58, the secondary vtable 0x531320) is its cMobilePhysics base.

class cLegoBergRacer;
// The Berg's body description (Lego Berg Racer.cpp; dynamic initialiser 0x43dee0, see Description Init.h).
extern sInitSkeleton BergInitSkel;

// The Berg's body is a cWalkerSkeleton (constructor 0x452460, Walker Skeleton.h); 0x3a0 bytes in total.
// SIZE 0x3a0
// VTABLE: LEGORACERS2 0x531370 cObject
// VTABLE: LEGORACERS2 0x531320 cMobilePhysics
class cBergBody : public cWalkerSkeleton {
public:
	virtual void ProcessMessage(String24& p_event, void* p_data); // out of line empty (PS2)
	cBergBody(sInitSkeleton& p_desc);                         // 0x43e0c0
	// No declared destructor: the original's is the implicit one.
	// FUNCTION: LEGORACERS2 0x445ee0 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); }        // VTable0x50: 0x445ee0
	int SpecialCameraControl(cCamera* p_camera, int& p_result);                         // VTable0x44: 0x43e450

	// UNSURE-NAME: invented helper name.
	sSkelFootsteps* GetFootsteps() { return &m_Footsteps; } // UNSURE-NAME

	cLegoBergRacer* m_pAi; // 0x39c
};

// SIZE 0x228
// VTABLE: LEGORACERS2 0x5313c4
class cLegoBergRacer : public cLegoRacer {
public:
	static const float m_MinRunScale; // PS2 cLegoBergRacer::m_MinRunScale (0x531310)
	static const float m_MaxRunScale; // PS2 cLegoBergRacer::m_MaxRunScale (0x531314)
	static const float m_RunScaleAddition; // PS2 cLegoBergRacer::m_RunScaleAddition (0x531318)
	static const float m_IdleToRunFade; // PS2 cLegoBergRacer::m_IdleToRunFade (0x53131c)
	cLegoBergRacer(sInitLegoRacer* p_desc);            // 0x43e0e0
	void InitialiseObject();                           // slot 4 (0x43e100): create the body
	int UpdateObject(float p_time);                  // VTable0x18: slot 6 (0x43e370)
	void ShutDownObject();                           // slot 7 (0x43e330)
	// FUNCTION: LEGORACERS2 0x445f30 FOLDED
	int GetObjectSize() { return sizeof(*this); }     // 0x445f30 (shared)
	// PS2 cLegoBergRacer::GetPosition / GetOrientation (Lego Berg Racer.cpp): the Berg overrides them
	// with cLegoRacer's bodies; the copies fold into cLegoRacer's.
	// FUNCTION: LEGORACERS2 0x445f10 FOLDED
	Vector* GetPosition() { return &m_Position; }
	// FUNCTION: LEGORACERS2 0x445f20 FOLDED
	Quaternion* GetOrientation() { return &m_Orientation; }
	void SetOrientation(const Quaternion& p_rot, int p_update);   // slot 24 (0x43e710)
	void SetDefaultMode();                             // slot 28 (0x43e4a0)

	void ChangeBergMode(int p_state);
	void InitModeStanding();
	void ModeStanding(float p_time);
	void InitModeRunning(); // PS2 name
	void ModeRunning(float p_time);
	void SetupFootsteps();
	void ShutdownFootsteps();
	Vector* GetLastGroundContact();
	Vector* GetSurfaceNormal();
	// cLegoRacer's other slots (not decompiled for this class; empty here).
	void SetPosition(const Vector& p_pos, int p_flag); // 0x446640 (the original shares cLegoMechRacer's function)
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void RepairRacer() {}
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	void HitThePits(float p_a) {}
	virtual void TurboBoost(float p_a); // out of line empty (PS2)
	virtual void StopPlayerMoving(int p_flag); // out of line empty (PS2)
	virtual void KillPlayerMotion(); // out of line empty (PS2)
	void SetIgnorePlayerInputs(int p_flag); // VTable0x7c: 0x446630 (shared with cLegoMechRacer)
	void HitRacerWithWeapon(int p_a, float p_b, void* p_c);

	cBergBody* m_pBody;    // 0x1f4
	cAnimMaster* m_pAnim; // 0x1f8
	int m_IdleAnimID;    // 0x1fc IDLE_LOOP animation. UNSURE-NAME
	int m_WalkAnimID;      // 0x200 UNSURE-NAME
	int m_RunAnimID;     // 0x204 RUN_LOOP animation. UNSURE-NAME
	char m_pad0x208[0x214 - 0x208];
	Vector m_MoveVelocity;    // 0x214 UNSURE-NAME
	float m_RunScale;    // 0x220 playback speed of the run animation. UNSURE-NAME
	float m_RunBlend;    // 0x224 idle to run blend, 0 - 1. UNSURE-NAME
};

#endif // BERGAI_H
