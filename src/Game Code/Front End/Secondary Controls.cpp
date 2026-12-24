#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Secondary Controls.h"

#include "Engine/Core/maths.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Engine/Input/Control Generic.h"
#include "platform/Platform.h" // PORT
#include "port/touch.h"

// ci-ui merge: views of other units forward inline to the real classes.
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Front End/Secondaries.h"


// 0x42af50 (jmp thunk) / 0x42af60: dynamic initialiser of this unit's TWOPI (0x56b954), from
// maths.h. Not annotated.

// Key / button codes (probably DirectInput scan codes: 0xcb left, 0xcd right, 0xc8 up, 0xd0 down,
// 0x1c enter, 0x01 escape, 0x50 / 0x48 / 0x4b / 0x4d keypad) followed by a second table.
// GLOBAL: LEGORACERS2 0x5305e0
const int SecKeyboardMappings[11] = { 0xcb, 0xcd, 0xc8, 0xd0, 0x1c, 0x1, 0x50, 0x48, 0x4b, 0x4d, 0x1 };

// GLOBAL: LEGORACERS2 0x53060c
const int g_inputKeysB[9] = { 0x0, 0x4, 0x5, 0x2, 0x6, 0x7, 0x8, 0x1, 0x3 };

// Enable the devices that exist (the first two joysticks, the keyboard; the mouse is always) and
// give each its controller record and its default bindings: joystick = stick axes plus the buttons
// of g_inputKeysB, keyboard = the arrow keys, enter, escape and keypad keys of SecKeyboardMappings,
// mouse = two axes and 12 buttons.
// FUNCTION: LEGORACERS2 0x42af70
void cSecondaryControls::Initialise()
{
	cSecondaryManager* game = gTheGameManager.pSecondaryManager;
	int device;

	if (gpInputSystem->GetNextDevice(0, tJoystick)) {
		SetControllerActive(tSecControllerJoystick1);
	}
	if (gpInputSystem->GetNextDevice(1, tJoystick)) {
		SetControllerActive(tSecControllerJoystick2);
	}
	if (gpInputSystem->GetNextDevice(0, tKeyboard)) {
		SetControllerActive(tSecControllerKeyboard);
	}
	if (Platform::HasTouchScreen()) { // PORT: a finger is the menus' mouse, which the original has and never switches on
		SetControllerActive(tSecControllerMouse);
	}

	for (device = 0; device < 4; device++) {
		if (IsControllerActive(device)) {
			if (device != tSecControllerMouse) {
				gpControlInterface->AssignControls(game, device, 0, 0);
				gpControlInterface->GetController(game, device, 0, 1)->DoesNotReplay = 1;
			}
			else {
				gpControlInterface->AssignControls(game, tSecControllerMouse, 1, 0);
			}

			switch (device) {
			case tSecControllerJoystick1:
			case tSecControllerJoystick2: {
				cControllerMapper binding;
				binding.m_DeviceType = tJoystick;
				binding.m_DeviceId = device;
				for (int j = 0; j < 11; j++) {
					if (j < 2) {
						binding.m_DestControlType = tDestControlAxis;
						binding.m_TargetIndex = j & 1;
						binding.m_SourceControlType = tSourceControlDigitalAxis;
						binding.m_InputIndex = j & 1;
					}
					else {
						binding.m_DestControlType = tDestControlDigitalButton;
						binding.m_TargetIndex = j - 2;
						binding.m_SourceControlType = tSourceControlDigitalButton;
						binding.m_InputIndex = g_inputKeysB[j - 2];
					}
					gpControlInterface->AddNewMapping(game, device, binding);
				}
				break;
			}
			case tSecControllerKeyboard: {
				Touch::Attach(gpControlInterface->GetController(game, device, 0, 1), Touch::eRole_Menus); // PORT
				cControllerMapper binding;
				binding.m_DeviceType = tKeyboard;
				binding.m_DeviceId = 0;
				binding.m_SourceControlType = tSourceControlDigitalButton;
				for (int j = 0; j < 11; j++) {
					if (j < 4) {
						binding.m_DestControlType = (j & 1) ? tDestControlAxisPositive : tDestControlAxisNegative;
						binding.m_TargetIndex = ((unsigned int) j >> 1) & 1;
						binding.m_InputIndex = SecKeyboardMappings[j];
					}
					else {
						binding.m_DestControlType = tDestControlDigitalButton;
						binding.m_TargetIndex = j - 4;
						binding.m_InputIndex = SecKeyboardMappings[j];
					}
					gpControlInterface->AddNewMapping(game, tSecControllerKeyboard, binding);
				}
				binding.m_DestControlType = tDestControlDigitalButton;
				binding.m_TargetIndex = 9;
				binding.m_InputIndex = 1;
				gpControlInterface->AddNewMapping(game, tSecControllerKeyboard, binding);
				break;
			}
			case tSecControllerMouse: {
				cControllerMapper binding;
				binding.m_DeviceType = tMouse;
				binding.m_DeviceId = 0;
				for (int j = 0; j < 14; j++) {
					if (j < 2) {
						binding.m_DestControlType = tDestControlAxis;
						binding.m_TargetIndex = j;
						binding.m_SourceControlType = tSourceControlAnalogAxis;
						binding.m_InputIndex = j;
					}
					else {
						binding.m_DestControlType = tDestControlDigitalButton;
						binding.m_TargetIndex = j - 2;
						binding.m_SourceControlType = tSourceControlDigitalButton;
						binding.m_InputIndex = j - 2;
					}
					gpControlInterface->AddNewMapping(game, tSecControllerMouse, binding);
				}
				break;
			}
			}
		}
	}
}

