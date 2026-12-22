// The platform layer's input and files, without hardware: SDL events put into the queue and a virtual gamepad, read back through
// Platform.h. The harness replaces these functions in the game, so nothing else runs them. tools/port.py gate.
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static int s_failed, s_checks;

#define CHECK(x)                                                                                                       \
	do {                                                                                                               \
		s_checks++;                                                                                                    \
		if (!(x)) {                                                                                                    \
			printf("FAIL line %d: %s\n", __LINE__, #x);                                                                \
			s_failed++;                                                                                                \
		}                                                                                                              \
	} while (0)

static void Pump()
{
	Platform::sEvent event;
	while (Platform::PollEvent(&event)) {
	}
}

static void Key(SDL_Scancode p_code, bool p_down)
{
	SDL_Event e;
	SDL_zero(e);
	e.type = p_down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	e.key.scancode = p_code;
	e.key.down = p_down;
	SDL_PushEvent(&e);
}

static int s_low, s_high; // what the virtual pad's motors got last

static bool SDLCALL Rumble(void*, Uint16 p_low, Uint16 p_high)
{
	s_low = p_low;
	s_high = p_high;
	return true;
}

static void TestKeyboard()
{
	unsigned char keys[Platform::eKey_Count];
	Key(SDL_SCANCODE_UP, true);
	Key(SDL_SCANCODE_KP_8, true);
	Pump();
	Platform::ReadKeyboard(keys);
	CHECK(keys[0xc8] == 0x80 && keys[0x48] == 0x80 && keys[0xd0] == 0);
	Key(SDL_SCANCODE_UP, false);
	Key(SDL_SCANCODE_KP_8, false);
	Pump();
	Platform::ReadKeyboard(keys);
	CHECK(keys[0xc8] == 0 && keys[0x48] == 0);

	// Down and up again between two looks is still one hit.
	Platform::KeyHit(Platform::eKey_F10);
	Key(SDL_SCANCODE_F10, true);
	Key(SDL_SCANCODE_F10, false);
	Pump();
	CHECK(Platform::KeyHit(Platform::eKey_F10) == 1);
	CHECK(Platform::KeyHit(Platform::eKey_F10) == 0);
	Key(SDL_SCANCODE_F10, true);
	Pump();
	CHECK(Platform::KeyHit(Platform::eKey_F10) == 1 && Platform::KeyHit(Platform::eKey_F10) == 0); // held: once
	Key(SDL_SCANCODE_F10, false);

	Key(SDL_SCANCODE_A, true);
	SDL_Event e;
	SDL_zero(e);
	e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
	SDL_PushEvent(&e);
	Pump();
	Platform::ReadKeyboard(keys);
	CHECK(keys[0x1e] == 0);
}

static void TestMouse()
{
	Platform::sMouse mouse;
	Platform::ReadMouse(&mouse);

	SDL_Event e;
	for (int i = 0; i < 2; i++) {
		SDL_zero(e);
		e.type = SDL_EVENT_MOUSE_MOTION;
		e.motion.xrel = 7.0f;
		e.motion.yrel = -3.0f;
		SDL_PushEvent(&e);
	}
	SDL_zero(e);
	e.type = SDL_EVENT_MOUSE_WHEEL;
	e.wheel.y = 1.0f;
	SDL_PushEvent(&e);
	SDL_zero(e);
	e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
	e.button.button = SDL_BUTTON_RIGHT;
	e.button.down = true;
	SDL_PushEvent(&e);
	Pump();
	Platform::ReadMouse(&mouse);
	CHECK(mouse.m_X == 14 && mouse.m_Y == -6 && mouse.m_Wheel == 120);
	CHECK(mouse.m_Buttons[1] && !mouse.m_Buttons[0] && !mouse.m_Buttons[2]);
	Platform::ReadMouse(&mouse);
	CHECK(mouse.m_X == 0 && mouse.m_Wheel == 0 && mouse.m_Buttons[1]); // movement once, buttons while held
}

static void TestGamepad()
{
	SDL_VirtualJoystickDesc desc;
	SDL_INIT_INTERFACE(&desc);
	desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
	desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
	desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
	desc.name = "lr2 test pad";
	desc.Rumble = Rumble;
	SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
	CHECK(id != 0);
	Pump();

	int count = Platform::GamepadCount();
	int pad = -1;
	Platform::sGamepadInfo info;
	for (int i = 0; i < count; i++) {
		Platform::GetGamepadInfo(i, &info);
		if (!strcmp(info.m_Name, desc.name)) {
			pad = i;
		}
	}
	CHECK(pad >= 0);
	if (pad < 0) {
		return;
	}
	Platform::GetGamepadInfo(pad, &info);
	CHECK(info.m_Buttons == 10 && info.m_Axes == 5 && info.m_ForceAxes == 2);

	SDL_Joystick* joystick = SDL_GetJoystickFromID(id);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 32767);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, -32768);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 32767);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
	SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, true);
	Pump();
	Platform::sGamepad state;
	Platform::ReadGamepad(pad, &state);
	CHECK(state.m_Axes[0] == 255 && state.m_Axes[1] == -255 && state.m_Axes[2] == 255);
	CHECK(state.m_Axes[3] == 0 && state.m_Axes[5] == 0);
	CHECK(state.m_Buttons[3] && !state.m_Buttons[0]);

	Platform::sForce force;
	memset(&force, 0, sizeof(force));
	force.m_Type = Platform::eForce_Constant;
	force.m_Axes = 2;
	force.m_Magnitude = 5000;
	force.m_DurationUs = Platform::eForce_Forever;
	Platform::StartForce(pad, 0, &force);
	CHECK(s_low == 32767 && s_high == 32767);
	force.m_Type = Platform::eForce_Sine;
	force.m_Magnitude = 2000;
	force.m_PeriodUs = 1000000;
	force.m_DurationUs = 50000;
	Platform::StartForce(pad, 1, &force);
	CHECK(s_low > 32767 && s_high > 32767 && s_low > s_high);
	SDL_Delay(80);
	Pump(); // the timed one has run out
	CHECK(s_low == 32767 && s_high == 32767);
	Platform::StopAllForces(pad);
	CHECK(s_low == 0 && s_high == 0);
	force.m_Type = Platform::eForce_Spring;
	force.m_Coefficient = 10000;
	force.m_DurationUs = Platform::eForce_Forever;
	Platform::StartForce(pad, 2, &force);
	CHECK(s_low == 0 && s_high == 0);

	SDL_DetachVirtualJoystick(id);
	Pump();
	Platform::ReadGamepad(pad, &state);
	CHECK(state.m_Axes[0] == 0 && !state.m_Buttons[3]);
}

