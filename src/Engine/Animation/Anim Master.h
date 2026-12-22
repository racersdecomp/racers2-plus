#ifndef ANIMMASTER_H
#define ANIMMASTER_H

#include "Engine/Animation/Anim Handler.h"
#include "Engine/Objects/Object Control.h"

// Unit 0x4c5190 - 0x4c5b90: the animation master ("QSpace for anim master", "ANIMMASTER
// buffer"). It belongs to an animated object (m_owner), loads the list of animations named in the
// owner's animation file into the shared cAnimHandler, runs up to four cAnimPlayer objects and blends
// their poses into the owner's bones. The class name is a guess based on those strings.

// Bone of the owner.
// SIZE 0x48
struct sAnimBone {
#if __SIZEOF_POINTER__ == 8 // PORT: a view of cBone, whose two pointers are wider
	char m_BoneHeader[36];
	Quaternion m_Rot;
	char m_BoneTail[28];
#else
	char m_BoneHeader[0x1c]; // 0x00 UNSURE-NAME
	Quaternion m_Rot;          // 0x1c
	char m_BoneTail[0x1c]; // 0x2c UNSURE-NAME
#endif
};

class cSkeleton;
class cAnimMaster;

// The animated object that owns an animation master (not decompiled; only the fields used here).
// The head of the animation list file.
struct sAnimListHead {
	char m_FileHeader[0x18]; // UNSURE-NAME
	int m_numAnims;     // 0x18
	int m_NameOffset;   // 0x1c offset of the first name
};

struct sAnimOwner {
#if __SIZEOF_POINTER__ == 8 // PORT: a view of cSkeleton; offsets checked in Anim Master.cpp
	char m_OwnerHead[448];
#else
	char m_OwnerHead[0x18c]; // UNSURE-NAME
#endif
	unsigned int m_Flags;        // 0x18c bit 0: pose changed, bit 14: snap the bones
	int m_numBones;              // 0x190
	sAnimBone* m_pBones;          // 0x194
#if __SIZEOF_POINTER__ == 8
	char m_HeadLookAtData[544 - 464];
#else
	char m_HeadLookAtData[0x1e4 - 0x198]; // UNSURE-NAME
#endif
	cAnimMaster* m_pAnimMaster;   // 0x1e4
	int m_AnimReserved;              // 0x1e8 UNSURE-NAME
	Vector m_Pos;                 // 0x1ec
	Vector m_Velocity;            // 0x1f8 as cSkeleton::m_velocity. UNSURE-NAME
	char m_AnimFile[0x100];      // 0x204 path of the animation list
};

// cAnimMaster::m_mode. UNSURE-NAME
enum eAnimMasterMode { tAnimMasterModeManual = 1, tAnimMasterModeAuto = 2 };

// SIZE 0x1ac
// VTABLE: LEGORACERS2 0x536604
class cAnimMaster : public cObject {
public:
	cAnimMaster(cSkeleton* p_owner, unsigned char* p_animList);
	~cAnimMaster();

	void InitialiseObject();        // vtable+0x10: allocate and load
	int UpdateObject(float p_dt); // VTable0x18: vtable+0x18: update
	void ShutDownObject();        // vtable+0x1c: free
	// FUNCTION: LEGORACERS2 0x4c51f0
	virtual int GetObjectSize() { return sizeof(cAnimMaster); }

	void SetupAllAnimsInSkeleton(); // load the animation list
	void ActivateAllAnims(); // reference every animation
	void FreeAllAnims(); // release every animation
	int FindAnimationID(char* p_name, int p_unused);    // cache index of a named animation, -1 if none
	void InitAnimIntoSlot(char* p_name, int p_track);    // play a named animation
	void InitAnimIDIntoSlot(int p_anim, int p_track);            // play by cache index
	void StopAnim(int p_track);                        // stop
	void SetManualParameters(int p_track, float p_speed, float p_weight, float p_unused);
	void SetManualSpeed(int p_track, float p_speed);
	void SetAnimBlend(float p_weight, int p_track);
	float GetAnimBlend(int p_track);                       // weight
	void SetManualBlend(float p_weight);                     // cross-fade tracks 0 and 1
	void ProcessActiveAnims(float p_dt, int p_flag);             // advance the tracks
	void ResetAnimations();
	void BlendActiveAnims(int p_flag);                         // blend the tracks into the owner
	void ApplyFrameToSkeleton(int p_flag, cAnimPlayer* p_track);    // apply a pose (0: the blended one)
	void BlendTwoFrames(sAnimFrame& p_a, sAnimFrame& p_b, float p_t, int p_flag); // m_pose = blend
	void ProcessAutoAnimation(float p_dt);                         // start the run loop

	int m_AnimFlags;            // 0x58 UNSURE-NAME
	sAnimOwner* m_pOwner;      // 0x5c
	sAnimFrame m_Pose;         // 0x60 blended pose
	int m_numBones;           // 0x80
	int m_Mode;               // 0x84 1 or 2; 2 starts "RUN_LOOP" on the first update
	int m_RunState;           // 0x88
	float m_RunSpeed;         // 0x8c
	cAnimPlayer* m_Tracks[4];  // 0x90
	cAnimHandler* m_pCache;       // 0xa0
	int m_numAnims;           // 0xa4
	int m_Anims[64];          // 0xa8 cache indices
	void* m_pAnimList;         // 0x1a8 preloaded animation list, or 0 to load it from m_owner->m_animFile
};

#endif // ANIMMASTER_H
