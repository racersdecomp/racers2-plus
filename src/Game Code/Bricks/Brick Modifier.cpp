// Unit 0x403790 - 0x403870, between Brick Collision.cpp and Lego Bricks.cpp: the brick model / position
// helpers of cLegoBrickObject (the PS2 build has them in their own file, apart from the class's main file).
// Like every includer of maths.h it starts with the 2 pi initialiser 0x403790 / 0x4037a0 (compiler-generated, not
// annotated), reading this unit's pi 0x52f2fc and writing its 2 pi copy 0x5538b8.

#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Bricks/Lego Bricks.h"
#include "Engine/Objects/GenMobile.h"

#include "Engine/Core/maths.h"

// FUNCTION: LEGORACERS2 0x4037b0
void cLegoBrickObject::ChangeBrickModel(int p_a, int p_b, cModel* p_model)
{
	if (p_model != 0) {
		pRenderObject->pModel = p_model;
		m_pModel = p_model;
		m_BrickId = p_a;
		m_Rotation = p_b;
	}
}

// FUNCTION: LEGORACERS2 0x4037e0
cModel* cLegoBrickObject::GetModelPointer()
{
	return pRenderObject->pModel;
}

// FUNCTION: LEGORACERS2 0x4037f0
void cLegoBrickObject::MoveThisBrick(Vector& p_delta)
{
	Vector target = *GetPosition();
	target += p_delta;
	SetPosition(target);
}

// FUNCTION: LEGORACERS2 0x403850
void cLegoBrickObject::PositionThisBrick(const Vector* p_pos)
{
	SetPosition(*p_pos);
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cLegoBrickObject::ChangeBrickProperties is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLegoBrickObject::ChangeBrickProperties(char*)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++;
}
