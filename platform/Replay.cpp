// Replay.h. The clock, key times and timers follow hook/hookmain.cpp's (fixed step 33333 us, key clock "active").

#include "platform/Replay.h"
#include "platform/Sound.h"

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
const unsigned int c_step = 33333; // us per frame: one simulation tick

struct sKey {
	unsigned int m_at, m_until; // ms of key time
	unsigned char m_dik, m_mask; // 1 = key hits, 2 = keyboard state
	unsigned char m_reported;
};

struct sTimer {
	void (*m_Callback)(void*);
	void* m_pUser;
	unsigned long long m_period, m_next; // us
	int m_live;
};

const struct {
	const char* m_name;
	unsigned char m_dik;
} c_names[] = {
	{"ESC", 0x01}, {"ENTER", 0x1c}, {"SPACE", 0x39}, {"UP", 0xc8}, {"DOWN", 0xd0}, {"LEFT", 0xcb}, {"RIGHT", 0xcd},
	{"TAB", 0x0f}, {"BACK", 0x0e}, {"Y", 0x15}, {"N", 0x31}, {"F1", 0x3b}, {"CTRL", 0x1d}, {"SHIFT", 0x2a}, {"ALT", 0x38},
};

FILE* s_file;
unsigned long long s_us;
unsigned int s_reads, s_frames, s_stop;
unsigned int s_perTick = 1; // PLUS: LR2_REPLAY_PER_TICK: presented frames in each c_step...
unsigned int s_perTickFrom; // ... from this step on
unsigned int s_part;        // the coming frame's place in its step; 0: at the step's own time
SDL_ThreadID s_main;
sKey s_keys[128];
int s_numKeys;
sTimer s_timers[8];
void (*s_writer)(FILE*);
unsigned int s_held;

// PLUS: the scripted gamepad.
struct sPadKey {
	unsigned int m_at, m_until;
	int m_pad;
	int m_button, m_axis, m_value; // m_button < 0: an axis; both < 0: the machine wakes
	int m_done;
};
const char* const c_padButtons[Platform::ePad_Count] = {"A", "B", "X", "Y", "LB", "RB", "BACK", "START", "LS", "RS",
	"UP", "DOWN", "LEFT", "RIGHT", "LT", "RT", "P1", "P2", "P3", "P4"};
const char* const c_padAxes[5] = {"LX", "LY", "", "RX", "RY"};
const char* const c_padKinds[5] = {"joystick", "xbox", "playstation", "switch", "deck"};
sPadKey s_padKeys[512];
int s_numPadKeys;
struct sClick {
	unsigned int m_at, m_until;
	float m_x, m_y;
};
sClick s_clicks[64];
int s_numClicks;
int s_padKind[8];
int s_numPads;

unsigned int KeyMs()
{
	return (unsigned int) ((unsigned long long) s_frames * c_step / 1000);
}

void ParseKeys(const char* p_keys)
{
	while (p_keys && *p_keys && s_numKeys < 128) {
		char item[64];
		int n = 0;
		for (; *p_keys && *p_keys != ','; p_keys++) {
			if (n < 63) {
				item[n++] = *p_keys;
			}
		}
		p_keys += *p_keys == ',';
		item[n] = 0;

		char* name = strchr(item, ':');
		if (!name) {
			continue;
		}
		*name++ = 0;
		unsigned int hold = 250;
		char* more = strchr(name, ':');
		if (more) {
			*more++ = 0;
			hold = (unsigned int) atoi(more);
		}
		unsigned char mask = 3;
		char* slash = strchr(name, '/');
		if (slash) {
			*slash++ = 0;
			mask = *slash == 'A' ? 1 : 2;
		}
		unsigned int dik = strncmp(name, "0x", 2) == 0 ? (unsigned int) strtoul(name, NULL, 16) : 0;
		for (unsigned int i = 0; i < sizeof(c_names) / sizeof(c_names[0]); i++) {
			if (strcmp(name, c_names[i].m_name) == 0) {
				dik = c_names[i].m_dik;
			}
		}
		if (!dik || dik > 255) {
			Replay::Fail("unknown key in LR2_REPLAY_KEYS");
		}
		sKey& key = s_keys[s_numKeys++];
		key.m_at = (unsigned int) (atof(item) * 1000.0 + 0.5);
		key.m_until = key.m_at + hold;
		key.m_dik = (unsigned char) dik;
		key.m_mask = mask;
	}
}

