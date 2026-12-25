// PLUS: input.h.
#include "port/input.h"
#include "port/glyphs.h"
#include "port/plus_text.h"

#include "Engine/Core/Net Play.h"
#include "Engine/Core/Timing.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Input/Joystick Device.h"
#include "Game Code/Front End/Controller Config.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "platform/Platform.h"
#include "port/touch.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const wchar_t* const PlusText::c_texts[PlusText::eEnd - PlusText::eFirst] = {L"GAMEPAD", L"ACTIONS", L"RACE", L"MENUS", L"PAUSE", L"UP",
	L"DOWN", L"CONFIRM", L"BACK", L"PREV BRICK", L"NEXT BRICK", L"TURN LEFT", L"TURN RIGHT", L"BUTTON SYMBOLS",
	L"AUTOMATIC", L"XBOX ~~@030~~@031~~@032~~@033", L"PLAYSTATION ~~@060~~@061~~@062~~@063", L"SWITCH ~~@090~~@091~~@092~~@093",
	L"STEAM DECK ~~@0c0~~@0c1~~@0c8~~@0c9", L"KEYBOARD",
	L"FRAME LIMIT", L"DRAW DISTANCE", L"RENDERER", L"MORE", L"UI OFFSET", L"SCREEN'S RATE", L"30 FPS", L"60 FPS", L"90 FPS", L"120 FPS",
	L"144 FPS", L"165 FPS", L"240 FPS", L"NO LIMIT", L"NEAR", L"MEDIUM", L"FAR", L"FURTHEST", L"SDL", L"DIRECT3D 8", L"DIRECT3D 8: FROM THE NEXT START", L"DISPLAY", L"FULL SCREEN", L"WINDOW",
	L"SLOT", L"COPY", L"DELETE", L"COPY / MOVE", L"MOVE", L"TO", L"DELETE THIS SAVE?",
	L"UNLOCK IT FOR GOOD?", L"CHANGE YOUR ADVENTURE?",
	L"ENHANCED", L"CLASSIC"};

wchar_t PlusText::g_own[PlusText::eOwnCount][40];

void PlusText::SetOwn(int p_index, const char* p_text)
{
	int i = 0;
	for (; p_text[i] && i < 39; i++) {
		g_own[p_index][i] = (unsigned char) p_text[i];
	}
	g_own[p_index][i] = 0;
}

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

// The players' own, and what they are called in Controls.txt. The menus' and what both share are player one's.
sActionBindings s_sets[2][eAction_Count];
int s_loaded;  // s_sets is filled
int s_own;     // the race's keys are s_sets', no longer the save's
int s_symbols;
const char* const c_symbols[eSymbols_Count] = {"auto", "xbox", "playstation", "switch", "deck", "keyboard"};
int s_changed; // since the file was written
const char* const c_actions[eAction_Count] = {"steer-left", "steer-right", "accelerate", "brake", "reverse", "fire", "boost",
	"talk", "look-behind", "next-target", "previous-target", "pause", "menu-up", "menu-down", "menu-left", "menu-right",
	"confirm", "back", "previous-brick", "next-brick", "turn-left", "turn-right"};
const char* const c_devices[eDevice_Count] = {"keyboard", "gamepad"};
const char* const c_buttons[Platform::ePad_Count] = {"A", "B", "X", "Y", "LB", "RB", "BACK", "START", "LS", "RS",
	"UP", "DOWN", "LEFT", "RIGHT", "LT", "RT", "P1", "P2", "P3", "P4"};
const char* const c_axes[5] = {"LX", "LY", "", "RX", "RY"};
const int c_maxButton = 32; // of a pad

unsigned int s_generation = 1; // of the bindings
int s_local = -1;

