// The platform layer's input and files, without hardware: SDL events put into the queue and a virtual gamepad, read back through
// Platform.h. The harness replaces these functions in the game, so nothing else runs them. tools/port.py gate.
#include "platform/Movie.h"
#include "platform/Sound.h"
#include "platform/Platform.h"
#include "port/player_name.h"
#include "port/profile.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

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

// Typed text comes one character a call, and the game may look at a key between two of them.
static void TestText()
{
	SDL_Event e;
	SDL_zero(e);
	e.type = SDL_EVENT_TEXT_INPUT;
	char* text = SDL_strdup("a\xc3\xa9z");
	e.text.text = text;
	SDL_PushEvent(&e);
	Platform::sEvent event;
	CHECK(Platform::PollEvent(&event) && event.m_Type == Platform::eEvent_Text && event.m_Char == 'a');
	SDL_memset(text, '?', 3); // as SDL's own string, which goes at the next pump
	Platform::KeyHit(Platform::eKey_F10);
	CHECK(Platform::PollEvent(&event) && event.m_Char == 0xe9);
	CHECK(Platform::PollEvent(&event) && event.m_Char == 'z');
	CHECK(!Platform::PollEvent(&event));
	SDL_free(text);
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

	// Fractions of a step add up.
	for (int i = 0; i < 10; i++) {
		SDL_zero(e);
		e.type = SDL_EVENT_MOUSE_MOTION;
		e.motion.xrel = 0.25f;
		SDL_PushEvent(&e);
	}
	Pump();
	Platform::ReadMouse(&mouse);
	CHECK(mouse.m_X == 2);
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
	CHECK(info.m_Buttons == Platform::ePad_Count && info.m_Kind == Platform::ePadKind_Xbox && info.m_Axes == 5 && info.m_ForceAxes == 2 && info.m_RangesKnown);

	SDL_Joystick* joystick = SDL_GetJoystickFromID(id);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 32767);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, -32768);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 32767);
	SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, -32768);
	SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, true);
	SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
	Pump();
	Platform::sGamepad state;
	Platform::ReadGamepad(pad, &state);
	CHECK(state.m_Axes[0] == 255 && state.m_Axes[1] == -255 && state.m_Axes[2] == 255);
	CHECK(state.m_Axes[3] == 0 && state.m_Axes[5] == 0);
	CHECK(state.m_Buttons[3] && !state.m_Buttons[0]);
	CHECK(state.m_Buttons[Platform::ePad_Left] && !state.m_Buttons[Platform::ePad_Right]);
	CHECK(state.m_Buttons[Platform::ePad_LeftTrigger] && !state.m_Buttons[Platform::ePad_RightTrigger]);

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

	Platform::Interrupted();
	CHECK(!Platform::Interrupted() && Platform::GamepadConnected(pad));
	SDL_DetachVirtualJoystick(id);
	Pump();
	CHECK(Platform::Interrupted() && !Platform::Interrupted() && !Platform::GamepadConnected(pad));
	Platform::ReadGamepad(pad, &state);
	CHECK(state.m_Axes[0] == 0 && !state.m_Buttons[3]);

	// Plugged in again: the same number. Another one beside it: one more.
	count = Platform::GamepadCount();
	id = SDL_AttachVirtualJoystick(&desc);
	CHECK(id != 0);
	Pump();
	CHECK(Platform::GamepadCount() == count);
	SDL_SetJoystickVirtualAxis(SDL_GetJoystickFromID(id), SDL_GAMEPAD_AXIS_LEFTX, 32767);
	Pump();
	Platform::ReadGamepad(pad, &state);
	CHECK(state.m_Axes[0] == 255);
	desc.name = "lr2 late pad";
	SDL_JoystickID late = SDL_AttachVirtualJoystick(&desc);
	CHECK(late != 0);
	Pump();
	CHECK(Platform::GamepadCount() == count + 1);
	Platform::GetGamepadInfo(count, &info);
	CHECK(!strcmp(info.m_Name, desc.name) && info.m_Buttons == Platform::ePad_Count);
	SDL_DetachVirtualJoystick(late);
	SDL_DetachVirtualJoystick(id);
	Pump();

	// Back under another name, and as another kind: still the first free number, and the game can tell.
	Platform::GetGamepadInfo(pad, &info);
	unsigned int serial = info.m_Serial;
	desc.name = "lr2 renamed pad";
	desc.vendor_id = 0x054c;
	desc.product_id = 0x0ce6; // DualSense
	id = SDL_AttachVirtualJoystick(&desc);
	CHECK(id != 0);
	Pump();
	CHECK(Platform::GamepadCount() == count + 1);
	Platform::GetGamepadInfo(pad, &info);
	CHECK(!strcmp(info.m_Name, desc.name) && info.m_Serial != serial && info.m_Kind == Platform::ePadKind_PlayStation);
	SDL_DetachVirtualJoystick(id);
	Pump();

	// Whose signs: by the numbers pads carry; Steam's virtual pad is the Deck's own on a Deck, elsewhere an Xbox pad.
	static const struct {
		unsigned short m_vendor, m_product;
		const char* m_onDeck;
		Platform::ePadKind m_kind;
	} c_kinds[] = {{0x045e, 0x028e, "0", Platform::ePadKind_Xbox}, {0x045e, 0x0b12, "0", Platform::ePadKind_Xbox},
		{0x054c, 0x05c4, "0", Platform::ePadKind_PlayStation}, {0x057e, 0x2009, "0", Platform::ePadKind_Switch},
		{0x28de, 0x1205, "0", Platform::ePadKind_Deck}, {0x28de, 0x11ff, "1", Platform::ePadKind_Deck},
		{0x28de, 0x11ff, "0", Platform::ePadKind_Xbox}, {0x045e, 0x028e, "1", Platform::ePadKind_Xbox}};
	for (unsigned int k = 0; k < sizeof(c_kinds) / sizeof(c_kinds[0]); k++) {
		SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "SteamDeck", c_kinds[k].m_onDeck, true);
		desc.vendor_id = c_kinds[k].m_vendor;
		desc.product_id = c_kinds[k].m_product;
		id = SDL_AttachVirtualJoystick(&desc);
		Pump();
		Platform::GetGamepadInfo(pad, &info);
		if (info.m_Kind != c_kinds[k].m_kind) {
			printf("pad %04x:%04x, SteamDeck=%s: kind %d\n", desc.vendor_id, desc.product_id, c_kinds[k].m_onDeck, info.m_Kind);
		}
		CHECK(id != 0 && info.m_Kind == c_kinds[k].m_kind);
		SDL_DetachVirtualJoystick(id);
		Pump();
	}
	SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "SteamDeck");
}

