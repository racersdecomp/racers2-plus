#ifndef JOYSTICK_H
#define JOYSTICK_H

#include "Engine/Input/Input Device.h"


// Joystick (0x2124 bytes) with force feedback. The PS2 build has no counterpart, so the
// names here follow the DirectInput calls and fields each function or member fed.
// PORT: the platform layer's gamepad in place of the DirectInput device; effects are Platform::sForce.

class cJoystick;
extern cJoystick* g_pFeedbackJoystick;

// Effect builders (they filled a DIEFFECT); p_numAxes is the number of force axes used.
void FillConstantDescription(Platform::sForce* p_force, int p_numAxes, float p_x, float p_y);
void FillSpringForceDescription(Platform::sForce* p_force, int p_numAxes, float p_coefficient);
void FillFrictionForceDescription(Platform::sForce* p_force, int p_numAxes, float p_coefficient);
void FillKnockDescription(Platform::sForce* p_force, int p_numAxes, float p_x, float p_y); // short constant force
void FillSineDescription(Platform::sForce* p_force, int p_numAxes, float p_frequency, float p_magnitude);
void FillTremorDescription(Platform::sForce* p_force, int p_numAxes, float p_frequency, float p_magnitude,
	float p_duration); // timed sine

extern cInputManager gInputSystem;

// Force effect slots: cJoystick::m_effects index and cForceEffect's p_type, named after the Apply* method that
// drives each. UNSURE-NAME
enum eForceEffectType {
	tForceEffectConstant = 0,
	tForceEffectFriction = 1,
	tForceEffectSpring = 2,
	tForceEffectSine = 3,
	tForceEffectSquare = 4,
	tForceEffectJolt = 5,
	tForceEffectRumble = 6
};

// One effect of a device.
class cForceEffect {
public:
	cForceEffect();
	~cForceEffect(); // empty, out of line (FOLDED 0x479030)
	cForceEffect(int p_pad, unsigned int p_type, unsigned int p_numAxes);
	// Set* rebuild the effect and start it.
	void SetConstantForce(float p_x, float p_y);
	void SetSpring(float p_coefficient);
	void SetFriction(float p_coefficient);
	void SetJolt(float p_x, float p_y);
	void SetSine(float p_frequency, float p_magnitude);
	void SetRumble(float p_frequency, float p_magnitude, float p_duration);
	void SetSquare(float p_a, float p_b, float p_c);
	int Stop();
	int Release();
	void Start(const Platform::sForce* p_force);

	int m_Pad;
	int m_Slot;
	int m_Created; // the square wave never was: the original asked DirectInput for it with no description
	int m_Playing; // started, not yet stopped
	int m_numAxes; // at most 2
};

// One axis of the joystick state and its range.
class cJoystickAxis {
public:
	cJoystickAxis();
	void Initialise(int* p_value);
	void ExtendRange(); // widen the range on the side the stick rests far towards. UNSURE-NAME
	int SetRange(float p_min, float p_max);
	float GetPosition(); // -1 to 1
	void UpdateRange() { m_Range = m_Max - m_Min; }

	int m_RangeSet;
	int* m_pValue;
	float m_Range;
	float m_Min;
	float m_Max;
};

// VTABLE: LEGORACERS2 0x536e70
class cJoystick : public cInputDevice {
public:
	cJoystick();
	int Initialise(int p_pad);
	void InitialiseAxes();
	void CalibrateAxes(); // on the first non-zero input. UNSURE-NAME
	void ResetForceFeedback();
	void CreateForceEffects();
	void ReleaseForceEffects();
	void SetAutoCentre(int p_flag);

	virtual int UpdateFromHardware(int p_flag);
	virtual int IsButtonDown(unsigned int p_button);
	// FUNCTION: LEGORACERS2 0x4ee050 FOLDED
	virtual float GetButton(int p_button) { return IsButtonDown(p_button) == 1 ? 1.0f : 0.0f; } // inline: folds with the mouse and keyboard copies
	virtual float GetAxisPosition(int p_axis);
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int GetButtonsNum() { return 0; }
	virtual int GetAxesNum();
	virtual void SwitchForceFeedBack(int p_enable);
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int IsDeviceConnected() { return 0; }
	virtual void Shutdown();
	virtual int IsAForceFeedbackDevice();
	virtual void ApplyConstantForce(int p_motor, float p_value);
	virtual void ApplySpring(float p_a);
	virtual void ApplyFriction(float p_a);
	virtual void ApplyJolt(float p_a);
	virtual void ApplySinePeriodic(float p_a, float p_b);
	virtual void ApplySquarePeriodic(float p_a, float p_b, float p_c);
	virtual void ApplyRumble(float p_a, float p_b, float p_c);
	virtual void RemoveAllForces();
	virtual void RemoveConstantForce();
	virtual void RemoveSpring();
	virtual void RemoveFriction();
	virtual void RemoveSinePeriodic();
	virtual void RemoveSquarePeriodic();
	virtual void RemoveJolt();
	virtual void RemoveRumble();

	cForceEffect m_Effects[0x20];  // 0xbc
	cJoystickAxis m_Axes[0x20];    // 0x1d3c
	int m_numAxes;                 // 0x20bc
	int m_numForceAxes;            // 0x20c0
	Platform::sGamepad m_State;    // 0x20c4
	int m_Pad;                     // the platform layer's number
	int m_Initialised;             // 0x2118
	int m_SeenInput;               // 0x211c an axis has read non-zero
	int m_ForceEnabled;            // 0x2120
};

#endif // JOYSTICK_H
