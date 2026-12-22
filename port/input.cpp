// PLUS: input.h.
#include "port/input.h"

#include "Engine/Core/Net Play.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Input/Joystick Device.h"
#include "Game Code/Game Control/Game Data.h"
#include "platform/Platform.h"

#include <math.h>
#include <string.h>

namespace Input
{
namespace
{
// A recognised pad's sticks rest a little beside the middle, and with two devices live nobody may be steered by that. The
// rest of the way is stretched, so that there is no step at the edge.
const float c_deadZone = 0.12f;

struct sActionBindings {
	sBinding m_Bind[eDevice_Count][c_slots];
};

#define NONE {eKind_None, 0}
#define BUTTON(b) {eKind_Button, b}
#define MINUS(a) {eKind_AxisMinus, a}
#define PLUS(a) {eKind_AxisPlus, a}
// Player one's. The keys are the original's.
const sActionBindings c_defaults[eAction_Count] = {
	{{{BUTTON(0xcb), NONE}, {MINUS(0), BUTTON(Platform::ePad_Left)}}},
	{{{BUTTON(0xcd), NONE}, {PLUS(0), BUTTON(Platform::ePad_Right)}}},
	{{{BUTTON(0xc8), NONE}, {BUTTON(Platform::ePad_RightTrigger), BUTTON(Platform::ePad_A)}}},
	{{{BUTTON(0x39), NONE}, {BUTTON(Platform::ePad_B), NONE}}},
	{{{BUTTON(0xd0), NONE}, {BUTTON(Platform::ePad_LeftTrigger), BUTTON(Platform::ePad_X)}}},
	{{{BUTTON(0x02), NONE}, {BUTTON(Platform::ePad_RightShoulder), NONE}}},
	{{{BUTTON(0x03), NONE}, {BUTTON(Platform::ePad_LeftShoulder), NONE}}},
	{{{BUTTON(0x04), NONE}, {BUTTON(Platform::ePad_Y), NONE}}},
	{{{BUTTON(0x05), NONE}, {BUTTON(Platform::ePad_RightStick), BUTTON(Platform::ePad_Back)}}},
	{{{BUTTON(0x06), NONE}, {BUTTON(Platform::ePad_Up), NONE}}},
	{{{BUTTON(0x07), NONE}, {BUTTON(Platform::ePad_Down), NONE}}},
	{{{BUTTON(0x01), NONE}, {BUTTON(Platform::ePad_Start), NONE}}},
	{{{BUTTON(0xc8), NONE}, {BUTTON(Platform::ePad_Up), MINUS(1)}}},
	{{{BUTTON(0xd0), NONE}, {BUTTON(Platform::ePad_Down), PLUS(1)}}},
	{{{BUTTON(0xcb), NONE}, {BUTTON(Platform::ePad_Left), MINUS(0)}}},
	{{{BUTTON(0xcd), NONE}, {BUTTON(Platform::ePad_Right), PLUS(0)}}},
	{{{BUTTON(0x1c), NONE}, {BUTTON(Platform::ePad_A), NONE}}},
	{{{BUTTON(0x01), NONE}, {BUTTON(Platform::ePad_B), NONE}}},
	{{{BUTTON(0x50), NONE}, {BUTTON(Platform::ePad_LeftTrigger), NONE}}},
	{{{BUTTON(0x48), NONE}, {BUTTON(Platform::ePad_RightTrigger), NONE}}},
	{{{BUTTON(0x4b), NONE}, {BUTTON(Platform::ePad_LeftShoulder), NONE}}},
	{{{BUTTON(0x4d), NONE}, {BUTTON(Platform::ePad_RightShoulder), NONE}}},
};
// Player two's race keys, the original's.
const unsigned char c_keys2[eAction_Pause] = {0x4b, 0x4d, 0x48, 0x4c, 0x50, 0xd2, 0xc7, 0xc9, 0xd3, 0xcf, 0xd1};
#undef NONE
#undef BUTTON
#undef MINUS
#undef PLUS

unsigned int s_generation = 1; // of the bindings
int s_local = -1;

struct sLast {
	int device, pad;
};
sLast s_last[2] = {{-1, -1}, {-1, -1}}; // -1: nothing used yet
unsigned char s_down[Platform::eKey_Count];
int s_padDown[8]; // something on this pad is down

cJoystick* Joystick(int p_pad)
{
	return (cJoystick*) gpInputSystem->GetNextDevice(p_pad, tJoystick);
}

// The pads of a user. Alone, a player has them all; two have one each, the first the first.
int Owns(int p_user, int p_pad)
{
	if (p_user >= eUser_MenuKeys) {
		return 1;
	}
	if (s_local >= 0) {
		return 1; // what this side reads is player one's, whichever racer it drives
	}
	return TwoPlayers() ? p_pad == p_user : p_user == eUser_Player1;
}

float WithoutRest(float p_value)
{
	float size = (float) fabs(p_value);
	if (size <= c_deadZone) {
		return 0.0f;
	}
	size = (size - c_deadZone) / (1.0f - c_deadZone);
	if (size > 1.0f) {
		size = 1.0f;
	}
	return p_value < 0.0f ? -size : size;
}

class cUserPads : public cInputDevice {
public:
	cUserPads() : m_User(0), m_On(0), m_pShaken(0)
	{
		Type = tVirtual;
		strcpy(Name, "Gamepad");
	}

