// The platform layer on SDL3 (Platform.h).
#include "platform/Platform.h"
#include "platform/Replay.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // the system's entry point: calls main() below
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include "platform/PlatformWin32.h"

#include <windows.h>
#else
#include <locale.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#endif

static SDL_Window* s_window;
static int s_textInput;

// Input: written by the event watch and UpdatePads() on the main thread, read by any thread.
static unsigned char s_keys[Platform::eKey_Count];
static unsigned char s_keyPressed[Platform::eKey_Count]; // since the last KeyHit
static SDL_AtomicInt s_mouseX, s_mouseY, s_mouseWheel, s_movedX, s_movedY;
static float s_mousePart[5]; // what is left of each below one, where the system reports fractions
static unsigned char s_mouseButtons[4];
static Uint64 s_mousePressed[4]; // when each last went down: a click can be over before it is read
static unsigned char s_mouseRead[4]; // and has been, in this frame: a menu reads the devices several times in one
static float s_pointerX = -1.0f, s_pointerY;
static int s_padPressed; // since the last PadHit
static SDL_AtomicInt s_interrupted; // PLUS: since the last Interrupted()

// SDL's scancodes (USB) to PC set 1 / DirectInput.
static const struct {
	unsigned short m_Sdl;
	unsigned char m_Code;
} s_scanCodes[] = {
	{SDL_SCANCODE_A, 0x1e}, {SDL_SCANCODE_B, 0x30}, {SDL_SCANCODE_C, 0x2e}, {SDL_SCANCODE_D, 0x20},
	{SDL_SCANCODE_E, 0x12}, {SDL_SCANCODE_F, 0x21}, {SDL_SCANCODE_G, 0x22}, {SDL_SCANCODE_H, 0x23},
	{SDL_SCANCODE_I, 0x17}, {SDL_SCANCODE_J, 0x24}, {SDL_SCANCODE_K, 0x25}, {SDL_SCANCODE_L, 0x26},
	{SDL_SCANCODE_M, 0x32}, {SDL_SCANCODE_N, 0x31}, {SDL_SCANCODE_O, 0x18}, {SDL_SCANCODE_P, 0x19},
	{SDL_SCANCODE_Q, 0x10}, {SDL_SCANCODE_R, 0x13}, {SDL_SCANCODE_S, 0x1f}, {SDL_SCANCODE_T, 0x14},
	{SDL_SCANCODE_U, 0x16}, {SDL_SCANCODE_V, 0x2f}, {SDL_SCANCODE_W, 0x11}, {SDL_SCANCODE_X, 0x2d},
	{SDL_SCANCODE_Y, 0x15}, {SDL_SCANCODE_Z, 0x2c}, {SDL_SCANCODE_1, 0x02}, {SDL_SCANCODE_2, 0x03},
	{SDL_SCANCODE_3, 0x04}, {SDL_SCANCODE_4, 0x05}, {SDL_SCANCODE_5, 0x06}, {SDL_SCANCODE_6, 0x07},
	{SDL_SCANCODE_7, 0x08}, {SDL_SCANCODE_8, 0x09}, {SDL_SCANCODE_9, 0x0a}, {SDL_SCANCODE_0, 0x0b},
	{SDL_SCANCODE_RETURN, 0x1c}, {SDL_SCANCODE_ESCAPE, 0x01}, {SDL_SCANCODE_BACKSPACE, 0x0e},
	{SDL_SCANCODE_TAB, 0x0f}, {SDL_SCANCODE_SPACE, 0x39}, {SDL_SCANCODE_MINUS, 0x0c},
	{SDL_SCANCODE_EQUALS, 0x0d}, {SDL_SCANCODE_LEFTBRACKET, 0x1a}, {SDL_SCANCODE_RIGHTBRACKET, 0x1b},
	{SDL_SCANCODE_BACKSLASH, 0x2b}, {SDL_SCANCODE_NONUSHASH, 0x2b}, {SDL_SCANCODE_SEMICOLON, 0x27},
	{SDL_SCANCODE_APOSTROPHE, 0x28}, {SDL_SCANCODE_GRAVE, 0x29}, {SDL_SCANCODE_COMMA, 0x33},
	{SDL_SCANCODE_PERIOD, 0x34}, {SDL_SCANCODE_SLASH, 0x35}, {SDL_SCANCODE_CAPSLOCK, 0x3a},
	{SDL_SCANCODE_F1, 0x3b}, {SDL_SCANCODE_F2, 0x3c}, {SDL_SCANCODE_F3, 0x3d}, {SDL_SCANCODE_F4, 0x3e},
	{SDL_SCANCODE_F5, 0x3f}, {SDL_SCANCODE_F6, 0x40}, {SDL_SCANCODE_F7, 0x41}, {SDL_SCANCODE_F8, 0x42},
	{SDL_SCANCODE_F9, 0x43}, {SDL_SCANCODE_F10, 0x44}, {SDL_SCANCODE_F11, 0x57}, {SDL_SCANCODE_F12, 0x58},
	{SDL_SCANCODE_F13, 0x64}, {SDL_SCANCODE_F14, 0x65}, {SDL_SCANCODE_F15, 0x66},
	{SDL_SCANCODE_PRINTSCREEN, 0xb7}, {SDL_SCANCODE_SCROLLLOCK, 0x46}, {SDL_SCANCODE_PAUSE, 0xc5},
	{SDL_SCANCODE_INSERT, 0xd2}, {SDL_SCANCODE_HOME, 0xc7}, {SDL_SCANCODE_PAGEUP, 0xc9},
	{SDL_SCANCODE_DELETE, 0xd3}, {SDL_SCANCODE_END, 0xcf}, {SDL_SCANCODE_PAGEDOWN, 0xd1},
	{SDL_SCANCODE_RIGHT, 0xcd}, {SDL_SCANCODE_LEFT, 0xcb}, {SDL_SCANCODE_DOWN, 0xd0}, {SDL_SCANCODE_UP, 0xc8},
	{SDL_SCANCODE_NUMLOCKCLEAR, 0x45}, {SDL_SCANCODE_KP_DIVIDE, 0xb5}, {SDL_SCANCODE_KP_MULTIPLY, 0x37},
	{SDL_SCANCODE_KP_MINUS, 0x4a}, {SDL_SCANCODE_KP_PLUS, 0x4e}, {SDL_SCANCODE_KP_ENTER, 0x9c},
	{SDL_SCANCODE_KP_1, 0x4f}, {SDL_SCANCODE_KP_2, 0x50}, {SDL_SCANCODE_KP_3, 0x51}, {SDL_SCANCODE_KP_4, 0x4b},
	{SDL_SCANCODE_KP_5, 0x4c}, {SDL_SCANCODE_KP_6, 0x4d}, {SDL_SCANCODE_KP_7, 0x47}, {SDL_SCANCODE_KP_8, 0x48},
	{SDL_SCANCODE_KP_9, 0x49}, {SDL_SCANCODE_KP_0, 0x52}, {SDL_SCANCODE_KP_PERIOD, 0x53},
	{SDL_SCANCODE_KP_EQUALS, 0x8d}, {SDL_SCANCODE_NONUSBACKSLASH, 0x56}, {SDL_SCANCODE_APPLICATION, 0xdd},
	{SDL_SCANCODE_INTERNATIONAL1, 0x73}, {SDL_SCANCODE_INTERNATIONAL2, 0x70},
	{SDL_SCANCODE_INTERNATIONAL3, 0x7d}, {SDL_SCANCODE_INTERNATIONAL4, 0x79},
	{SDL_SCANCODE_INTERNATIONAL5, 0x7b}, {SDL_SCANCODE_LCTRL, 0x1d}, {SDL_SCANCODE_LSHIFT, 0x2a},
	{SDL_SCANCODE_LALT, 0x38}, {SDL_SCANCODE_LGUI, 0xdb}, {SDL_SCANCODE_RCTRL, 0x9d},
	{SDL_SCANCODE_RSHIFT, 0x36}, {SDL_SCANCODE_RALT, 0xb8}, {SDL_SCANCODE_RGUI, 0xdc},
};
static unsigned char s_codeOfScancode[SDL_SCANCODE_COUNT];

