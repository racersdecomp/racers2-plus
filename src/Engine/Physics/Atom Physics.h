#ifndef ATOMPHYSICS_H
#define ATOMPHYSICS_H

// PS2 cAtomPhysics (Rigid Physics.cpp) and its init data sInitAtomPhysics: the physical part of every game object
// (cObject::m_unk0x54, PS2 pPhysicsObject) and the base of cMobilePhysics (Rigid Physics.h).

#include "Engine/Core/maths.h"

class cPhysicsCollInfo;

class cObject;
class cCollisionObject;
struct sPhysicalSurfaceProps; // Physical Surface Properties.h
struct cCollisionInfo;

// Placement part of an object description: PS2 sInitAtomPhysics (Pos, Q, CoF, CoR, SurfaceIndex) with its
// constructor sInitAtomPhysics(const Vector&, const Quaternion&, float, float, int) (PS2 Lego Car.cpp).
// Inline; LegoBrick Utils.cpp's copy is the out-of-line one at 0x404210. The empty default constructor is
// not in the PS2 symbols (an empty inline one never is) but descriptions that leave the placement unset
// need it.
// SIZE 0x28
struct sInitAtomPhysics {
	sInitAtomPhysics() {}
	// FUNCTION: LEGORACERS2 0x404210
	sInitAtomPhysics(const Vector& p_pos, const Quaternion& p_rot, float p_coF, float p_coR, int p_surfaceIndex)
		: Pos(p_pos), Q(p_rot), CoF(p_coF), CoR(p_coR), SurfaceIndex(p_surfaceIndex)
	{
	}

	Vector Pos;     // 0x00
	Quaternion Q; // 0x0c
	float CoF;  // 0x1c CoF
	float CoR;  // 0x20 CoR
	int SurfaceIndex;    // 0x24 SurfaceIndex
};
typedef sInitAtomPhysics sPlacementDesc;

// Physical part of an object; cObject::m_unk0x54 points at one. Base class of cMobilePhysics
// (Rigid Physics.h): cMobilePhysics's constructor 0x4a6070 inlines this constructor (vtable 0x531c3c,
// then 0x535398). The slot names are cMobilePhysics's: GetPosition .. SetOrientation for 0x14 - 0x24, and the
// slots 0x08 / 0x2c / 0x30 / 0x3c are named so that a class deriving from cObject and a body
// overrides cObject's slot 8 / 9 together with body slot 0x2c / 0x30 (cGeneralMobile), but
// cObject's slot 2 / 15 apart from body slot 0x08 / 0x3c.
// VTABLE: LEGORACERS2 0x531c3c
class cAtomPhysics {
public:
	cAtomPhysics() : pOwner(0), pCollObject(0)
	{
		PathedMobile = 0;
		FoundContact = 0;
	}
	// The placement is copied in the init list (before the vtable pointer store, which the
	// original makes after these members: 0x4a3cd0, 0x4a6070); members of one class so that
	// &m_rot is one value for the copy and both calls.
	cAtomPhysics(cObject* p_owner, const sPlacementDesc* p_desc)
		: pOwner(p_owner), pCollObject(0),
		  PathedMobile(0), // init list: this bit-field store precedes the vtable pointer store; m_foundContact (body) follows it
		  Rot(p_desc->Q), Pos(p_desc->Pos), CoF(p_desc->CoF),
		  CoR(p_desc->CoR), SurfaceIndex(p_desc->SurfaceIndex)
	{
		FoundContact = 0;
		Rot.Normalise();
		m_matrix = Rot;
	}
	// Slot order from the vtables at 0x531c3c (cAtomPhysics) and 0x52f318 / 0x53529c. The inline
	// bodies are the trivial functions the original linker folded (0x4038d0 - 0x403960).
	// FUNCTION: LEGORACERS2 0x403900 FOLDED
	virtual int IsMobile(int) { return 0; }        // 0x00: 0x403900
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetPhysicsGroup() { return 0; }           // 0x04: 0x403910
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int CanBePutToSleep() { return 1; }             // 0x08: 0x403920
	// PS2 GetSurfacePropsAtPos(sPhysicalSurfaceProps&, const Vector&, float); the base version copies the
	// surface m_surfaceIndex and ignores the position and radius.
	virtual void GetSurfacePropsAtPos(sPhysicalSurfaceProps& p_out, const Vector& p_pos, float p_radius); // 0x0c: 0x4a6460 (Rigid Physics.cpp)
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void CollisionEffectCallBack(cCollisionInfo*) {}                  // 0x10: 0x403930
	// FUNCTION: LEGORACERS2 0x403940
	virtual Vector* GetPosition() const { return (Vector*) &Pos; }       // 0x14: 0x403940
	// FUNCTION: LEGORACERS2 0x403950
	virtual Matrix* GetRotationMat() const { return (Matrix*) &m_matrix; } // 0x18: 0x403950
	// FUNCTION: LEGORACERS2 0x403960
	virtual Quaternion* GetQuaternion() const { return (Quaternion*) &Rot; }       // 0x1c: 0x403960
	virtual void SetPosition(const Vector& p_pos);         // 0x20: 0x4a63b0
	virtual void SetOrientation(const Quaternion& p_rot);         // 0x24: 0x4a63f0
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual cAtomPhysics* GetpParentPhysics() { return 0; }           // 0x28: 0x403910 (cMobilePhysics: the parent body)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int UpdatePhysics() { return 0; }           // 0x2c: 0x403910 (same name as cObject's slot 8)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int PreparePhysics() { return 0; }           // 0x30: 0x403910 (same name as cObject's slot 9)
	// FUNCTION: LEGORACERS2 0x403900 FOLDED
	virtual int PreventCollisionImpulse(struct cCollisionInfo* p_contact) { return 0; } // 0x34: 0x403900, collision response (scPartitionerStatic.h)
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void StoreSpecialContact(cCollisionInfo*) {}                  // VTable0x38: 0x38: 0x403930
	// FUNCTION: LEGORACERS2 0x4038e0 FOLDED
	virtual void CollisionCallBack(cCollisionInfo* p_info, cPhysicsCollInfo& p_phys) {}               // 0x3c: 0x4038e0
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void StoreOldPQ() {}                   // 0x40: 0x4038d0 (cMobilePhysics: store the current state)
	// FUNCTION: LEGORACERS2 0x4038f0 FOLDED
	virtual int GetOldPQ(Vector*, Quaternion*) { return 0; } // 0x44: 0x4038f0
	virtual ~cAtomPhysics() {}                           // 0x48: 0x451600 (scalar deleting)
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void ZeroKineticEnergy() {}                     // 0x4c: 0x4038d0

