#ifndef PARTICLEPOOL_H
#define PARTICLEPOOL_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Particle.h"

// Unit 0x4bd250 - 0x4bd5cc: a cObject (type category 7) at 0x67a318 that owns a pool of 4000
// 0x68-byte nodes and up to 16 registered clients that it updates (VTable0x18) and draws
// (VTable0x30). Callers (e.g. the smoke code that loads "game data/common/textures/Smoke...")
// take nodes from the pool and fill in position, velocity and colour, so these are most likely
// particles; the names here stay neutral.

// VTABLE: LEGORACERS2 0x53632c
// SIZE 0xac
class cParticleManager : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cParticleManager() : cObject(tGeneralM2, 0, 0), m_Count(0), m_pPool(0) {}

	void InitialiseObject();                 // vtable+0x10
	int UpdateObject(float p_time);        // VTable0x18: vtable+0x18
	void ShutDownObject();                 // vtable+0x1c
	void Render();                  // vtable+0x30
	virtual int GetObjectSize();            // vtable+0x50

	void RegisterRenderer(cEffectRenderer* p_client);
	void UnregisterRenderer(cEffectRenderer* p_client);
	cParticle* GetParticle();
	void FreeParticle(cParticle* p_node);

	int m_Count;                         // 0x58
	cEffectRenderer* m_Clients[16];   // 0x5c
	cParticleLink* m_pPool;        // 0x9c
	cParticleLink* m_pUsed;        // 0xa0
	cParticleLink* m_pFree;        // 0xa4
	int m_ActiveCount;                 // 0xa8 no reader found; GetObjectSize (0xac) and the .bss place give the size UNSURE-NAME
};

extern cParticleManager gParticleManager;

#endif // PARTICLEPOOL_H