	virtual int UpdateFromHardware(int p_flag) { return 1; }
	virtual int IsButtonDown(unsigned int p_button)
	{
		cJoystick* pad;
		for (int i = 0; (pad = Joystick(i)) != 0; i++) {
			if (Owns(m_User, i) && pad->IsButtonDown(p_button)) {
				return 1;
			}
		}
		return 0;
	}
	virtual float GetButton(int p_button) { return IsButtonDown(p_button) ? 1.0f : 0.0f; }
	virtual float GetAxisPosition(int p_axis) // the pad that is pushed furthest
	{
		float value = 0.0f;
		cJoystick* pad;
		for (int i = 0; (pad = Joystick(i)) != 0; i++) {
			if (Owns(m_User, i)) {
				float v = pad->GetAxisPosition(p_axis);
				if (fabs(v) > fabs(value)) {
					value = v;
				}
			}
		}
		return WithoutRest(value);
	}
	virtual int GetAxesNum() { return 5; }

	// Rumble: to the pad the user holds, and to none while they play on the keyboard.
	virtual int IsAForceFeedbackDevice()
	{
		for (int i = 0; Joystick(i); i++) {
			if (Owns(m_User, i)) {
				return 1;
			}
		}
		return 0;
	}
	virtual void SwitchForceFeedBack(int p_on)
	{
		m_On = p_on;
		if (!p_on) {
			RemoveAllForces();
		}
	}
	virtual void ApplyConstantForce(int p_motor, float p_value) { if (cJoystick* p = Held()) p->ApplyConstantForce(p_motor, p_value); }
	virtual void ApplySpring(float p_a) { if (cJoystick* p = Held()) p->ApplySpring(p_a); }
	virtual void ApplyFriction(float p_a) { if (cJoystick* p = Held()) p->ApplyFriction(p_a); }
	virtual void ApplyJolt(float p_a) { if (cJoystick* p = Held()) p->ApplyJolt(p_a); }
	virtual void ApplySinePeriodic(float p_a, float p_b) { if (cJoystick* p = Held()) p->ApplySinePeriodic(p_a, p_b); }
	virtual void ApplySquarePeriodic(float p_a, float p_b, float p_c) { if (cJoystick* p = Held()) p->ApplySquarePeriodic(p_a, p_b, p_c); }
	virtual void ApplyRumble(float p_a, float p_b, float p_c) { if (cJoystick* p = Held()) p->ApplyRumble(p_a, p_b, p_c); }
	virtual void RemoveAllForces()
	{
		if (m_pShaken) {
			m_pShaken->RemoveAllForces();
			m_pShaken->SwitchForceFeedBack(0);
			m_pShaken = 0;
		}
	}
	virtual void RemoveConstantForce() { if (cJoystick* p = Held()) p->RemoveConstantForce(); }
	virtual void RemoveSpring() { if (cJoystick* p = Held()) p->RemoveSpring(); }
	virtual void RemoveFriction() { if (cJoystick* p = Held()) p->RemoveFriction(); }
	virtual void RemoveSinePeriodic() { if (cJoystick* p = Held()) p->RemoveSinePeriodic(); }
	virtual void RemoveSquarePeriodic() { if (cJoystick* p = Held()) p->RemoveSquarePeriodic(); }
	virtual void RemoveJolt() { if (cJoystick* p = Held()) p->RemoveJolt(); }
	virtual void RemoveRumble() { if (cJoystick* p = Held()) p->RemoveRumble(); }