// Adds a movement's whole part and keeps the rest for the next.
static void Move(SDL_AtomicInt* p_sum, float* p_part, float p_by)
{
	*p_part += p_by;
	int whole = (int) *p_part;
	*p_part -= (float) whole;
	SDL_AddAtomicInt(p_sum, whole);
}

static bool SDLCALL InputWatch(void*, SDL_Event* p_event)
{
	switch (p_event->type) {
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP: {
		int code = p_event->key.scancode < SDL_SCANCODE_COUNT ? s_codeOfScancode[p_event->key.scancode] : 0;
		if (code) {
			s_keys[code] = p_event->key.down ? 0x80 : 0;
			if (p_event->key.down && !p_event->key.repeat) {
				s_keyPressed[code] = 1;
			}
		}
		break;
	}
	case SDL_EVENT_MOUSE_MOTION:
		Move(&s_mouseX, &s_mousePart[0], p_event->motion.xrel);
		Move(&s_mouseY, &s_mousePart[1], p_event->motion.yrel);
		Move(&s_movedX, &s_mousePart[3], p_event->motion.xrel);
		Move(&s_movedY, &s_mousePart[4], p_event->motion.yrel);
		s_pointerX = p_event->motion.x;
		s_pointerY = p_event->motion.y;
		break;
	case SDL_EVENT_MOUSE_WHEEL:
		Move(&s_mouseWheel, &s_mousePart[2], p_event->wheel.y * 120.0f);
		break;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP: {
		// DirectInput's order: left, right, middle.
		int button = p_event->button.button == SDL_BUTTON_RIGHT    ? 1
					 : p_event->button.button == SDL_BUTTON_MIDDLE ? 2
																   : p_event->button.button - 1;
		if (button >= 0 && button < 4) {
			s_mouseButtons[button] = p_event->button.down ? 0x80 : 0;
			if (p_event->button.down) {
				s_mousePressed[button] = SDL_GetTicks();
				s_mouseRead[button] = 0;
			}
		}
		break;
	}
	case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
		if (p_event->gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH || p_event->gbutton.button == SDL_GAMEPAD_BUTTON_EAST ||
			p_event->gbutton.button == SDL_GAMEPAD_BUTTON_START) {
			s_padPressed = 1;
		}
		break;
	case SDL_EVENT_JOYSTICK_REMOVED:
		SDL_SetAtomicInt(&s_interrupted, 1);
		break;
	case SDL_EVENT_FINGER_DOWN: // it is a mouse too: SDL sees to that
		s_padPressed = 1;
		break;
	case SDL_EVENT_WINDOW_FOCUS_LOST:
		memset(s_keys, 0, sizeof(s_keys));
		memset(s_mouseButtons, 0, sizeof(s_mouseButtons));
		break;
	}
	return true;
}

// --- Pads

struct sPad {
	SDL_Gamepad* m_pGamepad; // null for a joystick without the gamepad layout
	SDL_Joystick* m_pJoystick;
	SDL_Haptic* m_pHaptic; // force feedback; else rumble, if any
	Platform::sGamepadInfo m_Info;
	Platform::sGamepad m_State;
	Platform::sForce m_Forces[Platform::eForce_Slots];
	Uint64 m_Start[Platform::eForce_Slots]; // 0: not running
	int m_Effect[Platform::eForce_Slots];   // SDL's haptic effect + 1
	int m_Rumble;                           // can rumble
	Uint16 m_Low, m_High;                   // sent last
	Uint64 m_Sent;
};

static sPad s_pads[8];
static int s_numPads = -1;
static unsigned int s_padSerial; // PLUS

// PLUS: the signs on the pad. Through Steam SDL gives the type of the real pad (Steam tells it in a file); for the Deck's
// own controls, or if that file is missing there, it says Steam's or a plain Xbox pad's.
static Platform::ePadKind PadKind(SDL_Gamepad* p_pad)
{
	const char* deck = SDL_getenv("SteamDeck"); // set by Steam on a Deck
	int onDeck = deck && !strcmp(deck, "1");
	switch (SDL_GetGamepadType(p_pad)) {
	case SDL_GAMEPAD_TYPE_PS3:
	case SDL_GAMEPAD_TYPE_PS4:
	case SDL_GAMEPAD_TYPE_PS5:
		return Platform::ePadKind_PlayStation;
	case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
	case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
	case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
	case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
		return Platform::ePadKind_Switch;
	case SDL_GAMEPAD_TYPE_STEAM:
		return Platform::ePadKind_Deck;
	default:
		return SDL_GetGamepadVendor(p_pad) == 0x28de && (onDeck || SDL_GetGamepadProduct(p_pad) == 0x1205)
				   ? Platform::ePadKind_Deck
				   : Platform::ePadKind_Xbox;
	}
}

static int AxisValue(int p_value) // SDL's -32768..32767 to the game's -255..255
{
	return (p_value * 255 + (p_value < 0 ? -16383 : 16383)) / 32767 < -255
			   ? -255
			   : (p_value * 255 + (p_value < 0 ? -16383 : 16383)) / 32767;
}

static void UpdatePad(sPad* p_pad)
{
	static const SDL_GamepadButton c_buttons[] = {
		SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,           SDL_GAMEPAD_BUTTON_WEST,
		SDL_GAMEPAD_BUTTON_NORTH,         SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
		SDL_GAMEPAD_BUTTON_BACK,          SDL_GAMEPAD_BUTTON_START,          SDL_GAMEPAD_BUTTON_LEFT_STICK,
		SDL_GAMEPAD_BUTTON_RIGHT_STICK,   SDL_GAMEPAD_BUTTON_DPAD_UP,        SDL_GAMEPAD_BUTTON_DPAD_DOWN,
		SDL_GAMEPAD_BUTTON_DPAD_LEFT,     SDL_GAMEPAD_BUTTON_DPAD_RIGHT,     SDL_GAMEPAD_BUTTON_INVALID,
		SDL_GAMEPAD_BUTTON_INVALID,       SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1,  SDL_GAMEPAD_BUTTON_LEFT_PADDLE1,
		SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, SDL_GAMEPAD_BUTTON_LEFT_PADDLE2};
	Platform::sGamepad* state = &p_pad->m_State;
	int i;

	if (p_pad->m_pGamepad) {
		SDL_Gamepad* pad = p_pad->m_pGamepad;
		state->m_Axes[0] = AxisValue(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX));
		state->m_Axes[1] = AxisValue(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY));
		state->m_Axes[2] = AxisValue(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
									 - SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
		state->m_Axes[3] = AxisValue(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX));
		state->m_Axes[4] = AxisValue(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY));
		for (i = 0; i < Platform::ePad_Count; i++) {
			if (c_buttons[i] != SDL_GAMEPAD_BUTTON_INVALID) {
				state->m_Buttons[i] = SDL_GetGamepadButton(pad, c_buttons[i]) ? 0x80 : 0;
			}
		}
		state->m_Buttons[Platform::ePad_LeftTrigger] =
			SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 32767 / 3 ? 0x80 : 0;
		state->m_Buttons[Platform::ePad_RightTrigger] =
			SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 32767 / 3 ? 0x80 : 0;
	}
	else {
		for (i = 0; i < 6 && i < p_pad->m_Info.m_Axes; i++) {
			state->m_Axes[i] = AxisValue(SDL_GetJoystickAxis(p_pad->m_pJoystick, i));
		}
		int buttons = SDL_min(SDL_GetNumJoystickButtons(p_pad->m_pJoystick), 28);
		for (i = 0; i < buttons; i++) {
			state->m_Buttons[i < 10 ? i : i + 4] = SDL_GetJoystickButton(p_pad->m_pJoystick, i) ? 0x80 : 0;
		}
		if (SDL_GetNumJoystickHats(p_pad->m_pJoystick) > 0) {
			Uint8 hat = SDL_GetJoystickHat(p_pad->m_pJoystick, 0);
			state->m_Buttons[Platform::ePad_Up] = hat & SDL_HAT_UP ? 0x80 : 0;
			state->m_Buttons[Platform::ePad_Down] = hat & SDL_HAT_DOWN ? 0x80 : 0;
			state->m_Buttons[Platform::ePad_Left] = hat & SDL_HAT_LEFT ? 0x80 : 0;
			state->m_Buttons[Platform::ePad_Right] = hat & SDL_HAT_RIGHT ? 0x80 : 0;
		}
	}
}

