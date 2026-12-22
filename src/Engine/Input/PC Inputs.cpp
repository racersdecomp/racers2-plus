#include "Engine/Core/maths.h"

#include "Engine/Input/Keyboard Device.h"
#include "Engine/Input/Mouse Device.h"
#include "Engine/Input/Joystick Device.h"
#include "Engine/Input/Control Generic.h"
#include "platform/Platform.h"

#include <new>
#include <stdlib.h>

// PORT: the unit was DirectInput's; the devices now come from the platform layer.

// Its initialiser is 0x4aecd0 / 0x4aece0 (the inline constructor), after this unit's 2 pi pair and before 0x4aed00.
// UNSURE-NAME: PS2-style name of the object gpInputSystem points at
// GLOBAL: LEGORACERS2 0x653080
cInputManager gInputSystem;

// The keyboard, the mouse and the joysticks present now.
// FUNCTION: LEGORACERS2 0x4aed30
int cInputManager::Initialise()
{
	Platform::RaiseWindow();

	m_pKeyboard = new cKeyboardDevice;
	AddDevice(m_pKeyboard);

	m_pMouse = new cMouseDevice;
	AddDevice(m_pMouse);

	int count = Platform::GamepadCount();
	for (int pad = 0; pad < count; pad++) {
		cJoystick* joystick = new cJoystick();
		if (joystick->Initialise(pad) == 1) {
			AddDevice(joystick);
		}
		else {
			delete joystick;
		}
	}

	m_pKeyboard->Used = 1;
	m_pMouse->Used = 1;

	int i = 0;
	cInputDevice* pad = gpInputSystem->GetNextDevice(0, tJoystick);
	while (pad != 0) {
		pad->Used = 1;
		i++;
		pad = gpInputSystem->GetNextDevice(i, tJoystick);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4af000
int cInputManager::SwitchAllForceFeedback(int p_time)
{
	for (int i = 0; i < m_numDevices; i++) {
		if (m_Devices[i]->IsAForceFeedbackDevice()) {
			m_Devices[i]->SwitchForceFeedBack(p_time);
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4af050
void cInputManager::Shutdown()
{
	for (unsigned int i = 0; i < m_numDevices; i++) {
		m_Devices[i]->Shutdown();
		delete m_Devices[i];
	}
}

// FUNCTION: LEGORACERS2 0x4af090
void cInputManager::AddDevice(cInputDevice* p_device)
{
	m_Devices[m_numDevices] = p_device;
	m_numDevices++;
}

// FUNCTION: LEGORACERS2 0x4af170
void cInputManager::Update()
{
	// PORT: a pad plugged in since the game started joins them; the original looks once.
	int joysticks = 0;
	while (GetNextDevice(joysticks, tJoystick)) {
		joysticks++;
	}
	for (int count = Platform::GamepadCount(); joysticks < count && m_numDevices < 0x20; joysticks++) {
		// malloc: this may be the timer's thread, and the game's heap ends the game when two threads meet in it
		cJoystick* joystick = new (malloc(sizeof(cJoystick))) cJoystick();
		joystick->Initialise(joysticks);
		joystick->Used = 1;
		AddDevice(joystick);
	}

	for (unsigned int i = 0; i < m_numDevices; i++) {
		if (m_Devices[i]->Used) {
			m_Devices[i]->UpdateFromHardware(1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4af1a0
cInputDevice* cInputManager::GetNextDevice(int p_index, eDeviceType p_type)
{
	int n = 0;
	for (unsigned int i = 0; i < m_numDevices; i++) {
		if (m_Devices[i]->Type == p_type) {
			if (n == p_index) {
				return m_Devices[i];
			}
			n++;
		}
	}

	return NULL;
}

// GLOBAL: LEGORACERS2 0x549e80
cInputManager* gpInputSystem = &gInputSystem;
