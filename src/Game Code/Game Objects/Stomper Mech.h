#ifndef LEGOSTOMPER_H
#define LEGOSTOMPER_H

#include "Engine/Animation/skeleton.h"

class cSoundVoice;

// Unit 0x4919c0 - 0x493450: cLegoStomperMech, a skeleton-animated Mars bonus-level mech (the name
// picks the model kind: BLUE / BEAST / HOPPER / TREX / STEG) that plays footstep sounds and kicks up
// dust at set animation times. Derives cSkeleton and overrides slots 4, 6, 7 and 0x50.

// One footstep: dust amount (0 = none), the sound played and the animation time that triggers it.
struct sStomperStep {
	float m_Dust;           // 0x00
	cSoundVoice* m_pSound;   // 0x04
	float m_Time;           // 0x08
};

// UNSURE-NAME: cLegoStomperMech::m_type, named after the model-name prefixes InitialiseObject tests.
enum eStomperType {
	tStomperTypeUnknown = 0,
	tStomperTypeBlue = 1,
	tStomperTypeHopper = 2,
	tStomperTypeBeast = 3,
	tStomperTypeTRex = 4,
	tStomperTypeSteg = 5
};

// SIZE 0x31c
// VTABLE: LEGORACERS2 0x53423c cObject
// VTABLE: LEGORACERS2 0x5341ec cMobilePhysics
class cLegoStomperMech : public cSkeleton {
public:
	cLegoStomperMech(sInitSkeleton& p_desc); // 0x491a60, out of line

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();
	// FUNCTION: LEGORACERS2 0x491aa0
	int GetObjectSize() { return sizeof(cLegoStomperMech); }

	int m_Type;               // 0x2a4 1 BLUE, 2 HOPPER, 3 BEAST, 4 TREX, 5 STEG, 0 unknown
	int m_StepCount;          // 0x2a8
	int m_StepIndex;          // 0x2ac
	int m_PreviousStepIndex;           // 0x2b0 UNSURE-NAME
	sStomperStep m_Steps[8];  // 0x2b4
	int m_Wrapped;            // 0x314
	float m_WrapTime;         // 0x318
};

// VTABLE: LEGORACERS2 0x534290
class cRegisterLegoStomperMech : public cObjectFactory {
public:
	cRegisterLegoStomperMech(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4933f0
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cLegoStomperMech(*(sInitSkeleton*) p_desc); }
};

extern cObjectFactory* pRegisterLegoStomperMech;

extern cRegisterLegoStomperMech RegisterLegoStomperMech;

#endif // LEGOSTOMPER_H
