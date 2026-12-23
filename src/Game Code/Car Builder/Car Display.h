#ifndef CARBRICKDISPLAY_H
#define CARBRICKDISPLAY_H

#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Bricks/Lego Bricks.h"
#include "Engine/Core/maths.h"

// Unit 0x46a240 - 0x46a920: the "lego brick array in Car Display in car builder" (string at
// 0x546f88). It owns 36 brick objects (9 rows of 4, models listed in a table of nine 0x80-byte
// file names at 0x56d998) and a heap block of 36 more objects built by CreateALegoBrick. The class and
// member names are guesses.

// A brick object (0x104 bytes, constructor 0x403890): cLegoBrickObject (Lego Bricks.h).
typedef cLegoBrickObject cCarBrick;
// DestroyALegoBrick: LegoBrick Utils.h.

// SIZE 0xa0
class cCarDisplay {
public:
	cCarDisplay(); // inline, Secondaries.h (reads the cSecondaryManager's unique-brick table)
	cCarDisplay(class cLegoUniqueBlocks* p_bricks) : m_pUniqueBricks((char*) p_bricks), m_Count(0), m_pNewCar(0) {} // the car builder's own bricks


	void Initialise();
	void ShutDown();
	void BuildCar(sBrickCreationWrapper* p_data, const Vector& p_pos, const Quaternion& p_rot, int p_d);
	void DestroyCar();
	// PLUS: p_from: where this car was at the last tick; 0: another car was here, or none
	void SetNewCar(sBrickCreationWrapper* p_data, const Vector& p_pos, const Quaternion& p_rot, int p_d, const Vector* p_from = 0);

	void Blend(const Vector& p_pos, const Vector* p_from); // PLUS

	cObject** m_ppBricks; // 0x00 heap block of 36 pointers
	char* m_pUniqueBricks;    // 0x04 the unique-brick table (brick * 0x13c + rot * 0x28 + 0x2a4 is a position). UNSURE-NAME
	int m_Count;        // 0x08
	sBrickCreationWrapper* m_pNewCar; // 0x0c
	cObject* m_Objs[9][4]; // 0x10 the pegs, four per wheel model
};

#endif // CARBRICKDISPLAY_H