void ParsePads(const char* p_kinds, const char* p_script)
{
	if (p_script && !p_kinds) {
		p_kinds = "xbox";
	}
	for (; p_kinds && *p_kinds && s_numPads < 8; s_numPads++) {
		size_t n = strcspn(p_kinds, ",");
		int kind = 0;
		while (kind < 5 && (strlen(c_padKinds[kind]) != n || strncmp(c_padKinds[kind], p_kinds, n))) {
			kind++;
		}
		if (kind == 5) {
			Replay::Fail("unknown kind in LR2_REPLAY_PADS");
		}
		s_padKind[s_numPads] = kind;
		p_kinds += n + (p_kinds[n] == ',');
	}
	while (p_script && *p_script && s_numPadKeys < 512) {
		char item[64];
		size_t n = strcspn(p_script, ",");
		SDL_strlcpy(item, p_script, SDL_min(n + 1, sizeof(item)));
		p_script += n + (p_script[n] == ',');
		char* name = strchr(item, ':');
		if (!name) {
			continue;
		}
		*name++ = 0;
		if (!strncmp(name, "MOUSE/", 6)) {
			if (s_numClicks < 64) {
				sClick& click = s_clicks[s_numClicks++];
				char* more = strchr(name, ':');
				char* y = strchr(name + 6, '/');
				click.m_at = (unsigned int) (atof(item) * 1000.0 + 0.5);
				click.m_until = click.m_at + 100 + (more ? atoi(more + 1) : 100);
				click.m_x = (float) atof(name + 6);
				click.m_y = y ? (float) atof(y + 1) : 0.0f;
			}
			continue;
		}
		sPadKey& key = s_padKeys[s_numPadKeys++];
		memset(&key, 0, sizeof(key));
		unsigned int hold = 250;
		if (char* more = strchr(name, ':')) {
			*more++ = 0;
			hold = (unsigned int) atoi(more);
		}
		if (name[0] >= '0' && name[0] <= '7' && name[1] == '/') {
			key.m_pad = name[0] - '0';
			name += 2;
		}
		key.m_at = (unsigned int) (atof(item) * 1000.0 + 0.5);
		key.m_until = key.m_at + hold;
		key.m_button = key.m_axis = -1;
		for (int i = 0; i < Platform::ePad_Count; i++) {
			if (!strcmp(name, c_padButtons[i])) {
				key.m_button = i;
			}
		}
		for (int i = 0; i < 5; i++) {
			if (i != 2 && !strncmp(name, c_padAxes[i], 2) && (name[2] == '-' || name[2] == '+')) {
				key.m_axis = i;
				// "LX+0.4": part of the way
				key.m_value = (int) ((name[2] == '-' ? -255 : 255) * (name[3] ? atof(name + 3) : 1.0));
			}
		}
		if (key.m_button < 0 && key.m_axis < 0 && strcmp(name, "WAKE")) {
			Replay::Fail("unknown button in LR2_REPLAY_PAD");
		}
	}
}

void RunTimers()
{
	static int s_in;
	if (s_in) {
		return;
	}
	s_in = 1;
	for (int i = 0; i < 8; i++) {
		sTimer& timer = s_timers[i];
		for (int n = 0; timer.m_live && s_us >= timer.m_next && n < 16; n++) {
			timer.m_next += timer.m_period;
			timer.m_Callback(timer.m_pUser);
		}
		if (timer.m_live && s_us >= timer.m_next) {
			timer.m_next = s_us + timer.m_period;
		}
	}
	s_in = 0;
}

enum { c_mixed = 1470 }; // a step at 44100 Hz

FILE* s_audio;
FILE* s_voices; // PLUS

void Hear(int p_frames)
{
	static float s_mix[c_mixed * 2];
	Platform::SoundRender(s_mix, p_frames, 44100);
	if (s_voices) {
		fprintf(s_voices, "%d\n", Platform::SoundPlaying());
	}
	if (s_audio) {
		fwrite(s_mix, 2 * sizeof(float), p_frames, s_audio);
	}
}

#ifdef _WIN32
// A crash as addresses of the exe (at its preferred base, for llvm-symbolizer), in the state file.
LONG CALLBACK Crash(EXCEPTION_POINTERS* p_info)
{
	DWORD code = p_info->ExceptionRecord->ExceptionCode;
	if (code != EXCEPTION_ACCESS_VIOLATION && code != EXCEPTION_ILLEGAL_INSTRUCTION && code != EXCEPTION_STACK_OVERFLOW &&
		code != EXCEPTION_INT_DIVIDE_BY_ZERO && code != EXCEPTION_BREAKPOINT && code != 0xc0000374 /* heap corruption */) {
		return EXCEPTION_CONTINUE_SEARCH;
	}
	char* base = (char*) GetModuleHandleA(NULL);
	const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*) (base + ((const IMAGE_DOS_HEADER*) base)->e_lfanew);
	size_t size = nt->OptionalHeader.SizeOfImage;
	// The loader writes the load address into ImageBase; the link's own base is what the symbols are at.
#ifdef _WIN64
	unsigned long long preferred = 0x140000000ull;
#else
	unsigned long long preferred = 0x400000;
