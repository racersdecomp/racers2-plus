#ifndef CORKSCREW_H
#define CORKSCREW_H

#include "Game Code/Effects/Effects Manager.h"
#include "Game Code/Weapons/Weapon.h"
#include "Game Code/Weapons/Weapon Slizer.h"
#include "Game Code/Effects/Skidmark.h"

struct cCollisionInfo;
class cSpinner;

class cPhysicsCollInfo;

// Unit 0x483530 - 0x485a10: the corkscrew weapon (kind 4 at +0x180; models
// "corkscrew_drill.md2" and "corkscrew_rocket.md2", sounds "csfire.vag", "CSfly.vag",
// "bhhit.vag", "CSDrill.vag", textures "corkscrew_trail_01..04.tga"). A cWeapon subclass of 0x5bc
// bytes made by hand (not through a factory): a drill model (cGeneralMobile), a spinner and a
// sensor ride along with the rocket, and a ring of eight textured quads draws the trail.
// Everything about the class is provisional.

// One vertex of a trail quad (0x18 bytes). Arrays of them are built by the vector constructor
// iterator with the shared empty constructor 0x409190 (here an empty out-of-line constructor).
struct sCorkVertex {
	// The shared empty constructor (D1: inline, folded by the linker).
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	sCorkVertex() {}

	Vector m_Pos;            // 0x00 UNSURE-NAME
	cBGRA m_Colour;          // 0x0c
	float m_U;              // 0x10
	float m_V;              // 0x14
};

// The head of a trail quad: the first words of an cPolygon (D3D Renderer Setup.h), which the renderer reads it as.
// They sit in a base with its own constructor, which the store order needs; the split is a guess.
struct sCorkQuadHead {
	sCorkQuadHead(int p_type) : m_Type(p_type) {}

	int m_Type;                // 0x00 eRenderPrimitive (UNSURE-NAME)
	int m_Blend;               // 0x04 transparency mode (UNSURE-NAME)
};
// One of the eight trail quads (0x70 bytes); the renderer takes the whole record (queue type 3).
// SIZE 0x70
struct sCorkQuad : public sCorkQuadHead {
	sCorkQuad() : sCorkQuadHead(2), m_Flags(0) {}

	short m_Flags;             // 0x08 (UNSURE-NAME)
	short m_pad0x0a;           // 0x0a
	int m_Texture;             // 0x0c
	sCorkVertex m_Verts[4];    // 0x10
};

// The sensor that rides along (constructed by 0x48d590 from the static description 0x576000) is
// the slizer disk's cWeaponSensor (Weapon Slizer.h); 0x48d880 fills a cCollisionInfo.
typedef cWeaponSensor cCorkscrewSensor;

// Static descriptions (constructed at start-up by 0x4835e0, 0x4836e0 and 0x483880; Description Init.h types):
// the spinner (0x573a80, sInitSpinner, cSpinner.h), the drill (0x573eb8) and the weapon itself (0x573fb0).

// Helpers of the update (0x484a60): velocity = momentum * scale (the scale stays on the FPU stack), and
// a matrix column from three by-value floats (the original copies the columns through the FPU).
// UNSURE-NAME: invented helper name.
inline void CorkScrewScale(Vector* p_out, const Vector* p_in, float p_s)
{
	p_out->x = p_in->x * p_s;
	p_out->y = p_in->y * p_s;
	p_out->z = p_in->z * p_s;
}

// UNSURE-NAME: invented helper name.
inline void CorkScrewSetColumn(Matrix& p_m, int p_c, float p_x, float p_y, float p_z)
{
	p_m.m[0][p_c] = p_x;
	p_m.m[1][p_c] = p_y;
	p_m.m[2][p_c] = p_z;
}

// UNSURE-NAME: states of cWeaponCorkScrew::m_corkState, named after what UpdateObject does in each.
enum eCorkScrewState {
	tCorkScrewStateIdle = 0,
	tCorkScrewStateLaunch = 1, // first update after UseWeapon
	tCorkScrewStateRise = 2,   // rides above the kart for half a second
	tCorkScrewStateFly = 3
};

