#include "Engine/Core/Speed Conversion.h"
#include "Engine/Vehicles/Car.h"
#include "Engine/Core/Description Init.h"

#include "Engine/Render/Models.h"
#include "Engine/Vehicles/Wheel.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Load World.h"
#include "Engine/Core/maths.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Render/Camera.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Input/Control Generic.h"

// Static initialisers: 0x4c77b0/0x4c77c0 (2 pi, from maths.h); 0x4c77d0/0x4c77e0 build the factory.

// GLOBAL: LEGORACERS2 0x67b648
cRegisterCar RegisterCar = cRegisterCar("cCar");

// Inline, as in the PS2 build (multidef). It stays in this file: Car.h cannot include Wheel.h, which includes Car.h.
// FUNCTION: LEGORACERS2 0x4c7800
inline cObject* cRegisterCar::MakeGameObj(int p_unused, void* p_desc)
{
	sInitCar* desc = (sInitCar*) p_desc;
	cApplication::GetApp()->IsEditor();
	cCar* car = new cCar(desc);
	if (cApplication::GetApp()->IsEditor()) {
		return car;
	}

	// Wheel offsets in the car's frame.
	Vector offsets[4] = {Vector(0.7f, -0.28f, 1.07f), Vector(-0.7f, -0.28f, 1.07f), Vector(0.7f, -0.28f, -1.07f), Vector(-0.7f, -0.28f, -1.07f)};
	for (unsigned int i = 0; i < 4; i++) {
		sInitMobilePhysics place(
			sPlacementDesc(Vector(2.0f, 1.5f, 11.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0), 20.0f,
			MatDiag(1.0f, 1.0f, 1.0f)
		);
		place.InitAtomPhys.Pos = offsets[i];
		Matrix rot;
		rot = desc->m_Body.InitAtomPhys.Q;
		place.InitAtomPhys.Pos *= rot;
		place.InitAtomPhys.Pos.x += desc->m_Body.InitAtomPhys.Pos.x;
		place.InitAtomPhys.Pos.y += desc->m_Body.InitAtomPhys.Pos.y;
		place.InitAtomPhys.Pos.z += desc->m_Body.InitAtomPhys.Pos.z;

		sFileName model("Game Data\\Objects\\Cars\\Rob's Mini\\Mini Wheel.md2");
		sInitGeneralMobile head(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")), place, model, 0, 0, 0);
		sInitWheel d(head, Vector(0.0f, 1.0f, 0.0f), Vector(1.0f, 0.0f, 0.0f));
		if (i < 2) {
			d.m_ControlFactors.x = 1.0f;
			d.m_ControlFactors.y = 0.0f;
			d.m_ControlFactors.z = 0.0f;
		}
		else {
			d.m_ControlFactors.x = 0.0f;
			d.m_ControlFactors.y = 1.0f;
			d.m_ControlFactors.z = 4.0f;
		}

		cWheel* wheel = new cWheel(&d);
		wheel->LinkToParent(car, 0);
	}
	return car;
}

// FUNCTION: LEGORACERS2 0x4c7c60
cCar::cCar(sInitCar* p_desc)
	: cGeneralMobileFadable(9, p_desc)
{
}

// FUNCTION: LEGORACERS2 0x4c7cb0
void cCar::InitialiseObject()
{
	cGeneralMobile::InitialiseObject();
	sInitCar* desc = (sInitCar*) pDesc;
	m_maxSteerAngle = desc->FUN_inline_Floats()->m_maxSteerAngle;
	m_SteerRate = desc->FUN_inline_Floats()->m_SteerRate;
	m_maxEngineTorque = desc->FUN_inline_Floats()->m_maxEngineTorque;
	m_EngineTorqueRate = desc->FUN_inline_Floats()->m_EngineTorqueRate;
	m_maxBrakeTorque = desc->m_maxBrakeTorque;
	m_EngineTorque = 0;
	m_SteerAngle = 0;
	m_BrakeTorqueMagnitude = 0;
	m_KillMotionTime = 0;
	m_ControlFlags = 0;
	m_ContactWheelBits = 0;
}

// FUNCTION: LEGORACERS2 0x4c7d20
int cCar::UpdateObject(float p_time)
{
	int changed = 0;

	if (m_KillMotionTime > 0.0f) {
		m_KillMotionTime = m_KillMotionTime - p_time;
	}
	else {
		m_KillMotionTime = 0;
	}

	if (m_KillMotionTime > 0.0f) {
		float oldSteer = m_SteerAngle;
		float oldAccel = m_EngineTorque;
		ZeroKineticEnergy();
		if (oldSteer != 0.0f) {
			changed = 1;
		}
		else if (oldAccel != 0.0f) {
			changed = 1;
		}

		return changed;
	}

	cControlData state;
	if (!(m_ControlFlags & 1)) {
		gpControlInterface->ReadController(this, state, 0, 0);
	}

	unsigned char buttons = state.m_Buttons[1];
	float steer = state.GetAxis(0);
	float oldSteer = m_SteerAngle;
	float sum = steer * m_SteerRate + m_SteerAngle;
	m_SteerAngle = sum;
	if (steer == 0.0f) {
		m_SteerAngle = sum * 0.5f;
	}

	if (m_SteerAngle > m_maxSteerAngle) {
		m_SteerAngle = m_maxSteerAngle;
	}

	if (-m_maxSteerAngle > m_SteerAngle) {
		m_SteerAngle = -m_maxSteerAngle;
	}

	unsigned int flags = m_ControlFlags;
	float oldAccel = m_EngineTorque;
	if ((flags & 2) == 2) {
		m_EngineTorque = 0;
	}
	else {
		float accel = (float) ((buttons >> 2) & 1) * 0.1f + ((float) (buttons & 1) * -0.1f);
		float sum2 = m_EngineTorqueRate * m_maxEngineTorque * accel + m_EngineTorque;
		m_EngineTorque = sum2;
		if (accel == 0.0f) {
			m_EngineTorque = sum2 * 0.75f;
		}

		if (m_EngineTorque > m_maxEngineTorque) {
			m_EngineTorque = m_maxEngineTorque;
		}

		if (-m_maxEngineTorque > m_EngineTorque) {
			m_EngineTorque = -m_maxEngineTorque;
		}
	}

	if ((flags & 4) == 4) {
		m_BrakeTorqueMagnitude = m_maxBrakeTorque;
	}
	else {
		m_BrakeTorqueMagnitude = (float) ((buttons >> 1) & 1) * m_maxBrakeTorque;
	}

	if (m_BrakeTorqueMagnitude != 0.0f) {
		m_EngineTorque = 0;
	}

	if (oldAccel != m_EngineTorque) {
		changed = 1;
	}

	if (m_SteerAngle != oldSteer) {
		changed = 1;
	}

	return changed;
}

// FUNCTION: LEGORACERS2 0x4c7fd0
float cCar::GetEngineTorque(float p_a, float p_b)
{
	p_b = AbsBits(p_b);
	if (p_b < 12.0f) {
		p_b = 12.0f;
	}

	return m_EngineTorque / p_b * p_a;
}

// FUNCTION: LEGORACERS2 0x4c8010
float cCar::GetSteerAngle(float p_a)
{
	return p_a * m_SteerAngle;
}

// FUNCTION: LEGORACERS2 0x4c8020
float cCar::GetBrakeTorqueMagnitude(float p_a)
{
	return p_a * m_BrakeTorqueMagnitude;
}

// FUNCTION: LEGORACERS2 0x4c8030
int cCar::DetachWheels()
{
	cControlData state;

	gpControlInterface->ReadController(this, state, 0, 0);
	if (state.GetLowButton(3)) {
		cSoundInterface::GetSoundSystem(1)->SfxGetSound(this, &String24("Bill"))->StopSound();
		cSoundInterface::GetSoundSystem(1)->SfxGetSound(this, &String24("Frank"))->StopSound();
		return 1;
	}

	return 0;
}

// cCar's slot 19 of the body vtable (0x536680): stops the body. An override of a cMobilePhysics-only virtual:
// VC6 passes the cMobilePhysics at +0x58 as `this` and adjusts inside (the car's +0x18c is +0x134 of it).
// FUNCTION: LEGORACERS2 0x4c80d0
void cCar::ZeroKineticEnergy()
{
	Vector zero(0, 0, 0);
	w = zero;
	Vel = zero;
	L = zero;
	P = zero;
	m_EngineTorque = 0;
}

// FUNCTION: LEGORACERS2 0x4c8150 FOLDED
int cCar::GetCameraMode()
{
	return tCameraModeBackAbove;
}

// STAND-IN, size fitted: PS2 cCar::OtherWheelOnAxleIsTouching is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cCar::OtherWheelOnAxleIsTouching(int)
{
}
