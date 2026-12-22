#ifndef MECH_H
#define MECH_H

#include "Game Code/Game Objects/Walker Skeleton.h"

class cLegoMechRacer;

// Unit 0x445bd0 - 0x447190: the "BIG STOMPY MECH RACER" of the Mars levels (strings "game data\animation\bluemech\bluemech.*",
// "game data\sounds\mars\bluemech\*.vag", "cMechAIObject"). Two classes: the AI object cLegoMechRacer (Lego Racer.h,
// SIZE 0x228, vtable 0x53175c, made by cLegoRacer::CreateARacer for kind 2) which owns a body, cMechBody (SIZE 0x3a0, vtable 0x531708 with the
// mobile body's vtable 0x5316b8 at +0x58). All names are guesses.

// The body of the mech: a cWalkerSkeleton (Walker Skeleton.h; its constructor 0x452460 is called by 0x445ec0) with six
// footstep voices and steps (cWalkerSkeleton's 0x30c / 0x33c), plus the AI object that owns it.
// SIZE 0x3a0
// VTABLE: LEGORACERS2 0x531708 cObject
// VTABLE: LEGORACERS2 0x5316b8 cMobilePhysics
class cMechBody : public cWalkerSkeleton {
public:
	cMechBody(sInitSkeleton& p_desc); // 0x445ec0 (PS2 cMechSkeleton)
	// no ~cMechBody(): PS2 cMechSkeleton::~cMechSkeleton is a WEAK (multidef) symbol = implicit member.

	virtual void ProcessMessage(String24& p_name, void* p_data); // 0x4466c0 (cObject slot 15)
	virtual int SpecialCameraControl(cCamera* p_camera, int& p_result);                     // VTable0x44: 0x446350
	// FUNCTION: LEGORACERS2 0x445ee0 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); }            // VTable0x50: 0x445ee0 (folded with cLegoSkeleton's)

	cLegoMechRacer* m_pMechRacer;      // 0x39c. UNSURE-NAME
};

extern sInitSkeleton MechInitSkel;

#endif // MECH_H