static void ClosePad(sPad* p_pad)
{
	if (p_pad->m_pHaptic) {
		SDL_CloseHaptic(p_pad->m_pHaptic);
	}
	if (p_pad->m_pGamepad) {
		SDL_CloseGamepad(p_pad->m_pGamepad);
	}
	else {
		SDL_CloseJoystick(p_pad->m_pJoystick);
	}
}

// A pad that is plugged in: into the place of an unplugged one of its name, which the game goes on reading, else into the
// next free one.
static void AddPad(SDL_JoystickID p_id)
{
	for (int i = 0; i < s_numPads; i++) { // open already (SDL also tells of those that were there at the start)
		if (SDL_GetJoystickID(s_pads[i].m_pJoystick) == p_id && SDL_JoystickConnected(s_pads[i].m_pJoystick)) {
			return;
		}
	}
	const char* wanted = SDL_GetJoystickNameForID(p_id);
	int slot = 0;
	while (slot < s_numPads && (SDL_JoystickConnected(s_pads[slot].m_pJoystick) ||
								strcmp(s_pads[slot].m_Info.m_Name, wanted ? wanted : ""))) {
		slot++;
	}
	if (slot == s_numPads) { // PLUS: else any unplugged one's
		slot = 0;
		while (slot < s_numPads && SDL_JoystickConnected(s_pads[slot].m_pJoystick)) {
			slot++;
		}
	}
	if (slot == 8) {
		return;
	}
	sPad opened;
	sPad* pad = &opened;
	memset(pad, 0, sizeof(*pad));
	if (SDL_IsGamepad(p_id)) {
		pad->m_pGamepad = SDL_OpenGamepad(p_id);
		pad->m_pJoystick = pad->m_pGamepad ? SDL_GetGamepadJoystick(pad->m_pGamepad) : NULL;
	}
	else {
		pad->m_pJoystick = SDL_OpenJoystick(p_id);
	}
	if (!pad->m_pJoystick) {
		return;
	}

	Platform::sGamepadInfo* info = &pad->m_Info;
	const char* name = SDL_GetJoystickName(pad->m_pJoystick);
	SDL_strlcpy(info->m_Name, name ? name : "", sizeof(info->m_Name));
	int buttons = SDL_min(SDL_GetNumJoystickButtons(pad->m_pJoystick), 28);
	info->m_Buttons = pad->m_pGamepad ? Platform::ePad_Count : buttons > 10 ? buttons + 4 : 14;
	info->m_Kind = pad->m_pGamepad ? PadKind(pad->m_pGamepad) : Platform::ePadKind_Joystick;
	info->m_Serial = ++s_padSerial;
	info->m_RangesKnown = pad->m_pGamepad != NULL;
	info->m_Axes = pad->m_pGamepad ? 5 : SDL_min(SDL_GetNumJoystickAxes(pad->m_pJoystick), 6);

	if (SDL_IsJoystickHaptic(pad->m_pJoystick)) {
		pad->m_pHaptic = SDL_OpenHapticFromJoystick(pad->m_pJoystick);
		if (pad->m_pHaptic && !(SDL_GetHapticFeatures(pad->m_pHaptic) & SDL_HAPTIC_CONSTANT)) {
			SDL_CloseHaptic(pad->m_pHaptic); // a rumble pad
			pad->m_pHaptic = NULL;
		}
	}
	pad->m_Rumble = SDL_GetBooleanProperty(SDL_GetJoystickProperties(pad->m_pJoystick),
										   SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
	info->m_ForceAxes = pad->m_pHaptic ? SDL_min(SDL_max(SDL_GetNumHapticAxes(pad->m_pHaptic), 1), 2)
						: pad->m_Rumble ? 2
										: 0;
	// The timer's thread reads the pads meanwhile: a new one counts only once it is all there.
	sPad old = s_pads[slot];
	s_pads[slot] = opened;
	if (slot < s_numPads) {
		ClosePad(&old);
	}
	else {
		SDL_MemoryBarrierRelease();
		s_numPads++;
	}
}

static void OpenPads()
{
	s_numPads = 0;
	int count = 0;
	SDL_JoystickID* ids = SDL_GetJoysticks(&count);
	for (int i = 0; ids && i < count; i++) {
		AddPad(ids[i]);
	}
	SDL_free(ids);
}

// The rumble of the running effects. No DirectInput rule covers two motors, so: a constant force drives both; a sine
// wave both, more of the heavy (low) motor the slower it is (30 Hz and up: more of the light one); springs and friction
// are nothing to feel without an axis that moves.
static void UpdateRumble(sPad* p_pad)
{
	if (p_pad->m_pHaptic || !p_pad->m_Rumble) {
		return;
	}

	Uint64 now = SDL_GetTicks();
	float low = 0.0f;
	float high = 0.0f;
	for (int i = 0; i < Platform::eForce_Slots; i++) {
		const Platform::sForce* force = &p_pad->m_Forces[i];
		if (!p_pad->m_Start[i]) {
			continue;
		}
		if (force->m_DurationUs != Platform::eForce_Forever && now + 1 - p_pad->m_Start[i] > force->m_DurationUs / 1000) {
			p_pad->m_Start[i] = 0;
			continue;
		}

		float strength = fabsf((float) force->m_Magnitude) / 10000.0f;
		if (force->m_Type == Platform::eForce_Constant) {
			low += strength;
			high += strength;
		}
		else if (force->m_Type == Platform::eForce_Sine && force->m_PeriodUs) {
			float fast = SDL_min(1000000.0f / (float) force->m_PeriodUs / 30.0f, 1.0f);
			low += strength * (1.0f - 0.5f * fast);
			high += strength * (0.5f + 0.5f * fast);
		}
	}

	if (s_window && !(SDL_GetWindowFlags(s_window) & SDL_WINDOW_INPUT_FOCUS)) {
		low = high = 0.0f; // DirectInput's effects stop with the focus
	}

	Uint16 lowValue = (Uint16) (SDL_min(low, 1.0f) * 65535.0f);
	Uint16 highValue = (Uint16) (SDL_min(high, 1.0f) * 65535.0f);
	if (lowValue != p_pad->m_Low || highValue != p_pad->m_High || ((lowValue || highValue) && now - p_pad->m_Sent > 100)) {
		p_pad->m_Low = lowValue;
		p_pad->m_High = highValue;
		p_pad->m_Sent = now;
		// Short, and renewed above: it ends by itself if the game stops asking.
		SDL_RumbleJoystick(p_pad->m_pJoystick, lowValue, highValue, 250);
	}
}

static void UpdatePads()
{
	for (int i = 0; i < s_numPads; i++) {
		UpdatePad(&s_pads[i]);
		UpdateRumble(&s_pads[i]);
	}
}

static sPad* Pad(int p_pad)
{
	return p_pad >= 0 && p_pad < s_numPads ? &s_pads[p_pad] : NULL;
}

int main(int p_argc, char** p_argv)
{
	size_t size = 1;
	int i;
	for (i = 1; i < p_argc; i++) {
		size += strlen(p_argv[i]) + 3;
	}

	// One string again: the game searches it for its switches. Quotes go back around what needs them.
	char* cmdLine = (char*) calloc(size, 1);
	if (!cmdLine) {
		return 1;
	}
	for (i = 1; i < p_argc; i++) {
		const char* quote = strchr(p_argv[i], ' ') ? "\"" : "";
		if (i > 1) {
			strcat(cmdLine, " ");
		}
		strcat(cmdLine, quote);
		strcat(cmdLine, p_argv[i]);
		strcat(cmdLine, quote);
	}

	Replay::Start();
	int result = GameMain(cmdLine);
	free(cmdLine);
	return result;
}

namespace Platform
{

int Init()
{
	static int s_ready; // PLUS: the setup screen (port/setup.cpp) comes before the game
	if (s_ready) {
		return 1;
	}
#ifdef _WIN32
	// As the original: Windows scales the window on a high-density display. (Our own scaling comes with the renderer.)
	SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "unaware");
	SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "101");
	SDL_RegisterApp("Saracen II", CS_HREDRAW | CS_VREDRAW, NULL); // the original's window class
#endif
	SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0"); // eEvent_Close comes from the window only
	for (size_t i = 0; i < SDL_arraysize(s_scanCodes); i++) {
		s_codeOfScancode[s_scanCodes[i].m_Sdl] = s_scanCodes[i].m_Code;
	}
	if (!SDL_Init(SDL_INIT_VIDEO)) {
#ifndef _WIN32
		fprintf(stderr, "no display: %s\n", SDL_GetError());
#endif
		return 0;
	}
	// Without these the game runs, with no pads.
	SDL_InitSubSystem(SDL_INIT_GAMEPAD);
	SDL_InitSubSystem(SDL_INIT_HAPTIC);
	SDL_AddEventWatch(InputWatch, NULL);
	s_ready = 1;
	return 1;
}

