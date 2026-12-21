#ifndef WHEEL_H
#define WHEEL_H

#include "Engine/Vehicles/Car.h"
#include "Engine/Physics/Base Force Objects.h"
#include "Engine/Core/ClassRegister.h"
#include "Engine/Core/maths.h"

struct cCollisionInfo;

// Unit 0x4cc800 - 0x4cd7a0: cWheel (factory name "cWheel", gRegisterWheel at 0x67b690). A wheel of a
// cCar: a cGeneralMobileFadable whose parent object (m_parent, +0x40) is the car. It is held to the ground
// by a two-body constraint (the cPassiveForceObject second base at +0x18c) and applies the suspension / friction impulses itself.

// Placement new (the runtime has no <new>).
#if !defined(_NEW_) && !defined(_INC_NEW) && !defined(__clang__) // PORT: <new> has it
inline void* operator new(size_t, void* p_where)
{
	return p_where;
}
inline void operator delete(void*, void*) {}
#endif


// The wheel's description (PS2 sInitWheel): the mobile description plus the wheel's parameters from 0xf0.
// The constructor and empty destructor exist for Lego Car.cpp's function-local static. SIZE 0x138.
struct sInitWheel : public sInitGeneralMobile {
	sInitWheel(const sInitGeneralMobile& p_head, const Vector& p_suspensionAxis, const Vector& p_axleAxis) : sInitGeneralMobile(p_head)
	{
		m_ControlFactors.x = 0.0f;
		m_ControlFactors.y = 0.0f;
		m_ControlFactors.z = 0.0f;
		m_Radius = 0.375f;
		m_SpringStiffness = 50000.0f;
		m_Damping = 7000.0f;
		m_RestCompression = 0.3f;
		m_ContactHeightScale = 0.75f;
		m_Friction = 2.5f;
		m_InverseSpinInertia = 0.02f;
		m_WheelBit = 1;
		m_SuspensionAxis = p_suspensionAxis;
		m_AxleAxis = p_axleAxis;
	}

	Vector m_ControlFactors;    // 0xf0 the car's controls this wheel takes: x steering, y brake, z drive. UNSURE-NAME
	Vector m_SuspensionAxis;    // 0xfc car frame. UNSURE-NAME
	Vector m_AxleAxis;          // 0x108 car frame. UNSURE-NAME
	float m_Radius;             // 0x114 UNSURE-NAME
	float m_SpringStiffness;    // 0x118 the wheel stores it negated. UNSURE-NAME
	float m_Damping;            // 0x11c the wheel stores it negated. UNSURE-NAME
	float m_RestCompression;    // 0x120 UNSURE-NAME
	float m_ContactHeightScale; // 0x124 UNSURE-NAME
	float m_Friction;           // 0x128 UNSURE-NAME
	float m_InverseSpinInertia; // 0x12c UNSURE-NAME
	unsigned int m_WheelBit;    // 0x130 eWheelBit. UNSURE-NAME
	int m_unk0x134;             // 0x134 not read or written; it sizes the record 0x138
};

// The bit a wheel sets in the car's m_unk0x1b4 while touching the ground. Wheels 0 and 1 are the front
// (steering) pair, 2 and 3 the rear (driven) pair. UNSURE-NAME
enum eWheelBit {
	tWheelBitFront0 = 0x10,
	tWheelBitFront1 = 0x20,
	tWheelBitRear0 = 0x40,
	tWheelBitRear1 = 0x80
};

