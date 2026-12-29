#ifndef STARTLIGHTS_H
#define STARTLIGHTS_H

#include "Engine/Render/Particle.h"
#include "Engine/Objects/Positional Object.h"
#include "Engine/Core/ClassRegister.h"

class cMaterial;
class cPointLight;
class cSoundVoice;

// The start line power constants (PS2 Race Start.cpp). Every unit that includes this header gets its own copy of them,
// and a start-up initialiser for each of the two derived values, so include order sets the initialiser order.
// cStartLightsManager::CalcCurrPossStartLinePower reads the derived pair; cCarAIObject::StartSequenceInitiated and
// the Berg / Mech AI overrides read the plain pair.
// UNSURE-NAME: all four names (the PS2 build has no symbols for the values); the order of the names matters for .bss.
// VC6 emits a header const only in a unit that reads it, in declaration order, so the .rdata runs of startlights,
// racemanager and battlemanager fix the position of each constant here. The timing names are UNSURE-NAME too.
// GLOBAL: LEGORACERS2 0x52f7b8
const float RS_StartDelay = 0.0f;
// GLOBAL: LEGORACERS2 0x52f7bc
const float RS_LightsTime = 5.0f;
const float RS_PowerWindowTime = 0.8f;
// When the power peaks, from the start of the light sequence. UNSURE-NAME (NAME-FIT)
// PORT: the original's static initialiser runs before the game sets the x87 to 24 bits, so the intermediate keeps its bits;
// folded in float steps this came out one bit later, and so did every start boost.
const float RS_PowerOptimumTime = (float) (RS_PowerWindowTime * 3.0 - RS_PowerWindowTime);
// GLOBAL: LEGORACERS2 0x52f7c4
const float RS_FirstLightTime = 4.0f;
// GLOBAL: LEGORACERS2 0x52f7c8
const float RS_NextLightTime = 2.0f;
// GLOBAL: LEGORACERS2 0x52f7cc
const float RS_GoTime = 2.0f;
const float RS_PowerStepTime = 0.25f;
// The rate of the falloff around the peak. UNSURE-NAME (NAME-FIT)
const float RS_PowerDownInv = 1.0f / RS_PowerStepTime;
// GLOBAL: LEGORACERS2 0x52f7d4
const float RS_PowerPeak = 1.0f;
// GLOBAL: LEGORACERS2 0x52f7d8
const float RS_PowerBase = 0.25f;
// How long the race / battle manager holds its result stage; read by those two units only.
const float RS_ResultTime = 5.0f;
// PS2 name; never read. A declaration only: the PC .bss of the includers has no slot for it (gamemanager's
// constants run 0x55e128-0x55e140 without a gap; pausescreen and cheatinput likewise), where a header
// `static int` gives every includer 4 bytes. UNSURE: type and position in the header are not attested.
extern int StartLightRenderGroupIndex;

// Race start position (a position and a rotation). The description's rotation is copied inline.
// SIZE 0x74
// VTABLE: LEGORACERS2 0x52f7f4
class cRaceStartPos : public cPositionalObj {
public:
	cRaceStartPos(sObjectDesc* p_desc) : cPositionalObj(p_desc, p_desc->m_Placement.Pos), m_Rot(p_desc->m_Placement.Q) {}

	// FUNCTION: LEGORACERS2 0x40ed50 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); }

	Quaternion m_Rot; // 0x64
};

// VTABLE: LEGORACERS2 0x52f7e4
class cRegisterRaceStartPos : public cObjectFactory {
public:
	cRegisterRaceStartPos(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x40ecb0
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sObjectDesc*) p_desc)->State.SetUpdateSleep(1);

		return new cRaceStartPos((sObjectDesc*) p_desc);
	}
};

class cCheckPoint;
class cStartLightsManager;

// A sound voice (PC Sound Engine.h).
typedef cSoundVoice cStartLightsVoice;

// The six particle nodes that make up the lights of a cStartLightsManager (its m_lights member).
// SIZE 0x30
// VTABLE: LEGORACERS2 0x52f900
class cStartLights : public cEffectRenderer {
public:
	cStartLights(cStartLightsManager* p_owner) : m_Count(0), m_LitCount(0), m_Flag(0), m_pOwner(p_owner)
	{
		for (int i = 0; i < 6; i++) {
			m_Nodes[i] = 0;
		}
	}

	virtual void Initialise(); // 0x00: take the six nodes from the pool
	virtual int Update();  // 0x04: colour the nodes by the owner's state and m_brightness
	virtual void Render(); // 0x08: draw the first node if it is in view
	virtual void RenderDirectly(void* p_unused); // 0x0c: draw the nodes
	virtual void Shutdown(); // 0x10: give the nodes back

	void SetupLights();         // not virtual: place the six lights above the start checkpoint gate

	cParticle* m_Nodes[6]; // 0x04
	int m_Count;                  // 0x1c nodes taken from the pool
	int m_LitCount;                // 0x20 UNSURE-NAME
	int m_Flag;                   // 0x24 the lights are placed and drawn
	float m_Brightness;           // 0x28 UNSURE-NAME: 0..1
	cStartLightsManager* m_pOwner; // 0x2c
};

