#ifndef TORNADO_H
#define TORNADO_H

#include "Game Code/Weapons/Weapon.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/BGRA.h"
#include "Engine/Render/Overlay Props.h" // cTextureRect

class cSoundVoice;

// Unit 0x486aa0 - 0x4888a0: the tornado weapon. Evidence: the textures
// "game data\common\effects\common\textures\tornado\test01.tga" / "whisp01.tga" and the sounds
// "ncharge.vag" (Grow), "cavewind.vag" (Loop), "ndissap.vag" (Fade), "ndrop.vag" (Drop). It derives
// cWeapon (= cLegoWeapon, 0x4813c0) like the bloodhound. cWeaponNemesis is the PS2 class name. The pickup
// manager creates two of them (0x490290) from the description at 0x572fc0.

// One vertex of a quad (0x18 bytes). The default constructor is the shared empty function 0x409190.
struct sTornadoVertex {
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	sTornadoVertex() {}

	Vector m_Pos;       // 0x00
	cBGRA m_Col;        // 0x0c
	float m_U;          // 0x10
	float m_V;          // 0x14
};

// The first two fields of a quad, in a base with its own constructor (two constructors write the quad, which fixes the
// order of the vector-constructor pushes). Which two fields formed the original sub-object is a guess.
struct sTornadoQuadHead {
	sTornadoQuadHead(int p_type) : m_Type(p_type) {}

	int m_Type;           // 0x00 cPolygon type (UNSURE-NAME)
	int m_Blend;          // 0x04 transparency mode, 2 (UNSURE-NAME)
};
// One quad of the funnel / the whisps (0x70 bytes), queued to the renderer as a primitive.
// SIZE 0x70
struct sTornadoQuad : public sTornadoQuadHead {
	// The texture page and the corners of its rectangle (PS2 builds a page + two coordinate pairs per quad and reads the
	// fields back), the same body as sOilQuad::SetTextureRect. UNSURE-NAME
	void SetTextureRect(const cTextureRect& p_rect)
	{
		m_Texture = p_rect.Page;
		m_V[0].m_U = p_rect.Uv[0].U;
		m_V[1].m_U = p_rect.Uv[1].U;
		m_V[2].m_U = p_rect.Uv[0].U;
		m_V[3].m_U = p_rect.Uv[1].U;
		m_V[0].m_V = p_rect.Uv[0].V;
		m_V[1].m_V = p_rect.Uv[0].V;
		m_V[2].m_V = p_rect.Uv[1].V;
		m_V[3].m_V = p_rect.Uv[1].V;
	}
	// All four vertex colours from one colour taken by value (PS2 copies it into a parameter temporary, then reads it
	// back byte by byte for each vertex). UNSURE-NAME
	void SetColour(cBGRA p_col)
	{
		m_V[0].m_Col = p_col;
		m_V[1].m_Col = p_col;
		m_V[2].m_Col = p_col;
		m_V[3].m_Col = p_col;
	}
	sTornadoQuad() : sTornadoQuadHead(2), m_Flags(0) {}

	short m_Flags;        // 0x08 cPolygon flags, 0 (UNSURE-NAME)
	short m_pad0x0a;         // 0x0a
	int m_Texture;           // 0x0c
	sTornadoVertex m_V[4];   // 0x10
};

// UNSURE-NAME: the tornado's sub-state m_subState (the pickup base declares it int).
enum eTornadoPhase { tTornadoLaunch = 1, tTornadoGrow = 2, tTornadoLoop = 3, tTornadoDrop = 4, tTornadoFade = 5 };

// The tornado weapon, 0x45a8 bytes. State (m_state) tWeaponStateInUse once fired; its
// sub-state m_subState: 1 = launch, 2 = grow, 3 = loop (attached to the kart), 4 = dropped, 5 = fade.
// SIZE 0x45a8
// VTABLE: LEGORACERS2 0x533898 cObject
// VTABLE: LEGORACERS2 0x533848 cMobilePhysics
class cWeaponNemesis : public cWeapon {
public:
	static const float m_EffectRadius; // PS2 cWeaponNemesis::m_EffectRadius (0x533830)
	static const float m_WhorlMaxSizeAttached; // PS2 cWeaponNemesis::m_WhorlMaxSizeAttached (0x533840)
	static const float m_WhorlMaxSize; // PS2 cWeaponNemesis::m_WhorlMaxSize (0x533844)
	static float m_WhorlCircleAngle; // PS2 cWeaponNemesis::m_WhorlCircleAngle (0x575260)
	static float m_OneOverEffectRadius; // PS2 cWeaponNemesis::m_OneOverEffectRadius (0x5753f8)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWeaponNemesis(sInitLegoWeapon* p_desc);

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	int PreparePhysics();
	void Render();
	// FUNCTION: LEGORACERS2 0x486c30
	int GetObjectSize() { return sizeof(cWeaponNemesis); }
	// FUNCTION: LEGORACERS2 0x486c40
	float GetTotalWeaponEffectTime()
	{
		float total = m_FadeTime;
		total += m_ReleaseTime;
		total += m_GrowTime;
		return total;
	}
	void ActivateWeapon(cLegoRacer* p_a); // slot 22: 0x48e020 (folded shared body: cWeapon::ActivateWeapon)
	void UseWeapon();
	void DeactivateWeapon();

	// The phase lengths (PS2 class statics, .rodata, in this order; the car AI reads m_ReleaseTime).
	static const float m_GrowTime;    // 0x533834
	static const float m_ReleaseTime; // 0x533838
	static const float m_FadeTime;    // 0x53383c

	float m_PhaseTime;               // 0x194 seconds in the sub-state (UNSURE-NAME)
	Vector m_Centre;                 // 0x198 foot of the funnel: pulls racers and objects (UNSURE-NAME)
	float m_WhorlSize;               // 0x1a4 funnel size (UNSURE-NAME)
	float m_WhorlSizeRate;           // 0x1a8 size change per second (UNSURE-NAME)
	float m_FrameTime;               // 0x1ac fraction of the next texture frame (UNSURE-NAME)
	int m_Frame;                     // 0x1b0 funnel texture frame, 0 - 15 (UNSURE-NAME)
	float m_SwayAngle;               // 0x1b4 sway of the ring centres (UNSURE-NAME)
	float m_RingAngle;               // 0x1b8 spin of the funnel rings (UNSURE-NAME)
	float m_BobAngle;                // 0x1bc vertical wobble of ring and whisp points (UNSURE-NAME)
	float m_WhispAngles[7];          // 0x1c0 start angle of each level's whisps (UNSURE-NAME)
	sTornadoQuad m_WhorlQuads[112];  // 0x1dc funnel: 7 rings of 16 (UNSURE-NAME)
	int m_WhorlTextures[16];         // 0x32dc (UNSURE-NAME)
	sTornadoQuad m_WhispQuads[42];   // 0x331c 7 levels of 6 (UNSURE-NAME)
	int m_WhispTextures[6];          // 0x457c (UNSURE-NAME)
	unsigned int m_AttachFlags;      // 0x4594 bit 0: the funnel follows the kart (UNSURE-NAME)
	cSoundVoice* m_pGrowSound;        // 0x4598 "Grow" (UNSURE-NAME)
	cSoundVoice* m_pLoopSound;        // 0x459c "Loop" (UNSURE-NAME)
	cSoundVoice* m_pFadeSound;        // 0x45a0 "Fade" (UNSURE-NAME)
	cSoundVoice* m_pDropSound;        // 0x45a4 "Drop" (UNSURE-NAME)
};

#endif // TORNADO_H
