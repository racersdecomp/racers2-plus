#ifndef ATTRACTMODE_H
#define ATTRACTMODE_H

#include "Game Code/Game Control/Game View.h"
#include "Engine/Objects/Object Control.h"


// cDemoManager::m_state, named after the PS2 Sleep / StateCountdown / StateActive / StateMenu. UNSURE-NAME
enum eDemoState { tDemoStateAsleep = 0, tDemoStateCountdown = 1, tDemoStateActive = 2, tDemoStateMenu = 3 };

// Idle / attract mode: after 45 seconds without input on the front end it starts one of five
// demo races (the table at 0x53e390), then shows a text prompt (string 0x2b) while it runs. The
// name and the meaning of the states are guesses from behaviour. It is built by the game-mode
// setup code (0x40739c) and stored in a global; it has no factory.
// States: 0 idle off, 1 waiting for the timer, 2 demo running, 3 unused.
// SIZE 0x6c
// VTABLE: LEGORACERS2 0x52f4c0
class cDemoManager : public cObject {
public:
	cDemoManager();
	virtual ~cDemoManager();
	void InitialiseObject();  // slot 4, 0x43a3c0 (shared jmp thunk)
	virtual int UpdateObject(float p_dt);               // VTable0x18: slot 6, 0x406b30
	void ShutDownObject();  // slot 7, 0x4ba270 (shared jmp thunk)

	int StateCountdown(float p_dt);  // state 1: count down the timer
	int StateActive(float p_dt);  // state 2: show or hide the prompt
	int StateMenu(float p_dt); // state 3 (PS2 signature; a folded `return 1`)
	int StateMenu(int p_a);    // what the front-end calls with an int (same folded code). UNSURE-NAME
	void StartDemoRace();           // start the next demo
	void Sleep();           // go to state 0
	void StartTimer();           // go to state 1
	void ResetTimer();           // restart the timer

	int m_State;        // 0x58
	int m_DemoIndex;    // 0x5c next entry of the demo table, 0 - 4
	float m_Timer;      // 0x60 seconds left
	cTextString* m_pText;   // 0x64
	int m_unused0x68;          // 0x68 not used by this unit (the original allocates 0x6c bytes: 0x407250) UNSURE-NAME
};

struct sIdleDemo;
extern sIdleDemo Demos[];

#endif // ATTRACTMODE_H
