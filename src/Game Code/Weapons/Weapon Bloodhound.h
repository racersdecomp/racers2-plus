#ifndef BLOODHOUND_H
#define BLOODHOUND_H

#include "Game Code/Effects/Effects Manager.h"

#include "Game Code/Weapons/Weapon.h"
#include "Engine/Core/maths.h"
#include "Game Code/Game Objects/Lego Racer.h"

class cExplosionManager;
class cSoundVoice;

struct cCollisionInfo;
class cPhysicsCollInfo;

// Unit 0x4815b0 - 0x483540: the bloodhound (homing missile) weapon. Evidence: the model string
// "game data\common\weapons\bloodhound\models\bloodhound_weapon.md2", the sounds "bhhit.vag" /
// "bhfirelp.vag", the texture "bh_engburst_01.tga" and the event name at 0x576fe0, "HIT BY
// BLOODHOUND" (Lego Object Messages.h), which it sends to the racer it hits. cWeaponBloodhound is the PS2 class name.

// One vertex of a billboard quad (0x18 bytes). The default constructor is the shared empty
// function 0x409190.
struct sBhVertex {
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	sBhVertex() {}

	Vector m_Pos;       // 0x00
	cBGRA m_Col;        // 0x0c
	sPoint m_Uv;         // 0x10
};

// The first two fields of a quad, in a base with its own constructor (two constructors write the quad, which fixes the
// order of the vector-constructor pushes). Which two fields formed the original sub-object is a guess.
struct sBhQuadHead {
	sBhQuadHead(int p_type) : m_Type(p_type) {}

	int m_Type;           // 0x00 cPolygon type (UNSURE-NAME)
	int m_Blend;          // 0x04 transparency mode, 2 (UNSURE-NAME)
};
// One of the eight exhaust quads (0x58 bytes), queued to the renderer as a primitive.
struct sBhQuad : public sBhQuadHead {
	sBhQuad() : sBhQuadHead(0), m_Flags(0) {}

	short m_Flags;        // 0x08 cPolygon flags, 0 (UNSURE-NAME)
	short m_pad0x0a;      // 0x0a
	int m_Texture;        // 0x0c
	sBhVertex m_V[3];     // 0x10
};

// The weapon's owner and its targets are cLegoRacer (Lego Racer.h; IsStealthy 0x44b0a0).

// gTheGameManager.m_pEffectsManager->m_pExplosionManager (cExplosionManager): spawns an effect.
class cBhEffects {
public:
	void Initiate(Vector* p_pos, float p_scale, int p_type) { ((cExplosionManager*) this)->Initiate(*p_pos, p_scale, p_type); }
};
// A packed colour given by one constant.
struct sBhStaticColour {
	sBhStaticColour(unsigned int p_c) : m_C(p_c) {}
	unsigned int m_C;
};

// UNSURE-NAME: cBloodhoundWeapon's sub-state m_subState (the pickup base declares it int).
enum eBloodhoundPhase { tBloodhoundLaunch = 1, tBloodhoundClimb = 2, tBloodhoundSeek = 3, tBloodhoundApproach = 4, tBloodhoundExplode = 5 };

