#ifndef EFFECTSMANAGER_H
#define EFFECTSMANAGER_H

#include "Engine/Render/Models.h"
#include "Engine/Objects/Object Control.h"
#include "Game Code/Effects/Skidmark.h"
#include "Game Code/Effects/Sparkles.h"

class cEffectCameraShaker;
class cFireWorkManager; // FireWorks.h

// ---------------------------------------------------------------------------
// Effects owned by cEffectsManager that are not decompiled yet (named by constructor or vtable).
// ---------------------------------------------------------------------------

// Unit 0x4700f0: the smoke particles (cEffectCarSmoke, Car Smoke.h). Constructed inline by the
// effects manager.
class cEffectCarSmoke;

// Unit 0x47b210.
// SIZE 0x3c
class cEffectWind {
public:
	cEffectWind();
	void Update(); // update
	Vector* GetGust(float p_scale); // a random offset vector scaled by p_scale (Car Smoke.cpp)
	const Vector& GetWindVel() const { return m_WindVel; }           // PS2 WindVel (geyser / car smoke)
	const Vector& GetOldWindVel() const { return m_OldWindVel; } // last update's WindVel

	Vector m_WindVel;          // 0x00 (Car Smoke.cpp: the particles move by m_pos - m_OldWindVel)
	Vector m_OldWindVel;       // 0x0c
	Vector m_WindDelta;         // 0x18 velocity of the wind, new random value each interval
	Vector m_Gust;       // 0x24 the random vector GetGust returns
	float m_Strength;     // 0x30 5.0
	float m_Swirl;     // 0x34 0.5
	float m_TimeBeforeChange;        // 0x38 time to the next gust
	void SetWindSwirl(float p_swirl); // PS2, unreferenced (no PC code)
};

// Unit 0x47a9c0: the star effect (cEffectSparkles, Sparkles.h). Constructed inline by the effects manager.

// A pool of equal-sized effect clients (cExplosionRenderer subclasses, Explosion Effects.h) owned by the spawner.
// Item +4 is the in-use flag. m_used is decremented when an item is released but never
// incremented by the allocator (the original's behaviour).
// SIZE 0x10
class cExplosionRenderer;
struct sFxPool {
	// Fills the pool and starts every item: an inline member defined with the code that uses it (Explosion Manager.cpp;
	// was a file-local copy there). UNSURE-NAME
	inline void Init(cExplosionRenderer* p_data, int p_stride, int p_count);
	sFxPool() : m_pData(0) {}

	// item p_index, or 0 (0x473b30 where the compiler does not inline it). UNSURE-NAME
	// FUNCTION: LEGORACERS2 0x473b30
	cExplosionRenderer* GetItem(int p_index)
	{
		if (p_index >= m_Count) {
			return 0;
		}
		return (cExplosionRenderer*) ((char*) m_pData + m_Stride * p_index);
	}
	void Shutdown(); // shut down every item (slot 4) and free the storage. UNSURE-NAME

	cExplosionRenderer* m_pData;   // 0x00 PS2 cExplosionList::pList (cExplosionRenderer*)
	int m_Stride;   // 0x04 item size
	int m_Count;    // 0x08
	int m_Used;     // 0x0c
};

// One entry of the spawner's active list: the pool and the item taken from it.
// SIZE 0x08
struct sFxActive {
	sFxPool* m_pPool;    // 0x00
	cExplosionRenderer* m_pItem;  // 0x04
};

class cModel;

// The effect spawner (names follow the constructor address 0x4731f0; unit 0x473150, effects.cpp):
// it owns pools of flipbooks, bursts, trails, hosted effects and sprites, takes items out of them on
// request (GetElement) and keeps the live ones in an active list that it updates and draws.
// SIZE 0xd0
class cExplosionManager {
public:
	cExplosionManager();                              // 0x4731f0
	void ReinitialiseElements(int p_count, sFxPool* p_pool); // shut down the first p_count items of a pool (slot 5)
	void Initialise(); // after the manager's init
	int Update();  // update
	void Render(); // 0x473c60, PS2 name (elimination + body: renders every active element)
	void Shutdown(); // shut down
	cExplosionRenderer* GetElement(sFxPool* p_pool); // take a free item from the pool and make it active, or 0
	void InitiateFireball(const Vector& p_pos, float p_scale);
	void InitiateHotFragments(const Vector& p_pos, float p_a, float p_b, int p_c, cBGRA p_colour, float p_d);
	void InitiateVolanicBoulder(const Vector& p_pos, float p_a, float p_b, cModel* p_model); // spawn rock particles (Boulder Spitter.cpp)
	void InitiateBlastRing(const Vector& p_pos, float p_a, float p_b, float p_c, float p_d, cBGRA p_colour1, cBGRA p_colour2, const Vector* p_e); // (Weapon CorkScrew.cpp)
	void InitiateSmokingDebris(const Vector& p_pos, float p_a, int p_count, cModel* p_model); // spawn p_count rocks
	void InitiateScreenFlash(cBGRA p_colour, const Vector* p_pos, float p_speed, float p_range); // spawn a sprite
	void Initiate(const Vector& p_pos, float p_scale, int p_type); // spawn effects by type bits (Weapon CorkScrew.cpp, Weapon Bloodhound.cpp)