// PS2 name (no PC body; return type not attested). Empty on PC, ICF-folded into the shared ret 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cSecondaryControls::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x42b1e0
cSecondaryControls& cSecondaryControls::SetControllerActive(int p_device)
{
	ControllersActive |= 1 << p_device;
	return *this;
}

// FUNCTION: LEGORACERS2 0x42b200 FOLDED
int cSecondaryControls::IsControllerActive(int p_device)
{
	return (ControllersActive & (1 << p_device)) != 0;
}

// FUNCTION: LEGORACERS2 0x42b220
void cSecondaryControls::ReadSecondaryControllerData(int p_mask)
{
	cSecondaryManager* game = gTheGameManager.pSecondaryManager;
	for (int i = 0; i < 4; i++) {
		if ((p_mask & (1 << i)) && IsControllerActive(i)) {
			cControlData raw;
			gpControlInterface->ReadController(game, raw, i, i != tSecControllerMouse);
			ControlData[i].CalculateEdgeValues(raw);
			if (i == tSecControllerMouse) {
				MouseControlData = raw;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x42b2b0
sEdgeControlData* cSecondaryControls::GetEdgeControlData(int p_device)
{
	return &ControlData[p_device];
}

// FUNCTION: LEGORACERS2 0x42b2c0
int cSecondaryControls::AnyControllerActivity()
{
	for (int i = 0; i < 4; i++) {
		if (IsControllerActive(i) && (ControlData[i].EdgeAxesBits != 0 || ControlData[i].EdgeButtons != 0)) {
			return 1;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x42b300
int cSecondaryControls::KeyboardPauseButtonPressed()
{
	if (!IsControllerActive(tSecControllerKeyboard)) {
		return 0;
	}
	ReadSecondaryControllerData(1 << tSecControllerKeyboard);
	char c = ControlData[tSecControllerKeyboard].EdgeButtons;
	if (c & 0x40) {
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x42b330
unsigned int cSecondaryControls::ReadButtons()
{
	unsigned int buttons = 0;
	ReadSecondaryControllerData(-1);
	for (int i = 0; i < 4; i++) {
		if (IsControllerActive(i) && i != tSecControllerMouse) {
			buttons |= ControlData[i].Buttons;
		}
	}
	return buttons;
}

// FUNCTION: LEGORACERS2 0x42b370
int cSecondaryControls::GetPauseButton(eDeviceType p_set)
{
	const int* table = g_inputKeysB;
	int n = 6;
	if (p_set == tKeyboard) {
		table = SecKeyboardMappings;
		n = 10;
	}
	return table[n];
}
