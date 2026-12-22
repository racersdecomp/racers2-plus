#ifndef CARBUILDERBRICK_H
#define CARBUILDERBRICK_H

#include "Engine/Objects/GenStatic.h"
#include "Engine/Render/Models.h"

// PS2 sInitLegoBrickObject (cLegoBrickObject::cLegoBrickObject(sInitLegoBrickObject&)): the general
// static description; no PS2 DWARF layout. CreateALegoBrick builds an sInitGeneralStatic temporary and
// copies 0xdc bytes into it, so this struct adds no members.
// SIZE 0xdc
struct sInitLegoBrickObject : public sInitGeneralStatic {
	sInitLegoBrickObject(const sInitGeneralStatic& p_desc) : sInitGeneralStatic(p_desc) {}
};

// A brick (or wheel, see CreateALegoBrick) shown in the car builder. It can be hidden, highlighted and
// animated up and down between two heights. The methods at 0x4037b0 - 0x403850 are in the previous
// unit. UNSURE-NAME: the class name is a guess.
// SIZE 0x104
// VTABLE: LEGORACERS2 0x52f368 cObject
// VTABLE: LEGORACERS2 0x52f318 cAtomPhysics
class cLegoBrickObject : public cGeneralStatic {
public:
	cLegoBrickObject(sInitLegoBrickObject& p_desc);
	~cLegoBrickObject();

	void InitialiseObject();                          // vtable+0x10
	int UpdateObject(float p_time);                   // VTable0x18: vtable+0x18 (p_time is a float)
	void ShutDownObject();                          // vtable+0x1c
	void Render();                          // vtable+0x30
	// FUNCTION: LEGORACERS2 0x403970
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50: vtable+0x50 (0x403970)

	void ChangeBrickModel(int p_a, int p_b, cModel* p_model); // previous unit
	cModel* GetModelPointer();                                // previous unit: current model
	void MoveThisBrick(Vector& p_delta);                      // previous unit: move by
	void PositionThisBrick(const Vector* p_pos); // PS2 name: move the brick to p_pos

	void Activate();
	void Deactivate();
	void SelectBrick();
	void DeselectBrick();
	void StartFadingWireframeEffect(const Vector& p_target, const Vector& p_from, int p_newWireframeEffectPos);
	void SetNewWireframeEffectPos(const Vector& p_target, const Vector& p_from, int p_newWireframeEffectPos);
	void EndFadingWireframeEffect();

	// The position (cAtomPhysics slot 5) without a null check on the brick (Brick Builder.cpp).
	// UNSURE-NAME: invented helper name.
	Vector* GetBrickPosition()
	{
		return GetPosition();
	}

	// UNSURE-NAME: invented helper name.
	float GetGoalY() { return m_Phase == 1 ? m_Target.y : m_DestY; }

	unsigned int m_State;          // 0xb4 0x10 hidden, 0x20 hide locked, 0x80 shown, 0x100 animating
	Vector m_Offset;                // 0xb8
	int m_IsSelected;                 // 0xc4 UNSURE-NAME
	int m_WireframeActive;                 // 0xc8 cleared by InitialiseObject UNSURE-NAME
	int m_BrickId;                 // 0xcc unique-brick id, indexes the brick manager's brick list (UNSURE-NAME)
	int m_Rotation;                // 0xd0 quarter-turn rotation 0..3 (UNSURE-NAME)
	cModel* m_pModel;        // 0xd4 model to show
	cModel* m_pOrigModel;    // 0xd8 model restored by ShutDownObject
	int m_CoverCount;              // 0xdc number of placed bricks covering this one; a covered brick is skipped (UNSURE-NAME)
	Vector m_Target;                // 0xe0
	float m_DestY;                 // 0xec
	float m_CurY;                  // 0xf0
	int m_NewWireframeEffectPos;                 // 0xf4
	float m_Speed;                 // 0xf8
	int m_Phase;                   // 0xfc
	float m_Timer;                 // 0x100
	void ChangeBrickProperties(char*); // PS2 (no PC body; return type assumed)
	void HideBrick(int); // PS2, dead-stripped; STAND-IN body
	void TurnMD2IntoALegoBrickObject(char*); // PS2 (no PC body; return type assumed)
	void UntagBrick(); // PS2, dead-stripped; STAND-IN body
public: // PS2 method names
	void TagBrick(); // PS2, dead-stripped; STAND-IN body
};

#endif // CARBUILDERBRICK_H