// The light source the start lights create (0xb0 bytes, vtable 0x52f914) is a cPointLight (Lighting.h).
typedef cPointLight cStartLightSource;

// UNSURE-NAME: stages of the countdown (cStartLightsManager::m_state), named after the lights and sounds of each.
enum eStartLightsState {
	tStartLightsStateIdle = -1,
	tStartLightsStateReady = 0,
	tStartLightsStateLight1 = 1,
	tStartLightsStateLight2 = 2,
	tStartLightsStateLight3 = 3,
	tStartLightsStateGo = 4,
	tStartLightsStateGoFade = 5,
	tStartLightsStateFinished = 6
};

// The PS2 build's name for the argument of SetLightColour; the enumerator names are UNSURE-NAME.
enum eStartLightsColour {
	tStartLightsColourOff = 0,
	tStartLightsColourRed = 1,
	tStartLightsColourGreen = 2
};

// The countdown lights of the race start.
// SIZE 0xb8
// VTABLE: LEGORACERS2 0x52f8ac
class cStartLightsManager : public cObject {
public:
	cStartLightsManager(sInitCObject* p_desc);
	~cStartLightsManager();

	void InitialiseObject();        // 0x40f3d0
	int UpdateObject(float p_time); // VTable0x18: 0x40fdd0
	void ShutDownObject();        // 0x40f790
	void Render();        // vtable+0x30 (0x410330)
	// FUNCTION: LEGORACERS2 0x40f390
	virtual int GetObjectSize() { return sizeof(*this); }

	void End();
	void SetLightColour(int p_which, eStartLightsColour p_colour); // 0x410090
	float CalcCurrPossStartLinePower();
	void RemoveStartSounds();
	void Begin(int p_a);
	void LoadStartSounds();          // creates the two sounds ("321" and "Go")

	cCheckPoint* m_pStartCheckPoint;    // 0x58 the lights hang over its gate
	cStartLights m_Lights;             // 0x5c
	cMaterial* m_LightMaterials[3];    // 0x8c UNSURE-NAME: the materials "LIGHT1" - "LIGHT3"
	int m_State;                       // 0x98 eStartLightsState
	float m_StageTimeLeft;             // 0x9c UNSURE-NAME: seconds until the next state
	cStartLightsVoice* m_pCountSound;   // 0xa0 UNSURE-NAME: the "321" sound
	cStartLightsVoice* m_pGoSound;      // 0xa4 UNSURE-NAME: the "Go" sound
	int m_IsSetUp;                     // 0xa8 UNSURE-NAME: the first update has run
	cStartLightSource* m_pLightSource;  // 0xac UNSURE-NAME: point light shining from the lights
	int m_FlareTexture;                // 0xb0 UNSURE-NAME: texture handle of the light particles
	float m_Brightness;                // 0xb4 UNSURE-NAME: 0..1, scales the materials and the particles
};

// sInitCObject: Object Control.h.

// The global at 0x53e3c0 (game / mode settings): Game Data.h's sRaceData.

// The Race Manager at 0x554474 (cRaceManager) is Race Control.h.

class cEventList;
// The global at 0x554484 is the saved game cStoryManager (Story Control.h; Award Display.cpp reads its
// unlock sets at +0x1df4 / +0x1dfc).

// The description cStartOfRace is created from: only the object description head, but a type of its own that is
// copy-constructed from a head (the separate object is what the original's stack frame shows).
struct sInitStartOfRace : public sInitCObject {
	sInitStartOfRace(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// UNSURE-NAME: states of cStartOfRace::m_state, named after what the code does in each.
enum eStartOfRaceState {
	tStartOfRaceStateBegin = 0,
	tStartOfRaceStateFlyover = 1,
	tStartOfRaceStateScript = 2,
	tStartOfRaceStateDelay = 3,
	tStartOfRaceStateCountdown = 4,
	tStartOfRaceStateGo = 5,
	tStartOfRaceStateDone = 6
};

// Runs the countdown of the race start ("Start Lights Manager"); owns the cStartLightsManager.
// SIZE 0x68
// VTABLE: LEGORACERS2 0x52f964
class cStartOfRace : public cObject {
public:
	cStartOfRace(sInitStartOfRace* p_desc);
	~cStartOfRace();

	void InitialiseObject();           // 0x4103c0
	int UpdateObject(float p_time);  // VTable0x18: 0x4104a0
	cEventList* GetStartOfRaceScript();          // starts the "/script" cutscene (ignores this)
	void ShutDownObject();           // 0x410470
	// FUNCTION: LEGORACERS2 0x410380 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); }

	void End();
	void RestartTimersAndObjects();           // shows the race timer (ignores this)

	eStartOfRaceState m_State;           // 0x58
	float m_Time;          // 0x5c
	cStartLightsManager* m_pLights; // 0x60
	cEventList* m_pScript;  // 0x64 UNSURE-NAME: the intro script, from GetStartOfRaceScript
	int m_Held;             // PLUS: an accelerator was down in the flyover's last tick
};

#endif // STARTLIGHTS_H