static int Holds(const char* p_path, const char* p_text)
{
	char buf[32] = {0};
	Platform::sFile* file = Platform::FileOpen(p_path, Platform::eOpen_Read);
	int read = Platform::FileRead(file, buf, sizeof(buf));
	Platform::FileClose(file);
	return read == (int) strlen(p_text) && !memcmp(buf, p_text, read);
}

// A save that cannot be written leaves the old one and nothing beside it.
static void TestSaveFile(const char* p_root)
{
	char path[1200], side[1200];
	SDL_snprintf(path, sizeof(path), "%s/Save", p_root);
	SDL_snprintf(side, sizeof(side), "%s/Save.new", p_root);
	CHECK(Platform::SaveFile(path, "first", 5) && Holds(path, "first"));
	CHECK(Platform::SaveFile(path, "second", 6) && Holds(path, "second") && !SDL_GetPathInfo(side, NULL));
	SDL_SetHint("LR2_SAVE_FAIL", "1"); // the disk fills up
	CHECK(!Platform::SaveFile(path, "third", 5) && Holds(path, "second") && !SDL_GetPathInfo(side, NULL));
	SDL_SetHint("LR2_SAVE_FAIL", "0");
	CHECK(SDL_CreateDirectory(side)); // the side file cannot be made
	CHECK(!Platform::SaveFile(path, "third", 5) && Holds(path, "second"));
	CHECK(SDL_RemovePath(side));
#ifdef _WIN32
	// The old file cannot be replaced: someone holds it without sharing.
	HANDLE held = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
	CHECK(held != INVALID_HANDLE_VALUE);
	CHECK(!Platform::SaveFile(path, "third", 5) && !SDL_GetPathInfo(side, NULL));
	CloseHandle(held);
	CHECK(Holds(path, "second"));
#endif
	CHECK(SDL_RemovePath(path));
}