	sFxActive* pElements;   // 0x00 active list (0x69 entries)
	int MaxElements;          // 0x04 capacity
	int NumElements;          // 0x08 count
	sFxPool ExplosionFireballs;      // 0x0c 32 flipbooks (cExplosionFireball)
	sFxPool ExplosionHotFragments;      // 0x1c 8 bursts (cExplosionHotFragments)
	sFxPool ExplosionBlastRings;      // 0x2c 8 trails (cExplosionBlastRing)
	sFxPool ExplosionCampFires;      // 0x3c 16 idle clients (vtable 0x532d98)
	sFxPool ExplosionSmokingDebris;      // 0x4c 32 hosted effects (cExplosionSmokingDebris)
	sFxPool ExplosionScreenFlash;      // 0x5c 1 sprite (cExplosionScreenFlash)
	sFxPool ExplosionSparks;      // 0x6c 8 idle clients (vtable 0x532d68)
	int BlastRingTextures[16];      // 0x7c ring textures
	int FireballTexture;          // 0xbc explosion texture
	int FiretrailTexture;          // 0xc0 fireball texture
	int HotFragmentsTexture;          // 0xc4 snowflake texture
	cModel* pRockModel;      // 0xc8 the rock model
	int RockMapped;          // 0xcc set once the terrain's sound id has been applied
	void AddToList(sFxPool* p_list); // PS2, unreferenced (no PC code)
};

// No vtable: cEffectCameraShaker (Camera Shaker.h), unit 0x46fab0.

// Unit 0x479ba0: the skid marks (cEffectSkidmarks, Skidmark.h; vtable set by its constructor 0x47a2d0).

// Skid-mark trails of the cork screw and the ice spikes (PS2 class names): subclasses without overrides, constructed
// inline by the effects manager.
// VTABLE: LEGORACERS2 0x532d00
class cEffectCorkFurrow : public cEffectSkidmarks {
public:
	cEffectCorkFurrow() : cEffectSkidmarks(tCorkScrewTrail, 0x80, 0x10) {}
};

// VTABLE: LEGORACERS2 0x532cec
class cEffectIceCracks : public cEffectSkidmarks {
public:
	cEffectIceCracks() : cEffectSkidmarks(tIceCracks, 0x80, 0x10) {}
};

// PS2 cEffectGeyser (ps2_types: size 0x24, cEffectsManager 0x7c m_pGeysers). The geysers (unit 0x4774e0): eight cGeyserObject objects created up front. m_pGeysers of the effects
// manager. Geyser.h has cGeyserObject.
class cGeyserObject;
// SIZE 0x24
class cEffectGeyser {
public:
	cEffectGeyser();      // 0x477fd0
	~cEffectGeyser();     // 0x478010
	void Initialise(); // init
	void Shutdown(); // PS2 name
	int Update();  // update
	void Render(); // PS2 name
	void MakeGeyser(const Vector* p_pos, const cBGRA* p_color, float p_strength); // PS2 name: start a geyser

	int m_CurrentGeyserIndex;       // 0x00 geysers started so far (PS2 member names)
	cGeyserObject* m_Geysers[8];    // 0x04
};

// Unit 0x4742b0: the fireworks (cFireWorkManager, FireWorks.h).

// Unit 0x475bb0: the rage flame (cEffectFlameTrails, Flame Trail.h).
class cEffectFlameTrails;


class cEffectDustPuffs;
class cEffectFlares;

// PS2 sInitEffectsManager (cEffectsManager::cEffectsManager(sInitEffectsManager*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitEffectsManager : public sInitCObject {
	sInitEffectsManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// Unit 0x470c60 - 0x471160: the "Effects Manager" object (CreateInGameManagers creates it under that
// name). It owns the particle effects, creates
// them in its init, updates them (VTable0x18) and queues them for drawing (VTable0x30). The
// class name follows the object name.
// SIZE 0x8c
// VTABLE: LEGORACERS2 0x532c88
class cEffectsManager : public cObject {
public:
	cEffectsManager(sInitEffectsManager* p_desc);
	~cEffectsManager();

	virtual int ReInitialisable() { return 1; } // PS2 overrides it here with cObject's own answer; slot 5: 0x403920
	void InitialiseObject();         // vtable+0x10
	int UpdateObject(float p_time);  // VTable0x18: vtable+0x18
	void ShutDownObject();         // vtable+0x1c
	void Render();         // vtable+0x30
	cExplosionManager* GetExplosionManager(); // returns m_pExplosionManager. UNSURE-NAME

	cEffectCarSmoke* m_pFXCarSmoke;  // 0x58
	cEffectWind* m_pFXWind;  // 0x5c
	cEffectSparkles* m_pFXSparkles;  // 0x60
	cExplosionManager* m_pExplosionManager;  // 0x64
	cEffectCameraShaker* m_pCameraShaker;     // 0x68
	cEffectSkidmarks* m_pSkidmarks;  // 0x6c
	cEffectSkidmarks* m_pCorkFurrow;  // 0x70 (a cEffectCorkFurrow)
	cEffectSkidmarks* m_pIceCracks;  // 0x74 (a cEffectIceCracks)
	cEffectDustPuffs* m_pDustPuffs;    // 0x78
	cEffectGeyser* m_pGeysers;  // 0x7c
	cFireWorkManager* m_pFireWorks;  // 0x80
	cEffectFlares* m_pFXFlares;  // 0x84 flares
	cEffectFlameTrails* m_pFlameTrails;  // 0x88
public: // PS2-DECL block: PS2 method names; return types unknown (void placeholder), all UNSURE-SIG
};

#endif // EFFECTSMANAGER_H
