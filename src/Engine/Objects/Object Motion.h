#ifndef COLLISIONUPDATE_H
#define COLLISIONUPDATE_H

#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Objects/Object Control.h"

// Object movement / collision update (0x4e6690 - 0x4e705f). Only part of the unit is decompiled.

// Flags 2 / 0x10 of cObject::m_flags, as tested here and in 0x4e67c0 (an inline cObject accessor
// in the original, judging by the address arithmetic).
inline unsigned int IsObjectFrozen(const cObjectControl* p_flags)
{
	return p_flags->EditorSleepAll | p_flags->GetPhysicsSleep();
}

#endif // COLLISIONUPDATE_H