void Quit()
{
	SDL_Quit();
}

// --- The window

int OpenWindow(const char* p_title, int p_x, int p_y, int p_width, int p_height, int p_fullscreen)
{
	SDL_Rect screen = {0, 0, 640, 480};
	SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &screen);
	SDL_WindowFlags flags = 0;
	if (p_fullscreen) {
		// Not topmost, as the original's was: such a window covers what Alt-Tab goes to, and taking the flag off when the
		// focus goes puts it above all others that are not. Windows itself keeps the taskbar under a window of the screen's size.
		flags = SDL_WINDOW_BORDERLESS;
		p_x = screen.x;
		p_y = screen.y;
		p_width = screen.w;
		p_height = screen.h;
#ifndef _WIN32
		flags = SDL_WINDOW_FULLSCREEN; // over the whole desktop, without a mode change; Wayland has no other way
#endif
	}
	else {
		if (!Replay::Active()) {
			flags = SDL_WINDOW_RESIZABLE; // PLUS: the back buffer follows (FollowWindowSize)
#ifdef __EMSCRIPTEN__
			flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY; // the screen's pixels, not the page's units
#endif
		}
		p_x = p_x ? p_x : (int) SDL_WINDOWPOS_UNDEFINED;
		p_y = p_y ? p_y : (int) SDL_WINDOWPOS_UNDEFINED;
		p_width = p_width ? p_width : screen.w / 4 * 3;
		p_height = p_height ? p_height : screen.h / 4 * 3;
	}

	SDL_PropertiesID props = SDL_CreateProperties();
	SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, p_title);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, p_x);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, p_y);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, p_width);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, p_height);
	SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, flags);
#ifdef _WIN32
	SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_EXTERNAL_GRAPHICS_CONTEXT_BOOLEAN, true); // Direct3D 8 draws
#endif
	if (Replay::Active()) {
		SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, !getenv("LR2_REPLAY_SHOWN"));
	}
	s_window = SDL_CreateWindowWithProperties(props);
	SDL_DestroyProperties(props);
	if (!s_window) {
		return 0;
	}

#ifndef _WIN32
	// The window frame's toolkit (libdecor's GTK plugin) may have taken the user's locale; the game's files have decimal points.
	setlocale(LC_NUMERIC, "C");
#endif
	if (!Replay::Active()) {
		SDL_RaiseWindow(s_window);
	}
	if (p_fullscreen) {
		// The mouse moves the game, not a pointer: no screen edge stops it.
		SDL_SetWindowRelativeMouseMode(s_window, true);
	}
	return 1;
}

void CloseWindow()
{
	SDL_DestroyWindow(s_window);
	s_window = NULL;
	s_textInput = 0;
}

void GetWindowSize(int* p_width, int* p_height)
{
	*p_width = 0;
	*p_height = 0;
	SDL_GetWindowSizeInPixels(s_window, p_width, p_height);
}

void GetDesktopSize(int* p_width, int* p_height)
{
	const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
	*p_width = mode ? (int) (mode->w * mode->pixel_density + 0.5f) : 0;
	*p_height = mode ? (int) (mode->h * mode->pixel_density + 0.5f) : 0;
}

int GetDesktopRefresh()
{
	const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
	return mode && mode->refresh_rate > 1.0f ? (int) (mode->refresh_rate + 0.5f) : 60;
}

void SetFullscreen(int p_full, int p_width, int p_height)
{
	if (!s_window) {
		return;
	}
#ifdef _WIN32
	SDL_Rect screen = {0, 0, 640, 480};
	SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &screen);
	SDL_SetWindowResizable(s_window, !p_full);
	SDL_SetWindowBordered(s_window, !p_full);
	if (p_full) {
		SDL_SetWindowPosition(s_window, screen.x, screen.y);
		SDL_SetWindowSize(s_window, screen.w, screen.h);
	}
	else {
		SDL_SetWindowSize(s_window, p_width, p_height);
		SDL_SetWindowPosition(s_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
	}
#else
	SDL_SetWindowFullscreen(s_window, p_full != 0);
	if (!p_full) {
		SDL_SyncWindow(s_window);
		SDL_SetWindowResizable(s_window, true);
		SDL_SetWindowSize(s_window, p_width, p_height);
	}
#endif
	SDL_SyncWindow(s_window);
	SDL_SetWindowRelativeMouseMode(s_window, p_full != 0);
	ShowCursor(!p_full);
}

void SetWindowSize(int p_width, int p_height)
{
	SDL_SetWindowSize(s_window, p_width, p_height);
	SDL_SyncWindow(s_window);
}

void* SdlWindow()
{
	return s_window;
}

int WindowVisible()
{
	return Replay::Active() ||
		   (s_window && !(SDL_GetWindowFlags(s_window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED)));
}

void RaiseWindow()
{
	if (s_window) {
		SDL_RaiseWindow(s_window);
	}
}

void ShowCursor(int p_show)
{
	if (p_show) {
		SDL_ShowCursor();
	}
	else {
		SDL_HideCursor();
	}
}

// --- Events