#endif
	void* stack[48];
	int count = RtlCaptureStackBackTrace(0, 48, stack, NULL);
	fprintf(s_file, "\ncrash %08lx address %llx frame %u stack", code,
		p_info->ExceptionRecord->NumberParameters > 1
			? (unsigned long long) p_info->ExceptionRecord->ExceptionInformation[1]
			: 0ull,
		s_frames);
	char* at = (char*) p_info->ExceptionRecord->ExceptionAddress;
	for (int i = -1; i < count; i++) {
		char* p = i < 0 ? at : (char*) stack[i] - 1;
		if (p >= base && p < base + size) {
			fprintf(s_file, " %llx", preferred + (unsigned long long) (p - base));
		}
	}
	fputc('\n', s_file);
	fflush(s_file);
	TerminateProcess(GetCurrentProcess(), 3);
	return EXCEPTION_CONTINUE_SEARCH;
}
#endif
} // namespace

namespace Replay
{
void Start()
{
	const char* path = getenv("LR2_REPLAY");
	if (!path || s_file) {
		return;
	}
	s_file = fopen(path, "w");
	if (!s_file) {
		exit(2);
	}
	s_main = SDL_GetCurrentThreadID();
	const char* stop = getenv("LR2_REPLAY_FRAMES");
	s_stop = stop ? (unsigned int) atoi(stop) : 0;
	const char* perTick = getenv("LR2_REPLAY_PER_TICK");
	if (perTick) {
		sscanf(perTick, "%u,%u", &s_perTick, &s_perTickFrom);
		s_perTick = SDL_clamp(s_perTick, 1u, 100u);
	}
	const char* audio = getenv("LR2_REPLAY_AUDIO");
	if (audio) {
		s_audio = fopen(audio, "wb");
	}
	const char* voices = getenv("LR2_REPLAY_VOICES");
	if (voices) {
		s_voices = fopen(voices, "w");
	}
	ParseKeys(getenv("LR2_REPLAY_KEYS"));
	ParsePads(getenv("LR2_REPLAY_PADS"), getenv("LR2_REPLAY_PAD"));
	Platform::SoundUseDevice(0); // Frame() mixes: play positions follow the fake clock
#if defined(_WIN32) && !defined(LR2_ASAN) // the address sanitizer's shadow memory needs the first look at a fault
	AddVectoredExceptionHandler(1, Crash);
#endif
}

int Active()
{
	return s_file != NULL;
}

// The first 4096 reads of a frame see the frame's time; after that each adds 1 us so that waiting loops end.
unsigned long long Microseconds()
{
	if (SDL_GetCurrentThreadID() == s_main && ++s_reads > 4096) {
		return ++s_us;
	}
	return s_us;
}

void Delay(unsigned int p_ms)
{
	if (SDL_GetCurrentThreadID() == s_main) {
		s_us += (unsigned long long) p_ms * 1000;
		RunTimers();
	}
	else {
		SDL_Delay(p_ms);
	}
}

int AddTimer(unsigned int p_ms, void (*p_callback)(void*), void* p_user)
{
	for (int i = 0; i < 8; i++) {
		sTimer& timer = s_timers[i];
		if (!timer.m_live) {
			timer.m_Callback = p_callback;
			timer.m_pUser = p_user;
			timer.m_period = (unsigned long long) (p_ms ? p_ms : 1) * 1000;
			timer.m_next = s_us + timer.m_period;
			timer.m_live = 1;
			return i + 1;
		}
	}
	return 0;
}

void RemoveTimer(int p_id)
{
	if (p_id > 0 && p_id <= 8) {
		s_timers[p_id - 1].m_live = 0;
	}
}

void ReadKeyboard(unsigned char* p_keys)
{
	memset(p_keys, 0, 256);
	unsigned int now = KeyMs();
	for (int i = 0; i < s_numKeys; i++) {
		if ((s_keys[i].m_mask & 2) && now >= s_keys[i].m_at && now < s_keys[i].m_until) {
			p_keys[s_keys[i].m_dik] = 0x80;
		}
	}
	const unsigned char dik[4] = {0xc8, 0xcb, 0xcd, 0xd0};
	for (int i = 0; i < 4; i++) {
		if (s_held & (1 << i)) {
			p_keys[dik[i]] = 0x80;
		}
	}
}

int KeyHit(int p_key)
{
	int hit = 0;
	unsigned int now = KeyMs();
	for (int i = 0; i < s_numKeys; i++) {
		sKey& key = s_keys[i];
		if ((key.m_mask & 1) && key.m_dik == p_key && now >= key.m_at && !key.m_reported) {
			key.m_reported = 1;
			hit = 1;
		}
	}
	return hit;
}

int GamepadCount()
{
	return s_numPads;
}

void GetGamepadInfo(int p_pad, Platform::sGamepadInfo* p_info)
{
	if (p_pad >= 0 && p_pad < s_numPads) {
		SDL_snprintf(p_info->m_Name, sizeof(p_info->m_Name), "Scripted %s", c_padKinds[s_padKind[p_pad]]);
		p_info->m_Buttons = Platform::ePad_Count;
		p_info->m_Axes = 5;
		p_info->m_ForceAxes = 2;
		p_info->m_RangesKnown = 1;
		p_info->m_Kind = (Platform::ePadKind) s_padKind[p_pad];
		p_info->m_Serial = p_pad + 1;
	}
}

void Force(int p_pad, int p_slot, const Platform::sForce* p_force)
{
	static FILE* s_file;
	static unsigned int s_running; // a bit for each slot of each pad
	const char* path = getenv("LR2_REPLAY_FORCES");
	if (!path || p_pad < 0 || p_pad >= 4 || (!s_file && !(s_file = fopen(path, "w")))) {
		return;
	}
	unsigned int bit = 1u << (p_pad * 8 + p_slot);
	if (p_force) {
		fprintf(s_file, "%u %d %d %d %d %u\n", s_frames, p_pad, p_slot, p_force->m_Type, p_force->m_Magnitude, p_force->m_DurationUs);
		s_running |= bit;
	}
	else if (s_running & bit) {
		fprintf(s_file, "%u %d %d stop\n", s_frames, p_pad, p_slot);
		s_running &= ~bit;
	}
	fflush(s_file);
}

void ReadGamepad(int p_pad, Platform::sGamepad* p_state)
{
	unsigned int now = KeyMs();
	for (int i = 0; i < s_numPadKeys; i++) {
		const sPadKey& key = s_padKeys[i];
		if (key.m_pad == p_pad && now >= key.m_at && now < key.m_until) {
			if (key.m_button >= 0) {
				p_state->m_Buttons[key.m_button] = 0x80;
			}
			else if (key.m_axis >= 0) {
				p_state->m_Axes[key.m_axis] = key.m_value;
			}
		}
	}
}

int HasMouse()
{
	return s_numClicks != 0;
}

int Pointer(float* p_x, float* p_y)
{
	int found = 0;
	*p_x = *p_y = 0.0f;
	for (int i = 0; i < s_numClicks; i++) {
		if (KeyMs() >= s_clicks[i].m_at) {
			*p_x = s_clicks[i].m_x;
			*p_y = s_clicks[i].m_y;
			found = 1;
		}
	}
	return found;
}

void ReadMouse(Platform::sMouse* p_mouse)
{
	for (int i = 0; i < s_numClicks; i++) {
		if (KeyMs() >= s_clicks[i].m_at + 100 && KeyMs() < s_clicks[i].m_until) {
			p_mouse->m_Buttons[0] = 0x80;
		}
	}
}

int Interrupted()
{
	for (int i = 0; i < s_numPadKeys; i++) {
		sPadKey& key = s_padKeys[i];
		if (key.m_button < 0 && key.m_axis < 0 && !key.m_done && KeyMs() >= key.m_at) {
			key.m_done = 1;
			return 1;
		}
	}
	return 0;
}

unsigned int KeyTime()
{
	return KeyMs();
}

void HoldKeys(unsigned int p_bits)
{
	s_held = p_bits;
}

void SetStateWriter(void (*p_writer)(FILE*))
{
	s_writer = p_writer;
}

void Frame()
{
	if (!s_file) {
		return;
	}
	s_reads = 0;
	unsigned int parts = s_frames >= s_perTickFrom ? s_perTick : 1;
	int between = s_part != 0; // PLUS: this frame's time is not a whole step's: nothing is written for it
	s_part = s_part + 1 < parts ? s_part + 1 : 0;
	s_us += s_part ? c_step / parts : c_step - c_step / parts * (parts - 1);
	if (between) {
		RunTimers();
		if (s_audio) {
			Hear(c_mixed / parts);
		}
		return;
	}
	s_frames++;
	RunTimers();
	Hear(s_audio ? c_mixed - c_mixed / parts * (parts - 1) : c_mixed);
	fprintf(s_file, "%u ", s_frames);
	if (s_writer) {
		s_writer(s_file);
	}
	fprintf(s_file, " S %08x", Platform::SoundStateHash());
	fputc('\n', s_file);
	if (s_frames % 64 == 0) {
		fflush(s_file);
	}
	if (s_stop && s_frames >= s_stop) {
		fprintf(s_file, "end %u\n", s_frames);
		fclose(s_file);
		if (s_voices) {
			fclose(s_voices);
		}
		if (s_audio) {
			fclose(s_audio);
		}
		_exit(0); // not the game's shutdown: what is compared is done
	}
}

void Fail(const char* p_message)
{
	if (s_file) {
		fprintf(s_file, "fail %s\n", p_message);
		fflush(s_file);
	}
	_exit(2);
}
} // namespace Replay