// SIZE 0x294
// VTABLE: LEGORACERS2 0x536864 cObject
// VTABLE: LEGORACERS2 0x536814 cMobilePhysics
// VTABLE: LEGORACERS2 0x536810
class cWheel : public cGeneralMobileFadable, public cPassiveForceObject {
public:
	cWheel(sInitWheel* p_desc); // 0x4cc820, out of line

	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int CanBePutToSleep() { return 0; }   // cMobilePhysics slot 0x08 (0x403910)
	virtual void YouveBeenLinked();             // VTable0x08: 0x4cca10: remember the parent and its offset
	virtual void YouveBeenUnlinked();             // VTable0x0c: 0x4cca40: forget the parent
	virtual void InitialiseObject();           // 0x4cc940
	virtual int UpdatePhysics();              // 0x4ccc40 (+ thunk 0x4cd780 for cMobilePhysics slot 0x2c)
	virtual int PreparePhysics();              // 0x4ccb10 (+ thunk 0x4cd790 for cMobilePhysics slot 0x30)
	virtual int PreventCollisionImpulse(cCollisionInfo* p_contact); // 0x4cca60, cMobilePhysics slot 0x34
	virtual void StoreSpecialContact(cCollisionInfo* p_contact);      // VTable0x38: 0x4cca80, cMobilePhysics slot 0x38
	virtual void ZeroKineticEnergy();                   // 0x4cd6a0, cMobilePhysics slot 0x4c
	// FUNCTION: LEGORACERS2 0x4cc930
	virtual int GetObjectSize() { return sizeof(cWheel); }

	cCar* GetpCar(); // m_parent
	void GetWheelDirection(Quaternion& p_out, int p_relative);
	void MoveTheWheel(float p_compression, float p_torque);


	cObject* m_pLinkedParent;     // 0x1f4 relinked to it in PreparePhysics if m_parent differs. UNSURE-NAME
	float m_SteerFactor;         // 0x1f8 UNSURE-NAME
	float m_BrakeFactor;         // 0x1fc UNSURE-NAME
	float m_DriveFactor;         // 0x200 UNSURE-NAME
	Vector m_SuspensionAxis;     // 0x204 car frame. UNSURE-NAME
	Vector m_AxleAxis;           // 0x210 car frame. UNSURE-NAME
	float m_Radius;              // 0x21c UNSURE-NAME
	float m_SpringStiffness;     // 0x220 negative. UNSURE-NAME
	float m_Damping;             // 0x224 negative. UNSURE-NAME
	float m_RestCompression;     // 0x228 travel is limited to twice this. UNSURE-NAME
	float m_Friction;            // 0x22c UNSURE-NAME
	float m_InverseSpinInertia;  // 0x230 UNSURE-NAME
	float m_ContactHeightScale;  // 0x234 scales the height of the wheel's own contact point. UNSURE-NAME
	unsigned int m_WheelBit;     // 0x238 eWheelBit. UNSURE-NAME
	unsigned int m_ContactFrame; // 0x23c frame of the last ground contact. UNSURE-NAME
	Vector m_ContactNormal;      // 0x240 UNSURE-NAME
	char m_unk0x24c[0x258 - 0x24c]; // 0x24c
	float m_unk0x258;            // 0x258 the last contact's depth
	float m_RollAngle;           // 0x25c radians, kept in [0, 2 pi]. UNSURE-NAME
	float m_SpinSpeed;           // 0x260 UNSURE-NAME
	float m_SmoothedCompression; // 0x264 what the wheel model is placed by. UNSURE-NAME
	Vector m_MountPos;           // 0x268 position on the car, taken from m_offsetPos when linked. UNSURE-NAME
	int m_InContact;             // 0x274 UNSURE-NAME
	int m_StateFrames;           // 0x278 frames since m_inContact last changed. UNSURE-NAME
	cWheel* m_pPartner;           // 0x27c the other wheel of the axle. UNSURE-NAME
	cObject* m_pTouchedObject;    // 0x280 UNSURE-NAME
	float m_SlipSpeed;           // 0x284 UNSURE-NAME
	Vector m_RollingVelocity;    // 0x288 velocity of the tyre surface from the wheel's spin. UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x5368bc
class cRegisterWheel : public cObjectFactory {
public:
	cRegisterWheel(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4cd750
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cWheel((sInitWheel*) p_desc); }
};

extern cObjectFactory* pRegisterWheel;

#endif // WHEEL_H
