#ifndef OILSLICK_H
#define OILSLICK_H

#include "Game Code/Weapons/Lego Weapons.h"
#include "Game Code/Weapons/Quad Primitive.h"

// Stand-in view of the owner's car (cLegoCar) for its flags byte.
class cOilOwnerPart {
public:
#ifdef _WIN64 // PORT: cLegoCar::m_CarFlags moves with the pointers before it
	char m_pad0x00[612];
#else
	char m_pad0x00[0x214];     // 0x00
#endif
	unsigned char m_CarFlags;  // 0x214 cLegoCar::m_carFlags; bit 8 is tested before a splat. UNSURE-NAME
};

// cWeaponOilslick::m_subState: falling until DropASplat has laid the quad, then on the ground (timed, then
// faded out). UNSURE-NAME
enum eOilSlickState {
	tOilSlickDropping = 1,
	tOilSlickOnGround = 2
};

// The oil slick weapon: a quad lying on the ground that spins out karts driving over it. Name
// from the texture "oilslick.tga".
// SIZE 0x220
// VTABLE: LEGORACERS2 0x53396c cObject
// VTABLE: LEGORACERS2 0x53391c cMobilePhysics
class cWeaponOilslick : public cLegoWeapon {
public:
	// FUNCTION: LEGORACERS2 0x485d30 FOLDED
	virtual float GetTotalWeaponEffectTime() { return 1.0f; }
	static const float m_MaxOilTime; // PS2 cWeaponOilslick::m_MaxOilTime (0x533910)
	static const float m_FadeDownTime; // PS2 cWeaponOilslick::m_FadeDownTime (0x533914)
	static const float m_SplatSize; // PS2 cWeaponOilslick::m_SplatSize (0x533918)
	static float m_SplatSizeSQ; // PS2 cWeaponOilslick::m_SplatSizeSQ (0x5758d8)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWeaponOilslick(sInitLegoWeapon* p_desc);

	void InitialiseObject();
	void ShutDownObject();                 // shared with cWeaponIcespikes
	int UpdateObject(float p_dt);
	// FUNCTION: LEGORACERS2 0x4889e0
	virtual int GetObjectSize() { return sizeof(*this); }
	virtual void ActivateWeapon(cLegoRacer* p_a);
	virtual void UseWeapon();
	virtual void DeactivateWeapon();
	void Render();

	int DropASplat();

	int m_Texture;       // 0x194 texture handle. UNSURE-NAME
	sOilQuad m_Quad;     // 0x198
	Vector m_Centre;     // 0x208 centre of the slick, just above the ground. UNSURE-NAME
	Vector m_GroundNormal;   // 0x214 ground normal under the slick (written, never read). UNSURE-NAME
};

#endif // OILSLICK_H
