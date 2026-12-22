#ifndef WORLDRAIN_H
#define WORLDRAIN_H

class cSoundVoice;

#include "Game Code/Effects/Effects Manager.h"
#include "Engine/Core/ClassRegister.h"

struct cOverlay;

// Unit 0x46b300 - 0x46d7d0: the rain weather effect. cWorldRainManager (0x532a6c, registered as
// "cWorldRain") is a game object that makes one cWorldRain per active camera (up to four); each cWorldRain
// draws its own view of the rain as lines (and small quads on higher detail levels) from a ring
// of drop positions around the camera, plus 32 screen-space splash sprite pairs and thunder
// (a screen flash sprite and three sounds). The class names are guesses from the strings.

class cCamera;
struct cRenderGroup;

// Material description passed to the renderer's LoadMaterial (7 ints, the first is 2): a view of cShadeProps (Models.h).
// SIZE 0x1c
struct sRainMaterialDesc {
	int m_Type;     // 0x00
	int m_Params[6];   // 0x04 UNSURE-NAME
};

// One splash: two screen sprites that jump to a random place and fade out.
// SIZE 0x1c
struct sRainSplash {
	sRainSplash() : m_pA(0), m_pB(0) {}

	void Regenerate(float p_aspect); // PS2 name: restart at a random position

	cOverlay* m_pA; // 0x00
	cOverlay* m_pB; // 0x04
	int m_Age;           // 0x08
	int m_Cur;           // 0x0c
	int m_Target;        // 0x10
	int m_Life;          // 0x14 remaining updates, also the sprite alpha
	int m_Active;        // 0x18
};

// Description of a cWorldRainManager record: the common head followed by the number of drops (PS2 sInitRain, the
// cWorldRain constructor parameter).
// SIZE 0x38
struct sInitRain : public sInitCObject {
	sInitRain() : sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")) {}

	int m_numDrops; // 0x34
};

// VTABLE: LEGORACERS2 0x532a28
// SIZE 0x40c
class cWorldRain : public cEffectRenderer {
public:
	cWorldRain(sInitRain* p_desc, cCamera* p_owner); // PS2 cWorldRain::cWorldRain(sInitRain*,cCamera*)
	~cWorldRain() {}

	void Initialise();        // 0x46b4d0 init
	int Update();         // VTable0x04: 0x46c360 update
	void Render();        // VTable0x08: 0x46cad0 queue for drawing
	void RenderDirectly(void* p_a); // 0x46cba0 draw
	void Shutdown();        // 0x46d2d0 shut down

	void SetupRainDrops(); // scatter the drops around the camera

	cCamera* m_pOwner;          // 0x004 the camera this rain is drawn for
	int m_Material;            // 0x008
	int m_TexScale;            // 0x00c "rain scale.tga"
	int m_TexDrop1;            // 0x010 "raindrop1.tga"
	int m_TexDrop2;            // 0x014 "raindrop2.tga"
	Vector m_Pos;               // 0x018 point in front of the camera
	Vector m_PrevPos;           // 0x024 camera position at the last update
	Vector m_Vel;               // 0x030 drop velocity per update
	Vector m_Gust;              // 0x03c change of m_vel per update while a gust lasts
	int m_GustTimer;           // 0x048 -300 = idle, counts down from 400
	float m_Speed;             // 0x04c camera speed
	sRainSplash m_Splash[32];  // 0x050
	Vector* m_pDrops;            // 0x3d0
	int m_numDrops;            // 0x3d4
	cOverlay* m_pFlash;   // 0x3d8 full-screen lightning flash
	cRenderGroup* m_pLines;       // 0x3dc
	cRenderGroup* m_pQuads;       // 0x3e0
	int m_ThunderTimer;        // 0x3e4 counts down; thunder sounds play at 0 and -120
	int m_Flashing;            // 0x3e8 index of the thunder sound, 1 = flash visible
	cSoundVoice* m_Sounds[3];  // 0x3ec
	int m_Outside;             // 0x3f8 not in a covered area
	int m_Detail;              // 0x3fc high detail: draws the quads too
	int m_LineMode;            // 0x400
	float m_Intensity;         // 0x404 0 - 1
	float m_Aspect;            // 0x408 camera aspect ratio times 1.3
};

// VTABLE: LEGORACERS2 0x532a6c
// SIZE 0xa4
class cWorldRainManager : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cWorldRainManager(sInitRain* p_desc); // absent from PS2 function list (expanded in cRegisterWorldRain::MakeGameObj, 476 B)

	void InitialiseObject();             // slot 4 (0x46d5d0): create the cRains
	int UpdateObject(float p_time);    // VTable0x18: slot 6 (0x46d6f0): update them
	void ShutDownObject();             // slot 7 (0x46d730): destroy them
	void Render();             // slot 12 (0x46ead0, shared with the snow): queue them for drawing

	cWorldRain* m_Rain[4];            // 0x58
	int m_Count;                 // 0x68
	sInitRain m_Desc;       // 0x6c
};

// VTABLE: LEGORACERS2 0x532abc
class cRegisterWorldRain : public cObjectFactory {
public:
	cRegisterWorldRain(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x46d7a0
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cWorldRainManager((sInitRain*) p_desc); }
};

extern cObjectFactory* pRegisterWorldRain;

#endif // WORLDRAIN_H
