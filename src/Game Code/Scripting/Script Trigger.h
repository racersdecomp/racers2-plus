#ifndef SCRIPTTRIGGER_H
#define SCRIPTTRIGGER_H

#include "Game Code/Scripting/Script Trigger Manager.h"

class cEventList;

// Unit 0x47e7d0 - 0x47ee30: cScriptTrigger, a game object (type 11, size 0x188) that watches the
// player: while the player racer (held by cTriggerManager) is inside the sphere (m_pos, radius), a
// marker light shows above the first cutscene's actor, and pressing a button starts the cutscene named
// by m_name1 (or by m_name2 if the story manager refuses the first).

// The cutscene unit 0x47ee30 - 0x480360 (cEventList, cEventList::Create / Destroy).

// Something with a vtable whose slot 5 returns a position (the body at +0x58 of the player's
// +0x1e8 object, and the cAtomPhysics of an object).
class cPosSource {
public:
	virtual void IsMobile();
	virtual void GetPhysicsGroup();
	virtual void CanBePutToSleep();
	virtual void GetSurfacePropsAtPos();
	virtual void CollisionEffectCallBack();
	virtual Vector* GetPosition();
};

// Stand-in view of the parts of cGeneralMobile read here.
class cTriggerPlayerObj {
public:
#ifdef _WIN64 // PORT: sizeof(cObject)
	char m_pad0x00[112];
#else
	char m_pad0x00[0x58];
#endif
	cPosSource m_MobilePhysics; // UNSURE-NAME
};

// Stand-in view of the parts of cLegoRacer read here; the singleton's +0x5c points at it.
class cTriggerPlayer {
public:
#ifdef _WIN64 // PORT: offsets of cLegoRacer
	char m_pad0x00[124];
#else
	char m_pad0x00[0x64];
#endif
	int m_RacerType;                 // 0x64 UNSURE-NAME
	int m_RacerControl;              // 0x68 UNSURE-NAME
#ifdef _WIN64
	char m_pad0x6c[584 - 132];
#else
	char m_pad0x6c[0x1e8 - 0x6c];
#endif
	cTriggerPlayerObj* m_pCurrentMobile; // 0x1e8 UNSURE-NAME
};
// Description of a script trigger (PS2 sInitScriptTrigger): the object description head, then the class-specific fields.
// SIZE 0x148
struct sInitScriptTrigger : public sInitCObject {
	Vector m_Pos;         // 0x34
	float m_Radius;      // 0x40
	sFileName m_Name1;   // 0x44
	sFileName m_Name2;   // 0xc4
	int m_Enabled;       // 0x144 UNSURE-NAME
};

// UNSURE-NAME: states of cScriptTrigger::m_state, named after what the code does in each.
enum eScriptTriggerState {
	tTriggerStateWaiting = 0,
	tTriggerStateRunning = 1,
	tTriggerStateCoolingDown = 2
};

// SIZE 0x188
// VTABLE: LEGORACERS2 0x533260
class cScriptTrigger : public cObject {
public:
	cScriptTrigger(sInitScriptTrigger* p_desc);

	void InitialiseObject();      // slot 4: look the cutscenes up
	int UpdateObject(float p_dt); // VTable0x18: slot 6: update
	void ShutDownObject();      // slot 7: release the cutscenes
	void Render();      // slot 12 (0x30): draw the marker light

	void Activate();

	Vector m_Pos;              // 0x58
	float m_RadiusSq;         // 0x64
	sFileName m_Name1;        // 0x68
	cEventList* m_pCutscene1;   // 0xe8
	sFileName m_Name2;        // 0xec
	cEventList* m_pCutscene2;   // 0x16c
	cEventList* m_pActive;      // 0x170
	eScriptTriggerState m_State;              // 0x174 0 = waiting, 1 = running, 2 = cooling down
	int m_Enabled;            // 0x178 0 = not updated; cleared for a tiny radius or no trigger object. UNSURE-NAME
	int m_ShowMarker;         // 0x17c player in range and no button yet: Render draws the marker. UNSURE-NAME
	float m_Timer;            // 0x180
	int m_TriggerCount;           // 0x184 UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x5332b0
class cRegisterScriptTrigger : public cObjectFactory {
public:
	cRegisterScriptTrigger(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x47ee00
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cScriptTrigger((sInitScriptTrigger*) p_desc); }
};

extern cObjectFactory* pRegisterScriptTrigger;

#endif // SCRIPTTRIGGER_H
