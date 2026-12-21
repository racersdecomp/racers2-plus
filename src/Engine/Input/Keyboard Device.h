#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "Engine/Input/Input Device.h"

#include <string.h>


// Keyboard device (0x1bc bytes, vtable 0x53598c). Unit 0x4ec570 - 0x4ec650 (starts with the maths.h
// initialiser at 0x4ec570 / 0x4ec580); the constructor and the other slots are elsewhere.
// SIZE 0x1bc
// VTABLE: LEGORACERS2 0x53598c
class cKeyboardDevice : public cInputDevice {
public:
	cKeyboardDevice()
	{
		Type = tKeyboard;
		m_Buttons = Platform::eKey_Count;
		strcpy(Name, "Keyboard");
		memset(m_Keys, 0, sizeof(m_Keys));
	}

	int UpdateFromHardware(int p_flag);                // poll
	int IsButtonDown(unsigned int p_key);        // key down
	// FUNCTION: LEGORACERS2 0x4ee050 FOLDED
	float GetButton(int p_button) { return IsButtonDown(p_button) == 1 ? 1.0f : 0.0f; } // folds into 0x4ee050
	// FUNCTION: LEGORACERS2 0x4aeff0
	float GetAxisPosition(int p_axis) { return 0.0f; }

	unsigned char m_Keys[0x100]; // 0xbc by scan code (DirectInput's DIK numbers), 0x80 if down
};

#endif // KEYBOARD_H
