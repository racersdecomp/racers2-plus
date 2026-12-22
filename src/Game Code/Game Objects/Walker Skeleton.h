#ifndef SKELMOBILE_H
#define SKELMOBILE_H

#include "Engine/Animation/skeleton.h"

class cSoundVoice;

// Unit 0x452360 - 0x453320: cWalkerSkeleton, a cSkeleton (skeleton.h, base 0x2a4 bytes) that
// walks: it keeps itself upright on the ground it stands on, turns towards a heading and plays
// footstep sounds at given animation frames. 0x39c bytes.
//
// There is no factory and no plain instance: the constructor is called only by the three
// subclasses, all 0x3a0 bytes (one pointer to their owner at 0x39c): cBergBody (Lego Berg Racer.h),
// cMechBody (Lego Mech Racer.h), cLegoSkeleton (Minifigs.h). Their vtables keep this class's slots 8, 9,
// body slots 11 - 13 and cSkeleton's others.
//
// Kept free of game headers on purpose (only skeleton.h and PC Sound Engine.h): Minifigs.h,
// Bonus Support.h and Lego Mech Racer.h derive from it.

class cLegoRacer; // Lego Racer.h: the racer that drives this body at 0x2a4
struct cCollisionInfo; // scPartitionerStatic.h

// A footstep: when the animation reaches m_frame the voice m_voiceIndex (-1: none) plays.
// SIZE 0x0c
struct sSkelStep {
	float m_Frame; // 0x00 animation frame
	float m_Dust; // 0x04 UNSURE-NAME
	int m_VoiceIndex; // 0x08 index into sSkelFootsteps::m_voices
};

// The footstep sounds (0x304 - 0x39c of the object). The original reaches the voices through a
// pointer to this block (0x451210: base 0x304, entries at +0x0c / +0x08).
// SIZE 0x98
struct sSkelFootsteps {
	int m_On;                // 0x00 (0x304)
	int m_numVoices;         // 0x04 (0x308)
	cSoundVoice* m_Voices[8]; // 0x08 (0x30c)
	int m_Next;              // 0x28 (0x32c) next step
	float m_LastFrame;       // 0x2c (0x330)
	int m_Wrapped;           // 0x30 (0x334)
	int m_numSteps;          // 0x34 (0x338)
	sSkelStep m_Steps[8];    // 0x38 (0x33c)
};

// SIZE 0x39c
// VTABLE: LEGORACERS2 0x531e78 cObject
// VTABLE: LEGORACERS2 0x531e28 cMobilePhysics
class cWalkerSkeleton : public cSkeleton {
public:
	cWalkerSkeleton(sInitSkeleton& p_desc); // 0x452460, out of line

	void InitialiseWalkingValues(cLegoRacer* p_owner, int p_a);
	void MoveWalkerSkeleton(float p_time, int p_a);
	void SetForwardDirFromQuat(const Quaternion& p_rot);
	void SteerWalkerSkeletonByAngle(float p_time);
	void ProcessFootsteps(int p_index);

	int UpdatePhysics(); // 0x452fc0 (and the body's slot 11, thunk 0x43e9d0)
	int PreparePhysics(); // 0x452dd0 (and the body's slot 12, thunk 0x43e9e0)
	// FUNCTION: LEGORACERS2 0x4524b0
	int GetObjectSize() { return sizeof(cWalkerSkeleton); }
	int PreventCollisionImpulse(cCollisionInfo* p_contact); // 0x452b30 (the body's slot 13)

	cLegoRacer* m_pRacer;           // 0x2a4 the racer that drives this body (flags at +0xd8, surface record at +0xe4)
	unsigned int m_ContactFlags;   // 0x2a8 bit 0/1 contact seen, bit 2 may drive, bit 3 velocity reversed, bit 4 force applied
	Vector m_SurfaceNormal;        // 0x2ac
	Vector m_ForwardDir;           // 0x2b8 UNSURE-NAME: PS2 ForwardDirFromQuat
	Vector m_UpDir;                // 0x2c4 current up
	Vector m_TargetUpDir;          // 0x2d0 up captured at the last contact, blended back to upright
	Vector m_LastGroundContact;     // 0x2dc
	int m_AlignRotation;           // 0x2e8 nonzero: set the rotation from m_forwardDir / m_upDir
	int m_AlignToGround;                // 0x2ec. UNSURE-NAME
	float m_BlendTime;             // 0x2f0
	float m_Traction;              // 0x2f4 up . surface normal: scales the movement force
	float m_NoDriveTimer;          // 0x2f8 no force while it runs
	int m_ContactTimer;            // 0x2fc frames left in which footstep sounds play
	intptr_t m_ContactObject;      // 0x300 PORT: object of the last contact, stored as its address
	sSkelFootsteps m_Footsteps;    // 0x304
	void SteerWalkerSkeleton(Quaternion&); // PS2 (no PC body; return type assumed)
};

#endif // SKELMOBILE_H