struct sLast {
	int device, pad;
};
sLast s_last[2] = {{-1, -1}, {-1, -1}}; // -1: nothing used yet
unsigned char s_down[Platform::eKey_Count];
int s_padDown[8]; // something on this pad is down
int s_interrupted;
unsigned long s_interruptedAt;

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
		if (m_On && m_User < eUser_MenuKeys && (s_local < 0 || m_User == s_local) && gpGameData->m_RumbleOn[person] &&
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

namespace
{
int IsMenu(int p_action) { return p_action >= eAction_FirstMenu; }
int Same(const sBinding& p_a, const sBinding& p_b) { return p_a.kind == p_b.kind && p_a.value == p_b.value; }

void SetDefault(int p_player, int p_action, int p_device)
{
	sBinding* bind = s_sets[p_player][p_action].m_Bind[p_device];
	memcpy(bind, c_defaults[p_action].m_Bind[p_device], sizeof(sBinding) * c_slots);
	if (p_player && p_device == eDevice_Keyboard && p_action < eAction_Pause) {
		bind[0].value = c_keys2[p_action];
	}
}

void Path(char* p_path, int p_size)
{
	gTheGameManager.GetUserDataPath(p_path, 0, p_size);
	Platform::MakeDirectory(p_path);
	strcat(p_path, "\\Controls.txt");
}

void Write(const sBinding& p_bind, int p_device, char* p_out)
{
	if (p_bind.kind == eKind_None) {
		strcpy(p_out, "-");
	}
	else if (p_bind.kind != eKind_Button) {
		sprintf(p_out, "%s%c", c_axes[p_bind.value], p_bind.kind == eKind_AxisMinus ? '-' : '+');
	}
	else if (p_device == eDevice_Pad && p_bind.value < Platform::ePad_Count) {
		strcpy(p_out, c_buttons[p_bind.value]);
	}
	else {
		sprintf(p_out, "%d", p_bind.value);
	}
}

// 0: not understood.
int Read(const char* p_text, int p_device, sBinding& p_out)
{
	p_out.kind = eKind_None;
	p_out.value = 0;
	if (!strcmp(p_text, "-")) {
		return 1;
	}
	if (p_device == eDevice_Pad) {
		int i;
		for (i = 0; i < Platform::ePad_Count; i++) {
			if (!strcmp(p_text, c_buttons[i])) {
				p_out.kind = eKind_Button;
				p_out.value = i;
				return 1;
			}
		}
		for (i = 0; i < 5; i++) {
			if (c_axes[i][0] && !strncmp(p_text, c_axes[i], 2) && (p_text[2] == '-' || p_text[2] == '+') && !p_text[3]) {
				p_out.kind = p_text[2] == '-' ? eKind_AxisMinus : eKind_AxisPlus;
				p_out.value = i;
				return 1;
			}
		}
	}
	char* end;
	long value = strtol(p_text, &end, 10);
	if (end == p_text || *end || value < 0 || value >= (p_device == eDevice_Pad ? c_maxButton : Platform::eKey_Count)) {
		return 0;
	}
	p_out.kind = eKind_Button;
	p_out.value = (int) value;
	return 1;
}

// "1 keyboard fire 2 -": player, device, action, its bindings. What is missing or wrong stays as it was by default.
void Load()
{
	s_loaded = 1;
	int player;
	int action;
	for (player = 0; player < 2; player++) {
		for (action = 0; action < eAction_Count; action++) {
			SetDefault(player, action, eDevice_Keyboard);
			SetDefault(player, action, eDevice_Pad);
		}
	}
	char path[1024];
	Path(path, sizeof(path));
	char text[8192];
	Platform::sFile* file = Platform::FileOpen(path, Platform::eOpen_Read);
	int length = Platform::FileRead(file, text, sizeof(text) - 1);
	Platform::FileClose(file);
	if (length <= 0) {
		return;
	}
	text[length] = 0;
	s_own = 1;
	for (char* line = strtok(text, "\r\n"); line; line = strtok(0, "\r\n")) {
		char device[16];
		char name[24];
		char first[8];
		char second[8];
		if (sscanf(line, "symbols %15s", device) == 1) {
			for (int i = 0; i < eSymbols_Count; i++) {
				if (!strcmp(device, c_symbols[i])) {
					s_symbols = i;
				}
			}
			continue;
		}
		if (sscanf(line, "%d %15s %23s %7s %7s", &player, device, name, first, second) != 5 || player < 1 || player > 2) {
			continue;
		}
		int d = !strcmp(device, c_devices[eDevice_Pad]) ? eDevice_Pad : eDevice_Keyboard;
		for (action = 0; action < eAction_Count; action++) {
			sBinding bind[c_slots];
			if (!strcmp(name, c_actions[action]) && Read(first, d, bind[0]) && Read(second, d, bind[1]) &&
				(bind[0].kind != eKind_None || bind[1].kind != eKind_None)) {
				memcpy(s_sets[player - 1][action].m_Bind[d], bind, sizeof(bind));
			}
		}
	}
}

// From now on the race's keys are the ones here.
void Own()
{
	if (s_own) {
		return;
	}
	for (int player = 0; player < 2; player++) {
		for (int action = 0; action < eAction_Pause; action++) {
			sBinding key = Binding(player, action, eDevice_Keyboard, 0);
			s_sets[player][action].m_Bind[eDevice_Keyboard][0] = key;
		}
	}
	s_own = 1;
}

// One input may not do two things at once. The menus and the race are apart; pause is in both, but its key may be Back's.
int Clash(int p_a, int p_b)
{
	if (p_a == eAction_Pause || p_b == eAction_Pause) {
		int other = p_a == eAction_Pause ? p_b : p_a;
		return !IsMenu(other) || other == eAction_Confirm;
	}
	return IsMenu(p_a) == IsMenu(p_b);
}

int Holds(int p_player, int p_action, int p_device, const sBinding& p_bind)
{
	for (int slot = 0; slot < c_slots; slot++) {
		if (Same(Binding(p_player, p_action, p_device, slot), p_bind)) {
			return 1;
		}
	}
	return 0;
}

void Close(sBinding* p_bind) // no gap before the second
{
	if (p_bind[0].kind == eKind_None) {
		p_bind[0] = p_bind[1];
		p_bind[1].kind = eKind_None;
	}
}

// Would p_bind, moved from one action to another, clash with a third?
int Elsewhere(int p_player, int p_to, int p_from, int p_device, const sBinding& p_bind)
{
	for (int third = 0; third < eAction_Count; third++) {
		if (third != p_to && third != p_from && Clash(p_to, third) && Holds(p_player, third, p_device, p_bind)) {
			return 1;
		}
	}
	return 0;
}

// Two share a keyboard: the other's race keys are taken. (Pads they have one each.)
int OthersKey(int p_player, int p_action, int p_device, const sBinding& p_bind)
{
	if (p_device != eDevice_Keyboard || IsMenu(p_action)) {
		return 0;
	}
	for (int other = 0; other <= eAction_Pause; other++) {
		if ((p_action != eAction_Pause || other != eAction_Pause) && Holds(1 - p_player, other, p_device, p_bind)) {
			return 1;
		}
	}
	return 0;
}
} // namespace

const sBinding& Binding(int p_player, int p_action, int p_device, int p_slot)
{
	if (!s_loaded) {
		Load();
	}
	if (IsMenu(p_action)) {
		p_player = 0;
	}
	if (!s_own && p_action < eAction_Pause && p_device == eDevice_Keyboard && p_slot == 0) {
		// The race's keys are where the original has them: in the save.
		static sBinding s_key;
		const sLegoControllerMappings& saved = gpGameData->m_ControllerMappings[p_player];
		s_key.kind = eKind_Button;
		s_key.value = p_action < eAction_FirstButton ? saved.m_KeyboardAxisMappings[p_action].Value
													 : saved.m_KeyboardButtonMappings[p_action - eAction_FirstButton].Value;
		return s_key;
	}
	return s_sets[p_player][p_action].m_Bind[p_device][p_slot];
}

eBindResult Bind(int p_player, int p_action, int p_device, int p_slot, const sBinding& p_bind)
{
	if (IsMenu(p_action)) {
		p_player = 0;
	}
	Binding(p_player, p_action, p_device, p_slot); // loaded
	if (OthersKey(p_player, p_action, p_device, p_bind)) {
		return eBind_Taken;
	}
	Own();
	sBinding* mine = s_sets[p_player][p_action].m_Bind[p_device];
	sBinding old = mine[p_slot];
	int rest = 1 - p_slot;
	if (Same(old, p_bind)) {
		// The one it has: take it away, if another stays.
		if (mine[rest].kind == eKind_None) {
			return eBind_Done;
		}
		mine[p_slot].kind = eKind_None;
		Close(mine);
	}
	else if (Same(mine[rest], p_bind)) {
		mine[rest] = old; // its two change places
		mine[p_slot] = p_bind;
	}
	else {
		// Who has it now gets the old one for it. Look before anything is changed: nobody may end up with none.
		int pass;
		for (pass = 0; pass < 2; pass++) {
			for (int action = 0; action < eAction_Count; action++) {
				sBinding* theirs = s_sets[IsMenu(action) ? 0 : p_player][action].m_Bind[p_device];
				for (int slot = 0; slot < c_slots; slot++) {
					if (action != p_action && Clash(p_action, action) && Same(theirs[slot], p_bind)) {
						if (pass) {
							theirs[slot] = old;
							Close(theirs);
							break;
						}
						else if (old.kind == eKind_None ? theirs[1 - slot].kind == eKind_None : Elsewhere(p_player, action, p_action, p_device, old)) {
							return eBind_Taken;
						}
					}
				}
			}
		}
		mine[p_slot] = p_bind;
	}
	s_changed = 1;
	s_generation++;
	return eBind_Done;
}

void ResetBindings(int p_player, int p_device, int p_menus)
{
	Binding(0, 0, 0, 0); // loaded
	Own();
	int action;
	for (action = 0; action < eAction_Count; action++) {
		if (action == eAction_Pause || IsMenu(action) == p_menus) {
			SetDefault(IsMenu(action) ? 0 : p_player, action, p_device);
		}
	}
	// The other player may have taken one of these meanwhile.
	int taken = 0;
	for (action = 0; action <= eAction_Pause; action++) {
		taken |= OthersKey(p_player, action, p_device, Binding(p_player, action, p_device, 0));
	}
	for (action = 0; taken && action <= eAction_Pause; action++) {
		SetDefault(0, action, p_device);
		SetDefault(1, action, p_device);
	}
	s_changed = 1;
	s_generation++;
}

void SaveBindings()
{
	if (!s_changed) {
		return;
	}
	s_changed = 0;
	char text[8192];
	int length = sprintf(text, "# The controls: player, device, action, its one or two keys or buttons. Delete this file for the defaults.\n");
	length += sprintf(text + length, "symbols %s\n", c_symbols[s_symbols]);
	for (int player = 0; player < 2; player++) {
		for (int device = 0; device < eDevice_Count; device++) {
			for (int action = 0; action < (player ? eAction_FirstMenu : eAction_Count); action++) {
				char bind[c_slots][12];
				Write(s_sets[player][action].m_Bind[device][0], device, bind[0]);
				Write(s_sets[player][action].m_Bind[device][1], device, bind[1]);
				length += sprintf(text + length, "%d %s %s %s %s\n", player + 1, c_devices[device], c_actions[action], bind[0], bind[1]);
			}
		}
	}
	char path[1024];
	Path(path, sizeof(path));
	Platform::SaveFile(path, text, length);
}

int BindingName(const sBinding& p_bind, int p_device, wchar_t* p_out, int p_size)
{
	static const char* const c_sticks[5] = {"L STICK", "L STICK", "", "R STICK", "R STICK"};
	p_out[0] = 0;
	const char* text = 0;
	char name[32];
	if (p_bind.kind == eKind_None) {
		text = "-";
	}
	else if (p_device == eDevice_Pad) {
		if (p_bind.kind == eKind_Button) {
			if (p_bind.value < Platform::ePad_Count) {
				text = c_buttons[p_bind.value];
			}
			else {
				sprintf(name, "%d", p_bind.value + 1);
				text = name;
			}
		}
		else {
			int across = p_bind.value == 0 || p_bind.value == 3;
			int minus = p_bind.kind == eKind_AxisMinus;
			sprintf(name, "%s %s", c_sticks[p_bind.value], across ? (minus ? "LEFT" : "RIGHT") : (minus ? "UP" : "DOWN"));
			text = name;
		}
	}
	int i = 0;
	if (text) {
		for (; text[i] && i < p_size - 1; i++) {
			p_out[i] = (wchar_t) text[i];
		}
	}
	else {
		sMapping key;
		key.Kind = tMappingButton;
		key.Value = p_bind.value;
		const wchar_t* from = cControllerConfig::GetUnicodeStringFromMapping(tKeyboard, key);
		for (; from && from[i] && i < p_size - 1; i++) {
			p_out[i] = from[i];
		}
	}
	p_out[i] = 0;
	return i;
}

int Symbols()
{
	Binding(0, 0, 0, 0); // loaded
	return s_symbols;
}

void SetSymbols(int p_symbols)
{
	if (p_symbols == Symbols()) {
		return;
	}
	Own();
	s_symbols = p_symbols;
	s_changed = 1;
	SaveBindings();
}

int PadSymbols(int p_player)
{
	if (Symbols() != eSymbols_Auto && s_symbols != eSymbols_Keyboard) {
		return s_symbols - eSymbols_Xbox + Platform::ePadKind_Xbox;
	}
	int pad = LastPad(p_player);
	if (pad < 0) {
		return Platform::ePadKind_Xbox;
	}
	Platform::sGamepadInfo info;
	Platform::GetGamepadInfo(pad, &info);
	return info.m_Kind;
}

namespace
{
int s_person; // who used something last

int OnPad(int p_player)
{
	return Symbols() != eSymbols_Keyboard && LastDevice(p_player) == eDevice_Pad;
}
} // namespace

int HintsOwnKeys()
{
	return !Touch::Shown() && !OnPad(TwoPlayers() ? s_person : 0);
}

int BindingGlyph(const sBinding& p_bind, int p_kind)
{
	if (p_bind.kind == eKind_None) {
		return -1;
	}
	return Glyphs::Pad(p_kind,
		p_bind.kind == eKind_Button ? p_bind.value : Glyphs::eInput_Axis + p_bind.value * 2 + (p_bind.kind == eKind_AxisPlus));
}

int Glyph(int p_action)
{
	if (Touch::Shown()) {
		return Glyphs::eGlyph_Touch + p_action;
	}
	int person = TwoPlayers() ? s_person : 0;
	if (HintsOwnKeys()) {
		return Glyphs::eGlyph_Key + Binding(person, p_action, eDevice_Keyboard, 0).value;
	}
	return BindingGlyph(Binding(person, p_action, eDevice_Pad, 0), PadSymbols(person));
}

int HintGlyph(int p_action, int p_key)
{
	int glyph = Glyph(p_action);
	return glyph == Glyphs::eGlyph_Key + p_key ? -1 : glyph;
}

int DirectionsGlyph(int p_which)
{
	if (HintsOwnKeys()) {
		return -1;
	}
	int stick = !Touch::Shown() && Binding(0, p_which == 1 ? eAction_MenuLeft : eAction_MenuUp, eDevice_Pad, 0).kind != eKind_Button;
	return Glyphs::Pad(PadSymbols(TwoPlayers() ? s_person : 0), (stick ? Glyphs::eInput_StickUpDown : Glyphs::eInput_UpDown) + p_which);
}

const wchar_t* ButtonText(int p_player, int p_action)
{
	static wchar_t s_text[64];
	int player = p_player == 1 && s_local < 0 ? 1 : 0; // netplay: whoever drives, these are this side's
	if (Touch::Shown()) {
		Glyphs::Code(Glyphs::eGlyph_Touch + p_action, s_text);
	}
	else if (OnPad(player)) {
		Glyphs::Code(BindingGlyph(Binding(player, p_action, eDevice_Pad, 0), PadSymbols(player)), s_text);
	}
	else {
		BindingName(Binding(player, p_action, eDevice_Keyboard, 0), eDevice_Keyboard, s_text, 64);
	}
	return s_text;
}

sBinding Pressed(int p_device)
{
	sBinding bind = {eKind_None, 0};
	int i;
	if (p_device == eDevice_Keyboard) {
		cInputDevice* keyboard = gpInputSystem->GetNextDevice(0, tKeyboard);
		for (i = 0; keyboard && i < Platform::eKey_Count; i++) {
			if (keyboard->IsButtonDown(i)) {
				bind.kind = eKind_Button;
				bind.value = i;
				return bind;
			}
		}
		return bind;
	}
	cInputDevice* pads = Pads(eUser_MenuPads);
	for (i = 0; i < c_maxButton; i++) {
		if (pads->IsButtonDown(i)) {
			bind.kind = eKind_Button;
			bind.value = i;
			return bind;
		}
	}
	for (i = 0; i < 5; i++) {
		float value = c_axes[i][0] ? pads->GetAxisPosition(i) : 0.0f; // not the triggers, which are buttons too
		if (fabs(value) > 0.5) {
			bind.kind = value < 0.0f ? eKind_AxisMinus : eKind_AxisPlus;
			bind.value = i;
			return bind;
		}
	}
	return bind;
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
	if (Platform::Interrupted()) { // asked in the menus too: what happened there must not pause the next race
		s_interrupted = 1;
		s_interruptedAt = gpTimer()->GetTimeInMilliSeconds();
	}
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
			s_person = person;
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
			s_person = person;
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

void Flight(const cControlData& p_data, sFlight& p_flight)
{
	cInputDevice* keyboard = gpInputSystem->GetNextDevice(0, tKeyboard);
	int keys = 0; // which of the pedals are held on the keyboard
	for (int i = 0; keyboard && i < 2 * c_slots; i++) {
		const sBinding& bind = Binding(0, i < c_slots ? eAction_Accelerate : eAction_Reverse, eDevice_Keyboard, i % c_slots);
		if (bind.kind == eKind_Button && keyboard->IsButtonDown(bind.value)) {
			keys |= i < c_slots ? 1 : 2;
		}
	}
	cUserPads& pads = s_pads[eUser_Player1];
	float climb = (float) ((keys & 1) - (keys >> 1)) - pads.GetAxisPosition(1) + pads.GetButton(Platform::ePad_Up)
		- pads.GetButton(Platform::ePad_Down) + Touch::Climb();
	int buttons = p_data.m_Buttons[1];
	int faster = (buttons & 1 && !(keys & 1)) || buttons & 0x10, slower = (buttons & 4 && !(keys & 2)) || buttons & 2;
	p_flight.m_Across = p_data.GetAxis(0);
	p_flight.m_Climb = climb > 1.0f ? 1.0f : climb < -1.0f ? -1.0f : climb;
	p_flight.m_Faster = (float) (faster - slower);
}

void SetLocalPlayer(int p_player)
{
	s_local = p_player;
}

int Interrupted()
{
	int now = s_interrupted && gpTimer()->GetTimeInMilliSeconds() - s_interruptedAt < 3000;
	s_interrupted = 0;
	return now;
}
} // namespace Input
