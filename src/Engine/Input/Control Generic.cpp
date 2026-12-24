#include "Engine/Input/Control Generic.h"

#include <math.h>
#include "Engine/Core/File Support.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Networking/Network.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Engine/Core/Timing.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "port/input.h" // PLUS
#include "port/touch.h" // PORT

#include <stddef.h>

// match-only GUARD-PAD (rules D35, D37): 7 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06;
};

// LIBRARY: LEGORACERS2 0x51a038
// __ftol

// 0x4b7b60 / 0x4b7b70: dynamic initialiser of this unit's copy of TWOPI (0x679d38, maths.h).

// FUNCTION: LEGORACERS2 0x4b7b80
cController::cController(int p_record)
	: ValidForSaving(1), pUser(NULL), UserID(0), pData(NULL), NumMappings(0)
{
	pInputDevice = NULL;
	m_PlusUser = -1; // PLUS
	m_PlusGeneration = 0;
	m_HighInputFrame = -1;
	RecordData = p_record;
	DoesNotReplay = p_record == 0;
	IsRemote = 0;

	if (p_record) {
		pData = (cControlData*) cMemorySystem::GetMemorySys()->GetMemory(0x10000, "Controller Data");
	}
}

// FUNCTION: LEGORACERS2 0x4b7c20
cController::~cController()
{
	if (pData) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(pData);
	}

	pData = NULL;
}

// Empty on PC (cControlInterface::Restart calls it on every record).
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cController::ResetBuffer()
{
}

// FUNCTION: LEGORACERS2 0x4b7c50
void cControlInterface::Initialise(unsigned int p_rate, unsigned int p_ticksPerFrame)
{
	m_TicksPerFrame = p_ticksPerFrame;
	m_Rate = p_rate;
	m_FrameOffset = 0;
	InitialiseThread();
}