	cObject* pOwner;                   // 0x04
	cCollisionObject* pCollObject;                      // 0x08
	// 0x0c PS2 bit fields PathedMobile (bit 0), FoundContact (bit 1), Pad (DWARF). PathedMobile: the body is moved
	// along a path, not by the physics step (no forces, no update, never mobile to collisions). FoundContact: set by
	// TryToSleep when the body is slow enough to sleep, cleared by a hard collision; the next update then puts the
	// owner to sleep (0x4a6710).
	unsigned int PathedMobile : 1; // PS2 PathedMobile
	unsigned int FoundContact : 1; // PS2 FoundContact
	unsigned int Pad : 30;         // PS2 Pad

	Quaternion Rot;                        // 0x10
	Vector Pos;                        // 0x20
	Matrix m_matrix;                 // 0x2c
	float CoF;                    // 0x50
	float CoR;                    // 0x54
	int SurfaceIndex;                      // 0x58 SurfaceIndex (PS2 cAtomPhysics int)

	// PS2 cAtomPhysics statics (LR2.MAP, Rigid Physics.cpp; defined in Rigid Physics.cpp): the physics frame rate and
	// the per-frame values derived from it (dynamically initialised), and the frame counter (.data).
	static unsigned int PhysicsFPS;      // cApplication::GetApp()->GetPhysicsFPS()
	static float PhysicsDeltaTime;       // 1 / PhysicsFPS
	static float PhysicsDeltaMS;         // 1000 / PhysicsFPS
	static float Physics30FPSRatio;      // 30 / PhysicsFPS
	static unsigned int UniqueFrameID;   // frame counter
	// PS2 cAtomPhysics::RewindFrameID; no code reads it (PC .data 0x549bbc, initialised like UniqueFrameID).
	static unsigned int RewindFrameID;

	// PS2 cAtomPhysics::pCollObject (cCollisionObject*); inline everywhere on PS2, so the accessor name is ours
	cCollisionObject* GetCollisionObject() { return pCollObject; }
	// Forward to the virtuals (terrain code only). The extra inline call decides which later calls VC6 expands
	// (0x4c84c0, 0x4d2cb0); no PS2 symbol, so the names are ours.
	Vector* FUN_inline_GetPosition() { return GetPosition(); }
	Quaternion* FUN_inline_GetQuaternion() { return GetQuaternion(); }
	Matrix* FUN_inline_GetRotationMat() { return GetRotationMat(); }
	// Sets bit 0 (PS2 cAtomPhysics::PathedMobile). The `!= 0` normalisation keeps a load / and / store through a
	// register even for a constant argument (a plain `m_bit0 = 0` becomes `and [m],~1`; mcn1: 0x4d7300, 0x4d65a0).
	// Inline everywhere on PS2 (no symbol), so the name is ours.
	void SetPathedMobile(int p_on) { PathedMobile = p_on != 0; }
	void FUN_inline_SyncMobile() // UNSURE-NAME: the IsMobile -> bit 0 sequence written out at 4 sites
	{
		unsigned int on = 1;
		if (!IsMobile(0)) {
			on = 0;
		}

		PathedMobile = on;
	}
	sPhysicalSurfaceProps* GetSurfaceProps();                      // Rigid Physics.cpp: cSurfaceManagerBase::pSurfaceManager->GetpSurface(m_surfaceIndex)
	int eGetSurfaceIndex(); // PS2 cAtomPhysics::eGetSurfaceIndex() (unreferenced); declaration only, no PC body; return type not attested
	void LinkToParentPhysics(cAtomPhysics* p_other, int p_flag);
	void TryToSleep();
	void GetRelativeAttachedPos(Vector& p_out);
	void UnlinkFromParentPhysics(int p_flag);
public: // PS2-DECL block: PS2 method names; return types unknown (void placeholder), all UNSURE-SIG
};

#endif // ATOMPHYSICS_H