static void TestFiles()
{
	char* temp = SDL_GetCurrentDirectory();
	char root[1024];
	SDL_snprintf(root, sizeof(root), "%slr2-platform-test-%u", temp, (unsigned) SDL_GetTicksNS());
	SDL_free(temp);
	CHECK(Platform::MakeDirectory(root));
	CHECK(Platform::MakeDirectory(root)); // there already

	char path[1200];
	SDL_snprintf(path, sizeof(path), "%s\\Game Data", root);
	CHECK(Platform::MakeDirectory(path));
	SDL_snprintf(path, sizeof(path), "%s\\Game Data\\Menu.Dat", root);
	Platform::sFile* file = Platform::FileOpen(path, Platform::eOpen_Create);
	CHECK(file != NULL);
	CHECK(Platform::FileWrite(file, "0123456789", 10) == 10);
	CHECK(Platform::FileSize(file) == 10);
	Platform::FileClose(file);

	// Another case and both slashes, with the parts looked up one by one (as on a system that minds case).
	SDL_SetHint("LR2_FILE_WALK", "1");
	SDL_snprintf(path, sizeof(path), "%s/GAME DATA\\menu.dat", root);
	char resolved[1200];
	Platform::ResolvePath(path, resolved, sizeof(resolved));
	size_t length = strlen(resolved);
	CHECK(length > 18 && !strcmp(resolved + length - 18, "Game Data/Menu.Dat"));
	CHECK(Platform::PathExists(path));
	file = Platform::FileOpen(path, Platform::eOpen_Read);
	CHECK(file != NULL);
	char buf[16] = {0};
	CHECK(Platform::FileSeek(file, -4, Platform::eSeek_End) == 6);
	CHECK(Platform::FileRead(file, buf, 16) == 4 && !memcmp(buf, "6789", 4));
	CHECK(Platform::FileSeek(file, 2, Platform::eSeek_Set) == 2 && Platform::FileSeek(file, 1, Platform::eSeek_Current) == 3);
	CHECK(Platform::FileWrite(file, "x", 1) == -1); // opened to read
	Platform::FileClose(file);

	// Update keeps what is there; a new name in a folder of another case lands in that folder.
	file = Platform::FileOpen(path, Platform::eOpen_Update);
	CHECK(file && Platform::FileSize(file) == 10);
	Platform::FileClose(file);
	SDL_snprintf(path, sizeof(path), "%s/game data/New.sav", root);
	file = Platform::FileOpen(path, Platform::eOpen_Update);
	CHECK(file != NULL);
	Platform::FileClose(file);
	SDL_snprintf(path, sizeof(path), "%s/Game Data/New.sav", root);
	CHECK(SDL_GetPathInfo(path, NULL));
	SDL_RemovePath(path);
	SDL_snprintf(path, sizeof(path), "%s/none/such.dat", root);
	CHECK(!Platform::FileOpen(path, Platform::eOpen_Read) && !Platform::PathExists(path));
	SDL_SetHint("LR2_FILE_WALK", "0");

	SDL_snprintf(path, sizeof(path), "%s/Game Data/Menu.Dat", root);
	SDL_RemovePath(path);
	SDL_snprintf(path, sizeof(path), "%s/Game Data", root);
	SDL_RemovePath(path);
	SDL_RemovePath(root);
}

int GameMain(char*)
{
	if (!Platform::Init()) {
		printf("platform test: cannot initialise: %s\n", SDL_GetError());
		return 2;
	}
	TestKeyboard();
	TestMouse();
	TestGamepad();
	TestFiles();
	Platform::Quit();
	printf("platform test: %d of %d checks passed\n", s_checks - s_failed, s_checks);
	return s_failed ? 1 : 0;
}
