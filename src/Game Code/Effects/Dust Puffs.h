#ifndef DUSTPUFFS_H
#define DUSTPUFFS_H

#include "Game Code/Effects/Effects Manager.h"

// Unit 0x4706f0 - 0x470c60, original file "C:\Dev\Lego Racers 2\Game Code\Effects\Dust Puffs.cpp"
// (named in its assertion). Smoke puffs: a ring of up to 512 particles from the particle pool,
// textured with "Smoke\smoke001.tga", that fade in over 5 updates and out over the next 10.
// Owned by the effects manager (cEffectsManager::m_pDustPuffs) and updated by the particle pool.
// SIZE 0x810
// VTABLE: LEGORACERS2 0x532c68
class cEffectDustPuffs : public cEffectRenderer {
public:
	cEffectDustPuffs();

	void Initialise();        // init
	int Update();         // VTable0x04: update
	void Render();        // VTable0x08: queue for drawing
	void RenderDirectly(void* p_a); // draw
	void Shutdown();        // shut down

	// End of the live range of slots (at most 512 after m_head).
	unsigned int FUN_inline_End()
	{
		unsigned int tail = m_Top;
		unsigned int head = m_Bottom;
		return tail - head < 0x200 ? tail : head + 0x200;
	}

	int IsInitialised() const; // is initialised
	void FreeAllParticles(); // remove all puffs
	int UpdateParticle(cParticle* p_node); // update one puff, 0 when it has expired
	void MakeDustParticle(const Vector& p_pos, const cBGRA& p_color, float p_size, float p_unused); // add a puff (the last float is not read)
	int ParticleIsValid(cParticle* p_node) const; // node is valid
	int FreeParticle(unsigned int p_index); // release one slot
	cParticle* GetFreeParticle(); // allocate a slot

	cParticle* m_pParticles[0x200]; // 0x004
	unsigned int m_Bottom;              // 0x804 oldest slot (free running, masked with 0x1ff)
	unsigned int m_Top;              // 0x808 next slot
	int m_Texture;                    // 0x80c
};

#endif // DUSTPUFFS_H
