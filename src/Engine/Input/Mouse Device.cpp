#include "Engine/Input/Mouse Device.h"

#include "Engine/Core/maths.h"

// GLOBAL: LEGORACERS2 0x536e5c
const float g_mouseScale = 0.015686275f;

// FUNCTION: LEGORACERS2 0x4ec470
int cMouseDevice::UpdateFromHardware(int p_flag)
{
	Platform::ReadMouse(&m_State); // PORT: was DirectInput's GetDeviceState
	return 1;
}

// FUNCTION: LEGORACERS2 0x4ec4d0
int cMouseDevice::IsButtonDown(unsigned int p_button)
{
	if (p_button >= (unsigned int) m_Buttons) {
		return 0;
	}

	return m_State.m_Buttons[p_button] != 0;
}

// FUNCTION: LEGORACERS2 0x4ee050 FOLDED
float cMouseDevice::GetButton(int p_button)
{
	return IsButtonDown(p_button) == 1 ? 1.0f : 0.0f;
}

// FUNCTION: LEGORACERS2 0x4ec500
float cMouseDevice::GetAxisPosition(int p_axis)
{
	float value = 0.0f;

	switch (p_axis) {
	case 0:
		value = m_State.m_X * g_mouseScale;
		break;
	case 1:
		value = m_State.m_Y * g_mouseScale;
		break;
	case 2:
		value = m_State.m_Wheel * g_mouseScale;
		break;
	}

	if (value < -1.0f) {
		value = -1.0f;
	}
	else if (value > 1.0f) {
		value = 1.0f;
	}

	return value;
}
