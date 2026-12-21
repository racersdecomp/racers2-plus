#ifndef INPUTDEVICE_H
#define INPUTDEVICE_H

#include "platform/Platform.h"

// Kind of an input device (PS2 Inputs.h): the input manager's device lookup, a controller binding's
// source device and a player's chosen device.
enum eDeviceType {
	tUnknownDevice = 0,
	tKeyboard = 1,
	tMouse = 2,
	tJoystick = 3,
	tVirtual = 4
};

// PS2 Inputs.h: the device base and the manager. PS2 vtable cInputDevice::__vt = these slots + 8 (its 2-word header);
// the slot names after "PS2" are from it. The force-feedback slots are only implemented by the joystick.
// Input device. The keyboard (0x1bc bytes, vtable 0x53598c) and mouse (0xcc bytes, vtable
// 0x535928) derive from it. Only the slots used here are declared.
// VTABLE: LEGORACERS2 0x536ed4
class cInputDevice {
public:
	cInputDevice() : Used(0), m_Buttons(0), m_AxisCount(0) { Name[0] = 0; }
	virtual int UpdateFromHardware(int p_flag) = 0;                      // poll
	virtual int IsButtonDown(unsigned int p_button) = 0;           // button down
	virtual float GetButton(int p_button) = 0;                  // pure; each device defines it (copies fold into the joystick's 0x4ee050)
	virtual float GetAxisPosition(int p_axis) = 0;              // pure; each device defines it
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetButtonsNum() { return 0; }                       // 0x403910 PS2 GetButtonsNum
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetAxesNum() { return 0; }                       // 0x403910 PS2 GetAxesNum
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void SwitchForceFeedBack(int p_time) {}                       // 0x403930 PS2 SwitchForceFeedBack
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int IsDeviceConnected() { return 0; }                       // 0x403910 PS2 IsDeviceConnected
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Shutdown() {}                                 // 0x4038d0 PS2 Shutdown
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int IsAForceFeedbackDevice() { return 0; }                       // 0x403910 PS2 IsAForceFeedbackDevice
	// Force feedback slots; only the joystick implements them.
	// FUNCTION: LEGORACERS2 0x4038e0 FOLDED
	virtual void ApplyConstantForce(int p_motor, float p_value) {}       // 0x4038e0 PS2 ApplyConstantForce
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void ApplySpring(float p_a) {}                        // 0x403930 PS2 ApplySpring
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void ApplyFriction(float p_a) {}                        // 0x403930 PS2 ApplyFriction
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void ApplyJolt(float p_a) {}                        // 0x403930 PS2 ApplyJolt
	// FUNCTION: LEGORACERS2 0x4038e0 FOLDED
	virtual void ApplySinePeriodic(float p_a, float p_b) {}             // 0x4038e0 PS2 ApplySinePeriodic
	// FUNCTION: LEGORACERS2 0x4aefe0 FOLDED
	virtual void ApplySquarePeriodic(float p_a, float p_b, float p_c) {}  // 0x4aefe0 PS2 ApplySquarePeriodic
	// FUNCTION: LEGORACERS2 0x4aefe0 FOLDED
	virtual void ApplyRumble(float p_a, float p_b, float p_c) {}  // 0x4aefe0 PS2 ApplyRumble
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveAllForces() {}                                 // 0x4038d0 PS2 RemoveAllForces
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveConstantForce() {} // PS2 RemoveConstantForce
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveSpring() {} // PS2 RemoveSpring
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveFriction() {} // PS2 RemoveFriction
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveSinePeriodic() {} // PS2 RemoveSinePeriodic
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveSquarePeriodic() {} // PS2 RemoveSquarePeriodic
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveJolt() {} // PS2 RemoveJolt
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void RemoveRumble() {} // PS2 RemoveRumble

	int Used;                    // 0x04 PS2 Used (0x00 there: MW puts the vptr last)
	eDeviceType Type;            // 0x08
	char Name[0x80];             // 0x0c
	// PC only; PS2 cInputDevice ends with Name (size 0x8c with its vptr).
	// PORT: the platform layer's devices instead of a DirectInput device and its DIDEVCAPS.
	int m_Buttons; // how many the device has
	int m_AxisCount;
};

// Global instance at 0x653080.
// VTABLE: LEGORACERS2 0x535914
class cInputManager {
public:
	cInputManager() : m_numDevices(0) {}

	virtual int SwitchAllForceFeedback(int p_time);                       // vtable+0x00 0x4af000
	virtual int Initialise();                                 // vtable+0x04 0x4aed30 init
	virtual void Shutdown();                                // vtable+0x08 0x4af050 shut down
	virtual void Update();                                // vtable+0x0c 0x4af170
	virtual cInputDevice* GetNextDevice(int p_index, eDeviceType p_type); // vtable+0x10 0x4af1a0

	void AddDevice(cInputDevice* p_device); // UNSURE-NAME

	int m_numDevices;              // 0x08
	cInputDevice* m_Devices[0x20]; // 0x0c
	cInputDevice* m_pKeyboard;      // 0x8c (also in m_devices)
	cInputDevice* m_pMouse;         // 0x90 (also in m_devices)
};

// The input manager (gInputSystem, PC Inputs.cpp).
extern cInputManager* gpInputSystem;

#endif // INPUTDEVICE_H