static void TestFiles()
{
	char* temp = SDL_GetCurrentDirectory();
	char root[1024];
	SDL_snprintf(root, sizeof(root), "%slr2-platform-test-%u", temp, (unsigned) SDL_GetTicksNS());
	SDL_free(temp);
	CHECK(Platform::MakeDirectory(root));
	CHECK(Platform::MakeDirectory(root)); // there already
	TestSaveFile(root);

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
	CHECK(SDL_RemovePath(path));
	SDL_snprintf(path, sizeof(path), "%s/none/such.dat", root);
	CHECK(!Platform::FileOpen(path, Platform::eOpen_Read) && !Platform::PathExists(path));
	SDL_SetHint("LR2_FILE_WALK", "0");

	// Windows refuses to remove an open file: these also fail if a FileClose above left its stream open.
	SDL_snprintf(path, sizeof(path), "%s/Game Data/Menu.Dat", root);
	CHECK(SDL_RemovePath(path));
	SDL_snprintf(path, sizeof(path), "%s/Game Data", root);
	CHECK(SDL_RemovePath(path));
	CHECK(SDL_RemovePath(root));
}

// --- Sound: the mixer, rendered without a device, against what DirectSound did (port/sound_probe.cpp).

enum { c_rate = 22050 };

// A looping buffer of a constant value, so that what comes out is the gain.
static IDirectSoundBuffer* Constant(IDirectSound8* p_ds, DWORD p_flags, int p_frames)
{
	WAVEFORMATEX format = {WAVE_FORMAT_PCM, 1, c_rate, c_rate * 2, 2, 16, 0};
	DSBUFFERDESC desc = {sizeof(desc), p_flags | DSBCAPS_CTRLVOLUME, (DWORD) p_frames * 2, 0, &format};
	IDirectSoundBuffer* buffer = 0;
	CHECK(p_ds->CreateSoundBuffer(&desc, &buffer, 0) == DS_OK);
	void* data;
	DWORD bytes;
	CHECK(buffer->Lock(0, 0, &data, &bytes, 0, 0, DSBLOCK_ENTIREBUFFER) == DS_OK && bytes == (DWORD) p_frames * 2);
	for (int i = 0; i < p_frames; i++) {
		((short*) data)[i] = 16384;
	}
	buffer->Unlock(data, bytes, 0, 0);
	return buffer;
}

// The gains now: a fresh start of the buffer, one frame.
static int Gains(IDirectSoundBuffer* p_buffer, float p_left, float p_right)
{
	float out[2];
	p_buffer->Stop();
	p_buffer->SetCurrentPosition(0);
	p_buffer->Play(0, 0, DSBPLAY_LOOPING);
	Platform::SoundRender(out, 1, c_rate);
	int ok = SDL_fabsf(out[0] * 2 - p_left) < 0.007f && SDL_fabsf(out[1] * 2 - p_right) < 0.007f;
	if (!ok) {
		printf("  gains %.4f %.4f, expected %.4f %.4f\n", out[0] * 2, out[1] * 2, p_left, p_right);
	}
	return ok;
}

// A streamed source that counts what is asked of it.
static int Silence(void* p_user, float* p_out, int p_frames)
{
	memset(p_out, 0, p_frames * 2 * sizeof(float));
	SDL_AddAtomicInt((SDL_AtomicInt*) p_user, p_frames);
	return p_frames;
}

