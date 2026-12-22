#ifndef FORCESPRING_H
#define FORCESPRING_H

#include "Engine/Objects/CheckPoint.h" // Vector
#include "Engine/Physics/Base Force Objects.h"
#include "Engine/Core/ClassRegister.h"

struct cCollisionInfo;

// A constraint between two bodies that the force list (below) solves each step: the cPassiveForceObject
// base (Base Force Objects.h) with an extra vtable at 0x536ca4 and a flag at 0xbc. Built in place, 128 at a
// time, by the list's constructor at 0x4e66c9 (not decompiled here), which stores the intermediate
// vtable 0x5368e0 before this one. The name is a guess.

// The intermediate class cReactiveForceObject (vtable 0x5368e0) is in Base Force Objects.h.

// VTABLE: LEGORACERS2 0x536ca4
// SIZE 0xcc
class cForceContact : public cReactiveForceObject {
public:
	cForceContact() {}
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int GetSpecialType() { return 1; } // VTable0x04: 0x403920
	virtual int PreparePhysics();            // slot 2: set up (returns 0)
	virtual int UpdatePhysics();            // slot 3: solve

	Vector m_Normal;      // 0xc0. UNSURE-NAME
};

// List of constraints, one global instance at 0x67dd40 (constructed at 0x4e66c9). Vtable 0x536c50.
// The name is a guess.
// VTABLE: LEGORACERS2 0x536c50
class cContactForceController : public cObject {
public:
	// Inline: the original has no out-of-line constructor. 0x4e66c0 is ContactController's compiler-generated
	// dynamic initialiser (this constructor inlined, absolute this = 0x67dd40), which the CRT calls with
	// no this; a thiscall constructor annotated there made the hook harness construct at ecx garbage.
	cContactForceController() : cObject(tForceContactControl, 0, 0), m_Count(0) {}
	// FUNCTION: LEGORACERS2 0x4e6730
	virtual int GetObjectSize() { return sizeof(cContactForceController); }
	void ClearAll();                                           // empty the list
	void AddContacts(cCollisionInfo* p_contacts, int p_count);   // add constraints for the contacts
	int UpdatePhysics();  // 0x4fbf90: slot 3 of every constraint
	int PreparePhysics();  // 0x4fbf50: slot 2 of every constraint

	cForceContact m_Constraints[0x80]; // 0x58
	int m_Count;                           // 0x6658
};

// VTABLE: LEGORACERS2 0x537208
class cRegisterForceSpring : public cObjectFactory {
public:
	cRegisterForceSpring(const char* p_name) : cObjectFactory(p_name) {}
	// FUNCTION: LEGORACERS2 0x4038f0 FOLDED
	cObject* MakeGameObj(int p_unused, void* p_desc) { return 0; } // 0x4038f0
};

// VTABLE: LEGORACERS2 0x537218
class cRegisterForceUniJoint : public cObjectFactory {
public:
	cRegisterForceUniJoint(const char* p_name) : cObjectFactory(p_name) {}
	// FUNCTION: LEGORACERS2 0x4038f0 FOLDED
	cObject* MakeGameObj(int p_unused, void* p_desc) { return 0; } // 0x4038f0
};

#endif // FORCESPRING_H
