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
const unsigned int c_step = 33333; // us per frame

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
SDL_ThreadID s_main;
sKey s_keys[128];
int s_numKeys;
sTimer s_timers[8];
void (*s_writer)(FILE*);
unsigned int s_held;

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
	ParseKeys(getenv("LR2_REPLAY_KEYS"));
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
	s_us += c_step;
	s_reads = 0;
	s_frames++;
	RunTimers();
	static float s_mixed[1470 * 2]; // a frame at 44100 Hz
	Platform::SoundRender(s_mixed, 1470, 44100);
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
