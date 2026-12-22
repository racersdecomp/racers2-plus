#ifndef CAR_H
#define CAR_H

#include "Engine/Objects/GenMobile.h"
#include "Engine/Core/ClassRegister.h"

// Unit 0x4c77b0 - 0x4c8160: cCar (factory name "cCar"), a cGeneralMobileFadable driven by engine torque, steer
// angle and brake torque, with four cWheel children; its factory and helpers. ZeroKineticEnergy overrides a
// cMobilePhysics slot.

// Description of a cCar (PS2 sInitCar: cCar::cCar(sInitCar*); no PS2 layout): sInitGeneralMobile plus five floats
// at 0xf0. Base, not member: the pointer is passed unchanged to the cGeneralMobile constructor.
struct sCarDescFloats {
	float m_maxEngineTorque; // 0xf0 UNSURE-NAME
	float m_EngineTorqueRate; // 0xf4 UNSURE-NAME
	float m_maxSteerAngle; // 0xf8 UNSURE-NAME
	float m_SteerRate; // 0xfc UNSURE-NAME
};

// The constructor and empty destructor serve CreateALegoCar's function-local static (Lego Car.cpp).
// SIZE 0x104
struct sInitCar : public sInitGeneralMobile {
	sInitCar(const sInitGeneralMobile& p_head) : sInitGeneralMobile(p_head)
	{
		m_DriveValues.m_maxEngineTorque = 10000.0f;
		m_DriveValues.m_EngineTorqueRate = 1.0f;
		m_DriveValues.m_maxSteerAngle = 0.8f;
		m_DriveValues.m_SteerRate = 1.0f;
		m_maxBrakeTorque = 2000.0f;
	}

	sCarDescFloats m_DriveValues; // 0xf0 UNSURE-NAME
	float m_maxBrakeTorque; // 0x100 UNSURE-NAME
	// UNSURE-NAME: invented helper name.
	sCarDescFloats* GetDriveValues() { return &m_DriveValues; }
};


// SIZE 0x1b8
// VTABLE: LEGORACERS2 0x5366d0 cObject
// VTABLE: LEGORACERS2 0x536680 cMobilePhysics
class cCar : public cGeneralMobileFadable {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int CanBePutToSleep() { return 0; }
	virtual void ZeroKineticEnergy(); // cMobilePhysics slot 0x4c: zero the body (0x4c80d0)
	cCar(sInitCar* p_desc); // 0x4c7c60, out of line

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18
	int GetCameraMode(); // VTable0x40
	// FUNCTION: LEGORACERS2 0x4c7c90
	virtual int GetObjectSize() { return sizeof(cCar); }
	// FUNCTION: LEGORACERS2 0x4c7ca0
	virtual void RequestKillMotion(float p_value) { m_KillMotionTime = p_value; }

	float GetEngineTorque(float p_a, float p_b);
	float GetSteerAngle(float p_a);
	float GetBrakeTorqueMagnitude(float p_a);
	int DetachWheels();

	float m_EngineTorque;       // 0x18c
	float m_SteerAngle;       // 0x190
	float m_BrakeTorqueMagnitude;       // 0x194
	float m_maxSteerAngle;       // 0x198 UNSURE-NAME
	float m_SteerRate;       // 0x19c steer angle added per unit of stick per update. UNSURE-NAME
	float m_maxEngineTorque;       // 0x1a0 clamp on the engine torque either way. UNSURE-NAME
	float m_EngineTorqueRate;       // 0x1a4 fraction of the maximum gained per unit of throttle. UNSURE-NAME
	float m_maxBrakeTorque;       // 0x1a8 brake torque with the brake held. UNSURE-NAME
	unsigned int m_ControlFlags; // 0x1ac 1: do not read the controller, 2: no engine, 4: full brake, 8: held at rest. UNSURE-NAME
	float m_KillMotionTime;       // 0x1b0 RequestKillMotion time left; the body is stopped while positive. UNSURE-NAME
	int m_ContactWheelBits;         // 0x1b4 OR of the m_wheelBit of each wheel in contact. UNSURE-NAME
public: // PS2 method names
	void OtherWheelOnAxleIsTouching(int); // PS2 cCar::OtherWheelOnAxleIsTouching(int): stripped on PS2, absent from PS2 function list; void is a placeholder
};

// VTABLE: LEGORACERS2 0x536670
class cRegisterCar : public cObjectFactory {
public:
	cRegisterCar(const char* p_name) : cObjectFactory(p_name) {}

	cObject* MakeGameObj(int p_unused, void* p_desc);
};

#endif // CAR_H
