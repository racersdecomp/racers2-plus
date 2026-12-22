#ifndef FLARELIST_H
#define FLARELIST_H

#include "Game Code/Effects/Effects Manager.h"

class cObject;

// Flare description passed to cEffectFlares::StartFlare (cFlare builds it inline).
// SIZE 0x1c
struct sInitFlare {
	sInitFlare()
	{
		m_pAttach = 0;
		m_Color = cBGRA(0xffffffffu);
		m_Size = 0.5f;
		m_Texture = 0;
	}

	Vector m_Pos;            // 0x00 position, or offset from m_attach
	cObject* m_pAttach;      // 0x0c object the flare follows (0: fixed position)
	cBGRA m_Color;          // 0x10
	float m_Size;           // 0x14
	int m_Texture;          // 0x18 index into cEffectFlares::m_textures
};

// One flare. PS2 sFlareContainer (DWARF: pFlare, pParent, Position, Colour cBGRA).
// SIZE 0x18
struct sFlareContainer {
	cParticle* m_pNode; // 0x00
	cObject* m_pAttach;        // 0x04
	Vector m_Offset;           // 0x08
	cBGRA m_Color;     // 0x14
};

// PS2 names the type; the enumerators are ours.
enum FlareEnum { tFlareBH = 0, tFlareLight = 1, tFlareFloaty = 2 }; // count: PS2 LoadFlareTexture cases 0..2, Initialise loops < 3, m_textures[3]

// Unit 0x476f10 - 0x4774d0: the list of up to 256 flares (cEffectsManager::m_pFXFlares; cFlare and
// cFlareCircle objects add their flares here). Textures "bh_flare", "flares\light_flare" and
// "flares\floaty_flare". The name keeps the main checkout's provisional cEffectFlares.
// SIZE 0x1818
// VTABLE: LEGORACERS2 0x532cd8
class cEffectFlares : public cEffectRenderer {
public:
	cEffectFlares() : m_Active(0) {}

	void Initialise();        // init
	int Update();         // VTable0x04: update
	void Render();        // VTable0x08: queue for drawing
	void Shutdown();        // shut down

	void LoadFlareTexture(FlareEnum p_index, int p_load);  // load or release a texture
	int StartFlare(sInitFlare& p_desc);        // add a flare, returns its handle or -1
	void StopFlare(int p_handle);             // remove a flare
	void SetBrightness(int p_handle, float p_alpha); // fade a flare
	void PositionFlareAtParent(sFlareContainer* p_entry);     // follow the attached object

	sFlareContainer m_Flares[0x100]; // 0x0004
	int m_Active;                  // 0x1804
	int m_Texture[3];            // 0x1808
	int m_Checking;              // 0x1814
};

#endif // FLARELIST_H
