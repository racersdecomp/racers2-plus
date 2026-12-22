#ifndef BOULDERSPITTER_H
#define BOULDERSPITTER_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Core/ClassRegister.h"

class cModel;

// Unit 0x46f720 - 0x46fab0: cBoulderSpitter, a game object that periodically spawns rock
// particles ("game data\common\effects\explosions\models\rock2.md2") around a point.

// Parameters of a cBoulderSpitter in its description, where sInitAtomPhysics has the rotation,
// CoF, CoR and surface index. Offsets below are on the object's copy.
struct sBoulderSpitterParams {
	float m_unused0x00;  // 0x98 (unused) UNSURE-NAME
	Vector m_Center;   // 0x9c
	float m_Radius;   // 0xa8
	float m_Speed;    // 0xac launch speed of the boulders. UNSURE-NAME
	float m_Spread;   // 0xb0 half-angle of the random launch cone. UNSURE-NAME
	float m_Rate;     // 0xb4 scales the spawn interval (seconds)
};

// Description of a cBoulderSpitter; the object also keeps a copy of it (m_desc2). The constructor takes
// plain strings and passes String24 temporaries to an inline Set. The tail is the boulder parameters, not
// a rotation / scale. UNSURE-NAME: PS2 names no cBoulderSpitter ctor or desc type.
// SIZE 0x60
struct sInitBoulderSpitter : public sInitCObject {
	sInitBoulderSpitter(const cObjectControl& p_state, const char* p_name, const char* p_parentName)
		: sInitCObject(p_state, &String24(p_name), &String24(p_parentName))
	{
	}

	Vector m_Pos;                   // 0x34 the placement position (sInitAtomPhysics::m_pos)
	sBoulderSpitterParams m_Params; // 0x40
};

// SIZE 0xc4
// VTABLE: LEGORACERS2 0x532bcc
class cBoulderSpitter : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void Render() {}
	virtual int ReInitialisable() { return 1; } // PS2 overrides it here with cObject's own answer; slot 5: 0x403920
	cBoulderSpitter(sInitBoulderSpitter* p_desc); // 0x46f740

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	void ShutDownObject();

	sInitBoulderSpitter m_Desc2; // 0x58 copy of the description (its last field is the spawn rate)
	float m_Timer;             // 0xb8
	float m_Interval;          // 0xbc
	cModel* m_pModel;           // 0xc0
public: // PS2-DECL block: PS2 method names; return types unknown (void placeholder), all UNSURE-SIG
};

// VTABLE: LEGORACERS2 0x532c20
class cRegisterBoulderSpitter : public cObjectFactory {
public:
	cRegisterBoulderSpitter(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x46fa80
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cBoulderSpitter((sInitBoulderSpitter*) p_desc); }
};

extern cObjectFactory* pRegisterBoulderSpitter;

extern cRegisterBoulderSpitter gRegisterBoulderSpitter;

#endif // BOULDERSPITTER_H
