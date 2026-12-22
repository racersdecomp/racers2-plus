#ifndef LIGHTNING_H
#define LIGHTNING_H

#include "Engine/Render/Models.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Render/Particles.h"
#include "Engine/Core/ClassRegister.h"

// Unit 0x4fc750 - 0x4fdd10: "cLightning", a game object that draws up to four jagged bolts between
// two points (texture "lightning.tga", a flare "big_flare.tga" at both ends). Each bolt is a
// camera-facing ribbon of quads whose points wander along a Bezier curve (GetBezierPoint) and are
// displaced by a sine wave.

// 0x58-byte zeroed block; nothing in this unit uses it (InitialiseObject builds an cMaterialProps).
struct sLightningMaterial {
	sLightningMaterial() { for (int i = 0; i < 22; i++) m_Dw[i] = 0; }

	int m_Dw[22];
};

// Description of a lightning object, 0x70 bytes; cLightning keeps a copy.
struct sInitLightning : public sInitCObject {
	sInitLightning() : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")) {}

	Vector m_Start;            // 0x34
	Vector m_End;              // 0x40
	int m_numBolts;           // 0x4c 1 - 4
	int m_numPoints;          // 0x50 points per bolt, at most 0x20
	float m_RibbonWidth;          // 0x54 scale of the side and up vectors (ribbon width). UNSURE-NAME
	float m_WaveAmplitude;    // 0x58 amplitude of the wave UNSURE-NAME
	float m_ControlExtent;    // 0x5c extent of the random control points UNSURE-NAME
	float m_SecondsPerCurve;          // 0x60 seconds per curve. UNSURE-NAME
	float m_Scatter;          // 0x64 random scatter of the points UNSURE-NAME
	float m_FlipChance;          // 0x68 chance per update that visibility flips (1.0 = never). UNSURE-NAME
	float m_FlareSize;        // 0x6c UNSURE-NAME
};

// One bolt, 0x7f8 bytes (four per object).
class cLightningThread {
public:
	cLightningThread() : m_pMesh(0) {}

	void Initialise(sInitLightning& p_desc, int p_material, int p_texture); // build the mesh
	void UpdateBezier(int p_init);                                              // next set of random control points
	int Update();                                                         // update the points, 1
	void UpdateVertexBuffer();                                                        // write the vertices
	void Render();                                                        // cull and draw
	void Shutdown();                                                        // free the mesh

	Vector m_Curves[0x40];         // 0x000 two curves of 0x20 points UNSURE-NAME
	Vector m_Offsets[0x20];        // 0x300 current offsets UNSURE-NAME
	Vector m_OffsetSteps[0x20];    // 0x480 per-frame change of the offsets UNSURE-NAME
	int m_FramesLeft;              // 0x600 frames before new control points UNSURE-NAME
	int m_FramesPerCurve;          // 0x604 UNSURE-NAME
	int m_NewerCurve;              // 0x608 which half of m_curves is the newer UNSURE-NAME
	sInitLightning* m_pDesc;        // 0x60c
	Vector m_Points[0x20];         // 0x610 points of the bolt UNSURE-NAME
	Vector m_Side;                 // 0x790 side vector UNSURE-NAME
	Vector m_Up;                   // 0x79c up vector UNSURE-NAME
	Vector m_Center;               // 0x7a8 centre of the bounding sphere UNSURE-NAME
	float m_Radius;                // 0x7b4 bounding radius UNSURE-NAME
	float m_WavePhase;             // 0x7b8 UNSURE-NAME
	float m_WavePhaseStep;         // 0x7bc wave phase per update UNSURE-NAME
	float m_WavePointStep;         // 0x7c0 wave phase per point UNSURE-NAME
	int m_VerticesValid;           // 0x7c4 vertices are up to date UNSURE-NAME
	cRenderGroup* m_pMesh;          // 0x7c8 UNSURE-NAME
	int m_numPrims;                // 0x7cc 4 * points - 4 UNSURE-NAME
	int m_numVertices;             // 0x7d0 4 * points UNSURE-NAME
	Matrix m_Basis;                // 0x7d4 columns: side, direction, up UNSURE-NAME
};

// SIZE 0x20c0
// VTABLE: LEGORACERS2 0x537244
class cLightning : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cLightning(sInitLightning* p_desc); // 0x4fd630, out of line

	virtual void InitialiseObject();           // 0x4fd730
	virtual int UpdateObject(float p_time);  // VTable0x18: 0x4fda30
	virtual void ShutDownObject();           // 0x4fdc10
	virtual void Render();           // 0x4fdb20
	virtual void RenderDirectly(void* p_a);      // VTable0x34: 0x4fdbd0

	cLightningThread m_Threads[4];  // 0x058 UNSURE-NAME
	sInitLightning m_Desc;          // 0x2038
	int m_Material;                 // 0x20a8 UNSURE-NAME
	int m_BoltTexture;              // 0x20ac UNSURE-NAME
	int m_FlareTexture;             // 0x20b0 UNSURE-NAME
	int m_Visible;                  // 0x20b4 drawn this frame UNSURE-NAME
	cParticle* m_Flares[2];         // 0x20b8 flares at the two ends UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x537294
class cRegisterLightning : public cObjectFactory {
public:
	cRegisterLightning(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4fdce0
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cLightning((sInitLightning*) p_desc); }
};

extern cObjectFactory* pRegisterLightning;

#endif // LIGHTNING_H
