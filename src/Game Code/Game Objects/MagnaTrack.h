#ifndef MAGNATRACK_H
#define MAGNATRACK_H

#include "Engine/Core/maths.h"

// Small helper types whose methods live in the unit 0x44ca50 - 0x44cc60. They are used by the
// vehicle code in the units before it; their real names are unknown.

class cLegoRacer; // Lego Racer.h: the owner

// Countdown with a fade value; sets and clears bit 2 of the owner's flags while it runs.
// PS2 cMagnaTrack (MagnaTrack.cpp: Update and the two statics; its constructor is 0x44cb80). The sub-object at
// cLegoRacer + 0xf8.
struct cMagnaTrack {
	cMagnaTrack(); // 0x44cb80 (PS2 cMagnaTrack::cMagnaTrack): zeroes the three members

	static const float m_MaxTimer; // PS2 cMagnaTrack::m_MaxTimer (0x531b04; dead-stripped on PS2)
	static float m_MaxTimerInv;    // PS2 cMagnaTrack::m_MaxTimerInv (0x56ecc8; dead-stripped on PS2)

	void Update(); // update
	void Reset();  // 0x44cb90 (PS2 cMagnaTrack::Reset)

	float m_Timer;       // 0x00
	float m_Fade;        // 0x04
	cLegoRacer* m_pOwner; // 0x08
	Vector m_Up;         // 0x0c UNSURE-NAME: reset to (0, 1, 0), read as the racer's up vector
};

#endif // MAGNATRACK_H
