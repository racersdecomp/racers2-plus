#ifndef SMOKEPARTICLES_H
#define SMOKEPARTICLES_H

#include "Engine/Render/Particles.h"

// Unit 0x4700f0 - 0x4706f0: a set of up to 256 particles from the pool gParticleManager that are
// drawn with "game data\common\effects\common\textures\smoke1.tga" (dust / smoke puffs). The
// object is embedded in the game object whose factory is in the next unit (0x470710 constructs
// the vtable pointer, so no constructor is here). The vtable (0x532d28) is shaped like the
// particle manager's client interface: slot 1 updates, slot 2 draws. The names are guesses.

// gTheGameManager.m_pEffectsManager is the effects manager (cEffectsManager, Effects Manager.h); its m_pFXWind (cEffectWind)
// is the camera-like object whose 0x47b400 returns a random offset vector scaled by the argument.

// cParticle::m_userInts[2] of a smoke particle. UNSURE-NAME
enum eSmokePhase { tSmokePhaseDelayed = 1, tSmokePhaseDying = 2 };

// SIZE 0x40c
// VTABLE: LEGORACERS2 0x532d28
class cEffectCarSmoke : public cEffectRenderer {
public:
	cEffectCarSmoke() : m_Active(0) {} // inline in the effects manager's init

	void Initialise();        // 0x470110 slot 0: load the texture, no particles
	int Update();         // VTable0x04: 0x470190 slot 1: update
	void Render();        // VTable0x08: 0x470390 slot 2: draw (registers VTable0x0c with the renderer)
	void RenderDirectly(void* p_a); // 0x4703b0 slot 3: the renderer's draw callback
	void Shutdown();        // 0x470140 slot 4: free the particles and the texture

	int StartSmokeParticle(Vector& p_pos, float p_life, unsigned int p_color); // add a particle
	void MakeSmokeCloud(Vector& p_center);                                 // ring of 64 particles
	void MakeSmokePuff(Vector& p_pos, int p_count); // PS2, dead-stripped; STAND-IN body
	int MakeSmokeMask(Vector& p_pos, float p_life, unsigned int p_color);

	cParticle* m_pParticles[0x100]; // 0x004
	int m_Active;                          // 0x404
	int m_Texture;                        // 0x408
};

#endif // SMOKEPARTICLES_H