static void TestSound()
{
	Platform::SoundUseDevice(0);
	IDirectSound8* ds = 0;
	CHECK(Platform::SoundCreate(&ds) == DS_OK);
	DSBUFFERDESC desc = {sizeof(desc), DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D};
	IDirectSoundBuffer* primary = 0;
	IDirectSound3DListener* listener = 0;
	CHECK(ds->CreateSoundBuffer(&desc, &primary, 0) == DS_OK);
	CHECK(primary->QueryInterface(IID_IDirectSound3DListener, (void**) &listener) == S_OK);

	IDirectSoundBuffer* flat = Constant(ds, DSBCAPS_CTRLPAN, 1000);
	CHECK(Gains(flat, 1, 1));
	flat->SetVolume(-600);
	CHECK(Gains(flat, 0.501f, 0.501f));
	flat->SetPan(2000); // turns the left down
	CHECK(Gains(flat, 0.050f, 0.501f));
	flat->SetPan(-10000);
	CHECK(Gains(flat, 0.501f, 0));
	CHECK(flat->SetVolume(1) == DSERR_INVALIDPARAM);
	flat->Stop();

	// A sum beyond full scale is not clipped (the system limits it, as it does DirectSound's).
	{
		IDirectSoundBuffer* loud[4];
		for (int i = 0; i < 4; i++) {
			loud[i] = Constant(ds, 0, 1000);
			loud[i]->Play(0, 0, DSBPLAY_LOOPING);
		}
		float out[2];
		Platform::SoundRender(out, 1, c_rate);
		CHECK(SDL_fabsf(out[0] - 2) < 0.01f);
		for (int i = 0; i < 4; i++) {
			loud[i]->Release();
		}
	}
	// Resampled to the device's rate, 8 kHz keeps its level (DirectSound's does; linear interpolation lost 3.5 dB).
	{
		IDirectSoundBuffer* high = Constant(ds, 0, c_rate);
		void* data;
		DWORD bytes;
		CHECK(high->Lock(0, 0, &data, &bytes, 0, 0, DSBLOCK_ENTIREBUFFER) == DS_OK);
		for (int i = 0; i < c_rate; i++) {
			((short*) data)[i] = (short) (16384 * SDL_sinf(2 * 3.14159265f * 8000 * i / c_rate));
		}
		high->Play(0, 0, DSBPLAY_LOOPING);
		static float out[4800 * 2];
		Platform::SoundRender(out, 4800, 48000);
		double sum = 0;
		for (int i = 0; i < 4800; i++) {
			sum += (double) out[i * 2] * out[i * 2];
		}
		CHECK(SDL_fabs(SDL_sqrt(2 * sum / 4800) - 0.5) < 0.006);
		high->Release();
	}

	IDirectSoundBuffer* solid = Constant(ds, DSBCAPS_CTRL3D, 1000);
	IDirectSound3DBuffer* place = 0;
	CHECK(solid->QueryInterface(IID_IDirectSound3DBuffer, (void**) &place) == S_OK);
	listener->SetDopplerFactor(0.75f, DS3D_DEFERRED);
	place->SetMinDistance(5, DS3D_DEFERRED);
	place->SetMaxDistance(1000, DS3D_DEFERRED);
	static const float c_places[][5] = {// position, then the measured gains
		{0, 0, 5, 0.4074f, 0.4074f}, {0, 0, 1, 0.4074f, 0.4074f}, {0, 0, 10, 0.2042f, 0.2042f},
		{5, 0, 0, 0, 0.5689f}, {-5, 0, 0, 0.5689f, 0}, {3.5355f, 0, 3.5355f, 0.3126f, 0.4842f},
		{3.5355f, 0, -3.5355f, 0.3126f, 0.4842f}, {0, 5, 0, 0.4074f, 0.4074f}, {3, 4, 0, 0, 0.5689f}};
	for (int i = 0; i < (int) SDL_arraysize(c_places); i++) {
		place->SetPosition(c_places[i][0], c_places[i][1], c_places[i][2], DS3D_DEFERRED);
		listener->CommitDeferredSettings();
		CHECK(Gains(solid, c_places[i][3], c_places[i][4]));
	}
	// Closer than 2.5 m horizontally: less to one side (measured at min 1000, so no attenuation).
	place->SetMinDistance(1000, DS3D_IMMEDIATE);
	place->SetMaxDistance(2000, DS3D_IMMEDIATE);
	place->SetPosition(1, 0, 0, DS3D_IMMEDIATE);
	CHECK(Gains(solid, 0.3162f, 0.4843f));
	place->SetPosition(0.7071f, 0, 0.7071f, DS3D_IMMEDIATE);
	CHECK(Gains(solid, 0.3716f, 0.4416f));
	place->SetMinDistance(5, DS3D_IMMEDIATE);
	place->SetMaxDistance(20, DS3D_IMMEDIATE);
	place->SetPosition(0, 0, 80, DS3D_IMMEDIATE); // beyond the maximum distance: as at it
	CHECK(Gains(solid, 0.1019f, 0.1019f));
	// A deferred setting waits for the commit.
	place->SetPosition(0, 0, 5, DS3D_DEFERRED);
	CHECK(Gains(solid, 0.1019f, 0.1019f));
	listener->CommitDeferredSettings();
	CHECK(Gains(solid, 0.4074f, 0.4074f));
	// Turned to the right, a source ahead of the world is on the left.
	listener->SetOrientation(1, 0, 0, 0, 1, 0, DS3D_IMMEDIATE);
	CHECK(Gains(solid, 0.5689f, 0));
	listener->SetOrientation(0, 0, 1, 0, 1, 0, DS3D_IMMEDIATE);

	// Doppler: how far one second of output moves the position. Measured: source and listener speeds along z, factor,
	// the frequency a 700 Hz tone came out at.
	static const float c_doppler[][4] = {{30, 0, 0.75f, 658.8f}, {-100, 0, 0.75f, 884.4f}, {0, 30, 0.75f, 746.7f},
		{50, 50, 0.75f, 700}, {400, 0, 0.75f, 466.7f}, {-400, 0, 0.75f, 1400}, {100, 0, 1, 547.7f}};
	solid->Release(); // one of two references: the 3D interface keeps the buffer
	place->Release();
	static float second[c_rate * 2];
	flat->Release();
	IDirectSoundBuffer* longer = Constant(ds, DSBCAPS_CTRL3D, c_rate * 4);
	CHECK(longer->QueryInterface(IID_IDirectSound3DBuffer, (void**) &place) == S_OK);
	for (int i = 0; i < (int) SDL_arraysize(c_doppler); i++) {
		listener->SetDopplerFactor(c_doppler[i][2], DS3D_IMMEDIATE);
		listener->SetVelocity(0, 0, c_doppler[i][1], DS3D_IMMEDIATE);
		place->SetPosition(0, 0, 5, DS3D_IMMEDIATE);
		place->SetVelocity(0, 0, c_doppler[i][0], DS3D_IMMEDIATE);
		longer->SetCurrentPosition(0);
		longer->Play(0, 0, DSBPLAY_LOOPING);
		Platform::SoundRender(second, c_rate, c_rate);
		longer->Stop();
		DWORD at = 0;
		longer->GetCurrentPosition(&at, 0);
		CHECK(SDL_fabsf(at / 2.0f / c_rate - c_doppler[i][3] / 700) < 0.002f);
		DWORD frequency = 0;
		longer->GetFrequency(&frequency);
		CHECK(frequency == c_rate); // the doppler shift does not show
	}
	// A speed or place that is no number: silent, and the sound goes on after it.
	const float nan = (float) NAN;
	place->SetVelocity(nan, 0, 0, DS3D_IMMEDIATE);
	CHECK(Gains(longer, 0, 0));
	place->SetVelocity(0, 0, 0, DS3D_IMMEDIATE);
	place->SetPosition(0, nan, 5, DS3D_IMMEDIATE);
	CHECK(Gains(longer, 0, 0));
	place->SetPosition(0, 0, 5, DS3D_IMMEDIATE);
	listener->SetVelocity(0, 0, 0, DS3D_IMMEDIATE);
	place->SetMinDistance(5, DS3D_IMMEDIATE);
	CHECK(Gains(longer, 0.4074f, 0.4074f));
	place->Release();
	longer->Release();

	// Play positions, the end of a sound, and the notifications the music stream waits for.
	listener->SetDopplerFactor(1, DS3D_IMMEDIATE);
	IDirectSoundBuffer* once = Constant(ds, DSBCAPS_CTRLPOSITIONNOTIFY, 1000);
	IDirectSoundNotify* notify = 0;
	CHECK(once->QueryInterface(IID_IDirectSoundNotify, (void**) &notify) == S_OK);
	HANDLE middle = CreateEventA(0, FALSE, FALSE, 0), end = CreateEventA(0, FALSE, FALSE, 0);
	DSBPOSITIONNOTIFY positions[2] = {{999, middle}, {1999, end}};
	CHECK(notify->SetNotificationPositions(2, positions) == DS_OK);
	notify->Release();
	once->Play(0, 0, 0);
	DWORD status = 0, at = 0;
	Platform::SoundRender(second, 400, c_rate);
	once->GetCurrentPosition(&at, 0);
	CHECK(at == 800 && WaitForSingleObject(middle, 0) == WAIT_TIMEOUT);
	Platform::SoundRender(second, 400, c_rate);
	CHECK(WaitForSingleObject(middle, 0) == WAIT_OBJECT_0 && WaitForSingleObject(end, 0) == WAIT_TIMEOUT);
	once->GetStatus(&status);
	CHECK(status == DSBSTATUS_PLAYING);
	Platform::SoundRender(second, 400, c_rate);
	once->GetStatus(&status);
	once->GetCurrentPosition(&at, 0);
	CHECK(status == 0 && at == 0 && WaitForSingleObject(end, 0) == WAIT_OBJECT_0);
	once->Play(0, 0, DSBPLAY_LOOPING);
	Platform::SoundRender(second, 1500, c_rate);
	once->GetCurrentPosition(&at, 0);
	CHECK(at == 1000 && WaitForSingleObject(end, 0) == WAIT_OBJECT_0);

	// A duplicate shares the samples and keeps them when the first goes.
	IDirectSoundBuffer* copy = 0;
	CHECK(ds->DuplicateSoundBuffer(once, &copy) == DS_OK);
	once->Release();
	CHECK(Gains(copy, 1, 1));
	copy->Release();
	CloseHandle(middle);
	CloseHandle(end);
	listener->Release();
	primary->Release();
	ds->Release();

	// A device pulls what the mixer makes: SDL's dummy driver, which keeps time and is silent.
	Platform::SoundUseDevice(1);
	SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
	CHECK(Platform::SoundCreate(&ds) == DS_OK);
	SDL_AtomicInt pulled = {0};
	CHECK(Platform::StreamStart(48000, Silence, &pulled));
	for (int i = 0; i < 200 && SDL_GetAtomicInt(&pulled) < 4800; i++) {
		SDL_Delay(10);
	}
	CHECK(SDL_GetAtomicInt(&pulled) >= 4800);
	Platform::StreamStop(&pulled);
	ds->Release();
	SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);

	// The real device, if the machine has one.
	HRESULT result = Platform::SoundCreate(&ds);
	CHECK(result == DS_OK || result == DSERR_NODRIVER);
	if (result == DS_OK) {
		ds->Release();
	}
}