// The bloodhound weapon, 0x4f0 bytes. State (m_state) tWeaponStateReleased once fired; its
// sub-state m_subState: 1 = launch, 2 = climb, 3 = fly towards the target, 4 = final approach,
// 5 = explode.
// SIZE 0x4f0
// VTABLE: LEGORACERS2 0x5335e0 cObject
// VTABLE: LEGORACERS2 0x533590 cMobilePhysics
class cWeaponBloodhound : public cWeapon {
public:
	static float m_BestAngleDot; // PS2 cWeaponBloodhound::m_BestAngleDot (0x5737b8)
	static float m_BestAngleRemainder; // PS2 cWeaponBloodhound::m_BestAngleRemainder (0x5737bc)
	static float m_FastAngleDot; // PS2 cWeaponBloodhound::m_FastAngleDot (0x5737c0)
	static float m_FastAngleRemainder; // PS2 cWeaponBloodhound::m_FastAngleRemainder (0x5737c4)
	static const Vector m_FlareOffset; // PS2 cWeaponBloodhound::m_FlareOffset (0x5736f8)
	static sBhStaticColour m_EngineColour; // PS2 cWeaponBloodhound::m_EngineColour (0x5737b4)
private: // the two computed ones sort into their .bss places only as private members
	static const float m_LaunchStartVel; // PS2 cWeaponBloodhound::m_LaunchStartVel (0x533570)
	static const float m_MaxEngineFlare; // PS2 cWeaponBloodhound::m_MaxEngineFlare (0x533574)
	static const float m_MaxFlyTime; // PS2 cWeaponBloodhound::m_MaxFlyTime (0x533578)
	static const float m_MaxSpeed; // PS2 cWeaponBloodhound::m_MaxSpeed (0x53357c)
	static const float m_MinSpeed; // PS2 cWeaponBloodhound::m_MinSpeed (0x533580)
	static const float m_AccelVal; // PS2 cWeaponBloodhound::m_AccelVal (0x533584)
	static const float m_StrikeRangeSQ; // PS2 cWeaponBloodhound::m_StrikeRangeSQ (0x533588)
	static const float m_MinFlyTime; // PS2 cWeaponBloodhound::m_MinFlyTime (0x53358c)
	static const float m_LaunchVelStep; // PS2 cWeaponBloodhound::m_LaunchVelStep (0x573228)
	static const float m_FlareStartTime; // PS2 cWeaponBloodhound::m_FlareStartTime (0x573790)
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWeaponBloodhound(sInitLegoWeapon* p_desc);
	virtual void CollisionCallBack(cCollisionInfo* p_info, cPhysicsCollInfo& p_phys); // cMobilePhysics slot 0x3c only: MSVC enters it with this = the cMobilePhysics base (+0x58)

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	int UpdatePhysics();
	int PreparePhysics();
	void Render();
	// FUNCTION: LEGORACERS2 0x4819d0
	int GetObjectSize() { return sizeof(cWeaponBloodhound); }
	// FUNCTION: LEGORACERS2 0x4819e0
	float GetTotalWeaponEffectTime() { return m_LaunchTime; }

	static const float m_LaunchTime; // PS2 name
	void ActivateWeapon(cLegoRacer* p_a);
	void UseWeapon();
	void DeactivateWeapon();
	int GetWeaponTarget(cLegoRacer*& p_target);

	void CheckForTargettingChange(int p_direction);
	int TrackTarget();
	int AttackTarget();
	void FlyTowardsPoint(Vector& p_target, int p_mode);

	float m_RingOffsets[8];          // 0x194 cosine table of the exhaust ring; entry i+2 is the matching sine (UNSURE-NAME)
	float m_RingOffsetsCopy[8];             // 0x1b4 copy of the table, never read UNSURE-NAME
	float m_StateTime;               // 0x1d4 seconds in the climb / seek phase (UNSURE-NAME)
	float m_LaunchVel;               // 0x1d8 speed added along m_up while climbing (UNSURE-NAME)
	Vector m_Up;                     // 0x1dc up axis, kept perpendicular to the track direction (UNSURE-NAME)
	int m_Flare;                     // 0x1e8 engine flare handle, -1 none (UNSURE-NAME)
	float m_EngineLevel;             // 0x1ec engine ramp: sound volume and exhaust on/off (UNSURE-NAME)
	float m_EngineFlicker;           // 0x1f0 m_engineLevel with random flicker: exhaust brightness and length (UNSURE-NAME)
	int m_NewTextures;               // 0x1f4 set by update: Render picks new exhaust textures (UNSURE-NAME)
	sBhQuad m_ExhaustQuads[8];       // 0x1f8 (UNSURE-NAME)
	int m_ExhaustTextures[3];        // 0x4b8 (UNSURE-NAME)
	cAISection* m_pTrackSection;      // 0x4c4 track position followed while seeking (UNSURE-NAME)
	int m_TrackQuad;                 // 0x4c8 quad in m_trackSection (UNSURE-NAME)
	cLegoRacer* m_pTarget;            // 0x4cc target racer (UNSURE-NAME)
	Vector m_LastFlyTarget;               // 0x4d0 last point flown towards, never read UNSURE-NAME
	float m_FlySpeed;                // 0x4dc (UNSURE-NAME)
	int m_unused0x4e0;                  // 0x4e0 unused UNSURE-NAME
	cSoundVoice* m_pLaunchSound;      // 0x4e4 "Launch" (UNSURE-NAME)
	cSoundVoice* m_pFlySound;         // 0x4e8 "FlyLoop" (UNSURE-NAME)
	cSoundVoice* m_pExplodeSound;     // 0x4ec "Explode" (UNSURE-NAME)
};

struct sInitLegoWeapon;
extern sInitLegoWeapon DefaultLWBloodhoundInit;

#endif // BLOODHOUND_H