// FUNCTION: LEGORACERS2 0x4b7c70
int cControlInterface::Restart(int p_keep)
{
	Platform::sLock* token = LockControlInterface();
	while (!token) {
		token = LockControlInterface();
	}

	m_Paused = 0;
	m_PausedTicks = 0;
	m_PausedTime.m_Sec = 0;
	m_PausedTime.m_Usec = 0;
	m_PhysicsTick = 0;

	int i;
	for (i = 0; i < m_numRecords; i++) {
		if (p_keep == 1 || m_Records[i]->DoesNotReplay == 1) {
			m_Records[i]->RecordData = 0;
		}
		else {
			m_Records[i]->RecordData = 1;
		}

		m_Records[i]->ResetBuffer();
		m_Records[i]->ValidForSaving = 1;
	}

	if (p_keep == 0) {
		m_Frame = -1;
		for (i = 0; i < m_numRecords; i++) {
			m_Records[i]->m_HighInputFrame = -1;
		}
	}

	UnlockControlInterface(token);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4b7d40
void cControlInterface::Shutdown()
{
	ShutdownThread();

	for (int i = m_numRecords - 1; i >= 0; i--) {
		cController* record = m_Records[i];
		if (record) {
			delete record;
		}

		m_Records[i] = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x4b7d80
void cController::AssignObject(void* p_owner, int p_device, int p_unused)
{
	pUser = p_owner;
	UserID = p_device;
}

// FUNCTION: LEGORACERS2 0x4b7da0
void cController::AddNewMapping(const cControllerMapper& p_binding)
{
	ControlMappings[NumMappings] = p_binding;
	NumMappings++;
}

// STAND-IN, size fitted: PS2 cController::ChangeMapping is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 10 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cController::ChangeMapping(int p_index, const cControllerMapper& p_mapper)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++;
}

// FUNCTION: LEGORACERS2 0x4b7dd0
cInputDevice* cController::GetRealDevice()
{
	if (m_PlusUser >= 0) { // PLUS: asked for by the rumble only
		return Input::Pads(m_PlusUser);
	}
	if (NumMappings == 0) {
		return NULL;
	}

	cControllerMapper* binding = GetMapping(0);
	if (pInputDevice) {
		return pInputDevice;
	}

	switch (binding->m_DeviceType) {
	case tKeyboard:
		return gpControlInterface->m_pKeyboard;
	case tMouse:
		return gpControlInterface->m_pMouse;
	case tJoystick:
		return gpInputSystem->GetNextDevice(binding->m_DeviceId, tJoystick);
	}

	return NULL;
}

// FUNCTION: LEGORACERS2 0x4b7e30
cControllerMapper* cController::GetMapping(unsigned int p_index)
{
	return &ControlMappings[p_index];
}

// FUNCTION: LEGORACERS2 0x4b7e40
const cControlData* cController::GetData(unsigned int p_frame)
{
	if (p_frame > m_HighInputFrame) {
		static const cControlData NullData; // PS2 name; const there (.rodata NullData$537)
		return &NullData;
	}

	return &pData[p_frame & 0x3fff];
}

// 0x4b7ea0: compiler-generated destructor thunk for NullData, registered with atexit.

// FUNCTION: LEGORACERS2 0x4b7eb0
const cControlData* cController::GetLastUsedData()
{
	if (pData == NULL)
		return &CurrentData;

	static cControlData NullData; // PS2 name; not const there (.sbss NullData$555)
	if (m_HighInputFrame == -1) {
		return &NullData;
	}

	return GetData(m_HighInputFrame);
}

// 0x4b7f10: compiler-generated destructor thunk for NullData, registered with atexit.

// FUNCTION: LEGORACERS2 0x4b7f20
void cController::AddNewData(const cControlData* p_state, unsigned int p_from, unsigned int p_to)
{
	for (; p_from <= p_to; p_from++) {
		pData[p_from & 0x3fff] = *p_state;
	}

	if (p_to >= 0x4000) {
		ValidForSaving = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4b7f60
cController* cControlInterface::GetController(cObject* p_owner, int p_device, int p_create, int p_record)
{
	int i;
	for (i = 0; i < m_numRecords; i++) {
		if (m_Records[i]->pUser == p_owner && m_Records[i]->UserID == p_device) {
			return m_Records[i];
		}
	}

	if (!p_create) {
		return NULL;
	}

	if (i >= 12) {
		return m_Records[0];
	}

	m_Records[m_numRecords] = new cController(p_record);
	m_Records[m_numRecords]->AssignObject(p_owner, p_device, 0);
	return m_Records[m_numRecords++];
}

// STAND-IN, size fitted: PS2 cController::WrapBuffer is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cController::WrapBuffer()
{
	m_HighInputFrame &= 0x3fff;
	ValidForSaving = 0;
}

// FUNCTION: LEGORACERS2 0x4b8010
void cControlInterface::ReassignController(cObject* p_owner, cObject* p_newOwner, int p_device, int p_newDevice)
{
	GetController(p_owner, p_device, 0, 1)->AssignObject(p_newOwner, p_newDevice, 1);
}

// STAND-IN, size fitted: PS2 cControlInterface::ChangeMapping is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cControlInterface::ChangeMapping(cObject* p_object, int p_a, int p_b, const cControllerMapper& p_mapper)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x4b8040
void cControlInterface::AssignControls(cObject* p_owner, int p_device, int p_record, int p_defaults)
{
	GetController(p_owner, p_device, 1, p_record)->pInputDevice = NULL;

	if (p_defaults) {
		cControllerMapper buttons[12];
		cControllerMapper axes[2];
		int i;

		if (gpInputSystem->GetNextDevice(p_device, tJoystick)) {
			for (i = 0; i < 2; i++) {
				axes[i].m_DestControlType = tDestControlAxis;
				axes[i].m_TargetIndex = i & 1;
				axes[i].m_DeviceType = tJoystick;
				axes[i].m_DeviceId = p_device;
				axes[i].m_SourceControlType = tSourceControlDigitalAxis;
				axes[i].m_InputIndex = i & 1;
			}

			for (i = 0; i < 12; i++) {
				buttons[i].m_DestControlType = tDestControlDigitalButton;
				buttons[i].m_TargetIndex = i;
				buttons[i].m_DeviceType = tJoystick;
				buttons[i].m_DeviceId = p_device;
				buttons[i].m_SourceControlType = tSourceControlDigitalButton;
				buttons[i].m_InputIndex = i;
			}
		}
		else {
			unsigned char axisKeys[2] = {0x2c, 0x2d};
			unsigned char buttonKeys[12] = {0x27, 0x28, 0x34, 2, 3, 4};

			for (i = 0; i < 2; i++) {
				axes[i].m_DestControlType = (i & 1) ? tDestControlAxisPositive : tDestControlAxisNegative;
				axes[i].m_TargetIndex = 0;
				axes[i].m_DeviceType = tKeyboard;
				axes[i].m_DeviceId = 0;
				axes[i].m_SourceControlType = tSourceControlDigitalButton;
				axes[i].m_InputIndex = axisKeys[i];
			}

			for (i = 0; i < 12; i++) {
				buttons[i].m_DestControlType = tDestControlDigitalButton;
				buttons[i].m_TargetIndex = i;
				buttons[i].m_DeviceType = tKeyboard;
				buttons[i].m_DeviceId = 0;
				buttons[i].m_SourceControlType = tSourceControlDigitalButton;
				buttons[i].m_InputIndex = buttonKeys[i];
			}
		}

		for (i = 0; i < 2; i++) {
			AddNewMapping(p_owner, p_device, axes[i]);
		}

		for (i = 0; i < 12; i++) {
			AddNewMapping(p_owner, p_device, buttons[i]);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b8220
void cControlInterface::AddNewMapping(cObject* p_owner, int p_device, const cControllerMapper& p_binding)
{
	GetController(p_owner, p_device, 0, 1)->AddNewMapping(p_binding);
}

// FUNCTION: LEGORACERS2 0x4b8250
void cControlInterface::ReadController(cObject* p_owner, cControlData& p_state, int p_device, int p_live)
{
	static cControlData NullData;

	unsigned int frame = m_PhysicsTick / m_TicksPerFrame;
	cController* record = GetController(p_owner, p_device, 0, 1);
	p_state = NullData;

	if (record) {
		if (record->IsRemote && frame > m_FrameOffset && gpNetworkManager->AreWeBroadcastingControlData() &&
			!gpNetworkManager->IsFrameAvailable(record, frame - m_FrameOffset)) {
			gpNetworkManager->StopForData(record, frame - m_FrameOffset);
		}

		if (m_Paused == 1 || record->DoesNotReplay == 1 || p_live == 1) {
			PollInputDevices(1);
			p_state = record->CurrentData;
		}
		else if (NetTicking() && record->IsRemote == 0) {
			// PLUS: netplay's ticks are not this clock's: who joined a race late has run them in no time. The wait below froze
			// his game after the race for as long as he had missed. So: what was read last.
			PollInputDevices(0);
			p_state = *record->GetLastUsedData();
		}
		else {
			if (record->IsRemote == 0) {
				while (frame > m_Frame || m_Frame == -1) {
					if (record->RecordData != 1) {
						return;
					}

					PollInputDevices(0);
				}
			}

			if (record->RecordData == 1) {
				if (gpNetworkManager->AreWeBroadcastingControlData() && record->IsRemote == 0) {
					cControlData state = *record->GetData(frame);
					gpNetworkManager->BroadcastControlData(record, &state, frame);
				}

				if (frame < m_FrameOffset) {
					p_state = NullData;
				}
				else {
					p_state = *record->GetData(frame - m_FrameOffset);
				}
			}
			else {
				p_state = *record->GetData(frame);
			}
		}
	}

	if (m_MirrorSteering == 1) {
		float axis = p_state.m_D[0] * (-1.0f / 127.0f);
		if (axis < -1.0f) {
			axis = -1.0f;
		}
		else if (axis > 1.0f) {
			axis = 1.0f;
		}

		p_state.m_D[0] = axis * 127.0f;
	}
}

// 0x4b8450: compiler-generated destructor thunk for NullData, registered with atexit.

// FUNCTION: LEGORACERS2 0x4b8460
void cControlInterface::GetTime(cPhysicsTimeInfo& p_time)
{
	cMDTimer* timer = gpTimer();
	timer->GetTimeInMicroSeconds(&p_time.m_Real.m_Sec, &p_time.m_Real.m_Usec);
	p_time.m_Ticks = p_time.m_Real.m_Usec * m_Rate / 1000000 + p_time.m_Real.m_Sec * m_Rate;

	if (m_Paused == 1) {
		p_time.m_Game.m_Sec = m_PauseTime.m_Game.m_Sec;
		p_time.m_Game.m_Usec = m_PauseTime.m_Game.m_Usec;
		p_time.m_GameTicks = m_PauseTime.m_GameTicks;
		return;
	}

	p_time.m_Game = p_time.m_Real;
	p_time.m_Game.Subtract(m_PausedTime);
	p_time.m_GameTicks = p_time.m_Ticks;
	p_time.m_GameTicks -= m_PausedTicks;
}

// FUNCTION: LEGORACERS2 0x4b8520
void cControlInterface::GetRealTimePhysicsFrame(unsigned int& p_sec, unsigned int& p_usec, unsigned int& p_ticks)
{
	cPhysicsTimeInfo time;
	time.m_Real.m_Sec = 0;
	time.m_Real.m_Usec = 0;
	time.m_Game.m_Sec = 0;
	time.m_Game.m_Usec = 0;
	time.m_Ticks = 0;
	time.m_GameTicks = 0;
	GetTime(time);
	p_sec = time.m_Game.m_Sec;
	p_usec = time.m_Game.m_Usec;
	p_ticks = time.m_GameTicks;
}

// FUNCTION: LEGORACERS2 0x4b8570
unsigned int cControlInterface::GetRealTimeInputFrame()
{
	unsigned int ticks;
	unsigned int usec;
	unsigned int sec;
	GetRealTimePhysicsFrame(sec, usec, ticks);
	return ticks / m_TicksPerFrame + 1;
}

// FUNCTION: LEGORACERS2 0x4b85a0
int cControlInterface::PollInputDevices(int p_force)
{
	Platform::sLock* token = LockControlInterface();
	if (!token) {
		return 0;
	}

	unsigned int frame = GetRealTimeInputFrame();
	int newFrames;
	int count;
	unsigned int first;
	unsigned int last;

	if (frame > m_Frame || m_Frame == -1) {
		newFrames = 1;
		last = frame;
		if (m_Frame == -1) {
			first = 0;
		}
		else {
			first = m_Frame + 1;
		}

		count = frame - first + 1;
	}
	else {
		newFrames = 0;
		count = 0;
	}

	m_Frame = frame;

	int i;
	if (newFrames | p_force) {
		m_pKeyboard = gpInputSystem->GetNextDevice(0, tKeyboard);
		m_pMouse = gpInputSystem->GetNextDevice(0, tMouse);
		gpInputSystem->Update();
		Input::Update(); // PLUS

		for (i = 0; i < m_numRecords; i++) {
			cController* record = m_Records[i];
			if (record->IsRemote == 0) {
				for (int k = 0; k < 2; k++) {
					record->CurrentData.m_D[k] = 0;
				}
				record->CurrentData.m_Buttons[0] = 0;
				record->CurrentData.m_Buttons[1] = 0;
				PollInputDevice(record, count);
			}
		}
	}

	if (newFrames == 1) {
		for (i = 0; i < m_numRecords; i++) {
			cController* record = m_Records[i];
			if (record->RecordData == 1 && record->DoesNotReplay == 0 && record->IsRemote == 0) {
				record->AddNewData(&record->CurrentData, first, last);
			}
		}
	}

	UnlockControlInterface(token);
	return newFrames;
}

// Key ramp on an axis towards +1 / -1.
static inline void RampUp(float* p_axis, float p_step)
{
	float v = p_step + *p_axis;
	if (v >= 1.0f) {
		v = 1.0f;
	}
	*p_axis = v;
}

static inline void RampDown(float* p_axis, float p_step)
{
	float v = *p_axis - p_step;
	if (v <= -1.0f) {
		v = -1.0f;
	}
	*p_axis = v;
}

// PLUS: an action has several bindings, on both devices: the ones that are not held do not take it back. (The record starts
// from nothing every time.)
static inline void Press(cController* p_record, int p_button, float p_value)
{
	if (p_value >= 0.5f) {
		p_record->CurrentData.SetButton(p_button, p_value);
	}
}

// FUNCTION: LEGORACERS2 0x4b86f0
int cControlInterface::PollInputDevice(cController* p_record, unsigned int p_frames)
{
	cControlInterface* mgr = this;
	Input::Refresh(p_record); // PLUS
	cControlData latest = *p_record->GetLastUsedData();
	float frames = (float) (int) p_frames;
	float rampStep = frames * m_KeyRampStep;
	float returnStep = frames * m_KeyReturnStep;

	if (p_record->IsRemote != 0) {
		return 0;
	}

	// flags: bit 0 = the axis has a bound input, bit 1 = a key drove it this frame
	unsigned int flags[2];
	float value[2];
	unsigned int i;
	for (i = 0; i < 2; i++) {
		flags[i] = 0;
		value[i] = latest.GetAxis(i);
	}

	int snap;
	if (p_record->DoesNotReplay == 0 && gpControlInterface->m_Paused == 0) {
		snap = 0;
	}
	else {
		snap = 1;
	}

	for (unsigned int n = 0; n < (unsigned int) p_record->NumMappings; n++) {
		cControllerMapper* binding = p_record->GetMapping(n);
		cInputDevice* device = p_record->pInputDevice;
		if (!device) {
			switch (binding->m_DeviceType) {
			case tKeyboard:
				device = mgr->m_pKeyboard;
				break;
			case tMouse:
				device = mgr->m_pMouse;
				break;
			case tJoystick:
				device = gpInputSystem->GetNextDevice(binding->m_DeviceId, tJoystick);
				break;
			case tVirtual: // PLUS
				device = Input::Pads(binding->m_DeviceId);
				break;
			default:
				continue;
			}
			if (!device) {
				continue;
			}
		}

		switch (binding->m_SourceControlType) {
		case tSourceControlAnalogAxis: {
			float v = device->GetAxisPosition(binding->m_InputIndex);
			if (binding->m_DestControlType != tDestControlAxis) {
				if (binding->m_DestControlType > tDestControlAxisPositive && binding->m_DestControlType <= tDestControlAnalogButton) {
					Press(p_record, binding->m_TargetIndex, v * 0.5f + 1.0f);
				}
			}
			else {
				p_record->CurrentData.SetAxis(binding->m_TargetIndex, v);
			}
			break;
		}
		case tSourceControlAnalogAxisNegative: {
			float v = device->GetAxisPosition(binding->m_InputIndex);
			if (v < 0.0f) {
				if (binding->m_DestControlType != tDestControlAxis) {
					if (binding->m_DestControlType > tDestControlAxisPositive && binding->m_DestControlType <= tDestControlAnalogButton) {
						Press(p_record, binding->m_TargetIndex, v * -1.0f);
					}
					else { // PLUS: any half of a stick steers either way
						p_record->CurrentData.SetAxis(binding->m_TargetIndex, binding->m_DestControlType == tDestControlAxisNegative ? v : -v);
					}
				}
				else {
					p_record->CurrentData.SetAxis(binding->m_TargetIndex, v);
				}
			}
			break;
		}
		case tSourceControlAnalogAxisPositive: {
			float v = device->GetAxisPosition(binding->m_InputIndex);
			if (!(v < 0.0f)) {
				if (binding->m_DestControlType != tDestControlAxis) {
					if (binding->m_DestControlType > tDestControlAxisPositive && binding->m_DestControlType <= tDestControlAnalogButton) {
						Press(p_record, binding->m_TargetIndex, v);
					}
					else if (v > 0.0f) { // PLUS
						p_record->CurrentData.SetAxis(binding->m_TargetIndex, binding->m_DestControlType == tDestControlAxisNegative ? -v : v);
					}
				}
				else {
					p_record->CurrentData.SetAxis(binding->m_TargetIndex, v);
				}
			}
			break;
		}
		case tSourceControlDigitalAxis: {
			float v = device->GetAxisPosition(binding->m_InputIndex);
			switch (binding->m_DestControlType) {
			case tDestControlAxis:
				flags[binding->m_TargetIndex] |= 1;
				if (v >= 0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = 1.0f;
					}
					else {
						RampUp(&value[binding->m_TargetIndex], rampStep);
					}
				}
				else if (v <= -0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = -1.0f;
					}
					else {
						RampDown(&value[binding->m_TargetIndex], rampStep);
					}
				}
				break;
			case tDestControlAnalogButton:
				v = AbsBits(v);
				Press(p_record, binding->m_TargetIndex, v);
				break;
			case tDestControlDigitalButton:
				v = AbsBits(v);
				Press(p_record, binding->m_TargetIndex, v >= 0.5f ? 1.0f : 0.0f);
				break;
			}
			break;
		}
		case tSourceControlDigitalAxisNegative: {
			float v = device->GetAxisPosition(binding->m_InputIndex);
			if (binding->m_DestControlType == tDestControlAxisNegative || binding->m_DestControlType == tDestControlAxisPositive) {
				// PLUS: a stick as a key (the menus)
				float to = binding->m_DestControlType == tDestControlAxisNegative ? -1.0f : 1.0f;
				flags[binding->m_TargetIndex] |= 1;
				if (v <= -0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = to;
					}
					else if (to > 0.0f) {
						RampUp(&value[binding->m_TargetIndex], rampStep);
					}
					else {
						RampDown(&value[binding->m_TargetIndex], rampStep);
					}
				}
			}
			else if (binding->m_DestControlType != tDestControlAxis) {
				if (binding->m_DestControlType > tDestControlAxisPositive && binding->m_DestControlType <= tDestControlAnalogButton) {
					if (v <= -0.5f) {
						Press(p_record, binding->m_TargetIndex, -v);
					}
				}
			}
			else {
				flags[binding->m_TargetIndex] |= 1;
				if (v <= -0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = -1.0f;
					}
					else {
						RampDown(&value[binding->m_TargetIndex], rampStep);
					}
				}
			}
			break;
		}
		case tSourceControlDigitalAxisPositive: {
			float v = device->GetAxisPosition(binding->m_InputIndex);
			if (binding->m_DestControlType == tDestControlAxisNegative || binding->m_DestControlType == tDestControlAxisPositive) {
				// PLUS: a stick as a key (the menus)
				float to = binding->m_DestControlType == tDestControlAxisNegative ? -1.0f : 1.0f;
				flags[binding->m_TargetIndex] |= 1;
				if (v >= 0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = to;
					}
					else if (to > 0.0f) {
						RampUp(&value[binding->m_TargetIndex], rampStep);
					}
					else {
						RampDown(&value[binding->m_TargetIndex], rampStep);
					}
				}
			}
			else if (binding->m_DestControlType != tDestControlAxis) {
				if (binding->m_DestControlType > tDestControlAxisPositive && binding->m_DestControlType <= tDestControlAnalogButton) {
					if (v >= 0.5f) {
						Press(p_record, binding->m_TargetIndex, 1.0f);
					}
				}
			}
			else {
				flags[binding->m_TargetIndex] |= 1;
				if (v >= 0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = 1.0f;
					}
					else {
						RampUp(&value[binding->m_TargetIndex], rampStep);
					}
				}
			}
			break;
		}
		case tSourceControlDigitalButton: {
			float v = device->GetButton(binding->m_InputIndex);
			switch (binding->m_DestControlType) {
			case tDestControlAxisNegative:
				flags[binding->m_TargetIndex] |= 1;
				if (v >= 0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = -1.0f;
					}
					else {
						RampDown(&value[binding->m_TargetIndex], rampStep);
					}
				}
				break;
			case tDestControlAxisPositive:
				flags[binding->m_TargetIndex] |= 1;
				if (v >= 0.5f) {
					flags[binding->m_TargetIndex] |= 2;
					if (snap) {
						value[binding->m_TargetIndex] = 1.0f;
					}
					else {
						RampUp(&value[binding->m_TargetIndex], rampStep);
					}
				}
				break;
			case tDestControlDigitalButton:
			case tDestControlAnalogButton:
				Press(p_record, binding->m_TargetIndex, v);
				break;
			}
			break;
		}
		case tSourceControlAnalogButton: {
			float v = device->GetButton(binding->m_InputIndex);
			switch (binding->m_DestControlType) {
			case tDestControlAxisNegative:
				p_record->CurrentData.SetAxis(binding->m_TargetIndex, v * -1.0f);
				break;
			case tDestControlAxisPositive:
				p_record->CurrentData.SetAxis(binding->m_TargetIndex, v);
				break;
			case tDestControlDigitalButton:
			case tDestControlAnalogButton:
				Press(p_record, binding->m_TargetIndex, v);
				break;
			}
			break;
		}
		}
	}

	for (i = 0; i < 2; i++) {
		if (p_record->m_PlusUser >= 0 && flags[i] == 1 && p_record->CurrentData.m_D[i] != 0) {
			continue; // PLUS: no key steers, but the stick does
		}
		if (flags[i] == 1) {
			if (snap) {
				value[i] = 0.0f;
			}
			else {
				switch (mgr->m_AxisReturnMode) {
				case tAxisReturnStep:
					if (value[i] < 0.0f) {
						float v = returnStep + value[i];
						if (!(v < 0.0f)) {
							v = 0.0f;
						}
						value[i] = v;
					}
					else if (value[i] > 0.0f) {
						float v = value[i] - returnStep;
						if (v <= 0.0f) {
							v = 0.0f;
						}
						value[i] = v;
					}
					break;
				case tAxisReturnHalve:
					value[i] = value[i] * 0.5f;
					break;
				}
			}
		}

		if (flags[i] != 0) {
			p_record->CurrentData.SetAxis(i, value[i]);
		}
	}
	Touch::Apply(p_record); // PORT: the controls on the screen

	if (p_record->RecordData != 0) {
		p_record->m_HighInputFrame = mgr->GetFrame();
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4b8f40
void cControlInterface::SetPaused(int p_paused)
{
	if (m_Paused == p_paused) {
		return;
	}

	if (p_paused == 1) {
		GetTime(m_PauseTime);
	}
	else {
		cPhysicsTimeInfo now;
		now.m_Real.m_Sec = 0;
		now.m_Real.m_Usec = 0;
		now.m_Game.m_Sec = 0;
		now.m_Game.m_Usec = 0;
		now.m_Ticks = 0;
		now.m_GameTicks = 0;
		GetTime(now);

		// time spent paused = now - the time the pause started
		now.m_Real.Subtract(m_PauseTime.m_Real);
		m_PausedTime.Add(now.m_Real);
		now.m_Ticks -= m_PauseTime.m_Ticks;
		m_PausedTicks += now.m_Ticks;
	}
	m_Paused = p_paused;
}

// FUNCTION: LEGORACERS2 0x4b9030
void cControlInterface::StartRetry()
{
	GetTime(m_RetryStart);
}

// FUNCTION: LEGORACERS2 0x4b9040
void cControlInterface::GetRetryTime(unsigned int* p_sec, unsigned int* p_usec)
{
	gpTimer()->GetTimeInMicroSeconds(&m_RetryElapsed.m_Sec, &m_RetryElapsed.m_Usec);
	unsigned int* usec = &m_RetryElapsed.m_Usec;
	sControllerTimeVal* t = &m_RetryElapsed;
	t->m_Usec -= m_RetryStart.m_Real.m_Usec;
	while (t->m_Usec & 0x80000000) {
		t->m_Usec += 1000000;
		t->m_Sec--;
	}

	t->m_Sec -= m_RetryStart.m_Real.m_Sec;
	*p_sec = m_RetryElapsed.m_Sec;
	*p_usec = *usec;
}

// FUNCTION: LEGORACERS2 0x4b90b0
void cControlInterface::SaveController(int p_a, const char* p_name)
{
	int result;
	cFile file(p_name, tFileWrite, &result);
	if (result != 0) {
		int header[4];
		header[0] = 0x12344321;
		header[1] = 1;
		if (m_Frame == -1) {
			header[2] = 0;
			header[3] = 0;
		}
		else {
			header[2] = m_numRecords;
			header[3] = m_Frame + 1;
		}
		file.Write(header, 0x10);

		for (int i = 0; i < m_numRecords; i++) {
			int flag;
			if (m_Records[i]->ValidForSaving == 1 && m_Records[i]->pData != 0) {
				flag = 1;
				file.Write(&flag, 4);
				file.Write(m_Records[i]->pData, 0x10000);
			}
			else {
				flag = 0;
				file.Write(&flag, 4);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b9190
void cControlInterface::LoadController(int p_a, const char* p_name)
{
	int result;
	cFile file(p_name, tFileRead, &result);
	if (result != 0) {
		int header[4];
		file.Read(header, 0x10, 1);
		if (header[0] == 0x12344321 && header[1] == 1 && header[2] == m_numRecords) {
			Restart(0);
			for (int i = 0; i < m_numRecords; i++) {
				int flag;
				file.Read(&flag, 4, 1);
				if (flag == 1) {
					m_Records[i]->RecordData = 0;
					file.Read(m_Records[i]->pData, 0x10000, 1);
				}
			}
		}

		if (header[3] == 0) {
			m_Frame = -1;
		}
		else {
			m_Frame = header[3] - 1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b9280
int cControlInterface::ReplayAllowed()
{
	int ok = 1;
	for (int i = 0; i < m_numRecords; i++) {
		if (m_Records[i]->ValidForSaving == 0) {
			ok = 0;
		}
	}
	return ok;
}

// STAND-IN, size fitted: PS2 cControlInterface::SetDigitalCharacteristics is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cControlInterface::SetDigitalCharacteristics(eAxisReturnMode p_mode, float p_ramp, float p_return)
{
	volatile int fill;

	rand(); rand(); rand(); rand();
	fill++;
}

// FUNCTION: LEGORACERS2 0x4b92b0
void sEdgeControlData::CalculateEdgeValues(cControlData& p_raw)
{
	unsigned int oldButtons = Buttons;
	unsigned int oldStick = AxesBits;
	Buttons = (p_raw.m_Buttons[0] << 8) | p_raw.m_Buttons[1];
	float x = p_raw.GetAxis(0);
	float y = p_raw.GetAxis(1);
	AxesBits = 0;
	if (x < -0.5f) {
		AxesBits = 1;
	}
	else if (x > 0.5f) {
		AxesBits = 2;
	}

	if (y < -0.5f) {
		AxesBits |= 4;
	}
	else if (y > 0.5f) {
		AxesBits |= 8;
	}

	EdgeButtons = ~oldButtons & Buttons;
	EdgeAxesBits = ~oldStick & AxesBits;
}

// FUNCTION: LEGORACERS2 0x4b9370
void sEdgeControlData::MergeControlData(const sEdgeControlData& p_other)
{
	Buttons |= p_other.Buttons;
	EdgeButtons |= p_other.EdgeButtons;
	AxesBits |= p_other.AxesBits;
	EdgeAxesBits |= p_other.EdgeAxesBits;
}
