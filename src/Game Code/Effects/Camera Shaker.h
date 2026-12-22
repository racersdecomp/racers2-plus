#ifndef CAMERA_SHAKER_H
#define CAMERA_SHAKER_H

#include "Game Code/Effects/Secondary Effects Manager.h"

class cLegoRacer;

// sCamShake::m_type. Global shakes act on one racer (or all), local ones at a position within reach; a
// constant shake keeps its strength, a fading one decays with its remaining time. UNSURE-NAME
enum eShakeKind {
	tShakeGlobalFading = 1,
	tShakeGlobalConstant = 2,
	tShakeLocalFading = 3,
	tShakeLocalConstant = 4
};

// One camera shake of cEffectCameraShaker (PS2 sCamShake; member names from the PS2 debug layout).
// SIZE 0x34
struct sCamShake {
	int Type;            // 0x00 eShakeKind
	Vector Pos;          // 0x04 centre of a local shake
	float TTL;           // 0x10 lifetime
	float TimeLeft;      // 0x14
	float Radius;        // 0x18 reach of a local shake
	float InitialMag;    // 0x1c
	float CurrentMag;    // 0x20 fades from m_initialMag over the lifetime
	Vector Shaker;       // 0x24 current camera offset (random walk, damped)
	cLegoRacer* pExclude; // 0x30 the racer passed in (PS2 pExclude; no reader decompiled)
};

// Unit 0x46fab0 - 0x4700f0: a pool of up to 32 short-lived entries (no vtable). Its init and shut
// down are the folded empty function 0x479030. The class name is neutral on purpose.
// SIZE 0x684
class cEffectCameraShaker {
public:
	void Initialise(); // empty (FOLDED 0x479030)
	void Shutdown(); // empty (FOLDED 0x479030)
	cEffectCameraShaker() : m_Count(0) {}

	void Update(float p_time); // update (not decompiled)
	void StartGlobalShake(float p_a, float p_b, cLegoRacer* p_c);
	void MakeAShake(int p_kind, Vector& p_pos, float p_a, float p_b, float p_c, cLegoRacer* p_d);
	sCamShake* GetNextShake();   // allocate an entry, NULL when full
	void StopAShake(int p_index);  // remove an entry (the last one takes its place)

	sCamShake m_Items[32]; // 0x000
	int m_Count;               // 0x680
};

#endif // CAMERA_SHAKER_H
