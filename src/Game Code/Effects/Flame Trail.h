#ifndef RAGEFLAME_H
#define RAGEFLAME_H

#include "Engine/Render/Models.h"
#include "Engine/Render/Particles.h"


// Unit 0x475bb0 - 0x476f10: the rage flame effect (texture "rageflame_01.tga" .. "08"). A
// registered effect of the particle pool (the five-slot interface: init, update, queue for
// drawing, draw, shut down) that keeps up to 32 flame trails of up to 16 points each. The name
// cEffectFlameTrails is a guess from the texture.

// One point of a trail. The constructor is empty (the vector constructor iterator calls 0x409190,
// the folded empty constructor).
// SIZE 0x20
struct sRageFlamePoint {
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	sRageFlamePoint() {}

	Vector m_Pos;  // 0x00
	float m_Dist; // 0x0c distance from the previous point
	Vector m_Dir;  // 0x10
	float m_Life; // 0x1c counts down to 0
};

// Pool sizes: points per trail and trails per manager.
enum { c_flameTrailPoints = 16, c_flameTrails = 32 };

// One trail.
// SIZE 0x220
// PS2 eFlameTrailStatus (sFlameTrail::Status).
enum eFlameTrailStatus {
	eFTS_Open = 1,
	eFTS_Complete = 2
};

struct sFlameTrail {
	sRageFlamePoint m_Points[c_flameTrailPoints]; // 0x000
	eFlameTrailStatus m_Status;   // 0x200 PS2 Status
	short m_Count;                // 0x204 points in use
	short m_TrailSize;            // 0x206 width multiplier (1 or 2). PS2 TrailSize
	float m_U;                    // 0x208 texture U at the first point. PS2 U
	float m_StartIntensity;       // 0x20c rises along the trail from here. PS2 StartIntensity
	float m_EndIntensity;         // 0x210 falls along the trail from here. PS2 EndIntensity
	intptr_t m_Id;                // 0x214 PORT: the owner's address
	sFlameTrail* m_pPrev;      // 0x218
	sFlameTrail* m_pNext;      // 0x21c

	// PS2 sFlameTrail statics (Flame Trail.cpp dead-data list, same order as this unit's constants)
	static const float TextureScalar;    // 0.25: texture U per unit of trail length
	static const float IntensityScalar1; // 0.05
	static const float IntensityScalar2; // 0.2
};

// SIZE 0x4440
// VTABLE: LEGORACERS2 0x532f40
class cEffectFlameTrails : public cEffectRenderer {
public:
	cEffectFlameTrails();

	void Initialise();        // 0x475ce0 init (not decompiled)
	int Update();         // VTable0x04: update
	void Render();        // VTable0x08: queue for drawing
	void RenderDirectly(void* p_a); // draw
	void Shutdown();        // shut down

	void Reset();
	int IsFlameVertical(Vector p_dir);                           // direction is too steep
	void DropTrail(Vector& p_pos, Vector& p_dir, cAtomPhysics* p_owner, int p_flag);  // add a point to the owner's trail
	void StartANewTrail(Vector& p_pos, Vector& p_dir, cAtomPhysics* p_owner, int p_flag, sFlameTrail* p_prev); // start a trail
	void ExtendTrail(Vector& p_pos, Vector& p_dir, int p_flag, sFlameTrail* p_trail); // extend a trail
	void TrackTrails(); // PLUS
	void UpdateFlamePoint(Vector& p_dir, sFlameTrail* p_trail); // the sideways vector of the last point

	int m_Active;                 // 0x0004
	sFlameTrail m_Trails[c_flameTrails]; // 0x0008
	int m_Tex[8];           // 0x4408
	cRenderGroup* pRenderGroup;          // 0x4428
	int m_Material;              // 0x442c
	int TextureFrame;                 // 0x4430 16.16 fixed point
	int TextureFrameDelta;             // 0x4434
	int TextureFrameMax;              // 0x4438
	int UpdateIntensities;             // 0x443c

	// Tuning constants. Names and order from the PS2 build's dead-data list for Flame Trail.cpp; the
	// derived ones are dynamically initialised (.bss), the rest are this unit's .rdata constants
	// (m_FrameRate, m_Grow and m_Hold are never read on PC).
	static const float m_MaxSectionTime;
	static float m_InitialFade;
	static float m_TerminalFade;
	static const float m_MaxSectionLength;
	static float m_InvMaxSectionLength;
	static float m_MaxSectionLengthSQ;
	static const float m_MaxLinkedLengthSQ;
	static const float m_FrameRate;
	static const float m_MaxSectionHeight;
	static const float m_Grow;
	static const float m_Hold;
	static const float m_SegWidth;
};

#endif // RAGEFLAME_H
