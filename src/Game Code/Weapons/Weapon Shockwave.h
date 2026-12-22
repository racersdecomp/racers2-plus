#ifndef SHOCKWAVE_H
#define SHOCKWAVE_H

struct cRenderGroup;
class cVertexBuffer;

#include "Game Code/Weapons/Weapon.h"
#include "Engine/Render/Particles.h"

class cSoundVoice;

// Unit 0x489a10 - 0x48b490: the shockwave weapon (sounds "SWCharge", "SWFire", "SWRumble"; kind 2 at
// +0x180). Created by hand like the other weapons (the constructor 0x489ae0 has one caller, in the
// weapon spawner), not through an object factory. It is a cWeapon subclass of 0x6bc bytes with two
// embedded effect objects that follow the five-slot effect interface (cEffectRenderer): a
// 250 particle "spark" emitter at 0x194 (vtable 0x533b84) and a ring of up to six expanding
// shockwave quads at 0x5b4 (vtable 0x533b70). All names are guesses from behaviour.

// UNSURE-NAME: sub-state (cWeapon::m_subState) of the shockwave, named after what UpdateObject does in each.
enum eShockwavePhase {
	tShockwavePhaseStart = 1,  // set up the ring radii and the sparks
	tShockwavePhaseBuild = 2,  // m_ShockBuildTime: rings close in, sparks gather
	tShockwavePhaseFire = 3    // m_ShockFireTime: the shocks
};

// One of the six shockwave rings queued for drawing by the ring effect (0x1c bytes).
// SIZE 0x1c
struct sShockRingEntry { // member names: UNSURE-NAME
	Vector m_Position;     // 0x00 position
	unsigned int m_NoisePhase; // 0x0c noise phase
	float m_HalfSize;     // 0x10 half size
	float m_Radius;     // 0x14 radius
	float m_Height;     // 0x18 height
};

// The effect spawner at gTheGameManager.m_pEffectsManager->m_pExplosionManager is Effects Manager.h cExplosionManager (Explosion Manager.cpp).

// The expanding rings. Slots: init, update, (queue: empty), draw, shut down.
// SIZE 0xbc
// VTABLE: LEGORACERS2 0x533b70
class cShockwaveRing : public cEffectRenderer {
public:
	cShockwaveRing() : m_pMesh(0), m_Count(0) {}

	void Initialise();         // 0x48a7a0 init
	int Update();          // VTable0x04: 0x48aa00 update
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void Render() {}       // VTable0x08: queue (empty)
	void RenderDirectly(void* p_a);  // 0x48aa10 draw one ring
	void Shutdown();         // 0x48ab40 shut down

	// Builds the ring strip; the original passes this in ecx and does not use it.
	void FillRingVertexBuffer(cVertexBuffer* p_vb, float p_a, float p_b, int p_c, int p_d);
	void Render(float p_a, float p_b, float p_c, int p_d, const Vector& p_pos);

	cRenderGroup* m_pMesh;             // 0x04
	int m_Tex;                      // 0x08
	int m_Material;                 // 0x0c
	int m_Count;                    // 0x10 rings queued this frame
	sShockRingEntry m_Entries[6];   // 0x14
};

// The 250 sparks flying out from the weapon's owner.
// SIZE 0x41c
// VTABLE: LEGORACERS2 0x533b84
class cShockwaveParticles : public cEffectRenderer {
public:
	void SetTexture(const int& p_tex) { m_Tex = p_tex; } // by reference (REF-1 / CRP-1); was a file-local copy in Weapon Shockwave.cpp. UNSURE-NAME
	cShockwaveParticles() : m_Tex(-1), m_Count(0) {}

	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void Initialise() {}       // init (empty)
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	int Update() { return 1; } // VTable0x04
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void Render() {}       // VTable0x08: queue (empty)
	void RenderDirectly(void* p_a);  // 0x48b330 draw
	void Shutdown();         // 0x48b440 shut down

	void Initialise(float p_a, float p_b);  // create the sparks
	int Update(float p_t, float p_total); // update them
	void Render(Vector& p_pos);

	// members from 0x3f4: UNSURE-NAME
	cParticle* m_Nodes[250];  // 0x004
	int m_Count;               // 0x3ec
	int m_Tex;                 // 0x3f0
	Vector m_Rotation;          // 0x3f4 rotation angles
	Vector m_Position;          // 0x400 current position
	Vector m_PositionDelta;          // 0x40c last position delta
	float m_SpinRate;          // 0x418 spin rate
};

// SIZE 0x6bc
// VTABLE: LEGORACERS2 0x533b08 cObject
// VTABLE: LEGORACERS2 0x533ab8 cMobilePhysics
class cWeaponShockwave : public cWeapon {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWeaponShockwave(sInitLegoWeapon* p_desc); // 0x489ae0

	void InitialiseObject();           // slot 4: 0x489b60
	int UpdateObject(float p_time);  // VTable0x18: slot 6: 0x48a2f0
	void ShutDownObject();           // slot 7: 0x48a1e0
	void Render();           // slot 12: 0x48a650
	// FUNCTION: LEGORACERS2 0x489b40
	virtual int GetObjectSize() { return sizeof(cWeaponShockwave); }
	// FUNCTION: LEGORACERS2 0x489b50
	virtual float GetTotalWeaponEffectTime()
	{
		float r = m_ShockFireTime;
		r += m_ShockBuildTime;
		return r;
	}
	virtual void ActivateWeapon(cLegoRacer* p_a);  // 0x48e020 (stealth's copy, folded)
	virtual void UseWeapon();     // 0x48a260
	virtual void DeactivateWeapon();     // 0x48a2b0

	void ShockThemCars();           // tell the other karts
	float CalculateRingColour(float p_a); // ring colour for a radius (does not use this)

	// The phase lengths (PS2 class statics, .rodata, in this order).
	static const float m_ShockBuildTime; // 0x533aac
	static const float m_ShockFireTime;  // 0x533ab0
	static const int m_TotalShocks;      // 0x533ab4 (PS2 dead-data list; the use is folded)
	static float m_NextShockTime;        // 0x575cec (dynamic init)

	// members below: UNSURE-NAME
	cShockwaveParticles m_Sparks;      // 0x194
	int m_Texture;             // 0x5b0 texture
	cShockwaveRing m_Ring;          // 0x5b4
	float m_RingRadius[6];        // 0x670 ring radii
	int m_RingNoisePhase[6];          // 0x688 ring noise phases
	float m_RingSpeed;           // 0x6a0 ring speed
	float m_PhaseTimer;           // 0x6a4 timer
	float m_ShockTimer;           // 0x6a8 rumble timer
	int m_ShockCount;             // 0x6ac rumble count
	cSoundVoice* m_pChargeSound;    // 0x6b0 "SWCharge"
	cSoundVoice* m_pFireSound;    // 0x6b4 "SWFire"
	cSoundVoice* m_pRumbleSound;    // 0x6b8 "SWRumble"
};

#endif // SHOCKWAVE_H
