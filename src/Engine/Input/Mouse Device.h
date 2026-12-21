#ifndef MOUSE_H
#define MOUSE_H

#include "Engine/Input/Input Device.h"

#include <string.h>


// Mouse device (0xcc bytes). Unit 0x4ec3d0 - 0x4ec570; the constructor and the rest are in the
// DirectInput unit that follows (0x4ec650 onwards).
// SIZE 0xcc
// VTABLE: LEGORACERS2 0x535928
class cMouseDevice : public cInputDevice {
public:
	cMouseDevice()
	{
		Type = tMouse;
		m_Buttons = 4;
		m_AxisCount = 3;
		strcpy(Name, "Mouse");
		memset(&m_State, 0, sizeof(m_State));
	}

	int UpdateFromHardware(int p_flag);                                // poll
	int IsButtonDown(unsigned int p_button);                     // button down
	// FUNCTION: LEGORACERS2 0x4ee050 FOLDED
	float GetButton(int p_button) { return IsButtonDown(p_button) == 1 ? 1.0f : 0.0f; } // folds into 0x4ee050
	float GetAxisPosition(int p_axis);                             // axis, -1 to 1

	Platform::sMouse m_State; // 0xbc movement since the last poll
};

#endif // MOUSE_H
