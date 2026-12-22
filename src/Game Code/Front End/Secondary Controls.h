#ifndef INPUTSTATE_H
#define INPUTSTATE_H

#include "Engine/Input/Input Device.h"

// Input device state (0x42af50 - 0x42b3a0). Four devices (0 - 3); each has a 16 byte record at
// 0x04 + 0x10 * device. Names are guesses.

// Raw input of one device as delivered by the platform layer (a mouse, or a pad's buttons and stick).
// SIZE 0x04
// PS2 cControlData (HighButtons, LowButtons, Axis[2]; Control Generic.cpp). ClearData is a header inline (PS2
// multidef; PS2 body = this SetAxis loop + the two button stores); its PC out-of-line copy 0x427470 has SetAxis
// inlined and folded (one word store). Every record is cleared by its ctor -> ClearData (cLegoRacer's records before
// its vptr store, the network packet after its type). The AI object ctors call 0x427470; the bonus AI ctor (no
// member ctor sites of its own, larger nested share) expands ClearData and calls SetAxis.
// SetAxis's inline body is in this header for every unit (PS2: every file that calls it emitted its own multidef
// copy, Camera.cpp included). The original still CALLS 0x448750 from FlyCamera, the network packet and cLegoRacer's
// UpdateObject, because of those callers' own inline sites (cControlData accessors, sDpnPlayer ring members,
// checkpoint progress accessors and the cLegoRacer countdown).
class cControlData {
public:
	cControlData() { ClearData(); }
	// No user-declared dtor (`~cControlData() {}` adds a site per record and flips 0x497300 / 0x4c8030 /
	// 0x408850 / 0x42b220 / 0x4f4600 to calls; ReadController's static NullData stays at 100 without it).

	void SetAxis(int p_index, float p_value);
	// Button p_index on when p_value >= 0.5 (bits 0 - 7 in m_buttons[1], 8 - 15 in m_buttons[0]). UNSURE-NAME
	void SetButton(int p_index, float p_value)
	{
		if (p_index <= 7) {
			if (p_value < 0.5f) {
				m_Buttons[1] &= ~(unsigned char) (1 << p_index);
			}
			else {
				m_Buttons[1] |= (unsigned char) (1 << p_index);
			}
		}
		else {
			if (p_value < 0.5f) {
				m_Buttons[0] &= ~(unsigned char) (1 << (p_index - 8));
			}
			else {
				m_Buttons[0] |= (unsigned char) (1 << (p_index - 8));
			}
		}
	}
	// Axis as a float in [-1, 1] and one bit of the low button byte (cln2). PS2 FlyCamera scales the axis in two
	// steps (* 1/127, then * 1/64: the axis read, then the turn rate); VC6 folds the pair into the PC's single
	// 1/8128 constant. In FlyCamera these 4 calls are the inline sites after its record that make it call SetAxis
	// like the original.
	float GetAxis(int p_index) const { return m_D[p_index] * (1.0f / 127.0f); }
	int GetLowButton(int p_bit) const { return (m_Buttons[1] >> p_bit) & 1; }
	// FUNCTION: LEGORACERS2 0x427470
	void ClearData()
	{
		for (int i = 0; i < 2; i++) {
			SetAxis(i, 0.0f);
		}
		m_Buttons[0] = 0;
		m_Buttons[1] = 0;
	}

	// One-bit setters of the low button byte, used by the AI controllers that write their output into this record
	// (separate one-bit stores - a direct bitfield assignment list would merge into one
	// read-modify-write). UNSURE-NAME
	void SetBit0(int p_v)
	{
		if (p_v) {
			m_Bit0 = 1;
		}
		else {
			m_Bit0 = 0;
		}
	}
	void SetBit1(int p_v)
	{
		if (p_v) {
			m_Bit1 = 1;
		}
		else {
			m_Bit1 = 0;
		}
	}
	void SetBit2(int p_v)
	{
		if (p_v) {
			m_Bit2 = 1;
		}
		else {
			m_Bit2 = 0;
		}
	}
	void SetBit3(int p_v)
	{
		if (p_v) {
			m_Bit3 = 1;
		}
		else {
			m_Bit3 = 0;
		}
	}
	void SetBit4(int p_v)
	{
		if (p_v) {
			m_Bit4 = 1;
		}
		else {
			m_Bit4 = 0;
		}
	}