// A streamed source (the movies'): a ramp at half the device's rate comes out resampled, and stops when told.
static int Ramp(void* p_user, float* p_out, int p_frames)
{
	int* at = (int*) p_user;
	int i = 0;
	for (; i < p_frames && *at < 100; i++, (*at)++) {
		p_out[i * 2] = p_out[i * 2 + 1] = *at / 1000.0f;
	}
	return i;
}

static void TestStream()
{
	Platform::SoundUseDevice(0);
	int at = 0;
	CHECK(Platform::StreamStart(24000, Ramp, &at));
	float out[400 * 2];
	Platform::SoundRender(out, 400, 48000);
	CHECK(fabsf(out[0]) < 1e-6f && fabsf(out[2] - 0.0005f) < 1e-6f && fabsf(out[101 * 2 + 1] - 0.0505f) < 1e-6f);
	CHECK(at == 100 && out[399 * 2] == 0);
	Platform::StreamStop(&at);
	at = 0;
	Platform::SoundRender(out, 10, 48000);
	CHECK(at == 0);
}

// lr2platformtest --movie FILE...: decodes each movie at 100 steps a second with the mixer run beside it, and reports.
static int TestMovies(char* p_files)
{
	Platform::SoundUseDevice(0);
	int failed = 0;
	for (char* file = strtok(p_files, "|\""); file; file = strtok(NULL, "|\"")) {
		Platform::sMovie* movie = Platform::MovieOpen(file);
		if (!movie) {
			printf("%s: cannot open\n", file);
			failed = 1;
			continue;
		}
		int width, height;
		Platform::MovieSize(movie, &width, &height);
		unsigned char* picture = (unsigned char*) SDL_malloc(width * height * 4);
		Platform::MoviePlay(movie);
		int step = 0, pictures = 0, loud = 0, state = 0;
		float peak = 0;
		float out[480 * 2];
		for (; step < 100 * 600 && (state = Platform::MovieUpdate(movie, step / 100.0)) >= 0; step++) {
			if (state > 0) {
				Platform::MoviePicture(movie, picture, width * 4);
				pictures++;
			}
			Platform::SoundRender(out, 480, 48000);
			float most = 0;
			for (int i = 0; i < 480 * 2; i++) {
				most = SDL_max(most, fabsf(out[i]));
			}
			loud += most > 0.001f;
			peak = SDL_max(peak, most);
		}
		printf("%s: %dx%d, %d pictures, over after %.2f s, sound in %.2f s of it, peak %.2f\n", file, width, height,
			   pictures, step / 100.0, loud / 100.0, peak);
		failed |= state >= 0 || !pictures; // ATD splash is silent in the file
		SDL_free(picture);
		Platform::MovieClose(movie);
	}
	return failed;
}

