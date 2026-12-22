#ifndef SLIZERDISK_H
#define SLIZERDISK_H

#include "Game Code/Weapons/Weapon.h"

class cSoundVoice;
class cParticle;
struct cCollisionInfo;


class cPhysicsCollInfo;

// gTheGameManager.m_pEffectsManager (cFlare.h) is the cEffectsManager; its m_pExplosionManager (cExplosionManager) spawns the effects.
// cCollisionInfo: scPartitionerStatic.h (m_objects[0] / [1]->m_owner = the two objects); Vector: Camera.h.

// Two vectors (0x18 bytes); arrays of them are built by the vector constructor iterator, the
// default constructor being the empty out-of-line 0x409190.
struct sSlizerVecPair {
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	sSlizerVecPair() {}

	Vector m_Pos;
	unsigned int m_Colour; // colour
	float m_U;        // u
	float m_V;        // v
};

// The first two fields sit in a base with its own constructor, so the type store and the store at +0x08
// belong to two constructors. Which fields formed the base is a guess.
struct sSlizerVertexHead {
	sSlizerVertexHead(int p_type) : m_Type(p_type) {}

	int m_Type;                   // 0x00 2 (the record is a cPolygon). UNSURE-NAME
	int m_Blend;                  // 0x04 2, transparency mode. UNSURE-NAME
};
// One of the 0x40 vertex records of the disk's trail ribbon (0x70 bytes).
struct sSlizerVertex : public sSlizerVertexHead {
	sSlizerVertex() : sSlizerVertexHead(2), m_Flags(0) {}

	short m_Flags;                // 0x08 0. UNSURE-NAME
	short m_pad0x0a;              // 0x0a
	int m_Texture;                // 0x0c effect handle
	sSlizerVecPair m_Corners[4];  // 0x10
};

// The disk's sensor object: a small mobile ("disk sensor.md2") that follows the disk and records
// the nearest surface it touches. Created by hand with new (0x1a0 bytes).
// SIZE 0x1a0
// VTABLE: LEGORACERS2 0x533cf4 cObject
// VTABLE: LEGORACERS2 0x533ca4 cMobilePhysics
class cWeaponSensor : public cGeneralMobile { // member names UNSURE-NAME
public:
	virtual int UpdatePhysics(); // out of line (PS2)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int PreparePhysics() { return 0; }
	int UpdateObject(float) { return 0; } // PS2 overrides it here; slot 6: 0x403900
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void Render() {}
	cWeaponSensor();
	virtual int PreventCollisionImpulse(cCollisionInfo* p_contact); // cMobilePhysics slot 0x34 only: MSVC enters it with this = the cMobilePhysics base (+0x58)
	~cWeaponSensor();

	void InitialiseObject();
	void ShutDownObject(); // tail-call thunk (original shares 0x451be0 with cLegoWeapon, cThePits)
	void Reset();                // reset the result (PS2 dead-stripped Reset(), inlined into SetSensorPosition there)
	int GetSensorInfo(cCollisionInfo* p_out); // copy the result out, 0 if there is none
	void SetSensorPosition(const Vector& p_pos, const Vector& p_dir, const Vector& p_vel);

	int m_HitCount;    // 0x180 hit count
	Vector m_HitNormal;  // 0x184 hit normal
	float m_HitDistance;  // 0x190 smallest distance
	Vector m_SweepDir;  // 0x194 sweep direction PS2? SensorPosition
};

// One of the 0x40 recorded positions of the disk's trail (0x38 bytes).
struct sSlizerTrail {
	Vector m_Pos;  // 0x00 position
	Vector m_Left;  // 0x0c left edge of the ribbon
	Vector m_Right;  // 0x18 right edge of the ribbon
	Vector m_Side;  // 0x24 sideways direction
	float m_Width;  // 0x30 half width (grows)
	float m_Life;  // 0x34 age, 0 when unused
};

