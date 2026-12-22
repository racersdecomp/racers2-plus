#ifndef WATERFALL_H
#define WATERFALL_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Particles.h"
#include "Engine/Render/RGBA.h"

class cMobilePhysics;

// Unit 0x4ce3a0 - 0x4d0b40: two effect objects, cWaterFall and cSteamPoint (factory strings
// "cWaterFall" at 0x54aaf8 and "cSteamPoint" at 0x54ab1c, particle allocation tag
// "Steam point particles"). Both draw sprites from the particle pool (gParticleManager). Member
// names are UNSURE-NAME from behaviour.

#include "Engine/Objects/Object Flags.h"
// sInitWaterFall::m_mode: the direction the texture scrolls (cWaterFall::UpdateModel). UNSURE-NAME
enum eWaterFallScroll {
	tWaterFallScrollU = 0,
	tWaterFallScrollV = 1,
	tWaterFallScrollReverseU = 2,
	tWaterFallScrollReverseV = 3
};

// SIZE 0x7c
struct sInitWaterFall : public sInitCObject {
	sInitWaterFall()
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""))
	{
	}

	String24 m_Source;            // 0x34 name of the object whose model gives the path of the fall
	int m_Mode;                  // 0x4c 0 - 3: direction in which the texture scrolls
	cRGBA m_Color;                // 0x50 r, g, b, a (PS2 cRGBA)
	float m_Intensity;           // 0x54 0 - 1
	float m_Scroll[2];           // 0x58 texture scroll per update
	String24 m_Second;            // 0x60 name of the water sheet the fall lands in
	float m_Scale;               // 0x78
};

// A vertex of the path of the fall, with the direction it faces and the distance to the previous one.
// SIZE 0x1c
struct sWaterFallPoint {
	Vector m_Pos;   // 0x00
	Vector m_Dir;   // 0x0c
	float m_Dist;  // 0x18
};

// SIZE 0x4dc
// VTABLE: LEGORACERS2 0x5368fc
class cWaterFall : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWaterFall(sInitWaterFall* p_desc);

	void InitialiseObject();           // slot 4 (0x4ce500): create the textures, find the model, build the path
	int UpdateObject(float p_time);  // VTable0x18: slot 6 (0x4ce6c0): update
	void ShutDownObject();           // slot 7 (0x4ce5f0): release the particles and textures
	void Render();           // slot 12 (0x4cfc00): queue for drawing
	void RenderDirectly(void* p_a);      // VTable0x34: slot 13 (0x4cfcf0): draw the particles

	void FreeParticles();
	void FindWaterfallEdges(int p_unused);
	void UpdateModel();
	void GetEdgePosition(float p_distance, int& p_segment, float& p_fraction);
	void CreateWaterSplashes();
	void UpdateWaterSplashes();
	void CreateWaterDrops();
	void UpdateWaterDrops();

	sInitWaterFall m_Desc;                // 0x058
	cObject* m_pTarget;                    // 0x0d4 object found by m_desc.m_source
	cObject* m_pTarget2;                   // 0x0d8 object found by m_desc.m_second
	cParticle* m_Spray[0x20];      // 0x0dc
	cParticle* m_Drops[0x20];      // 0x15c
	cParticle* m_Splash[0x40];     // 0x1dc
	sWaterFallPoint m_Points[16];         // 0x2dc
	int m_numPoints;                      // 0x49c
	int m_TexDrop;                        // 0x4a0 water droplet texture
	int m_TexSmoke;                       // 0x4a4 smoke texture
	float m_minY;                         // 0x4a8
	float m_Length;                       // 0x4ac total length of the path
	float m_ScrollU;                      // 0x4b0
	float m_ScrollV;                      // 0x4b4
	float m_Radius;                       // 0x4b8
	int m_numSpray;                       // 0x4bc
	int m_numDrops;                       // 0x4c0
	int m_numSplash;                      // 0x4c4
	cBGRA m_Color;                   // 0x4c8
	Vector m_Centre;                       // 0x4cc
	int m_IsEditor;                      // 0x4d8 1 in the editor: the targets are re-fetched every update
};

// Description of a steam point, 0xa0 bytes (the object keeps a copy at +0x58).
// SIZE 0xa0
struct sInitSteamPoint : public sInitCObject {
	sInitSteamPoint()
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""))
	{
	}

	Vector m_Pos;              // 0x34
	Quaternion m_Rot;          // 0x40
	cRGBA m_Color;             // 0x50 r, g, b, a (PS2 cRGBA)
	float m_Lifetime;          // 0x54 seconds a particle lives; the fade ticks and scales are fractions of it
	float m_SizeGrowth;        // 0x58 size added per unit of particle age
	float m_BaseSize;          // 0x5c size at age 0
	float m_EmitRadius;        // 0x60 radius the particles are emitted in
	float m_Height;            // 0x64 height of the cone
	float m_ParticleDensity;           // 0x68 particle count / 16 UNSURE-NAME
	float m_Speed;             // 0x6c emission speed
	float m_Spin;              // 0x70 spin per unit of age
	float m_Opacity;           // 0x74 opacity of the colour
	String24 m_Target;         // 0x78 name of the object the point is attached to
	Vector m_Offset;           // 0x90 offset from that object
	int m_StartAsleep;         // 0x9c nonzero = the point starts with render and update asleep. UNSURE-NAME
};

// SIZE 0x150
// VTABLE: LEGORACERS2 0x53696c
class cSteamPoint : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cSteamPoint(sInitSteamPoint* p_desc);

	void InitialiseObject();           // slot 4 (0x4d02e0)
	int UpdateObject(float p_time);  // VTable0x18: slot 6 (0x4d0480): update
	void ShutDownObject();           // slot 7 (0x4d0400)
	void Render();           // slot 12 (0x4d0890): queue for drawing
	void RenderDirectly(void* p_a);      // VTable0x34: slot 13 (0x4d0940): draw the particles

	void AttachToObject(cMobilePhysics* p_object, Vector& p_offset); // attach to the physics part of an object
	void UpdatePosAndOri();

	sInitSteamPoint m_Desc;               // 0x058
	cParticle** m_ppParticles;       // 0x0f8
	int m_numParticles;                   // 0x0fc
	int m_Texture;                        // 0x100
	cBGRA m_Color;                   // 0x104
	cBGRA m_Color2;                  // 0x108
	Vector m_Velocity;                     // 0x10c
	Vector m_Velocity2;                    // 0x118
	Vector m_Centre;                       // 0x124
	float m_Radius;                       // 0x130
	float m_Rate;                         // 0x134
	int m_FadeInEnd;                     // 0x138 age (x256) at which the fade-in ends
	int m_FadeOutStart;                  // 0x13c age at which the fade-out starts
	int m_FadeOutEnd;                    // 0x140 age at which the particle is freed
	int m_FadeInScale;                   // 0x144 opacity scale of the fade-in
	int m_FadeOutScale;                  // 0x148 opacity scale of the fade-out
	cAtomPhysics* m_pAttached;                 // 0x14c
};

class cObjectFactory;
extern cObjectFactory* pRegisterWaterFall;

#endif // WATERFALL_H