int PollEvent(sEvent* p_event)
{
	// What is left of the last text event. A copy: SDL frees its string at the next pump, and the game may pump (KeyHit)
	// between two characters.
	static char s_textCopy[256];
	static const char* s_text;
	SDL_Event event;

	for (;;) {
		if (s_text) {
			p_event->m_Type = eEvent_Text;
			p_event->m_Char = SDL_StepUTF8(&s_text, NULL);
			if (p_event->m_Char) {
				return 1;
			}
			s_text = NULL;
		}

		if (!SDL_PollEvent(&event)) {
			UpdatePads();
			for (int i = 0; i < 4; i++) { // a frame has gone
				if (s_mousePressed[i] && SDL_GetTicks() - s_mousePressed[i] >= (s_mouseRead[i] ? 100u : 400u)) {
					s_mousePressed[i] = 0;
				}
			}
			return 0;
		}

		switch (event.type) {
		case SDL_EVENT_JOYSTICK_ADDED:
			if (s_numPads >= 0) { // else GamepadCount opens them
				AddPad(event.jdevice.which);
			}
			break;
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
		case SDL_EVENT_QUIT:
			p_event->m_Type = eEvent_Close;
			p_event->m_Char = 0;
			return 1;
		case SDL_EVENT_TEXT_INPUT:
			SDL_strlcpy(s_textCopy, event.text.text, sizeof(s_textCopy));
			s_text = s_textCopy;
			break;
		case SDL_EVENT_KEY_DOWN:
			if (s_textInput) {
				if (event.key.key == SDLK_BACKSPACE) {
					s_text = "\b";
				}
				else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER) {
					s_text = "\r";
				}
			}
			break;
		}
	}
}

void SetTextInput(int p_on)
{
	if (s_window && s_textInput != p_on) {
		s_textInput = p_on;
		if (p_on) {
			SDL_StartTextInput(s_window);
		}
		else {
			SDL_StopTextInput(s_window);
		}
	}
}

int CloseRequested()
{
	SDL_PumpEvents();
	return SDL_HasEvent(SDL_EVENT_QUIT) || SDL_HasEvent(SDL_EVENT_WINDOW_CLOSE_REQUESTED);
}

// --- Time

unsigned int Milliseconds()
{
	if (Replay::Active()) {
		return 1000000 + (unsigned int) (Replay::Microseconds() / 1000);
	}
	return (unsigned int) SDL_GetTicks();
}

unsigned long long Counter()
{
	if (Replay::Active()) {
		return Replay::Microseconds() * 1000;
	}
	return SDL_GetPerformanceCounter();
}

unsigned long long CounterFrequency()
{
	return Replay::Active() ? 1000000000ull : SDL_GetPerformanceFrequency();
}

void Delay(unsigned int p_ms)
{
	if (Replay::Active()) {
		Replay::Delay(p_ms);
		return;
	}
	SDL_Delay(p_ms);
}

static int s_frameLimit;

void SetFrameLimit(int p_perSecond)
{
	s_frameLimit = p_perSecond;
}

void PaceFrame()
{
	static Uint64 s_next;
	if (s_frameLimit <= 0 || Replay::Active()) {
		return;
	}
	Uint64 period = SDL_NS_PER_SECOND / s_frameLimit;
	Uint64 now = SDL_GetTicksNS();
	if (now < s_next && s_next - now <= period) {
		SDL_DelayPrecise(s_next - now);
		s_next += period;
	}
	else { // late: the lost time is not made up by faster frames
		s_next = now + period;
	}
}

#ifdef __EMSCRIPTEN__
int FrameTooEarly()
{
	static Uint64 s_next;
	if (s_frameLimit <= 0 || Replay::Active()) {
		return 0;
	}
	Uint64 period = SDL_NS_PER_SECOND / s_frameLimit;
	Uint64 now = SDL_GetTicksNS() + SDL_NS_PER_MS; // refreshes come a little early and late
	if (now < s_next && s_next - now <= period) {
		return 1;
	}
	s_next = now - s_next < period ? s_next + period : now + period;
	return 0;
}
#endif

struct sTimer {
	void (*m_Callback)(void*);
	void* m_pUser;
	SDL_TimerID m_Id;
};

static sTimer s_timers[8];

static Uint32 SDLCALL TimerCallback(void* p_timer, SDL_TimerID, Uint32 p_interval)
{
	sTimer* timer = (sTimer*) p_timer;
	timer->m_Callback(timer->m_pUser);
	return p_interval;
}

int AddTimer(unsigned int p_ms, void (*p_callback)(void*), void* p_user)
{
	if (Replay::Active()) {
		return Replay::AddTimer(p_ms, p_callback, p_user);
	}

	for (int i = 0; i < 8; i++) {
		sTimer* timer = &s_timers[i];
		if (!timer->m_Id) {
			timer->m_Callback = p_callback;
			timer->m_pUser = p_user;
			timer->m_Id = SDL_AddTimer(p_ms ? p_ms : 1, TimerCallback, timer);
			return timer->m_Id ? i + 1 : 0;
		}
	}

	return 0;
}

void RemoveTimer(int p_id)
{
	if (Replay::Active()) {
		Replay::RemoveTimer(p_id);
		return;
	}

	if (p_id > 0 && p_id <= 8 && s_timers[p_id - 1].m_Id) {
		SDL_RemoveTimer(s_timers[p_id - 1].m_Id);
		s_timers[p_id - 1].m_Id = 0;
	}
}

// --- Locks

struct sLock {
	SDL_Mutex* m_pMutex;
};

sLock* NewLock()
{
	sLock* lock = (sLock*) SDL_malloc(sizeof(sLock)); // not new: the game's heap
	if (lock) {
		lock->m_pMutex = SDL_CreateMutex();
	}
	return lock;
}

int TryLock(sLock* p_lock)
{
	return p_lock && SDL_TryLockMutex(p_lock->m_pMutex);
}

void Unlock(sLock* p_lock)
{
	SDL_UnlockMutex(p_lock->m_pMutex);
}

// --- Input

void ReadKeyboard(unsigned char* p_keys)
{
	if (Replay::Active()) {
		Replay::ReadKeyboard(p_keys);
		return;
	}
	memcpy(p_keys, s_keys, sizeof(s_keys));
}

void SetKey(int p_key, int p_down)
{
	s_keys[p_key & (eKey_Count - 1)] = p_down ? 0x80 : 0;
}

void SetMouse(float p_x, float p_y, int p_button, int p_down)
{
	int width, height;
	if (s_window && SDL_GetWindowSize(s_window, &width, &height)) {
		s_pointerX = p_x * width;
		s_pointerY = p_y * height;
		s_mouseButtons[p_button & 3] = p_down ? 0x80 : 0;
	}
}

void SetPad(int p_button, int p_down)
{
	static SDL_Joystick* s_pad;
	if (!s_pad) {
		SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); // several games on one screen
		SDL_VirtualJoystickDesc desc;
		SDL_INIT_INTERFACE(&desc);
		desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
		desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
		desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
		desc.name = "Script";
		s_pad = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
	}
	if (s_pad) {
		SDL_SetJoystickVirtualButton(s_pad, p_button, p_down != 0);
	}
}

int KeyHit(int p_key)
{
	if (Replay::Active()) {
		return Replay::KeyHit(p_key);
	}

	SDL_PumpEvents();
	int hit = s_keyPressed[p_key];
	s_keyPressed[p_key] = 0;
	return hit;
}

int PadHit()
{
	if (Replay::Active()) {
		return 0;
	}

	SDL_PumpEvents();
	int hit = s_padPressed;
	s_padPressed = 0;
	return hit;
}

void ReadMouse(sMouse* p_mouse)
{
	if (Replay::Active()) {
		memset(p_mouse, 0, sizeof(*p_mouse));
		Replay::ReadMouse(p_mouse);
		return;
	}

	p_mouse->m_X = SDL_SetAtomicInt(&s_mouseX, 0);
	p_mouse->m_Y = SDL_SetAtomicInt(&s_mouseY, 0);
	p_mouse->m_Wheel = SDL_SetAtomicInt(&s_mouseWheel, 0);
	memcpy(p_mouse->m_Buttons, s_mouseButtons, sizeof(s_mouseButtons));
	for (int i = 0; i < 4; i++) {
		if (s_mousePressed[i]) {
			p_mouse->m_Buttons[i] = 0x80;
			s_mouseRead[i] = 1;
		}
	}
}

