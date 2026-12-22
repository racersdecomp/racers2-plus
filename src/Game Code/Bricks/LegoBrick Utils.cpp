#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Bricks/LegoBrick Utils.h"

#include "Game Code/Bricks/Lego Bricks.h"
#include "Engine/Core/maths.h"

// 0x403fb0 / 0x403fc0: the maths.h 2 pi initialiser of this unit (TWOPI copy at 0x5538c0).

// Creates the car builder's wheel object. The name is a guess.
// FUNCTION: LEGORACERS2 0x403fd0
cLegoBrickObject* cLegoBrickUtils::CreateALegoBrick()
{
	sInitLegoBrickObject desc = sInitGeneralStatic(
		sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
		"game data\\Arctic\\Objects\\Models\\cwheel.md2"
	);

	cLegoBrickObject* wheel = new cLegoBrickObject(desc);
	wheel->InitialiseObject();
	return wheel;
}

// FUNCTION: LEGORACERS2 0x4042a0
void cLegoBrickUtils::DestroyALegoBrick(cLegoBrickObject* p_object)
{
	p_object->ShutDownObject();
	delete p_object;
}
