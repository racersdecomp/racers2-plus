#ifndef SPINNER_H
#define SPINNER_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/ClassRegister.h"

// Description of a cSpinner (PS2 sInitSpinner). The corkscrew's is stored straight into a global (0x4835e0): the head is
// copied from a temporary, the two vectors from inline-built temporaries, the floats as immediates.
// SIZE 0x60
struct sInitSpinner : public sInitCObject {
	sInitSpinner(const sInitCObject& p_head, const Vector& p_axis, float p_speed, const Vector& p_direction,
		float p_range, float p_moveSpeed, float p_start)
		: sInitCObject(p_head), m_Axis(p_axis), m_Speed(p_speed), m_Direction(p_direction), m_Range(p_range),
		  m_MoveSpeed(p_moveSpeed), m_Start(p_start)
	{
	}

	Vector m_Axis;           // 0x34 spin axis
	float m_Speed;          // 0x40 spin speed (revolutions per second at 60 frames per second?)
	Vector m_Direction;      // 0x44 direction of the back-and-forth movement
	float m_Range;          // 0x50 movement range (offsets are kept in 0 .. m_range)
	float m_MoveSpeed;      // 0x54 movement speed
	float m_Start;          // 0x58 starting offset
	int m_Flags;           // 0x5c (not set by the initialiser) UNSURE-NAME
};

// Object that spins its parent about an axis and moves it back and forth, 0x90 bytes. The name is
// the factory's ("cSpinner", 0x54acd0).
// VTABLE: LEGORACERS2 0x536b2c
class cSpinner : public cObject {
public:
	virtual void ShutDownObject(); // out of line (PS2)
	cSpinner(sInitSpinner* p_desc);

	void InitialiseObject();         // vtable+0x10
	int UpdateObject(float p_dt); // VTable0x18: vtable+0x18: the per-frame update, returns 1

	void CalculateRotationQuat();

	// UNSURE-NAME: invented helper names (these one-liners).
	sInitSpinner* GetDesc() { return (sInitSpinner*) pDesc; }
	cAtomPhysics* GetBody() { return pParent->pPhysicsObject; }

	Vector m_Axis;      // 0x58
	float m_Speed;     // 0x64
	float m_Angle;     // 0x68 rotation per frame
	Quaternion m_Rot;       // 0x6c rotation per frame
	int m_Direction;   // 0x7c 1 / -1, 0 when not moving
	float m_Offset;    // 0x80
	Vector m_BasePos; // 0x84
};

// Factory registered as "cSpinner" (gRegisterSpinner).
// VTABLE: LEGORACERS2 0x536b84
class cRegisterSpinner : public cObjectFactory {
public:
	cRegisterSpinner() : cObjectFactory("cSpinner") {}

	// FUNCTION: LEGORACERS2 0x4d7860
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cSpinner((sInitSpinner*) p_desc); }
};

extern cObjectFactory* pRegisterSpinner;

#endif // SPINNER_H
