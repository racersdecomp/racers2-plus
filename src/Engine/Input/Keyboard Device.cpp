#include "Engine/Input/Keyboard Device.h"

#include "Engine/Core/maths.h"

// FUNCTION: LEGORACERS2 0x4ec590
int cKeyboardDevice::UpdateFromHardware(int p_flag)
{
	Platform::ReadKeyboard(m_Keys); // PORT: was DirectInput's GetDeviceState
	return 1;
}

// FUNCTION: LEGORACERS2 0x4ec630
int cKeyboardDevice::IsButtonDown(unsigned int p_key)
{
	return m_Keys[p_key] >> 7;
}