int PointerPosition(float* p_x, float* p_y)
{
	if (Replay::Active()) {
		return Replay::Pointer(p_x, p_y);
	}
	int width, height;
	if (s_pointerX < 0.0f || !s_window || SDL_GetWindowRelativeMouseMode(s_window) || !SDL_GetWindowSize(s_window, &width, &height) ||
		width <= 0 || height <= 0) {
		*p_x = (float) SDL_SetAtomicInt(&s_movedX, 0);
		*p_y = (float) SDL_SetAtomicInt(&s_movedY, 0);
		return 0;
	}
	*p_x = s_pointerX / width;
	*p_y = s_pointerY / height;
	return 1;
}

#ifdef __EMSCRIPTEN__
// Bits 0 to 9: the race's buttons; 10 to 16: the menus'; 17 to 20: left, right, up, down; 21 to 28: the wheel, signed; 29:
// the controls are shown, 30: and lie on the picture.
EM_JS(int, PageTouch, (int p_set), { return Module["touch"] ? Module["touch"](p_set) | 0 : 0; });
#endif

int ReadTouch(eTouchSet p_set, sTouch* p_touch)
{
	memset(p_touch, 0, sizeof(*p_touch));
#ifdef __EMSCRIPTEN__
	static const char* s_touched = getenv("LR2_REPLAY_TOUCH"); // PLUS: the site's test flies by script and touch
	int held = Replay::Active() && !s_touched ? 0 : PageTouch(p_set);
	if (held) {
		p_touch->m_Race = held & 0x3ff;
		p_touch->m_Menu = held >> 10 & 0x7f;
		p_touch->m_Across = (held >> 18 & 1) - (held >> 17 & 1);
		p_touch->m_Down = (held >> 20 & 1) - (held >> 19 & 1);
		p_touch->m_Steer = (float) (signed char) (held >> 21 & 0xff) / 127.0f;
		p_touch->m_Shown = held >> 30 & 1 ? 2 : held >> 29 & 1;
		return 1;
	}
#endif
	return 0;
}

int GamepadCount()
{
	if (Replay::Active()) {
		return Replay::GamepadCount();
	}

	if (s_numPads < 0) {
		OpenPads();
	}
	return s_numPads;
}

void GetGamepadInfo(int p_pad, sGamepadInfo* p_info)
{
	memset(p_info, 0, sizeof(*p_info));
	if (Replay::Active()) {
		Replay::GetGamepadInfo(p_pad, p_info);
		return;
	}
	if (sPad* pad = Pad(p_pad)) {
		*p_info = pad->m_Info;
	}
}

void ReadGamepad(int p_pad, sGamepad* p_state)
{
	memset(p_state, 0, sizeof(*p_state));
	if (Replay::Active()) {
		Replay::ReadGamepad(p_pad, p_state);
		return;
	}
	sPad* pad = Pad(p_pad);
	if (pad && SDL_JoystickConnected(pad->m_pJoystick)) {
		*p_state = pad->m_State;
	}
}

int GamepadConnected(int p_pad)
{
	if (Replay::Active()) {
		return p_pad < Replay::GamepadCount();
	}
	sPad* pad = Pad(p_pad);
	return pad && SDL_JoystickConnected(pad->m_pJoystick);
}

// How long the machine has slept since it started, in ms (0: this system does not tell).
static long long SleptMs()
{
#if defined(__linux__)
	timespec all, awake;
	if (clock_gettime(CLOCK_BOOTTIME, &all) || clock_gettime(CLOCK_MONOTONIC, &awake)) {
		return 0;
	}
	return (all.tv_sec - awake.tv_sec) * 1000LL + (all.tv_nsec - awake.tv_nsec) / 1000000;
#elif defined(_WIN32)
	typedef BOOL(WINAPI * tUnbiased)(ULONGLONG*);
	typedef ULONGLONG(WINAPI * tTicks)();
	static HMODULE s_kernel = GetModuleHandleA("kernel32.dll");
	static tUnbiased s_unbiased = (tUnbiased) (void*) GetProcAddress(s_kernel, "QueryUnbiasedInterruptTime");
	static tTicks s_ticks = (tTicks) (void*) GetProcAddress(s_kernel, "GetTickCount64");
	ULONGLONG awake;
	if (!s_unbiased || !s_ticks || !s_unbiased(&awake)) {
		return 0;
	}
	return (long long) s_ticks() - (long long) (awake / 10000);
#else
	return 0;
#endif
}

int Interrupted()
{
	if (Replay::Active()) {
		return Replay::Interrupted();
	}
	static long long s_slept = SleptMs();
	long long slept = SleptMs();
	int woke = slept - s_slept > 1000;
	s_slept = slept;
	return SDL_SetAtomicInt(&s_interrupted, 0) || woke;
}

// --- Files

struct sFile {
	SDL_IOStream* m_pStream;
};

struct sNameSearch {
	const char* m_Want;
	char m_Found[256];
};

static SDL_EnumerationResult SDLCALL FindName(void* p_search, const char*, const char* p_name)
{
	sNameSearch* search = (sNameSearch*) p_search;
	if (!SDL_strcasecmp(p_name, search->m_Want)) {
		SDL_strlcpy(search->m_Found, p_name, sizeof(search->m_Found));
		if (!strcmp(p_name, search->m_Want)) {
			return SDL_ENUM_SUCCESS; // the very name: of two that differ in case only, it wins
		}
	}
	return SDL_ENUM_CONTINUE;
}

// Part by part, each looked up without regard to case; a part that is not there stays as written.
static void WalkPath(const char* p_path, char* p_out, size_t p_size)
{
	char built[1024] = "";
	const char* part = p_path;
	if (part[0] == '/' && part[1] == '/') {
		SDL_strlcpy(p_out, p_path, p_size); // a network name
		return;
	}
	if (part[0] == '/') {
		SDL_strlcpy(built, "/", sizeof(built));
		part++;
	}
	else if (part[0] && part[1] == ':' && part[2] == '/') {
		SDL_strlcpy(built, p_path, 4);
		part += 3;
	}

	while (*part) {
		const char* end = strchr(part, '/');
		size_t length = end ? (size_t) (end - part) : strlen(part);
		char name[256];
		SDL_strlcpy(name, part, SDL_min(length + 1, sizeof(name)));

		sNameSearch search;
		search.m_Want = name;
		search.m_Found[0] = 0;
		if (length && strcmp(name, ".") && strcmp(name, "..")) {
			SDL_EnumerateDirectory(built[0] ? built : ".", FindName, &search);
		}
		SDL_strlcat(built, search.m_Found[0] ? search.m_Found : name, sizeof(built));
		part += length;
		if (*part) {
			SDL_strlcat(built, "/", sizeof(built));
			part++;
		}
	}
	SDL_strlcpy(p_out, built, p_size);
}

void ResolvePath(const char* p_path, char* p_out, int p_size)
{
	char path[1024];
	SDL_strlcpy(path, p_path, sizeof(path));
	for (char* c = path; *c; c++) {
		if (*c == '\\') {
			*c = '/';
		}
	}
	// A system that ignores case finds it as it is. (The hint is the test's.)
	if (!SDL_GetHintBoolean("LR2_FILE_WALK", false) && SDL_GetPathInfo(path, NULL)) {
		SDL_strlcpy(p_out, path, p_size);
		return;
	}
	WalkPath(path, p_out, p_size);
}