	union {
		unsigned char m_Buttons[2]; // 0x00 high byte first (PS2 HighButtons, LowButtons)
		struct {
			unsigned char : 8;
			unsigned char m_Bit0 : 1; // 0x01 low button bits written by the AI
			unsigned char m_Bit1 : 1;
			unsigned char m_Bit2 : 1;
			unsigned char m_Bit3 : 1;
			unsigned char m_Bit4 : 1;
		};
	};
	union {
		short m_Axes;           // 0x02
		signed char m_D[2];     // 0x02 dx, dy
	};
};

// FUNCTION: LEGORACERS2 0x448750
inline void cControlData::SetAxis(int p_index, float p_value)
{
	if (p_value < -1.0f) {
		p_value = -1.0f;
	}
	else if (p_value > 1.0f) {
		p_value = 1.0f;
	}
	m_D[p_index] = (signed char) (int) (p_value * 127.0f);
}

// SIZE 0x10. The methods are in the engine (0x4b92b0, 0x4b9370), not decompiled. PS2 DWARF (int fields): Buttons, EdgeButtons,
// AxesBits, EdgeAxesBits. Also cLegoRacer's records at 0xb4 / 0xc8.
struct sEdgeControlData {
	sEdgeControlData() { Buttons = EdgeButtons = AxesBits = EdgeAxesBits = 0; }
	// Zeroes the record from the last field down (cLegoRacer::InitialiseObject / UpdateObject; the PS2 constructor
	// stores 0xc0 .. 0xb4 in the same order). UNSURE-NAME
	void Clear()
	{
		EdgeAxesBits = 0;
		AxesBits = 0;
		EdgeButtons = 0;
		Buttons = 0;
	}

	void CalculateEdgeValues(cControlData& p_raw);       // update from the raw input
	void MergeControlData(const sEdgeControlData& p_other); // or the other record in

	int Buttons;      // 0x00
	int EdgeButtons;      // 0x04 newly pressed buttons
	int AxesBits;        // 0x08 bits 0 / 1: x < / > 0, 2 / 3: y < / > 0
	int EdgeAxesBits; // 0x0c
};

// The four controller slots of cSecondaryControls (Initialise enables them and gives each its bindings).
// UNSURE-NAME (names from the devices the slots are bound to).
enum eSecondaryController {
	tSecControllerJoystick1 = 0,
	tSecControllerJoystick2 = 1,
	tSecControllerKeyboard = 2,
	tSecControllerMouse = 3
};

class cSecondaryControls {
public:
	void ShutDown(); // PS2 name (no PC body; return type not attested)
	// Inline in the original (expanded in cSecondaryManager::InitialiseObject 0x4270a0): clears the mask, the four
	// records (their constructors, in the array construction loop), then the raw mouse input.
	cSecondaryControls() : ControllersActive(0) {}
	void Initialise();                        // 0x42af70 (608 bytes): sets up the devices; not decompiled
	cSecondaryControls& SetControllerActive(int p_device);    // enable a device
	int IsControllerActive(int p_device);             // is a device enabled
	void ReadSecondaryControllerData(int p_mask);              // poll the devices in the mask
	sEdgeControlData* GetEdgeControlData(int p_device);
	int AnyControllerActivity();                         // any input from an enabled device
	int KeyboardPauseButtonPressed();                         // bit 6 of device 2's pressed buttons after polling
	unsigned int ReadButtons();                // buttons of the devices 0 - 2 ored
	int GetPauseButton(eDeviceType p_set);     // a count from one of two key tables

	unsigned int ControllersActive; // 0x00 bit mask of enabled devices
	sEdgeControlData ControlData[4]; // 0x04
	cControlData MouseControlData;                // 0x44 raw input of device 3 (the mouse)
};

#endif // INPUTSTATE_H
