#ifndef PAUSEMODE_H
#define PAUSEMODE_H

class cPauseMode;


#include "Engine/Objects/Object Control.h"

// Unit 0x4bb640 - 0x4bb9c0: the "Global Pause Mode" object gPauseMode and the base of the
// objects that listen to it.

class cPauseModeController;

// sInitCObject (the 0x34-byte head of sObjectDesc): Object Control.h.

// Pause handling: the only instance is gPauseMode, named "Global Pause Mode". Its vtable
// (0x5360d0) has no overrides of cObject's. Pause / unpause requests (PauseGame /
// UnpauseGame) are applied on the next UpdatePauseMode, which cObjectList's frame function calls
// once per frame. The real class name is unknown.
// SIZE 0x78
// VTABLE: LEGORACERS2 0x5360d0
class cPauseMode : public cObject {
public:
	cPauseMode(const sInitCObject& p_desc); // PORT: const (called with a temporary)

	void RegisterPMController(cPauseModeController* p_listener); // set the listener
	void UnregisterPMController(cPauseModeController* p_listener); // clear the listener (argument unused)
	void PauseGame(cObject* p_a);                   // request pause
	void UnpauseGame(int p_a);                   // request unpause
	void ProcessPause();                          // pause now
	void ProcessUnpause();                          // unpause now
	void UpdatePauseMode();                          // per-frame update
	void SetTimeBlock(float p_delay);             // start a timer running out after p_delay seconds
	int IsPauseTimeBlockOn();                           // timer still running // PS2? cPauseMode::GetCurrentTimeInSeconds
	void CleanupPossiblePauseLock();                          // cancel a pause request

	float GetCurrentTimeInSeconds(); // PS2 name; folded with cLoadingScreensManager's (0x434150)

	int m_Paused;                 // 0x58
	int m_PauseRequested;         // 0x5c
	int m_UnpauseRequested;       // 0x60
	cObject* m_pPauseArg;          // 0x64 passed to the listener's pause slot
	int m_UnpauseArg;             // 0x68 nonzero: also resume sound
	float m_Time;                 // 0x6c time of the last update
	float m_TimerEnd;             // 0x70 -1 when no timer is running
	cPauseModeController* m_pListener;   // 0x74
};

// Base of the objects that are told about pausing (vtable 0x52f5d8 is a subclass's; no vtable
// of the base itself was kept). The name is a guess.
class cPauseModeController {
public:
	cPauseModeController() : m_pObject(0) {} // inline in cLegoPauseController's constructor (0x407250)

	virtual void Initialise(); // register with gPauseMode (0x4bb980)
	virtual void ShutDown();   // unregister (0x4bb990)
	virtual void BeginPauseMode(cObject* p_a); // paused (0x4bb9a0)
	virtual void EndPauseMode();                // unpaused: clears m_pObject (folded with scListPtr::Init 0x5075d0)
	virtual void UpdatePauseMode(float p_dt);  // update while paused: the 2D overlays


	cObject* m_pObject; // 0x04. UNSURE-NAME
};

extern cPauseMode gPauseMode;

#endif // PAUSEMODE_H