sFile* FileOpen(const char* p_path, eOpenMode p_mode)
{
	char path[1024];
	ResolvePath(p_path, path, sizeof(path));
	SDL_IOStream* stream = SDL_IOFromFile(path, p_mode == eOpen_Create ? "w+b" : p_mode == eOpen_Update ? "r+b" : "rb");
	if (!stream && p_mode == eOpen_Update && !SDL_GetPathInfo(path, NULL)) {
		stream = SDL_IOFromFile(path, "w+b");
	}
	if (!stream) {
		return NULL;
	}
	sFile* file = (sFile*) SDL_malloc(sizeof(sFile)); // not new: that is the game's heap in this program
	file->m_pStream = stream;
	return file;
}

void FileClose(sFile* p_file)
{
	if (p_file) {
		SDL_CloseIO(p_file->m_pStream);
		SDL_free(p_file);
	}
}

int FileRead(sFile* p_file, void* p_buf, unsigned int p_size)
{
	if (!p_file) {
		return -1;
	}
	unsigned int done = 0;
	while (done < p_size) {
		size_t read = SDL_ReadIO(p_file->m_pStream, (char*) p_buf + done, p_size - done);
		if (!read) {
			if (!done && SDL_GetIOStatus(p_file->m_pStream) == SDL_IO_STATUS_ERROR) {
				return -1;
			}
			break;
		}
		done += (unsigned int) read;
	}
	return (int) done;
}

int FileWrite(sFile* p_file, const void* p_buf, unsigned int p_size)
{
	if (!p_file) {
		return -1;
	}
	size_t written = SDL_WriteIO(p_file->m_pStream, p_buf, p_size);
	return !written && p_size ? -1 : (int) written;
}

long long FileSeek(sFile* p_file, long long p_offset, eSeek p_from)
{
	if (!p_file) {
		return -1;
	}
	return SDL_SeekIO(p_file->m_pStream, p_offset,
					  p_from == eSeek_Set ? SDL_IO_SEEK_SET : p_from == eSeek_End ? SDL_IO_SEEK_END : SDL_IO_SEEK_CUR);
}

// Not SDL_GetIOSize: SDL buffers writes and that asks the system, which has not seen them yet. A seek writes them out.
long long FileSize(sFile* p_file)
{
	if (!p_file) {
		return -1;
	}
	Sint64 at = SDL_TellIO(p_file->m_pStream);
	Sint64 size = SDL_SeekIO(p_file->m_pStream, 0, SDL_IO_SEEK_END);
	if (at < 0 || SDL_SeekIO(p_file->m_pStream, at, SDL_IO_SEEK_SET) < 0) {
		return -1;
	}
	return size;
}

int SaveFile(const char* p_path, const void* p_buf, unsigned int p_size)
{
	char path[1024], side[1024 + 4];
	ResolvePath(p_path, path, sizeof(path));
	SDL_snprintf(side, sizeof(side), "%s.new", path);
	SDL_IOStream* stream = SDL_IOFromFile(side, "wb");
	if (!stream) {
		return 0;
	}
	// The hint is the test's: a disk that fills up half way.
	unsigned int size = SDL_GetHintBoolean("LR2_SAVE_FAIL", false) ? p_size / 2 : p_size;
	bool ok = SDL_WriteIO(stream, p_buf, size) == p_size && SDL_FlushIO(stream);
	ok = SDL_CloseIO(stream) && ok;
	ok = ok && SDL_RenamePath(side, path);
	if (!ok) {
		SDL_RemovePath(side);
	}
	return ok;
}

int PathExists(const char* p_path)
{
	char path[1024];
	ResolvePath(p_path, path, sizeof(path));
	return SDL_GetPathInfo(path, NULL);
}

int RenameFile(const char* p_from, const char* p_to)
{
	char from[1200], to[1200];
	ResolvePath(p_from, from, sizeof(from));
	ResolvePath(p_to, to, sizeof(to));
	// The hint is the test's: which one of a run's fails, or, below 0, before which one the program ends as by a power cut.
	static int s_count;
	const char* hint = SDL_GetHint("LR2_RENAME_FAIL");
	int stop = hint ? SDL_atoi(hint) : 0;
	s_count++;
	if (stop == s_count) {
		return 0;
	}
	if (stop == -s_count) {
		_exit(9);
	}
	return !SDL_GetPathInfo(to, NULL) && SDL_RenamePath(from, to);
}

static int LocalDate(SDL_Time p_time, sDate* p_date)
{
	SDL_DateTime local;
	if (!SDL_TimeToDateTime(p_time, &local, true)) {
		SDL_zerop(p_date);
		return 0;
	}
	p_date->m_Year = local.year;
	p_date->m_Month = local.month;
	p_date->m_Day = local.day;
	p_date->m_Hour = local.hour;
	p_date->m_Minute = local.minute;
	p_date->m_Second = local.second;
	return 1;
}

int FileDate(const char* p_path, sDate* p_date)
{
	char path[1200];
	ResolvePath(p_path, path, sizeof(path));
	SDL_PathInfo info;
	return SDL_GetPathInfo(path, &info) && LocalDate(info.modify_time, p_date);
}

void Now(sDate* p_date)
{
	SDL_Time now = 0;
	SDL_GetCurrentTime(&now);
	LocalDate(now, p_date);
}

int MakeDirectory(const char* p_path)
{
	char path[1024];
	ResolvePath(p_path, path, sizeof(path));
	return SDL_CreateDirectory(path);
}

int ChangeDirectory(const char* p_path)
{
	char path[1024];
	ResolvePath(p_path, path, sizeof(path));
#ifdef _WIN32
	wchar_t wide[1024]; // PLUS: the path is UTF-8
	return MultiByteToWideChar(CP_UTF8, 0, path, -1, wide, 1024) && SetCurrentDirectoryW(wide);
#else
	return chdir(path) == 0;
#endif
}

void UserPath(char* p_out, int p_size)
{
	// LR2_USER_DIR: another directory, so that a test run leaves the real saves alone (PORTING.md "Play it").
	const char* other = SDL_getenv("LR2_USER_DIR");
	if (other && *other) {
		SDL_strlcpy(p_out, other, p_size);
	}
	else {
#ifdef _WIN32
		const char* folder = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
		SDL_strlcpy(p_out, folder ? folder : ".", p_size);
#else
		char* folder = SDL_GetPrefPath("LEGO Media", "LEGO Racers 2");
		SDL_strlcpy(p_out, folder ? folder : ".", p_size);
		SDL_free(folder);
#endif
	}
	size_t length = strlen(p_out);
	if (length && (p_out[length - 1] == '/' || p_out[length - 1] == '\\')) {
		p_out[length - 1] = 0;
	}
}

// --- Force feedback

static void RunHaptic(sPad* p_pad, int p_slot, const sForce* p_force)
{
	SDL_HapticEffect effect;
	SDL_zero(effect);
	Uint32 length =
		p_force->m_DurationUs == eForce_Forever ? SDL_HAPTIC_INFINITY : SDL_max(p_force->m_DurationUs / 1000, 1u);
	SDL_HapticDirection direction;
	SDL_zero(direction);
	direction.type = SDL_HAPTIC_CARTESIAN;
	direction.dir[0] = p_force->m_Direction[0];
	direction.dir[1] = p_force->m_Direction[1];

	switch (p_force->m_Type) {
	case eForce_Constant:
		effect.type = SDL_HAPTIC_CONSTANT;
		effect.constant.direction = direction;
		effect.constant.length = length;
		effect.constant.level = (Sint16) (p_force->m_Magnitude * 32767 / 10000);
		break;
	case eForce_Sine:
		effect.type = SDL_HAPTIC_SINE;
		effect.periodic.direction = direction;
		effect.periodic.length = length;
		effect.periodic.period = (Uint16) SDL_min(p_force->m_PeriodUs / 1000, 65535u);
		effect.periodic.magnitude = (Sint16) (p_force->m_Magnitude * 32767 / 10000);
		break;
	default:
		effect.type = p_force->m_Type == eForce_Spring ? SDL_HAPTIC_SPRING : SDL_HAPTIC_FRICTION;
		effect.condition.direction = direction;
		effect.condition.length = length;
		for (int i = 0; i < p_force->m_Axes && i < 3; i++) {
			effect.condition.right_sat[i] = effect.condition.left_sat[i] = 0xffff;
			effect.condition.right_coeff[i] = effect.condition.left_coeff[i] =
				(Sint16) (p_force->m_Coefficient * 32767 / 10000);
		}
		break;
	}

	int id = p_pad->m_Effect[p_slot] - 1;
	if (id < 0 || !SDL_UpdateHapticEffect(p_pad->m_pHaptic, id, &effect)) {
		id = SDL_CreateHapticEffect(p_pad->m_pHaptic, &effect);
		p_pad->m_Effect[p_slot] = id + 1;
	}
	if (id >= 0) {
		SDL_RunHapticEffect(p_pad->m_pHaptic, id, 1);
	}
}

