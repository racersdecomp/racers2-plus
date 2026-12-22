#include "Engine/Core/Net Play.h"
#include "Engine/Input/Joystick Device.h"
#include "Engine/Core/maths.h"
#include <math.h>
#include <string.h>

// The joystick and its force-feedback effects.
// PORT: the unit drove a DirectInput device; the platform layer has the devices now. The numbers an effect gets are the
// ones the original put into its DIEFFECT.

// cForceEffect's destructor is empty; the original folds it with cSecondaryEffectsManager::Render, whose
// header is included for that pairing.
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "platform/Platform.h"


// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e47d0
cJoystick* g_pFeedbackJoystick;

// FUNCTION: LEGORACERS2 0x4ec670
cForceEffect::cForceEffect()
{
	m_numAxes = 0;
	m_Created = 0;
	m_Playing = 0;
	m_Pad = -1;
	m_Slot = 0;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
cForceEffect::~cForceEffect()
{
}

// FUNCTION: LEGORACERS2 0x4ec680
cForceEffect::cForceEffect(int p_pad, unsigned int p_type, unsigned int p_numAxes)
{
	if (p_numAxes > 2) {
		p_numAxes = 2;
	}

	m_numAxes = p_numAxes;
	m_Playing = 0;
	m_Pad = p_pad;
	m_Slot = p_type;
	m_Created = p_type != tForceEffectSquare;
}

static void ClearForce(Platform::sForce* p_force, Platform::eForceType p_type, int p_numAxes)
{
	memset(p_force, 0, sizeof(*p_force));
	p_force->m_Type = p_type;
	p_force->m_Axes = p_numAxes;
	p_force->m_DurationUs = Platform::eForce_Forever;
}

// The constant force of the two builders below.
static void FillForce(Platform::sForce* p_force, int p_numAxes, float p_x, float p_y)
{
	ClearForce(p_force, Platform::eForce_Constant, p_numAxes);

	if (p_x < -0.99f) {
		p_x = -0.99f;
	}
	else if (p_y > 0.99f) {
		p_x = 0.99f;
	}
	if (p_y < -0.99f) {
		p_y = -0.99f;
	}
	else if (p_y > 0.99f) {
		p_y = 0.99f;
	}

	if (p_numAxes == 1) {
		p_force->m_Magnitude = FloatToInt(p_x * 10000.0f);
		return;
	}
	p_force->m_Magnitude = FloatToInt((float) sqrt(p_y * p_y + p_x * p_x) * 10000.0f);
	p_force->m_Direction[0] = FloatToInt(p_x * 10000.0f);
	p_force->m_Direction[1] = FloatToInt(p_y * 10000.0f);
}

// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4ec820
void FillConstantDescription(Platform::sForce* p_force, int p_numAxes, float p_x, float p_y)
{
	FillForce(p_force, p_numAxes, p_x, p_y);
}

// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4eca50
void FillSpringForceDescription(Platform::sForce* p_force, int p_numAxes, float p_coefficient)
{
	ClearForce(p_force, Platform::eForce_Spring, p_numAxes);
	p_force->m_Coefficient = FloatToInt(p_coefficient * 10000.0f);
}

// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4ecbe0
void FillFrictionForceDescription(Platform::sForce* p_force, int p_numAxes, float p_coefficient)
{
	ClearForce(p_force, Platform::eForce_Friction, p_numAxes);
	p_force->m_Coefficient = FloatToInt(p_coefficient * 10000.0f);
}

// A tenth of a second. (The original filled an envelope and did not attach it.)
// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4ecd70
void FillKnockDescription(Platform::sForce* p_force, int p_numAxes, float p_x, float p_y)
{
	FillForce(p_force, p_numAxes, p_x, p_y);
	p_force->m_DurationUs = 100000;
}

// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4ed030
void FillSineDescription(Platform::sForce* p_force, int p_numAxes, float p_frequency, float p_magnitude)
{
	ClearForce(p_force, Platform::eForce_Sine, p_numAxes);
	if (p_frequency > 300.0f) {
		p_frequency = 300.0f;
	}
	else if (p_frequency < 1.0f) {
		p_frequency = 1.0f;
	}
	{
		// Microseconds to DirectInput, so ten times the period the frequency names: kept.
		float period = (1.0f / p_frequency) * 1000.0f;
		p_force->m_PeriodUs = FloatToInt(period * 10000.0f);
	}
	p_force->m_Magnitude = FloatToInt(p_magnitude * 10000.0f);
}

// The sine for a time. (Its envelope was set when the effect was made, with no time, and never again.)
// UNSURE-NAME (NAME-FIT)
// FUNCTION: LEGORACERS2 0x4ed250
void FillTremorDescription(Platform::sForce* p_force, int p_numAxes, float p_frequency, float p_magnitude,
	float p_duration)
{
	FillSineDescription(p_force, p_numAxes, p_frequency, p_magnitude);
	p_force->m_DurationUs = FloatToInt(p_duration * 1000000.0f);
}

void cForceEffect::Start(const Platform::sForce* p_force)
{
	if (!NetResim()) { // PLUS: a tick run again does not shake the pad again
		Platform::StartForce(m_Pad, m_Slot, p_force);
	}
	m_Playing = 1;
}

// FUNCTION: LEGORACERS2 0x4ed520
void cForceEffect::SetConstantForce(float p_x, float p_y)
{
	if (m_Created) {
		Platform::sForce force;
		FillConstantDescription(&force, m_numAxes, p_x, p_y);
		Start(&force);
	}
}

// FUNCTION: LEGORACERS2 0x4ed580
void cForceEffect::SetSpring(float p_coefficient)
{
	if (m_Created) {
		Platform::sForce force;
		FillSpringForceDescription(&force, m_numAxes, p_coefficient);
		Start(&force);
	}
}

// FUNCTION: LEGORACERS2 0x4ed5e0
void cForceEffect::SetFriction(float p_coefficient)
{
	if (m_Created) {
		Platform::sForce force;
		FillFrictionForceDescription(&force, m_numAxes, p_coefficient);
		Start(&force);
	}
}

// FUNCTION: LEGORACERS2 0x4ed640
void cForceEffect::SetJolt(float p_x, float p_y)
{
	if (m_Created) {
		Platform::sForce force;
		FillKnockDescription(&force, m_numAxes, p_x, p_y);
		Start(&force);
	}
}

// FUNCTION: LEGORACERS2 0x4ed6a0
void cForceEffect::SetSine(float p_frequency, float p_magnitude)
{
	if (m_Created) {
		Platform::sForce force;
		FillSineDescription(&force, m_numAxes, p_frequency, p_magnitude);
		Start(&force);
	}
}

// FUNCTION: LEGORACERS2 0x4ed700
void cForceEffect::SetRumble(float p_frequency, float p_magnitude, float p_duration)
{
	if (m_Created) {
		Platform::sForce force;
		FillTremorDescription(&force, m_numAxes, p_frequency, p_magnitude, p_duration);
		Start(&force);
	}
}

// Never created.
// FUNCTION: LEGORACERS2 0x4ed760
void cForceEffect::SetSquare(float p_a, float p_b, float p_c)
{
}

// FUNCTION: LEGORACERS2 0x4ed7c0
int cForceEffect::Stop()
{
	if (!m_Created || m_Playing == 0) {
		return 0;
	}

	if (!NetResim()) { // PLUS
		Platform::StopForce(m_Pad, m_Slot);
	}
	m_Playing = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4ed810
int cForceEffect::Release()
{
	Stop();
	m_Created = 0;
	m_Pad = -1;
	m_Playing = 0;
	m_numAxes = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4ed850
void cJoystick::Shutdown()
{
	ReleaseForceEffects();
	SetAutoCentre(1);

	m_Initialised = 0;
	m_numAxes = 0;
	m_numForceAxes = 0;
	m_SeenInput = 0;
	m_ForceEnabled = 0;
}

// FUNCTION: LEGORACERS2 0x4ed8c0
cJoystick::cJoystick()
	: m_numAxes(0), m_numForceAxes(0), m_Pad(-1), m_Initialised(0), m_ForceEnabled(0)
{
	Type = tJoystick;
	memset(&m_State, 0, sizeof(m_State));
}

// FUNCTION: LEGORACERS2 0x4ed940
int cJoystick::IsAForceFeedbackDevice()
{
	return 0 < m_numForceAxes;
}

// FUNCTION: LEGORACERS2 0x4ed950
void cJoystick::InitialiseAxes()
{
	m_numAxes = 6;
	for (int i = 0; i < m_numAxes; i++) {
		m_Axes[i].Initialise(&m_State.m_Axes[i]);
	}
}

// FUNCTION: LEGORACERS2 0x4ed9a0
int cJoystick::Initialise(int p_pad)
{
	Platform::sGamepadInfo info;
	Platform::GetGamepadInfo(p_pad, &info);

	Type = tJoystick;
	m_Initialised = 1;
	m_SeenInput = info.m_RangesKnown; // PORT: the first input would double the range of an axis that is already past half
	m_ForceEnabled = 0;
	m_Pad = p_pad;
	m_Serial = info.m_Serial;
	m_Buttons = info.m_Buttons;
	m_AxisCount = info.m_Axes;
	strncpy(Name, info.m_Name, sizeof(Name) - 1);
	Name[sizeof(Name) - 1] = 0;
	m_numForceAxes = info.m_ForceAxes;

	g_pFeedbackJoystick = this;
	InitialiseAxes();
	if (m_numForceAxes) {
		CreateForceEffects();
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4edbf0
cJoystickAxis::cJoystickAxis()
{
	m_RangeSet = 0;
	m_pValue = NULL;
	m_Range = 1.0f;
	m_Min = 0.0f;
	m_Max = 0.0f;
}

// FUNCTION: LEGORACERS2 0x4edc10
void cJoystickAxis::Initialise(int* p_value)
{
	m_pValue = p_value;
	m_RangeSet = SetRange(-255.0f, 255.0f);
}

// FUNCTION: LEGORACERS2 0x4edc50
int cJoystickAxis::SetRange(float p_min, float p_max)
{
	m_Min = p_min;
	m_Max = p_max;
	m_RangeSet = 1;
	UpdateRange();
	return m_RangeSet;
}

// FUNCTION: LEGORACERS2 0x4edcf0
float cJoystickAxis::GetPosition()
{
	if (m_RangeSet == 0) {
		return 0.0f;
	}

	float pos = ((float) *m_pValue - m_Min) / m_Range;
	return (pos + pos) - 1.0f;
}

// FUNCTION: LEGORACERS2 0x4edd50
int cJoystick::UpdateFromHardware(int p_flag)
{
	// PLUS: another device in this one's place (a dock, a sleep, another pad)
	Platform::sGamepadInfo info;
	Platform::GetGamepadInfo(m_Pad, &info);
	if (info.m_Serial != m_Serial) {
		int enabled = m_ForceEnabled;
		Initialise(m_Pad);
		m_ForceEnabled = enabled;
	}
	Platform::ReadGamepad(m_Pad, &m_State);
	CalibrateAxes();
	return 1;
}

// FUNCTION: LEGORACERS2 0x4edec0
void cJoystick::RemoveAllForces()
{
	for (int i = 0; i < 7; i++) {
		m_Effects[i].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4edee0
void cJoystick::SwitchForceFeedBack(int p_enable)
{
	if (p_enable == 0) {
		m_ForceEnabled = 0;
		RemoveAllForces();
	}
	else {
		m_ForceEnabled = 1;
	}
}

// FUNCTION: LEGORACERS2 0x4edf10
int cJoystick::GetAxesNum()
{
	return m_numAxes;
}

// FUNCTION: LEGORACERS2 0x4edf20
void cJoystick::CalibrateAxes()
{
	if (m_SeenInput == 0) {
		const int* axes = m_State.m_Axes;
		if (axes[0] | axes[1] | axes[2] | axes[3] | axes[4] | axes[5]) {
			m_SeenInput = 1;
			if (m_AxisCount > 2) {
				if (m_numAxes > 1) {
					int i = 1;
					do {
						m_Axes[i].ExtendRange();
						i++;
					} while (i < m_numAxes);
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4edfc0
void cJoystickAxis::ExtendRange()
{
	if (m_RangeSet != 0) {
		float pos = ((float) *m_pValue - m_Min) / m_Range;
		pos = (pos + pos) - 1.0f;
		if (pos > 0.5f) {
			float max = m_Max;
			m_Max = max + m_Range;
			m_Range = m_Max - m_Min;
		}
		else if (pos < -0.5f) {
			m_Min = m_Min - m_Range;
			m_Range = m_Max - m_Min;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4ee020
int cJoystick::IsButtonDown(unsigned int p_button)
{
	if (p_button >= (unsigned int) m_Buttons) {
		return 0;
	}

	return m_State.m_Buttons[p_button] != 0;
}

// FUNCTION: LEGORACERS2 0x4ee050 FOLDED
float cJoystick::GetButton(int p_button)
{
	return IsButtonDown(p_button) == 1 ? 1.0f : 0.0f;
}

// FUNCTION: LEGORACERS2 0x4ee080
float cJoystick::GetAxisPosition(int p_axis)
{
	if (p_axis < m_numAxes && p_axis >= 0) {
		return m_Axes[p_axis].GetPosition();
	}

	return 0.0f;
}

// FUNCTION: LEGORACERS2 0x4ee160
void cJoystick::ResetForceFeedback()
{
	Platform::StopAllForces(m_Pad);
}

// FUNCTION: LEGORACERS2 0x4ee190
void cJoystick::CreateForceEffects()
{
	ResetForceFeedback();

	for (int i = tForceEffectConstant; i <= tForceEffectRumble; i++) {
		m_Effects[i] = cForceEffect(m_Pad, i, m_numForceAxes);
	}

	SetAutoCentre(0);
}

// FUNCTION: LEGORACERS2 0x4ee3d0
void cJoystick::ApplyConstantForce(int p_motor, float p_value)
{
	if (m_ForceEnabled) {
		switch (p_motor) {
		case 0:
			if (m_numAxes > 0) {
				m_Effects[tForceEffectConstant].SetConstantForce(p_value, 0);
			}
			break;
		case 1:
			if (m_numAxes > 1) {
				m_Effects[tForceEffectConstant].SetConstantForce(0, p_value);
			}
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4ee430
void cJoystick::ApplySpring(float p_coefficient)
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectSpring].SetSpring(p_coefficient);
	}
}

// FUNCTION: LEGORACERS2 0x4ee450
void cJoystick::ApplyFriction(float p_coefficient)
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectFriction].SetFriction(p_coefficient);
	}
}

// FUNCTION: LEGORACERS2 0x4ee470
void cJoystick::ApplySinePeriodic(float p_frequency, float p_magnitude)
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectSine].SetSine(p_frequency, p_magnitude);
	}
}

// FUNCTION: LEGORACERS2 0x4ee4a0
void cJoystick::ApplyJolt(float p_strength)
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectJolt].SetJolt(p_strength, p_strength);
	}
}

// FUNCTION: LEGORACERS2 0x4ee4c0
void cJoystick::ApplySquarePeriodic(float p_a, float p_b, float p_c)
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectSquare].SetSquare(p_a, p_b, p_c);
	}
}

// FUNCTION: LEGORACERS2 0x4ee4f0
void cJoystick::ApplyRumble(float p_frequency, float p_magnitude, float p_duration)
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectRumble].SetRumble(p_frequency, p_magnitude, p_duration);
	}
}

// FUNCTION: LEGORACERS2 0x4ee520
void cJoystick::RemoveConstantForce()
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectConstant].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4ee540
void cJoystick::RemoveRumble()
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectRumble].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4ee560
void cJoystick::RemoveSpring()
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectSpring].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4ee580
void cJoystick::RemoveFriction()
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectFriction].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4ee5a0
void cJoystick::RemoveSinePeriodic()
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectSine].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4ee5c0
void cJoystick::RemoveSquarePeriodic()
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectSquare].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4ee5e0
void cJoystick::RemoveJolt()
{
	if (m_ForceEnabled) {
		m_Effects[tForceEffectJolt].Stop();
	}
}

// FUNCTION: LEGORACERS2 0x4ee600
void cJoystick::ReleaseForceEffects()
{
	for (int i = 0; i < 7; i++) {
		m_Effects[i].Release();
	}

	ResetForceFeedback();
}

// FUNCTION: LEGORACERS2 0x4ee660
void cJoystick::SetAutoCentre(int p_flag)
{
	Platform::SetAutoCentre(m_Pad, p_flag);
}