// The slizer disk weapon ("Weapon slizer"), 0x2cb8 bytes. Created by hand, not through an object
// factory.
// SIZE 0x2cb8
// PS2 sInitWeaponSlizer (cWeaponSlizer::cWeaponSlizer(sInitWeaponSlizer*) 0x48b850 MEDIUM). No DWARF; the PS2
// ctor hands it to cLegoWeapon(sInitLegoWeapon*) unadjusted and DefaultLWSlizerInit is 240 = 0xf0 bytes, so it is an
// sInitLegoWeapon with no members of its own. Built by copy-init from an sInitLegoWeapon temporary (0x48b540).
// SIZE 0xf0
struct sInitWeaponSlizer : public sInitLegoWeapon {
	sInitWeaponSlizer(const sInitLegoWeapon& p_desc) : sInitLegoWeapon(p_desc) {}
};

// VTABLE: LEGORACERS2 0x533c34 cObject
// VTABLE: LEGORACERS2 0x533be4 cMobilePhysics
class cWeaponSlizer : public cWeapon { // member names UNSURE-NAME
public:
	// FUNCTION: LEGORACERS2 0x485d30 FOLDED
	virtual float GetTotalWeaponEffectTime() { return 1.0f; }
	static int m_ParticleTextureIndex; // PS2 cWeaponSlizer::m_ParticleTextureIndex (0x548c80)
	static int m_PolygonTextureIndex; // PS2 cWeaponSlizer::m_PolygonTextureIndex (0x548c84)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWeaponSlizer(sInitWeaponSlizer* p_desc);
	virtual int PreventCollisionImpulse(cCollisionInfo* p_contact); // cMobilePhysics slot 0x34 (0x48c8f0, this = body): PS2 PreventCollisionImpulse
	virtual void CollisionCallBack(cCollisionInfo* p_info, cPhysicsCollInfo& p_phys);     // cMobilePhysics slot 0x3c (0x48c880, this = body): PS2 CollisionCallBack

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	int UpdatePhysics();
	int PreparePhysics();
	void Render();
	// FUNCTION: LEGORACERS2 0x48b8c0
	int GetObjectSize() { return sizeof(cWeaponSlizer); }
	void ActivateWeapon(cLegoRacer* p_a);
	void UseWeapon();
	void DeactivateWeapon();

	float GetLaunchRotation();
	void Launch();            // launch the disk
	void UpdateTrail(float p_time); // advance the trail
	void InitTrailParticles();
	void InitTrailPolys();
	void FreeTrailParticles();
	void LoadSounds();
	void FreeSounds();

	float m_Time;                     // 0x194 time since launch / since the weapon was taken
	float m_SpinAngle;                // 0x198 spin angle
	float m_SpinPhase;                // 0x19c spin phase
	int m_Launched;                 // 0x1a0
	Vector m_LaunchDir;               // 0x1a4 launch direction
	Vector m_Up;              // 0x1b0
	float m_Speed;              // 0x1bc
	Vector m_TargetVel;              // 0x1c0 target velocity
	Vector m_TargetUp;              // 0x1cc
	int m_BounceCount;                // 0x1d8 bounce count
	cWeaponSensor* m_pSensor;       // 0x1dc
	cParticle* m_Particles[0x30]; // 0x1e0 particles from the pool at 0x67a318
	int m_ParticleIndex;                // 0x2a0
	sSlizerTrail m_Trail[0x40]; // 0x2a4
	sSlizerVertex m_Polys[0x40]; // 0x10a4
	int m_TrailHead;               // 0x2ca4
	cSoundVoice* m_pFireSound;      // 0x2ca8 "SL_FIRE"
	cSoundVoice* m_pFlySound;      // 0x2cac "SL_FLY"
	cSoundVoice* m_pBounceSound;      // 0x2cb0 "SL_BOUNCE"
	cSoundVoice* m_pExplodeSound;      // 0x2cb4 "SL_EXPLODE"
};

extern sInitWeaponSlizer DefaultLWSlizerInit;

#endif // SLIZERDISK_H
