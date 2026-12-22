#ifndef REVERB_H
#define REVERB_H

#include "Engine/Sound/PC Sound Engine.h"

#include "Game Code/Game Control/Game Data.h"

#include "Game Code/Overlay/hud.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Core/ClassRegister.h"

class cReverbArea;
class cReverbGateway;

// UNSURE-NAME: cReverbGateway::m_mode.
enum eReverbGatewayMode {
	tReverbGatewayNeverCrossed = 1,
	tReverbGatewayAlwaysInside = 2
};

// Description of a cReverbArea. UNSURE-NAME
struct sInitReverbArea : public sInitCObject {
	float m_ReverbParam0;     // 0x34 reverb parameter (passed to the sound manager). UNSURE-NAME
	float m_ReverbParam1;     // 0x38 reverb parameter. UNSURE-NAME
	int m_Effect;      // 0x3c reverb effect
	int m_BelowGroundFlag;     // 0x40 matched against the camera test (see cReverbAreaManager::GetReverbArea). UNSURE-NAME
};

// Description of a cReverbInit: the sInitCObject head, 0x18 bytes the object never reads, then the world's default
// reverb. UNSURE-NAME: PS2 names no cReverbInit ctor or desc type; sInit<Class> deriving sInitCObject is the PS2 pattern.
// SIZE 0x58
struct sInitReverbInit : public sInitCObject {
	char m_pad0x34[0x18]; // 0x34
	int m_Effect;        // 0x4c default reverb effect
	float m_ReverbParam0;       // 0x50 default reverb parameter. UNSURE-NAME
	float m_ReverbParam1;       // 0x54 default reverb parameter. UNSURE-NAME
};

// Sound manager (cSoundInterface::GetSoundSystem(1)): slot 0x28 sets the reverb. cPS2SoundInterface, PC Sound Engine.h.


// A quad that the listener crosses to enter or leave a reverb area (0xa8 bytes).
// SIZE 0xa8
// VTABLE: LEGORACERS2 0x5311f8
class cReverbGateway : public cObject {
public:
	cReverbGateway(sObjectDesc* p_desc);
	~cReverbGateway();

	// FUNCTION: LEGORACERS2 0x49a640 FOLDED
	int UpdateObject(float) { return 1; } // VTable0x18

	int IsCrossed(const Vector* p_start, const Vector* p_dir, const Vector* p_end, float* p_t); // PS2 name
	int Contains(const Vector* p_pos);

	Vector m_Pos;         // 0x58 centre
	Vector m_Corners[4];  // 0x64
	Vector m_Normal;      // 0x94
	int m_Mode;          // 0xa0 eReverbGatewayMode: 1 = never crossed, 2 = always inside
	float m_RadiusSq;    // 0xa4 squared radius around the centre outside of which the quad is not tested
};

// A reverb region with the gateways that bound it (0x8c bytes).
// SIZE 0x8c
// VTABLE: LEGORACERS2 0x531188
class cReverbArea : public cObject {
public:
	cReverbArea(sInitReverbArea* p_desc);
	~cReverbArea();

	int Contains(const Vector* p_pos, int p_flag);
	int IsCrossed(const Vector* p_start, const Vector* p_dir, const Vector* p_end, float* p_t);

	float m_ReverbParam0;         // 0x58 first MasterSetReverb argument. UNSURE-NAME
	float m_ReverbParam1;         // 0x5c second MasterSetReverb argument. UNSURE-NAME
	int m_Effect;                 // 0x60
	int m_BelowGroundFlag;        // 0x64 area applies when the listener is on this side of the terrain. UNSURE-NAME
	int m_numGateways;            // 0x68
	cReverbGateway* m_Gateways[8]; // 0x6c
};

// The position source embedded at +0x58 of the objects in the object list (its vtable slot 5 returns the position).
class sPosSource {
public:
	virtual void IsMobile() = 0;
	virtual void GetPhysicsGroup() = 0;
	virtual void CanBePutToSleep() = 0;
	virtual void GetSurfacePropsAtPos() = 0;
	virtual void CollisionEffectCallBack() = 0;
	virtual const Vector* GetPosition() = 0;
};