void StartForce(int p_pad, int p_slot, const sForce* p_force)
{
	if (Replay::Active()) {
		Replay::Force(p_pad, p_slot, p_force);
		return;
	}
	sPad* pad = Pad(p_pad);
	if (!pad || p_slot < 0 || p_slot >= eForce_Slots) {
		return;
	}
	pad->m_Forces[p_slot] = *p_force;
	pad->m_Start[p_slot] = SDL_GetTicks() + 1; // 0 is "not running"
	if (pad->m_pHaptic) {
		RunHaptic(pad, p_slot, p_force);
	}
	UpdateRumble(pad);
}

void StopForce(int p_pad, int p_slot)
{
	if (Replay::Active()) {
		Replay::Force(p_pad, p_slot, NULL);
		return;
	}
	sPad* pad = Pad(p_pad);
	if (!pad || p_slot < 0 || p_slot >= eForce_Slots) {
		return;
	}
	pad->m_Start[p_slot] = 0;
	if (pad->m_pHaptic && pad->m_Effect[p_slot]) {
		SDL_StopHapticEffect(pad->m_pHaptic, pad->m_Effect[p_slot] - 1);
	}
	UpdateRumble(pad);
}

void StopAllForces(int p_pad)
{
	for (int i = 0; i < eForce_Slots; i++) {
		StopForce(p_pad, i);
	}
}

void SetAutoCentre(int p_pad, int p_on)
{
	sPad* pad = Pad(p_pad);
	if (pad && pad->m_pHaptic) {
		SDL_SetHapticAutocenter(pad->m_pHaptic, p_on ? 100 : 0);
	}
}

// --- Windows only

#ifdef _WIN32

int ClaimSingleInstance(const char* p_title)
{
	if (Replay::Active()) {
		return 1; // runs side by side
	}
	if (CreateMutexA(NULL, FALSE, "Saracen II") && GetLastError() != ERROR_ALREADY_EXISTS) {
		return 1;
	}

	HWND other = FindWindowA("Saracen II", p_title);
	if (other) {
		if (IsIconic(other)) {
			ShowWindow(other, SW_RESTORE);
		}
		SetForegroundWindow(other);
	}
	return 0;
}

int ErrorBox(const char* p_message)
{
	if (Replay::Active()) {
		Replay::Fail(p_message);
	}
	return MessageBoxA(NULL, p_message, "Error", MB_OKCANCEL | MB_ICONINFORMATION | MB_SYSTEMMODAL | MB_SETFOREGROUND) == IDOK;
}

void* NativeWindow()
{
	return SDL_GetPointerProperty(SDL_GetWindowProperties(s_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
}

void* NativeInstance()
{
	return GetModuleHandleA(NULL);
}

int DriveType(const char* p_root)
{
	switch (GetDriveTypeA(p_root)) {
	case DRIVE_REMOVABLE:
		return 0;
	case DRIVE_FIXED:
		return 1;
	case DRIVE_REMOTE:
		return 2;
	case DRIVE_CDROM:
		return 4;
	case DRIVE_RAMDISK:
		return 3;
	default:
		return 5;
	}
}

int UserSetting(const char* p_key, const char* p_name, int* p_value, int p_write)
{
	HKEY key = 0;
	DWORD disposition = 0;
	int ok = 0;

	RegCreateKeyExA(HKEY_CURRENT_USER, p_key, 0, 0, 0, KEY_ALL_ACCESS, 0, &key, &disposition);
	if (p_write) {
		RegSetValueExA(key, p_name, 0, REG_DWORD, (BYTE*) p_value, 4);
		ok = 1;
	}
	else if (disposition == REG_OPENED_EXISTING_KEY) {
		DWORD size = 4;
		int value;
		if (RegQueryValueExA(key, p_name, 0, 0, (BYTE*) &value, &size) == 0) {
			*p_value = value;
			ok = 1;
		}
	}

	RegCloseKey(key);
	return ok;
}

int InstallSetting(const char* p_key, const char* p_name, char* p_out, int p_size)
{
	// The installer is 32-bit, so its keys are in the 32-bit view. Only opened, not made as the original does: that needs
	// rights a 64-bit program does not get.
	HKEY key = 0;
	if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, p_key, 0, KEY_READ | KEY_WOW64_32KEY, &key) != ERROR_SUCCESS) {
		return 0;
	}

	// The layer's paths are UTF-8, and the registry's strings may come without their 0.
	wchar_t name[64];
	wchar_t value[512];
	DWORD size = sizeof(value) - sizeof(wchar_t);
	DWORD type = 0;
	int ok = 0;
	if (MultiByteToWideChar(CP_UTF8, 0, p_name, -1, name, 64) &&
		RegQueryValueExW(key, name, 0, &type, (BYTE*) value, &size) == ERROR_SUCCESS && type == REG_SZ) {
		value[size / sizeof(wchar_t)] = 0;
		ok = WideCharToMultiByte(CP_UTF8, 0, value, -1, p_out, p_size, NULL, NULL) != 0;
	}
	RegCloseKey(key);
	return ok;
}

#else

int ErrorBox(const char* p_message)
{
	const SDL_MessageBoxButtonData buttons[] = {
		{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "OK"},
		{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
	};
	SDL_MessageBoxData box = {SDL_MESSAGEBOX_ERROR, NULL, "Error", p_message, 2, buttons, NULL};
	int button = 0;
	return SDL_ShowMessageBox(&box, &button) && button == 1;
}

int ClaimSingleInstance(const char*)
{
	return 1;
}

int DriveType(const char*)
{
	return 1;
}

// The registry's place takes "settings.txt" in the user directory: a line "name=number" for each setting.
int UserSetting(const char*, const char* p_name, int* p_value, int p_write)
{
	char path[1024];
	UserPath(path, sizeof(path) - 16);
	SDL_strlcat(path, "/settings.txt", sizeof(path));
	char* text = (char*) SDL_LoadFile(path, NULL);

	char rest[1024] = ""; // the other settings
	size_t length = strlen(p_name);
	int found = 0;
	char* next = NULL;
	for (char* line = text ? SDL_strtok_r(text, "\r\n", &next) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &next)) {
		if (!strncmp(line, p_name, length) && line[length] == '=') {
			found = 1;
			if (!p_write) {
				*p_value = atoi(line + length + 1);
			}
		}
		else {
			SDL_strlcat(rest, line, sizeof(rest));
			SDL_strlcat(rest, "\n", sizeof(rest));
		}
	}
	SDL_free(text);
	if (!p_write) {
		return found;
	}

	char all[1200];
	SDL_snprintf(all, sizeof(all), "%s%s=%d\n", rest, p_name, *p_value);
	return SaveFile(path, all, (unsigned int) strlen(all));
}

int InstallSetting(const char*, const char*, char*, int)
{
	return 0;
}

#endif

} // namespace Platform
