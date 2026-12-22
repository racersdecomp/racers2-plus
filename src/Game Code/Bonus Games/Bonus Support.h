#ifndef BONUSSUPPORT_H
#define BONUSSUPPORT_H

class cAnimMaster;
#include "Game Code/Game Objects/Walker Skeleton.h"

struct cOverlay;
struct sPoint;

// Types the bonus-game units (cSandyBonusGame ...) use from elsewhere, under the names those units call them.

// Sound / animation loop object of a person (the pointer at +0x1e4).
typedef cAnimMaster cBonusLoops; // Anim Master.h (named only here)

// A walking skeleton character: the passenger that is picked up and dropped off, the kart's driver and the
// drop-off markers (of which only position and rotation are read).
typedef cWalkerSkeleton cBonusPerson;

// Sound or speech playing object returned by cEventList::GetEventList.
class cEventList;
typedef cEventList cBonusSound; // (Script Trigger.h; g13's Scripted Event List.h)

// View of the particle that cTriggerManager::m_node points to (the marker over the nearest passenger).
struct sBonusListener {
	char m_pad0x00[0x10]; // 0x00
	Vector m_Position;     // 0x10 cParticle position. UNSURE-NAME
};

#endif // BONUSSUPPORT_H