#ifdef _WIN32
static bool Above(HWND p_a, HWND p_b)
{
	for (HWND window = GetTopWindow(NULL); window; window = GetWindow(window, GW_HWNDNEXT)) {
		if (window == p_a || window == p_b) {
			return window == p_a;
		}
	}
	return false;
}

// Alt-Tab from full screen, twice: the window gone to is seen, and the game's comes back over it.
static void TestSwitch()
{
	CHECK(Platform::OpenWindow("platform test", 0, 0, 0, 0, 1));
	HWND game = (HWND) SDL_GetPointerProperty(SDL_GetWindowProperties((SDL_Window*) Platform::SdlWindow()),
		SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
	HWND other = CreateWindowA("STATIC", "another program", WS_POPUP | WS_VISIBLE, 50, 50, 300, 200, NULL, NULL, NULL, NULL);
	for (int i = 0; i < 4; i++) {
		HWND to = i & 1 ? game : other, from = i & 1 ? other : game;
		BringWindowToTop(to); // Windows does both in one; Wine without a window manager only gives the focus
		SetForegroundWindow(to);
		for (int k = 0; k < 20; k++) {
			Pump();
			SDL_Delay(5);
		}
		if (GetForegroundWindow() != to) {
			printf("platform test: Alt-Tab not tried: Windows does not give the foreground to this program\n");
			break;
		}
		CHECK(Above(to, from));
	}
	DestroyWindow(other);
	Platform::CloseWindow();
}
#endif

// What a name may have in it, whoever sent it (port/player_name.h).
static bool Cleaned(const char* p_from, int p_size, const char* p_wanted)
{
	char name[PlayerName::c_size];
	memset(name, 'x', sizeof(name));
	PlayerName::Clean(name, p_from, p_size);
	bool zeros = true;
	for (int i = (int) strlen(p_wanted); i < PlayerName::c_size; i++) {
		zeros &= !name[i];
	}
	return zeros && !strcmp(name, p_wanted);
}

static void TestNames()
{
	CHECK(Cleaned("fox", 16, "FOX"));
	CHECK(Cleaned("  a  b  ", 16, "A B"));
	CHECK(Cleaned("%s%n\x7f~~X\xff\x01\x80..#\n\\", 16, "SNX.."));
	CHECK(Cleaned("WWWWWWWWWWWWWWWWWWWW", 16, "WWWWWWWWWWWWWW"));
	CHECK(Cleaned("ABCDEF", 3, "ABC"));
	CHECK(Cleaned("j\xfcrgen", 16, "J\xdcRGEN"));
	CHECK(Cleaned("", 16, "") && Cleaned("...", 16, "") && Cleaned("?!", 16, "") && Cleaned("~~#%", 16, ""));
	for (int i = 0; i < 0x10000; i++) {
		unsigned int letter = PlayerName::Letter(i);
		CHECK(!letter || (i < 0x100 && letter < 0x100 && PlayerName::Letter(letter) == letter && !strchr("~#%\\/<>&\"", (int) letter)));
	}
	const char* names[4] = {"FOX", 0, "FOX", ""};
	const int numbers[4] = {1, 2, 3, 4};
	char shown[PlayerName::c_shownSize];
	PlayerName::Shown(shown, names, numbers, 4, 0);
	CHECK(!strcmp(shown, "FOX #1"));
	PlayerName::Shown(shown, names, numbers, 4, 2);
	CHECK(!strcmp(shown, "FOX #3"));
	PlayerName::Shown(shown, names, numbers, 4, 3);
	CHECK(!strcmp(shown, "PLAYER 4"));
	names[0] = "PLAYER 4"; // who types what another is called without a name
	PlayerName::Shown(shown, names, numbers, 4, 3);
	CHECK(!strcmp(shown, "PLAYER 4 #4"));
}

// The player's profile as text (port/profile.h): what is written is read again, and what is damaged is no more than left out.
static Profile::eRead ReadProfile(Profile::sProfile& p_to, const char* p_text)
{
	static char s_text[Profile::c_textSize * 2];
	snprintf(s_text, sizeof(s_text), "%s", p_text);
	return Profile::Read(p_to, s_text);
}

static void TestProfile()
{
	Profile::sProfile one, two;
	memset(&one, 0, sizeof(one));
	strcpy(one.name, "J\xdcRGEN");
	one.hasDriver = one.hasCar = 1;
	for (int i = 0; i < 5; i++) {
		one.driver[i] = i - 1;
	}
	one.world = 4;
	for (int i = 0; i < Profile::c_words; i++) {
		one.car[i] = 0xffffffffu - i * 0x01234567u;
	}
	char text[Profile::c_textSize], cut[Profile::c_textSize];
	int length = Profile::Write(one, text);
	CHECK(length == (int) strlen(text) && length > 1000);
	CHECK(ReadProfile(two, text) == Profile::eRead_Good && !memcmp(&one, &two, sizeof(one)));
	for (int i = 0; i < length; i++) {
		memcpy(cut, text, i);
		cut[i] = 0;
		Profile::eRead how = ReadProfile(two, cut);
		CHECK(how == (i < 7 ? Profile::eRead_Unknown : i == length - 1 ? Profile::eRead_Good : Profile::eRead_Partly) || two.hasCar);
		CHECK(!two.hasCar || i >= length - 9); // the last word may have lost letters and be one all the same
		for (int k = 0; k < 256; k += 5) { // any letter another one
			memcpy(cut, text, length + 1);
			cut[i] = (char) k;
			ReadProfile(two, cut);
			CHECK(!two.name[sizeof(two.name) - 1] && !two.vehicle[sizeof(two.vehicle) - 1] && two.world >= 0 && two.world <= 4);
		}
	}
	strcpy(one.vehicle, "SEA PLANE");
	Profile::Write(one, text);
	CHECK(ReadProfile(two, text) == Profile::eRead_Good && !two.hasCar && !strcmp(two.vehicle, "SEA PLANE"));
	CHECK(ReadProfile(two, "racer 1\r\nname FOX\r\ndriver 1 2 3 4 0\r\nvehicle BERG\r\n") == Profile::eRead_Good && !strcmp(two.vehicle, "BERG"));
	CHECK(ReadProfile(two, "racer 1\nname fox\ndriver 1 2 3 4 0\nvehicle BERG\n") == Profile::eRead_Partly && !strcmp(two.name, "FOX") && two.hasDriver);
	CHECK(ReadProfile(two, "racer 1\nname FOX\ndriver 1 2 3 4 0 5\nvehicle A TITLE THAT IS LONGER THAN ANY OF THEM\n") == Profile::eRead_Partly && !two.hasDriver && !two.vehicle[0]);
	CHECK(ReadProfile(two, "racer 2\nname FOX\n") == Profile::eRead_Unknown && !two.name[0]);
	CHECK(ReadProfile(two, "") == Profile::eRead_Unknown);
}

int GameMain(char* p_cmdLine)
{
	if (!Platform::Init()) {
		printf("platform test: cannot initialise: %s\n", SDL_GetError());
		return 2;
	}
	if (!strncmp(p_cmdLine, "--movie ", 8)) {
		return TestMovies(p_cmdLine + 8);
	}
	TestNames();
	TestProfile();
	TestKeyboard();
	TestText();
	TestMouse();
	TestGamepad();
	TestFiles();
#ifdef _WIN32
	TestSwitch();
#endif
	TestSound();
	TestStream();
	Platform::Quit();
	printf("platform test: %d of %d checks passed\n", s_checks - s_failed, s_checks);
	return s_failed ? 1 : 0;
}
