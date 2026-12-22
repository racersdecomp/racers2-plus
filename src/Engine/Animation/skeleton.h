#ifndef SKELETON_H
#define SKELETON_H

#include "Engine/Objects/GenMobile.h"
#include "Engine/Core/ClassRegister.h"

class cRenderSkin;
class cAnimMaster;

// Unit 0x4c1d80 - 0x4c2e00: cSkeleton ("skeleton buffer space"), its factory and the static factory
// object gRegisterSkeleton (0x67a3f8).

class cRenderSkin; // Models.h

// The skinning hook GetPlatformSpecificAccelerator (0x4f5d60): Platform Specific Accelerator.h.

// Header of the skeleton file (loaded into "skeleton buffer space").
struct sSkelFileHeader {
	char m_Magic[0x10]; // UNSURE-NAME
	int m_numBones;   // 0x10
	int m_BoneOffset; // 0x14 offset of the bone table (0x20 bytes per entry)
	char m_Reserved[8]; // UNSURE-NAME
	int m_Root;       // 0x20 index of the controlled bone
};

class cSkeleton;

// One bone entry of a skeleton file: index, parent, local rotation and offset from the parent (PS2 name).
struct sInitBone {
	short m_Index;
	short m_ParentIndex;
	Quaternion m_Rot;
	Vector m_Offset;
};

// A bone (0x48 bytes). The constructor is empty and out of line (0x460680, shared with other
// classes by the linker).
struct cBone {
	cBone(); // empty; the linker folds it into the shared empty function 0x409190
	void Initialise(sInitBone* p_entry, cSkeleton* p_owner); // init from a file entry
	void CalcBonePos();                                          // compute the world rotation / position

	cSkeleton* m_pOwner;   // 0x00
	cBone* m_pParent;  // 0x04
	int m_Index;          // 0x08
	int m_ParentIndex;    // 0x0c -1 = the root of the skeleton
	Vector m_Offset;       // 0x10 offset from the parent
	Quaternion m_Rot;          // 0x1c local rotation
	Quaternion m_WorldRot;     // 0x2c
	Vector m_WorldPos;     // 0x3c
	void CalcWRPosFromBRPos(Vector& p_pos); // PS2 only; no PC code references it
	void CalcWRPosFromBRPos(Vector& p_in, Vector& p_out); // PS2 only; no PC code references it
};

// Description of a cSkeleton (PS2 sInitSkeleton, Description Init.h): sInitGeneralMobile + the "bsb" and "skn" names.
struct sInitSkeleton;

// Engine constant 0x530c58 (1 / 180), defined in another unit.

// SIZE 0x2a4
// VTABLE: LEGORACERS2 0x536550 cObject
// VTABLE: LEGORACERS2 0x536500 cMobilePhysics
class cSkeleton : public cGeneralMobileFadable {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int CanBePutToSleep() { return 0; }
	cSkeleton(sInitSkeleton& p_desc); // 0x4c1ee0, out of line

	int UpdateObject(float p_time); // VTable0x18
	void InitialiseObject();
	void ShutDownObject();
	int UpdatePhysics();
	int PreparePhysics();
	void PreRenderFunc();
	int GetCameraMode(); // VTable0x40: 0x4c8150 (folded with cCar's)

	void SetSkeletonDisplayOff(int p_on);
	void RefreshSkeletonForNewFrame();
	void SetExternalForce(Vector& p_vec);
	void SetHeadMaxViewAngle(float p_angle);
	void HeadOverride(int p_a);
	void GetHeadPosAndOrient(Vector& p_pos, Quaternion& p_rot);
	void CalculateHeadPoint(float p_time);
	// Set the head's look-at target and start the blend (inline in the original, so the PS2 map has no name for it).
	// UNSURE-NAME: invented helper name.
	void SetHeadTarget(const Vector& p_target)
	{
		m_HeadTarget = p_target;
		m_HeadBlendTime = 1.0f;
	}

	// Slot 20 (0x4c1f40): size getter
	// FUNCTION: LEGORACERS2 0x4c1f40
	virtual int GetObjectSize() { return sizeof(cSkeleton); }

	unsigned int m_SkeletonDisplayOff;     // 0x18c flags
	int m_numBones;              // 0x190 number of bones; UNSURE-NAME
	cBone* m_pBones;       // 0x194 bones (array of 0x48 byte entries); UNSURE-NAME
	int m_HeadBoneIndex;              // 0x198 index of the controlled (head) bone, -1 = none; UNSURE-NAME
	Vector m_HeadTarget;            // 0x19c target point of the head look-at; UNSURE-NAME
	Vector m_HeadUp;            // 0x1a8 up vector for the look-at; UNSURE-NAME
	int m_HeadLookAtEnabled;              // 0x1b4 1 while the head follows the target; UNSURE-NAME
	float m_HeadMaxViewCos;            // 0x1b8 cos of the look-at limit angle; UNSURE-NAME
	Quaternion m_LastHeadRot;            // 0x1bc last orientation of the controlled bone; UNSURE-NAME
	float m_HeadBlendTime;            // 0x1cc blend time; UNSURE-NAME
	unsigned int m_BlendFlags;     // 0x1d0 bit 0: restart the blend (tested and cleared, never set). UNSURE-NAME
	Quaternion m_PrevHeadRot;            // 0x1d4 written, never read UNSURE-NAME
	cAnimMaster* m_pAnimMaster;     // 0x1e4 the animation master (made by slot 4); UNSURE-NAME
	int m_AnimReserved;              // 0x1e8 no use in our source UNSURE-NAME
	Vector m_RootBoneOffset;            // 0x1ec position offset of the root bone; UNSURE-NAME
	Vector m_Velocity;            // 0x1f8 velocity (in the body frame); UNSURE-NAME
	sFileName m_Bsb;             // 0x204 skeleton file (from the description)
	cRenderSkin* m_pRenderSkin;     // 0x284 the model's skin; UNSURE-NAME
	Vector m_ExternalForce;            // 0x288
	int m_FreezeTime;              // 0x294 written when the physics freeze starts, never read UNSURE-NAME
	Vector m_FreezeBodyPos;            // 0x298 body position saved with m_FreezeTime, never read. UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x5365a4
class cRegisterSkeleton : public cObjectFactory {
public:
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	int GetVersionNum() { return 1; }
	cRegisterSkeleton(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4c2d90
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cSkeleton(*(sInitSkeleton*) p_desc); }
	// FUNCTION: LEGORACERS2 0x4c2dc0
	int ConvertInitDataToNewFormat(void* p_aV, unsigned int& p_bV, int p_c, unsigned int p_dV)
	{
		intptr_t p_a = (intptr_t) p_aV; // PORT
		int p_d = (int) p_dV;
		if (p_c == 0) {
			if (p_bV == 0x1f8) {
				p_bV = 0x1f0;
				return 1;
			}

			if (p_bV == 0x1f0) {
				return 1;
			}
		}

		return 0;
	}
};

extern cObjectFactory* pRegisterSkeleton;

extern cRegisterSkeleton gRegisterSkeleton;

#endif // SKELETON_H