	int m_User;

private:
	// The pad to shake now, or 0; one that was shaken before is let go.
	cJoystick* Held()
	{
		int person = s_local >= 0 ? 0 : m_User;
		cJoystick* pad = 0;
		if (m_On && m_User < eUser_MenuKeys && (s_local < 0 || m_User == s_local) && gpGameData->m_RumbleOn[m_User] &&
			LastDevice(person) == eDevice_Pad) {
			pad = Joystick(LastPad(person));
		}
		if (pad != m_pShaken) {
			int on = m_On;
			RemoveAllForces();
			m_On = on;
			m_pShaken = pad;
			if (pad) {
				pad->SwitchForceFeedBack(1);
			}
		}
		return pad;
	}

	int m_On;
	cJoystick* m_pShaken;
};
cUserPads s_pads[eUser_Count];

void Add(cController* p_controller, int p_user, int p_player, int p_action, eDestControlType p_dest, int p_target)
{
	for (int device = 0; device < eDevice_Count; device++) {
		if ((device == eDevice_Keyboard && p_user == eUser_MenuPads) || (device == eDevice_Pad && p_user == eUser_MenuKeys)) {
			continue;
		}
		for (int slot = 0; slot < c_slots; slot++) {
			const sBinding& bind = Binding(p_player, p_action, device, slot);
			if (bind.kind == eKind_None) {
				continue;
			}
			cControllerMapper map;
			map.m_DestControlType = p_dest;
			map.m_TargetIndex = p_target;
			map.m_DeviceType = device == eDevice_Keyboard ? tKeyboard : tVirtual;
			map.m_DeviceId = device == eDevice_Keyboard ? 0 : p_user;
			map.m_InputIndex = bind.value;
			int steer = p_action == eAction_SteerLeft || p_action == eAction_SteerRight;
			if (bind.kind == eKind_Button) {
				map.m_SourceControlType = tSourceControlDigitalButton;
			}
			else if (bind.kind == eKind_AxisMinus) {
				map.m_SourceControlType = steer ? tSourceControlAnalogAxisNegative : tSourceControlDigitalAxisNegative;
			}
			else {
				map.m_SourceControlType = steer ? tSourceControlAnalogAxisPositive : tSourceControlDigitalAxisPositive;
			}
			p_controller->AddNewMapping(map);
		}
	}
}
} // namespace

int TwoPlayers()
{
	return gpRaceData->GameType == tGameTypeSplitScreen && s_local < 0;
}

const sBinding& Binding(int p_player, int p_action, int p_device, int p_slot)
{
	static sBinding s_key;
	if (p_action < eAction_Pause && p_device == eDevice_Keyboard && p_slot == 0) {
		// The race's keys are where the original has them: in the save.
		const sLegoControllerMappings& saved = gpGameData->m_ControllerMappings[p_player];
		s_key.kind = eKind_Button;
		s_key.value = p_action < eAction_FirstButton ? saved.m_KeyboardAxisMappings[p_action].Value
													 : saved.m_KeyboardButtonMappings[p_action - eAction_FirstButton].Value;
		return s_key;
	}
	return c_defaults[p_action].m_Bind[p_device][p_slot];
}

void Attach(cController* p_controller, int p_user)
{
	p_controller->m_PlusUser = p_user;
	p_controller->m_PlusGeneration = 0;
	Refresh(p_controller);
}

void Refresh(cController* p_controller)
{
	int user = p_controller->m_PlusUser;
	if (user < 0 || p_controller->m_PlusGeneration == s_generation) {
		return;
	}
	p_controller->m_PlusGeneration = s_generation;
	p_controller->NumMappings = 0;
	if (user < eUser_MenuKeys) {
		Add(p_controller, user, user, eAction_SteerLeft, tDestControlAxisNegative, 0);
		Add(p_controller, user, user, eAction_SteerRight, tDestControlAxisPositive, 0);
		for (int i = 0; i < 10; i++) {
			Add(p_controller, user, user, eAction_FirstButton + i, tDestControlDigitalButton, i);
		}
		return;
	}
	// The menus' buttons: 0 confirm, 1 and 9 back, 2 and 3 the brick before and after, 4 and 5 turn it, 6 pause.
	Add(p_controller, user, 0, eAction_MenuLeft, tDestControlAxisNegative, 0);
	Add(p_controller, user, 0, eAction_MenuRight, tDestControlAxisPositive, 0);
	Add(p_controller, user, 0, eAction_MenuUp, tDestControlAxisNegative, 1);
	Add(p_controller, user, 0, eAction_MenuDown, tDestControlAxisPositive, 1);
	for (int i = 0; i < 6; i++) {
		Add(p_controller, user, 0, eAction_Confirm + i, tDestControlDigitalButton, i);
	}
	Add(p_controller, user, 0, eAction_Back, tDestControlDigitalButton, 9);
	Add(p_controller, user, 0, eAction_Pause, tDestControlDigitalButton, 6);
	Add(p_controller, user, 1, eAction_Pause, tDestControlDigitalButton, 6);
}

cInputDevice* Pads(int p_user)
{
	s_pads[p_user].m_User = p_user;
	return &s_pads[p_user];
}

void Update()
{
	cInputDevice* keyboard = gpInputSystem->GetNextDevice(0, tKeyboard);
	int two = TwoPlayers();
	for (int key = 0; keyboard && key < Platform::eKey_Count; key++) {
		int down = keyboard->IsButtonDown(key);
		if (down && !s_down[key]) {
			// Two at one keyboard: the one whose key it is.
			int person = 0;
			for (int i = 0; two && i < eAction_FirstMenu * c_slots; i++) {
				const sBinding& bind = Binding(1, i / c_slots, eDevice_Keyboard, i % c_slots);
				if (i / c_slots != eAction_Pause && bind.kind == eKind_Button && bind.value == key) {
					person = 1;
				}
			}
			s_last[person].device = eDevice_Keyboard;
		}
		s_down[key] = (unsigned char) down;
	}
	cJoystick* pad;
	for (int i = 0; i < 8 && (pad = Joystick(i)) != 0; i++) {
		int down = 0;
		for (int b = 0; b < pad->m_Buttons; b++) {
			down |= pad->IsButtonDown(b);
		}
		for (int a = 0; a < 5; a++) {
			down |= a != 2 && fabs(pad->GetAxisPosition(a)) > 0.5; // 2: the triggers, which are buttons too
		}
		if (down && !s_padDown[i]) {
			int person = two && i == 1;
			s_last[person].device = eDevice_Pad;
			s_last[person].pad = i;
		}
		s_padDown[i] = down;
	}
}

eDevice LastDevice(int p_player)
{
	if (s_last[p_player].device >= 0) {
		return (eDevice) s_last[p_player].device;
	}
	return LastPad(p_player) >= 0 ? eDevice_Pad : eDevice_Keyboard;
}

int LastPad(int p_player)
{
	int pad = s_last[p_player].pad;
	if (pad >= 0 && (!TwoPlayers() || pad == p_player)) {
		return pad;
	}
	pad = TwoPlayers() ? p_player : 0;
	return Joystick(pad) ? pad : -1;
}

void SetLocalPlayer(int p_player)
{
	s_local = p_player;
}

int Interrupted()
{
	return Platform::Interrupted();
}
} // namespace Input
