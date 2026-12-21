#include "Engine/Core/maths.h"

#include "Engine/Input/PC Inputs.h"
#include "Engine/Input/Keyboard Device.h"
#include "Engine/Input/Mouse Device.h"
#include "Engine/Input/Joystick Device.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Windows/Window Setup.h"
#include "platform/Platform.h"

#include <string.h>

#pragma comment(lib, "dinput8.lib")
#pragma comment(lib, "dxguid.lib")

// LIBRARY data of dinput8/dxguid, named so reccmp pairs the original's copies.
// GLOBAL: LEGORACERS2 0x538478
// IID_IDirectInput8A

// GLOBAL: LEGORACERS2 0x5383c8
// GUID_SysKeyboard

// GLOBAL: LEGORACERS2 0x53abfc
// c_dfDIKeyboard

// GLOBAL: LEGORACERS2 0x5383d8
// GUID_SysMouse

// GLOBAL: LEGORACERS2 0x53a9f4
// c_dfDIMouse

// Its initialiser is 0x4aecd0 / 0x4aece0 (the inline constructor), after this unit's 2 pi pair and before 0x4aed00.
// UNSURE-NAME: PS2-style name of the object gpInputSystem points at
// GLOBAL: LEGORACERS2 0x653080
cInputManager gInputSystem;

// UNSURE-NAME: PS2-style (g prefix) form of its DirectInput role
// GLOBAL: LEGORACERS2 0x653114
HRESULT gDirectInputResult;

// DirectInput result check: 1 on success; on failure reads the device's force feedback state.
// p_what is unused.
// FUNCTION: LEGORACERS2 0x4aed00
int CheckDirectInputResult(LPDIRECTINPUTDEVICE8 p_device, HRESULT p_result, const char* p_what)
{
	if (p_result == 0) {
		return 1;
	}

	if (p_device) {
		p_device->GetForceFeedbackState((LPDWORD) &p_result);
	}
	return 0;
}

// Initialise DirectInput: create the DirectInput 8 object, the keyboard and the mouse (both added
// to the device list and set up in exclusive-free "foreground / non-exclusive" mode), enumerate the
// joysticks (cJoystick objects are added by the enumeration callback) and acquire everything.
// FUNCTION: LEGORACERS2 0x4aed30
int cInputManager::Initialise()
{
	Platform::RaiseWindow();
	gDirectInputResult = DirectInput8Create(g_appState.m_HInstance, DIRECTINPUT_VERSION, IID_IDirectInput8A, (void**) &m_DirectInput, NULL);
	if (gDirectInputResult != 0) {
		return 0;
	}

	m_pKeyboard = new cKeyboardDevice;
	LPDIRECTINPUTDEVICE8 device;
	gDirectInputResult = m_DirectInput->CreateDevice(GUID_SysKeyboard, &device, NULL);
	m_pKeyboard->Device = device;
	CheckDirectInputResult(device, gDirectInputResult, "CreateDevice");
	gDirectInputResult = m_pKeyboard->Device->SetCooperativeLevel(g_appState.m_Hwnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
	CheckDirectInputResult(device, gDirectInputResult, "IDirectInputDevice8_SetCooperativeLevel");
	gDirectInputResult = m_pKeyboard->Device->SetDataFormat(&c_dfDIKeyboard);
	CheckDirectInputResult(device, gDirectInputResult, "IDirectInputDevice8_SetDataFormat");
	AddDevice(m_pKeyboard);

	m_pMouse = new cMouseDevice;
	gDirectInputResult = m_DirectInput->CreateDevice(GUID_SysMouse, &device, NULL);
	m_pMouse->Device = device;
	CheckDirectInputResult(device, gDirectInputResult, "SetDeviceObject");
	gDirectInputResult = m_pMouse->Device->SetCooperativeLevel(g_appState.m_Hwnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
	CheckDirectInputResult(device, gDirectInputResult, "IDirectInputDevice8_SetCooperativeLevel");
	gDirectInputResult = m_pMouse->Device->SetDataFormat(&c_dfDIMouse);
	CheckDirectInputResult(device, gDirectInputResult, "IDirectInputDevice8_SetDataFormat");
	AddDevice(m_pMouse);

	gDirectInputResult = m_pMouse->Device->EnumObjects(EnumMouseObjectsCallback, m_pMouse, DIDFT_ALL);
	CheckDirectInputResult(device, gDirectInputResult, "IDirectInputDevice8_EnumObjects");
	gDirectInputResult = m_DirectInput->EnumDevices(DI8DEVCLASS_GAMECTRL, EnumJoysticksCallback, NULL, DIEDFL_ATTACHEDONLY);
	CheckDirectInputResult(device, gDirectInputResult, "IDirectInput_EnumDevices");

	m_pKeyboard->Used = 1;
	m_pMouse->Used = 1;

	int i = 0;
	cInputDevice* pad = gpInputSystem->GetNextDevice(0, tJoystick);
	while (pad != 0) {
		pad->Used = 1;
		i++;
		pad = gpInputSystem->GetNextDevice(i, tJoystick);
	}

	AcquireDevices();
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

	m_DirectInput->Release();
}

// FUNCTION: LEGORACERS2 0x4af090
void cInputManager::AddDevice(cInputDevice* p_device)
{
	DIDEVCAPS* caps = &p_device->Caps;
	__asm {
		mov edx, 0x2c
		mov ecx, 0
		and ecx, 0xff
		mov eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		mov ecx, edx
		mov edi, caps
		shr ecx, 2
		jecxz dwords_done
		rep stosd
	dwords_done:
		mov ecx, edx
		and ecx, 3
		je bytes_done
		rep stosb
	bytes_done:
	}
	caps->dwSize = sizeof(DIDEVCAPS);

	gDirectInputResult = p_device->Device->GetCapabilities(caps);
	CheckDirectInputResult(p_device->Device, gDirectInputResult, "IDirectInputDevice8_GetCapabilities");
	p_device->ReadProductName();

	m_Devices[m_numDevices] = p_device;
	m_numDevices++;
}

// FUNCTION: LEGORACERS2 0x4af130
void cInputManager::AcquireDevices()
{
	for (unsigned int i = 0; i < m_numDevices; i++) {
		if (m_Devices[i]->Used) {
			gDirectInputResult = m_Devices[i]->Device->Acquire();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4af170
void cInputManager::Update()
{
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

// FUNCTION: LEGORACERS2 0x4af1e0
void cInputDevice::ReadProductName()
{
	DIDEVICEINSTANCE info;
	DIDEVICEINSTANCE* p = &info;
	__asm {
		mov edx, 0x244
		mov ecx, 0
		and ecx, 0xff
		mov eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		shl ecx, 8
		or eax, ecx
		mov ecx, edx
		mov edi, p
		shr ecx, 2
		jecxz dwords_done
		rep stosd
	dwords_done:
		mov ecx, edx
		and ecx, 3
		je bytes_done
		rep stosb
	bytes_done:
	}
	info.dwSize = sizeof(DIDEVICEINSTANCE);

	if (Device->GetDeviceInfo(&info) == DI_OK) {
		strcpy(Name, info.tszProductName);
	}
	else {
		Name[0] = '\0';
	}
}

// GLOBAL: LEGORACERS2 0x549e80
cInputManager* gpInputSystem = &gInputSystem;