struct sInitCObject;
// Keeps track of the reverb areas and which one each listener is in (the object at 0x5544bc).
// SIZE 0xbc
// VTABLE: LEGORACERS2 0x531248
class cReverbAreaManager : public cObject {
public:
	cReverbAreaManager(sInitCObject* p_desc);

	void Reset();
	void SetDefaultsAndInitialise(int p_effect, float p_a, float p_b);
	int IsOutsideAllAreas(cCamera* p_listener);
	int CameraHasJumped(int p_index, Vector p_pos); // PS2 name: moved more than 2 units
	int UpdateObject(float p_time); // VTable0x18
	void EnterArea(int p_index, cReverbArea* p_area);
	void LeaveArea(int p_index, int p_flag);
	void EnterPauseMode();
	void ExitPauseMode();
	void SetReverbArea(int p_index, const Vector& p_pos);
	void ListenerHasCutToNewPosition();
	cReverbArea* GetReverbArea(const Vector& p_pos);

	int m_numAreas;               // 0x58
	cReverbArea* m_Areas[8];      // 0x5c
	float m_DefaultReverbParam0;  // 0x7c default reverb parameter, first MasterSetReverb argument
	float m_DefaultReverbParam1;  // 0x80 default reverb parameter, second MasterSetReverb argument
	int m_DefaultEffect;          // 0x84
	int m_CurrentEffect;          // 0x88
	cReverbArea* m_Current[2];    // 0x8c area each listener is in
	Vector m_LastPos[2];           // 0x94
	cObject* m_Listeners[2];      // 0xac
	int m_ListenerCut;            // 0xb4 a listener jumped: skip the crossing test this update
	int m_GraceFrames;            // 0xb8 updates left before the crossing tests resume
};


// Default reverb effect, restored when no area is active (PS2 name).
extern int gDefaultReverb;

// Sets the default reverb when the world starts and clears it when it ends.
// VTABLE: LEGORACERS2 0x5312a8
class cReverbInit : public cObject {
public:
	cReverbInit(sInitReverbInit* p_desc) : cObject(tGeneralP1, p_desc, 0) {}

	// FUNCTION: LEGORACERS2 0x43dd60
	void InitialiseObject()
	{
		cObject::InitialiseObject();
		sInitReverbInit* desc = (sInitReverbInit*) pDesc;
		gTheGameManager.pReverbAreaManager->SetDefaultsAndInitialise(desc->m_Effect, desc->m_ReverbParam0, desc->m_ReverbParam1);
		gTheGameManager.pReverbAreaManager->LeaveArea(0, 1);
	}
	// FUNCTION: LEGORACERS2 0x43dda0
	void ShutDownObject()
	{
		cObject::ShutDownObject();
		if (gTheGameManager.pReverbAreaManager) {
			gTheGameManager.pReverbAreaManager->m_CurrentEffect = gDefaultReverb;
		}

		cSoundInterface::GetSoundSystem(1)->MasterSetReverb(0, 0);
	}
};

inline cReverbArea::~cReverbArea()
{
	gTheGameManager.pReverbAreaManager->Reset();
}

inline cReverbGateway::~cReverbGateway()
{
	gTheGameManager.pReverbAreaManager->Reset();
}


// VTABLE: LEGORACERS2 0x5311d8
class cRegisterReverbArea : public cObjectFactory {
public:
	cRegisterReverbArea(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43ced0
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sInitReverbArea*) p_desc)->State.SetUpdateSleep(1);

		return new cReverbArea((sInitReverbArea*) p_desc);
	}
};


// VTABLE: LEGORACERS2 0x531298
class cRegisterReverbInit : public cObjectFactory {
public:
	cRegisterReverbInit(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43dd20
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cReverbInit((sInitReverbInit*) p_desc); }
};

// Current reverb effect (the manager's, else the default); called by the sound manager.

extern cObjectFactory* pRegisterReverbArea;
extern cObjectFactory* pRegisterReverbGateway;
extern cObjectFactory* pRegisterReverbInit;

#endif // REVERB_H
