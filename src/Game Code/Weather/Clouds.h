#ifndef CLOUDS_H
#define CLOUDS_H

#include "Engine/Render/Camera.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/Vec2.h"
#include "Engine/Render/BGRA.h"
#include "Engine/Core/ClassRegister.h"

// Unit 0x46a920 - 0x46b2f0: the sky clouds object, registered with the object factory as
// "cClouds" (string at 0x546fbc).

// The description's flag word: cObjectControl (Object Flags.h; constructor 0x404150).

// One vertex of a polygon handed to the renderer (PS2 cPolygonVertex: its constructor is the same empty element loop
// over a one-element 8-byte array at 0x10, size 0x18): position, colour and one texture coordinate pair.
// SIZE 0x18
struct cPolygonVertex {
	Vector m_Pos;       // 0x00
	cBGRA m_Color;     // 0x0c
	sPoint m_Uv[1];     // 0x10
};

// A quad handed to the renderer's RenderPolygon (PS2 cPS2Renderer::RenderPolygon(cPolygon&); the clouds and the
// laser's cQuadRing use it). The constructor is out of line (0x46ae60). D3D Renderer Setup.h cPolygon / sPrimVertex are the
// same records seen from the renderer (open twin).
// SIZE 0x70
class cPolygon {
public:
	cPolygon(); // 0x46ae60

	int m_Type;              // 0x00 2 (as D3D Renderer Setup.h cPolygon). UNSURE-NAME
	int m_Blend;             // 0x04 transparency mode: 6 when the description's flag is set, else 2. UNSURE-NAME
	short m_Flags;           // 0x08 0 (as D3D Renderer Setup.h cPolygon). UNSURE-NAME
	int m_Texture;           // 0x0c
	cPolygonVertex m_Verts[4]; // 0x10
};

// The camera position (the camera pointer goes through a local: the global is reloaded at every
// call and the vtable load follows the `this` adjustment, as in the original).
// UNSURE-NAME: invented helper name.
inline Vector* GetCurrentCameraPos()
{
	cCamera* camera = gpCurrentCamera;
	return (*camera).GetPosition(); // cCamera derives cMobilePhysics (+0x58)
}

// One cloud.
// SIZE 0x94
struct sCloud {
	float m_HalfWidth;  // 0x00
	float m_HalfHeight; // 0x04
	float m_Alpha;      // 0x08
	Vector m_Pos;        // 0x0c
	Vector m_Vel;        // 0x18
	cPolygon m_Mesh;  // 0x24
};

// The description of a cClouds object. It is longer than sObjectDesc: the object keeps a copy of
// the whole 0x180 bytes. The head is built like sObjectDesc (flags, name, parent name).
// SIZE 0x180
struct sInitClouds : public sInitCObject {
	sInitClouds()
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""))
	{
	}

	int m_Counts[3];       // 0x34 clouds per layer
	float m_LayerSpeeds[3];    // 0x40 per layer. UNSURE-NAME
	float m_Heights[3];    // 0x4c per layer
	float m_HalfWidth;     // 0x58 largest cloud half width. UNSURE-NAME
	float m_HalfHeight;    // 0x5c largest cloud half height. UNSURE-NAME
	float m_Extent;        // 0x60
	float m_WindX;       // 0x64 UNSURE-NAME
	float m_WindY;       // 0x68 UNSURE-NAME
	float m_WindZ;       // 0x6c UNSURE-NAME
	sFileName m_Tex[2];    // 0x70
	int m_AlternateBlend;        // 0x170 UNSURE-NAME
	float m_Alphas[3];     // 0x174 per layer
};

// SIZE 0x1e8
// VTABLE: LEGORACERS2 0x5329ac
class cClouds : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cClouds(sInitClouds* p_desc);
	~cClouds();
	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	void Render();

	sInitClouds m_Desc; // 0x58
	sCloud* m_pClouds;   // 0x1d8
	int m_Total;        // 0x1dc
	int m_Tex0;         // 0x1e0
	int m_Tex1;         // 0x1e4
};

// VTABLE: LEGORACERS2 0x532a08
class cRegisterClouds : public cObjectFactory {
public:
	cRegisterClouds(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x46b2c0
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cClouds((sInitClouds*) p_desc); }
};

extern cObjectFactory* pRegisterClouds;

#endif // CLOUDS_H