// SIZE 0x5bc
// VTABLE: LEGORACERS2 0x5336b4 cObject
// VTABLE: LEGORACERS2 0x533664 cMobilePhysics
class cWeaponCorkScrew : public cWeapon {
public:
	cWeaponCorkScrew(sInitLegoWeapon* p_desc); // 0x483a50
	~cWeaponCorkScrew();            // 0x483b00 (0x483ae0 is the deleting destructor)

	void InitialiseObject();             // slot 4: 0x483b20
	int UpdateObject(float p_time);    // slot 6: 0x484a60
	void ShutDownObject();             // slot 7: 0x4845b0
	int UpdatePhysics();                // slot 8: 0x4857b0 (and the body's slot 0x2c)
	int PreparePhysics();                // slot 9: 0x485520 (and the body's slot 0x30)
	void Render();             // slot 12: 0x485110
	int PreventCollisionImpulse(cCollisionInfo* p_contact);  // body slot 0x34: 0x485990
	void CollisionCallBack(cCollisionInfo* p_info, cPhysicsCollInfo& p_phys);      // body slot 0x3c: 0x485980 (Rigid Physics.h names it apart from cObject's)
	// FUNCTION: LEGORACERS2 0x483ac0
	virtual int GetObjectSize() { return sizeof(*this); }
	// FUNCTION: LEGORACERS2 0x483ad0
	virtual float GetTotalWeaponEffectTime() { return m_CorkBuildTime + m_CorkFireTime; }

	static const float m_CorkBuildTime; // PS2 names
	static const float m_CorkFireTime;
	virtual void ActivateWeapon(cLegoRacer* p_owner); // 0x4846c0: take the kart (a cLegoRacer*)
	virtual void UseWeapon();       // 0x484750
	virtual void DeactivateWeapon(); // 0x484960

	void AddFurrow(Vector* p_pos, int p_flag);
	void StopFurrow();
	void InitEngineEffect();
	void UpdateEngineEffect();

	// Member names from here on are UNSURE-NAME (from what this file does with them).
	int m_unused0x194;                 // 0x194 UNSURE-NAME
	int m_unused0x198;                 // 0x198 UNSURE-NAME
	float m_FlightTime;             // 0x19c time since launch
	int m_CorkState;                // 0x1a0 eCorkScrewState
	int m_Hit;                      // 0x1a4 hit something
	int m_FireReleased;             // 0x1a8
	Vector m_Heading;               // 0x1ac heading
	Vector m_WantedHeading;         // 0x1b8 wanted heading
	Vector m_Thrust;                // 0x1c4 thrust
	Vector m_KartOffset;            // 0x1d0 offset from the kart
	Vector m_TrailDir;              // 0x1dc trail direction
	float m_Speed;                  // 0x1e8
	int m_unused0x1ec;                 // 0x1ec UNSURE-NAME
	int m_SteerTime;                 // 0x1f0 UNSURE-NAME
	cGeneralMobile* m_pDrill;        // 0x1f4 drill model
	cSpinner* m_pSpinner;            // 0x1f8
	cBGRA m_RingColour1;            // 0x1fc colour
	cBGRA m_RingColour2;            // 0x200 colour
	int m_Skidmark;                 // 0x204 trail handle
	cCorkscrewSensor* m_pSensor;     // 0x208
	Vector m_WantedVel;             // 0x20c
	int m_TrailTextures[4];         // 0x218 trail textures
	int m_TrailFrame;               // 0x228
	sCorkQuad m_TrailQuads[8];      // 0x22c
	cSoundVoice* m_Sounds[4];       // 0x5ac launch, fly loop, explode, drill
};

// 0x576fc8 is Lego Object Messages.h's LRMSG_HitByCorkScrew.

// An sInitWeaponSlizer (Weapon Slizer.h): the PS2 and PC initialisers have the slizer one's extra temporary -> global copy
// (the bloodhound / icespikes ones construct in place), and its name is the slizer's ("Weapon slizer"). UNSURE.
extern sInitWeaponSlizer DefaultLWCorkScrewInit;

#endif // CORKSCREW_H
