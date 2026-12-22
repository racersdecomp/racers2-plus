// lr2hook.dll runtime: applies the patch table produced by tools/hook_gen.py.
// Design notes: the comments below, launcher.cpp, tools/hook_gen.py and notes/hook_harness.md.
//
// Order of events (HookEntry is the linker /ENTRY):
//   1. The launcher starts the game suspended and makes its main thread call LoadLibraryA(lr2hook.dll)
//      before the exe entry point, i.e. before the game's CRT and static initialisers run.
//   2. HookEntry(PROCESS_ATTACH) runs the DLL's own CRT start-up (_DllMainCRTStartup): our heap,
//      our TLS, and our C++ static initialisers. Nothing is patched yet, so those initialisers only
//      touch the DLL's own copies of globals (which become dead once redirected).
//   3. Patch: global/vtable references are rewritten, CRT/stub/library/denied bodies in the DLL get
//      `jmp original`, enabled game functions get `jmp trampoline` (the trampoline counts the call
//      in shared memory and jumps to ours).
//   From step 3 on this file must not call the C runtime: its functions are now jumps into the
//   game's CRT, which is not initialised until the game's entry point runs. Only Win32 is used.
//   4. PROCESS_DETACH does not run the DLL's CRT shutdown (its free() is the game's by then).
//
// Runtime instrumentation (read by lr2launch through the shared mapping, see rtshared.h):
//   - hit counters per hooked function (calls entering through the original address);
//   - a vectored exception handler recording every error-class exception (EIP, registers, stack
//     words pointing into code), and a top-level filter that marks the fatal one and terminates the
//     process with the exception code (no WER dialog, no game crash handler);
//   - MessageBoxA (game and DLL imports) is answered automatically and logged, so a fatal error
//     never blocks a timed run;
//   - the game's debug-file writer 0x4ab310 (used by both Fatal and the debug printf) is replaced by
//     a tap that logs the message (the DBUG file is not written).

#include <windows.h>
#include <stdlib.h>

#include "rtshared.h"

#ifdef __MINGW32__ // the portable build's tap DLL (port/CMakeLists.txt): built with clang, LR2_TAPONLY
#define _DllMainCRTStartup DllMainCRTStartup
#define __try if (1) // the SEH blocks of the tap build only guard the scripted network menu
#undef __except
#define __except(...) else
#endif

#include <d3d8.h>
#include "nulld3d8.h"
#include "nulld3d8.cpp" // (nd1) one object with the harness: hook_gen / sb.py treat hookmain.obj as harness code
#include <stdarg.h>
#include "nulldsound.cpp"

extern "C" BOOL WINAPI _DllMainCRTStartup(HANDLE p_inst, DWORD p_reason, LPVOID p_reserved);
typedef void(__cdecl* PVFV)(void);
extern "C" PVFV __xc_a[], __xc_z[]; // the CRT's C++ initialiser table (crt0init)

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID)
{
	return TRUE;
}

namespace {

HANDLE g_log = INVALID_HANDLE_VALUE;
char* g_base = 0;
sRtShared* g_rt = 0;
DWORD g_gameTextLo, g_gameTextHi, g_dllTextLo, g_dllTextHi;
CRITICAL_SECTION g_logLock;

void Log(const char* p_fmt, ...)
{
	char buf[1024];
	va_list ap;
	va_start(ap, p_fmt);
	int n = wvsprintfA(buf, p_fmt, ap);
	va_end(ap);
	if (n < 0)
		return;
	buf[n++] = '\r';
	buf[n++] = '\n';
	DWORD w;
	if (g_log != INVALID_HANDLE_VALUE) {
		EnterCriticalSection(&g_logLock);
		WriteFile(g_log, buf, n, &w, 0);
		LeaveCriticalSection(&g_logLock);
	}
}

// --- small string helpers (no CRT) ---
bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\r'; }

const char* SkipSpace(const char* p)
{
	while (IsSpace(*p))
		p++;
	return p;
}

// Reads one whitespace-delimited token into p_out (NUL-terminated, truncated to p_max-1).
const char* Token(const char* p, char* p_out, int p_max)
{
	p = SkipSpace(p);
	int n = 0;
	while (*p && *p != '\n' && !IsSpace(*p)) {
		if (n < p_max - 1)
			p_out[n++] = *p;
		p++;
	}
	p_out[n] = 0;
	return p;
}

bool ParseHex(const char* p, DWORD* p_out)
{
	if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X'))
		p += 2;
	DWORD v = 0;
	if (!*p)
		return false;
	for (; *p; p++) {
		char c = *p;
		int d;
		if (c >= '0' && c <= '9') d = c - '0';
		else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
		else return false;
		v = (v << 4) | d;
	}
	*p_out = v;
	return true;
}

bool StrEqI(const char* a, const char* b)
{
	for (;; a++, b++) {
		char x = *a, y = *b;
		if (x >= 'A' && x <= 'Z') x += 32;
		if (y >= 'A' && y <= 'Z') y += 32;
		if (x != y)
			return false;
		if (!x)
			return true;
	}
}

const char* NextLine(const char* p)
{
	while (*p && *p != '\n')
		p++;
	return *p ? p + 1 : p;
}

// Whole file into a NUL-terminated buffer (VirtualAlloc, never freed: tiny and process-lifetime).
char* ReadWholeFile(const char* p_path)
{
	HANDLE h = CreateFileA(p_path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
	if (h == INVALID_HANDLE_VALUE)
		return 0;
	DWORD size = GetFileSize(h, 0);
	char* buf = (char*) VirtualAlloc(0, size + 1, MEM_COMMIT, PAGE_READWRITE);
	DWORD got = 0;
	if (buf)
		ReadFile(h, buf, size, &got, 0);
	CloseHandle(h);
	if (buf)
		buf[got] = 0;
	return buf;
}

// Path of a file next to the DLL, unless the environment variable overrides it.
void ConfigPath(const char* p_env, const char* p_file, char* p_out)
{
	if (GetEnvironmentVariableA(p_env, p_out, MAX_PATH) > 0)
		return;
	GetModuleFileNameA((HMODULE) g_base, p_out, MAX_PATH);
	char* slash = p_out;
	for (char* q = p_out; *q; q++)
		if (*q == '\\' || *q == '/')
			slash = q + 1;
	lstrcpyA(slash, p_file);
}

// --- allow/deny list ---
// Lines: `default allow|deny`, then `allow|deny <0xaddr | unit.cpp | all>`; the last matching
// line wins. `#` starts a comment.
const char* g_list = 0;

bool Enabled(DWORD p_orig, const char* p_unit)
{
	bool on = false;
	if (!g_list)
		return false;
	char verb[16], arg[MAX_PATH];
	for (const char* p = g_list; *p; p = NextLine(p)) {
		const char* q = Token(p, verb, sizeof(verb));
		if (verb[0] == '#' || !verb[0])
			continue;
		Token(q, arg, sizeof(arg));
		bool allow;
		if (StrEqI(verb, "allow")) allow = true;
		else if (StrEqI(verb, "deny")) allow = false;
		else if (StrEqI(verb, "default")) { on = StrEqI(arg, "allow"); continue; }
		else continue;
		DWORD a;
		if (StrEqI(arg, "all") || (ParseHex(arg, &a) && a == p_orig) || StrEqI(arg, p_unit))
			on = allow;
	}
	return on;
}

// --- patching ---
bool WriteBytes(void* p_at, const void* p_src, int p_len)
{
	DWORD old;
	if (!VirtualProtect(p_at, p_len, PAGE_EXECUTE_READWRITE, &old))
		return false;
	for (int i = 0; i < p_len; i++)
		((BYTE*) p_at)[i] = ((const BYTE*) p_src)[i];
	VirtualProtect(p_at, p_len, old, &old);
	FlushInstructionCache(GetCurrentProcess(), p_at, p_len);
	return true;
}

void PutJmp(BYTE* p_at, DWORD p_from, DWORD p_to)
{
	DWORD rel = p_to - (p_from + 5);
	p_at[0] = 0xe9;
	p_at[1] = (BYTE) rel;
	p_at[2] = (BYTE) (rel >> 8);
	p_at[3] = (BYTE) (rel >> 16);
	p_at[4] = (BYTE) (rel >> 24);
}

bool WriteJmp(DWORD p_from, DWORD p_to)
{
	BYTE j[5];
	PutJmp(j, p_from, p_to);
	return WriteBytes((void*) p_from, j, 5);
}

// Counting trampolines: 32 bytes each. Flags are not live at a function entry under any of the
// calling conventions used, so the inc is safe.
//   MakeTrampoline:     inc dword [hits]; jmp ours            (the game's entry jumps here)
//   MakeCopyTrampoline: inc dword [hits]; <our first N bytes>; jmp ours+N
//                       (our own entry jumps here, so our code's direct calls are counted too;
//                       N comes from the table: whole, position-independent instructions)
#define TRAMP_SIZE 32
BYTE* g_tramp = 0;

DWORD MakeCopyTrampoline(int p_slot, DWORD p_ours, DWORD p_len)
{
	BYTE* t = g_tramp + p_slot * TRAMP_SIZE;
	DWORD hits = (DWORD) &g_rt->hooks[p_slot].hits;
	t[0] = 0xff;
	t[1] = 0x05;
	*(DWORD*) (t + 2) = hits;
	DWORD fix = p_len >> 8; // (offset of a rel32 call/jmp field in the prologue) + 1, 0 = none (hook_gen)
	p_len &= 0xff;
	for (DWORD i = 0; i < p_len; i++)
		t[6 + i] = ((BYTE*) p_ours)[i];
	if (fix) // the copy runs at t + 6: keep the call/jmp target
		*(DWORD*) (t + 6 + fix - 1) += p_ours - (DWORD) (t + 6);
	PutJmp(t + 6 + p_len, (DWORD) (t + 6 + p_len), p_ours + p_len);
	return (DWORD) t;
}

DWORD MakeTrampoline(int p_slot, DWORD p_ours)
{
	BYTE* t = g_tramp + p_slot * TRAMP_SIZE;
	DWORD hits = (DWORD) &g_rt->hooks[p_slot].hits;
	t[0] = 0xff;
	t[1] = 0x05;
	*(DWORD*) (t + 2) = hits;
	PutJmp(t + 6, (DWORD) (t + 6), p_ours);
	return (DWORD) t;
}

// --- shared state ---
void CreateShared()
{
	char name[64];
	wsprintfA(name, "Local\\lr2hook_%lu", GetCurrentProcessId());
	HANDLE h = CreateFileMappingA(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, sizeof(sRtShared), name);
	if (h)
		g_rt = (sRtShared*) MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(sRtShared));
	if (!g_rt) // still count, just not visible to the launcher
		g_rt = (sRtShared*) VirtualAlloc(0, sizeof(sRtShared), MEM_COMMIT, PAGE_READWRITE);
	g_rt->magic = RT_MAGIC;
	g_rt->dllBase = (DWORD) g_base;
	g_rt->stage = 1;
}

void TextRange(char* p_image, DWORD* p_lo, DWORD* p_hi)
{
	IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) (p_image + ((IMAGE_DOS_HEADER*) p_image)->e_lfanew);
	IMAGE_SECTION_HEADER* s = IMAGE_FIRST_SECTION(nt);
	*p_lo = *p_hi = 0;
	for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
		if (s->Characteristics & IMAGE_SCN_MEM_EXECUTE) {
			DWORD lo = (DWORD) p_image + s->VirtualAddress, hi = lo + s->Misc.VirtualSize;
			if (!*p_lo || lo < *p_lo) *p_lo = lo;
			if (hi > *p_hi) *p_hi = hi;
		}
	}
}

// --- exceptions ---
bool IsErrorCode(DWORD p_code)
{
	if (p_code == 0xe06d7363) // C++ throw
		return false;
	return (p_code & 0xf0000000) == 0xc0000000 || p_code == EXCEPTION_BREAKPOINT;
}

bool InCode(DWORD p_v)
{
	return (p_v >= g_gameTextLo && p_v < g_gameTextHi) || (p_v >= g_dllTextLo && p_v < g_dllTextHi);
}

DWORD StackBase()
{
	DWORD v;
	__asm {
		mov eax, fs:[4]
		mov v, eax
	}
	return v;
}

sRtCrash* Record(EXCEPTION_POINTERS* p_ep)
{
	DWORD n = InterlockedIncrement((LONG*) &g_rt->nCrash) - 1;
	sRtCrash* c = &g_rt->crash[n < RT_MAX_CRASH ? n : RT_MAX_CRASH - 1];
	EXCEPTION_RECORD* er = p_ep->ExceptionRecord;
	CONTEXT* cx = p_ep->ContextRecord;
	c->code = er->ExceptionCode;
	c->eip = cx->Eip;
	c->info0 = er->NumberParameters > 0 ? (DWORD) er->ExceptionInformation[0] : 0;
	c->info1 = er->NumberParameters > 1 ? (DWORD) er->ExceptionInformation[1] : 0;
	c->eax = cx->Eax; c->ebx = cx->Ebx; c->ecx = cx->Ecx; c->edx = cx->Edx;
	c->esi = cx->Esi; c->edi = cx->Edi; c->ebp = cx->Ebp; c->esp = cx->Esp; c->eflags = cx->EFlags;
	c->thread = GetCurrentThreadId();
	c->unhandled = 0;
	c->nstack = 0;
	if (c->code != EXCEPTION_STACK_OVERFLOW) {
		DWORD* p = (DWORD*) cx->Esp;
		DWORD* end = (DWORD*) StackBase();
		for (int i = 0; p < end && i < 4096 && c->nstack < RT_STACK; p++, i++) {
			if (InCode(*p))
				c->stack[c->nstack++] = *p;
		}
	}
	Log("EXC   %08x at eip %08x info %x %08x thread %lu (exception #%lu)", c->code, c->eip, c->info0, c->info1,
		c->thread, n + 1);
	// registers and the code-pointing stack words in the log too: a process that dies within the launcher's
	// first poll leaves no shared-memory record behind
	Log("EXCREG eax=%08x ebx=%08x ecx=%08x edx=%08x esi=%08x edi=%08x ebp=%08x esp=%08x", c->eax, c->ebx, c->ecx,
		c->edx, c->esi, c->edi, c->ebp, c->esp);
	char sbuf[RT_STACK * 9 + 16];
	int sl = 0;
	for (DWORD k = 0; k < c->nstack && k < 48; k++)
		sl += wsprintfA(sbuf + sl, " %08x", c->stack[k]);
	sbuf[sl] = 0;
	Log("EXCSTK%s", sbuf);
	// ebp chain (frames of functions that keep a frame pointer): return addresses, verified readable
	sl = 0;
	DWORD bp = cx->Ebp;
	for (int f = 0; f < 24 && bp >= cx->Esp && bp < StackBase() - 8 && !(bp & 3); f++) {
		DWORD* fr = (DWORD*) bp;
		sl += wsprintfA(sbuf + sl, " %08x", fr[1]);
		if (fr[0] <= bp)
			break;
		bp = fr[0];
	}
	sbuf[sl] = 0;
	Log("EXCEBP%s", sbuf);
	return c;
}

LONG CALLBACK Veh(EXCEPTION_POINTERS* p_ep)
{
	if (g_rt && IsErrorCode(p_ep->ExceptionRecord->ExceptionCode))
		Record(p_ep);
	return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI TopFilter(EXCEPTION_POINTERS* p_ep)
{
	if (g_rt) {
		sRtCrash* c = 0;
		DWORD n = g_rt->nCrash;
		if (n) {
			c = &g_rt->crash[n <= RT_MAX_CRASH ? n - 1 : RT_MAX_CRASH - 1];
			if (c->code != p_ep->ExceptionRecord->ExceptionCode || c->eip != p_ep->ContextRecord->Eip)
				c = 0;
		}
		if (!c)
			c = Record(p_ep);
		c->unhandled = 1;
	}
	Log("CRASH unhandled %08x at eip %08x: terminating", p_ep->ExceptionRecord->ExceptionCode,
		p_ep->ContextRecord->Eip);
	if (g_log != INVALID_HANDLE_VALUE)
		FlushFileBuffers(g_log);
	TerminateProcess(GetCurrentProcess(), p_ep->ExceptionRecord->ExceptionCode);
	return EXCEPTION_EXECUTE_HANDLER;
}

// --- import taps ---
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI TapSetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER p_filter)
{
	Log("TAP   SetUnhandledExceptionFilter(%08x) ignored (lr2hook keeps its own)", (DWORD) p_filter);
	return 0;
}

int WINAPI TapMessageBoxA(HWND, LPCSTR p_text, LPCSTR p_caption, UINT p_type)
{
	int r;
	bool def2 = (p_type & 0xf00) == MB_DEFBUTTON2;
	switch (p_type & 0xf) {
	case MB_OKCANCEL: r = def2 ? IDCANCEL : IDOK; break;
	case MB_ABORTRETRYIGNORE: r = IDABORT; break;
	case MB_YESNOCANCEL: case MB_YESNO: r = def2 ? IDNO : IDYES; break;
	case MB_RETRYCANCEL: r = IDCANCEL; break;
	default: r = IDOK; break;
	}
	if (g_rt) {
		g_rt->nMsgBox++;
		lstrcpynA(g_rt->lastMsgBox, p_text ? p_text : "", RT_MSG_LEN);
	}
	Log("MSGBOX \"%s\": \"%s\" type %x -> answered %d", p_caption ? p_caption : "", p_text ? p_text : "", p_type, r);
	if (g_log != INVALID_HANDLE_VALUE)
		FlushFileBuffers(g_log);
	return r;
}

// The game's two named (session-wide) mutexes get a per-process name under the harness, so several test
// instances (and a user's own game) never share them:
// - "Saracen II": WinMain's single-instance check (CreateMutexA + ERROR_ALREADY_EXISTS);
// - "ATDControlInterfacePollMutex": the controller poll lock (created by 0x4b9500, try-locked with
//   OpenMutexA by 0x4f4bb0). Shared between instances, one instance's lock made another's main-thread
//   first poll skip constructing s_timer, and its poll thread then divided by the half-built timer's 0
//   ticks-per-second (0xc0000094 in 0x4b2c40) - the "timer race" seen only with parallel launches.
const char* PerProcessName(const char* p_name, char* p_buf)
{
	if (p_name && (StrEqI(p_name, "Saracen II") || StrEqI(p_name, "ATDControlInterfacePollMutex"))) {
		wsprintfA(p_buf, "%s lr2hook %lu", p_name, GetCurrentProcessId());
		return p_buf;
	}
	return p_name;
}

HANDLE WINAPI TapOpenMutexA(DWORD p_access, BOOL p_inherit, LPCSTR p_name)
{
	char name[128];
	typedef HANDLE(WINAPI * tOpenMutexA)(DWORD, BOOL, LPCSTR);
	static tOpenMutexA real = 0;
	if (!real)
		real = (tOpenMutexA) GetProcAddress(GetModuleHandleA("kernel32.dll"), "OpenMutexA");
	return real(p_access, p_inherit, PerProcessName(p_name, name));
}

HANDLE WINAPI TapCreateMutexA(LPSECURITY_ATTRIBUTES p_sa, BOOL p_owner, LPCSTR p_name)
{
	char name[128];
	p_name = PerProcessName(p_name, name);
	typedef HANDLE(WINAPI * tCreateMutexA)(LPSECURITY_ATTRIBUTES, BOOL, LPCSTR);
	static tCreateMutexA real = 0; // not through our own (patched) import slot
	if (!real)
		real = (tCreateMutexA) GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateMutexA");
	return real(p_sa, p_owner, p_name);
}

// --- scripted input: LR2HOOK_KEYS="3:ESC,6.5:ENTER,8:DOWN:500" (seconds since the DLL loaded : key [: hold ms,
// default 250]). Each key is reported held during its window to GetAsyncKeyState (with the "pressed since the
// last call" bit on the first query) and to keyboard IDirectInputDevice8::GetDeviceState (DIK code). A failed
// GetDeviceState (a background window has no foreground DirectInput access) is turned into success with the
// scripted keys only, so background test instances can be driven.
struct sKey {
	DWORD at, until;
	BYTE vk, dik;
	BYTE reported;
	BYTE mask; // 1 = GetAsyncKeyState, 2 = DirectInput (key name suffix /A or /D; default both)
	char name[12];
	BYTE dyn; // injected by the harness (InjectKey)
};
sKey g_keys[128];
int g_nKeys = 0;
DWORD g_t0 = 0;

struct sKeyName {
	const char* name;
	BYTE vk, dik;
};
const sKeyName c_keyNames[] = {
	{"ESC", 0x1b, 0x01}, {"ENTER", 0x0d, 0x1c}, {"SPACE", 0x20, 0x39}, {"UP", 0x26, 0xc8}, {"DOWN", 0x28, 0xd0},
	{"LEFT", 0x25, 0xcb}, {"RIGHT", 0x27, 0xcd}, {"TAB", 0x09, 0x0f}, {"BACK", 0x08, 0x0e}, {"Y", 'Y', 0x15},
	{"N", 'N', 0x31}, {"F1", 0x70, 0x3b}, {"CTRL", 0x11, 0x1d}, {"SHIFT", 0x10, 0x2a}, {"ALT", 0x12, 0x38},
};

// "12.5" -> 12500
DWORD ParseMs(const char* p)
{
	DWORD v = 0, frac = 0, scale = 1000;
	for (; *p >= '0' && *p <= '9'; p++)
		v = v * 10 + (*p - '0');
	if (*p == '.') {
		for (p++; *p >= '0' && *p <= '9' && scale > 1; p++) {
			scale /= 10;
			frac += (*p - '0') * scale;
		}
	}
	return v * 1000 + frac;
}

void ParseKeys()
{
	char buf[1024];
	if (!GetEnvironmentVariableA("LR2HOOK_KEYS", buf, sizeof(buf)))
		return;
	char* p = buf;
	while (*p && g_nKeys < 100) {
		char item[64];
		int n = 0;
		while (*p && *p != ',' && n < 63)
			item[n++] = *p++;
		item[n] = 0;
		if (*p == ',')
			p++;
		char* f[3] = {item, 0, 0};
		int nf = 1;
		for (char* q = item; *q && nf < 3; q++)
			if (*q == ':') {
				*q = 0;
				f[nf++] = q + 1;
			}
		if (nf < 2)
			continue;
		BYTE mask = 3;
		for (char* sl = f[1]; *sl; sl++)
			if (*sl == '/') {
				mask = (sl[1] == 'A' || sl[1] == 'a') ? 1 : (sl[1] == 'D' || sl[1] == 'd') ? 2 : 3;
				*sl = 0;
				break;
			}
		const sKeyName* k = 0;
		for (int i = 0; i < (int) (sizeof(c_keyNames) / sizeof(c_keyNames[0])); i++)
			if (StrEqI(f[1], c_keyNames[i].name))
				k = &c_keyNames[i];
		DWORD raw = 0;
		if (!k && !(f[1][0] == '0' && (f[1][1] == 'x' || f[1][1] == 'X') && ParseHex(f[1], &raw) && raw < 256)) {
			Log("KEYS  unknown key \"%s\" ignored", f[1]);
			continue;
		}
		sKey* e = &g_keys[g_nKeys++];
		e->at = ParseMs(f[0]);
		e->until = e->at + (nf > 2 ? ParseMs(f[2]) / 1000 : 250);
		e->vk = k ? k->vk : 0;          // raw "0xNN" = a DirectInput DIK code (keyboard device only)
		e->dik = k ? k->dik : (BYTE) raw;
		e->reported = 0;
		e->mask = mask;
		lstrcpynA(e->name, k ? k->name : f[1], sizeof(e->name));
	}
	Log("KEYS  %d scripted key presses", g_nKeys);
}

DWORD KeyClockMs();
bool g_inMovie = false; // TapMovieThrough

// (net1) press a key from the harness (DirectInput only), for p_hold ms of key time starting now. Reuses expired
// injected slots; the first call also makes the real keyboard ignored (g_nKeys > 0), like any key script.
void InjectKey(const char* p_name, DWORD p_hold)
{
	const sKeyName* k = 0;
	int i;
	for (i = 0; i < (int) (sizeof(c_keyNames) / sizeof(c_keyNames[0])); i++)
		if (StrEqI(p_name, c_keyNames[i].name))
			k = &c_keyNames[i];
	if (!k)
		return;
	DWORD now = KeyClockMs();
	sKey* e = 0;
	for (i = 0; i < g_nKeys; i++)
		if (g_keys[i].dyn && now >= g_keys[i].until + 100) {
			e = &g_keys[i];
			break;
		}
	if (!e && g_nKeys < 128)
		e = &g_keys[g_nKeys++];
	if (!e)
		return;
	e->at = now;
	e->until = now + p_hold;
	e->vk = k->vk;
	e->dik = k->dik;
	e->reported = 0;
	e->mask = 2;
	e->dyn = 1;
	lstrcpynA(e->name, k->name, sizeof(e->name));
}

// Key clock. LR2HOOK_KEYCLOCK=active: key times count "active" time = the sum over presented frames of
// min(frame time, 50 ms), so loading screens (few, long frames) and a slow machine (8 parallel instances)
// stretch the script instead of making keys land on the wrong screen. Default: game time since the DLL loaded.
bool g_activeClock = false;
DWORD g_activeMs = 0, g_lastFrameMs = 0;

extern DWORD g_fixedStep; // the clock section below

void ActiveFrame()
{
	if (g_fixedStep) { // rt4: exactly one step per frame (no dependence on clock reads)
		static DWORD s_us = 0;
		s_us += g_fixedStep < 50000 ? g_fixedStep : 50000;
		g_activeMs += s_us / 1000;
		s_us %= 1000;
		return;
	}
	DWORD now = GetTickCount();
	if (g_lastFrameMs) {
		DWORD dt = now - g_lastFrameMs;
		g_activeMs += dt < 50 ? dt : 50;
	}
	g_lastFrameMs = now;
}

DWORD KeyClockMs()
{
	return g_activeClock ? g_activeMs : GetTickCount() - g_t0;
}

// Is the key down now (by VK when p_vk, else by DIK)? Logs each press once.
bool ScriptedDown(int p_vk, int p_dik, bool* p_first)
{
	DWORD now = KeyClockMs();
	for (int i = 0; i < g_nKeys; i++) {
		sKey* e = &g_keys[i];
		if (now < e->at || now >= e->until)
			continue;
		if ((p_vk >= 0 && e->vk == p_vk && (e->mask & 1)) || (p_dik >= 0 && e->dik == p_dik && (e->mask & 2))) {
			if (!(e->reported & 3)) {
				Log("KEY   %s down at %lu ms", e->name, now);
				if (g_rt) {
					DWORD m = InterlockedIncrement((LONG*) &g_rt->nMsg) - 1;
					wsprintfA(g_rt->msg[m % RT_MAX_MSG], "key %s at %lu ms", e->name, now);
				}
			}
			int bit = p_vk >= 0 ? 1 : 2;
			if (p_first)
				*p_first = !(e->reported & bit);
			e->reported |= bit;
			return true;
		}
	}
	return false;
}

extern DWORD g_fixedStep; // the clock section below

SHORT WINAPI TapGetAsyncKeyState(int p_vk)
{
	typedef SHORT(WINAPI * tGAKS)(int);
	static tGAKS real = 0;
	if (!real)
		real = (tGAKS) GetProcAddress(GetModuleHandleA("user32.dll"), "GetAsyncKeyState");
	// rt4: a WM_CLOSE waiting in the main thread's queue (the launcher's --close) while the movie player runs:
	// its loop (0x499500: Sleep(100), GetAsyncKeyState(VK_ESCAPE)) pumps no messages, so the close was never seen
	// until all intro movies had played (boot scenario: "hang on exit"). Report ESC so skippable movies end.
	if (p_vk == VK_ESCAPE) {
		MSG m;
		if (PeekMessageA(&m, 0, WM_CLOSE, WM_CLOSE, PM_NOREMOVE)) {
			static int s_logged = 0;
			if (!s_logged++)
				Log("CLOSE WM_CLOSE pending: ESC reported to the movie player");
			return (SHORT) 0x8001;
		}
	}
	if (g_inMovie && g_nKeys && p_vk == VK_ESCAPE)
		return (SHORT) 0x8001;
	bool first = false;
	if (g_nKeys && ScriptedDown(p_vk, -1, &first))
		return (SHORT) (0x8000 | (first ? 1 : 0));
	// scripted runs ignore the real keyboard (the user's typing); so do fixed-step runs without a script (rt8)
	return (g_nKeys || g_fixedStep) ? 0 : real(p_vk);
}

// (rt8) fixed step: GetActiveWindow reports the game's own top-level window. cDisplay::VTable0x00c (0x4dd130) begins a
// scene only while GetActiveWindow() is the game window (cLR2App::VTable0x94 = 0), and Present runs either way, so a
// run whose window lost the focus (another launch came up) skipped drawing for those frames. Draw-time code has side
// effects on game state (draw-time random draws, lazy loads), so focus changed the results: zero-hook demo runs
// differed by a frame at race loads and rng1/rng3 split into families.
BOOL CALLBACK FindGameWindow(HWND p_hwnd, LPARAM p_out)
{
	if (!GetParent(p_hwnd) && IsWindowVisible(p_hwnd)) {
		*(HWND*) p_out = p_hwnd;
		return FALSE;
	}
	return TRUE;
}

HWND WINAPI TapGetActiveWindow()
{
	static HWND s_game = 0;
	if (!s_game || !IsWindow(s_game)) {
		s_game = 0;
		EnumThreadWindows(GetCurrentThreadId(), FindGameWindow, (LPARAM) &s_game);
		if (s_game) {
			char title[64] = "";
			GetWindowTextA(s_game, title, sizeof(title));
			Log("FOCUS GetActiveWindow reports the game window %08x \"%s\" (fixed step)", (DWORD) s_game, title);
		}
	}
	if (s_game)
		return s_game;
	typedef HWND(WINAPI * tGAW)(void);
	static tGAW real = 0; // not through our own (patched) import
	if (!real)
		real = (tGAW) GetProcAddress(GetModuleHandleA("user32.dll"), "GetActiveWindow");
	return real();
}

typedef HRESULT(STDMETHODCALLTYPE* tGetDeviceState)(void*, DWORD, LPVOID);
tGetDeviceState g_realGetDeviceState = 0;

extern DWORD g_autoKeys; // rt7 autosteer (below)

HRESULT STDMETHODCALLTYPE TapGetDeviceState(void* p_this, DWORD p_size, LPVOID p_data)
{
	HRESULT hr = g_realGetDeviceState(p_this, p_size, p_data);
	static int s_logged = 0;
	if (s_logged < 4) {
		s_logged++;
		Log("KEYS  GetDeviceState(%08x, size %lu) -> %08x", (DWORD) p_this, p_size, hr);
	}
	// (rt8) a fixed-step run WITHOUT a key script (demo) is scripted too: no input at all. It used to get the real
	// devices: their result depends on window focus (DIERR_INPUTLOST / NOTACQUIRED vs DI_OK) and on the user's
	// keyboard and mouse, which shifted the demo's race loads by a frame in some runs (statediff / bisect noise).
	if (!g_nKeys && !g_fixedStep)
		return hr;
	BYTE* keys = (BYTE*) p_data;
	if (p_size != 256) {
		// rt4, fixed step: other devices (the mouse, 16 bytes) report no input and success, focused or not: the
		// user's mouse must not reach a deterministic run, and focus must not change the game's code path
		if (!g_fixedStep)
			return hr;
		for (DWORD i = 0; i < p_size; i++)
			keys[i] = 0;
		return 0;
	}
	// a background window has no device access: scripted keys only (a focused window adds the real keys, except
	// with a fixed step: deterministic runs see the script only)
	if (hr || g_fixedStep)
		for (int i = 0; i < 256; i++)
			keys[i] = 0;
	for (int k = 0; k < g_nKeys; k++)
		if (ScriptedDown(-1, g_keys[k].dik, 0))
			keys[g_keys[k].dik] = 0x80;
	if (g_autoKeys & 1) keys[0xc8] = 0x80; // rt7 autosteer: UP LEFT RIGHT DOWN
	if (g_autoKeys & 2) keys[0xcb] = 0x80;
	if (g_autoKeys & 4) keys[0xcd] = 0x80;
	if (g_autoKeys & 8) keys[0xd0] = 0x80;
	return 0; // DI_OK even when the background window has no device access
}

typedef HRESULT(STDMETHODCALLTYPE* tCreateDevice)(void*, REFGUID, void**, void*);
tCreateDevice g_realCreateDevice = 0;

bool PatchVtableSlot(void* p_obj, int p_slot, void* p_new, void** p_old)
{
	void** vtbl = *(void***) p_obj;
	if (vtbl[p_slot] == p_new)
		return true;
	if (p_old && !*p_old)
		*p_old = vtbl[p_slot];
	return WriteBytes(&vtbl[p_slot], &p_new, 4);
}

HRESULT STDMETHODCALLTYPE TapCreateDevice(void* p_this, REFGUID p_guid, void** p_device, void* p_outer)
{
	HRESULT hr = g_realCreateDevice(p_this, p_guid, p_device, p_outer);
	if (hr == 0 && p_device && *p_device) // IDirectInputDevice8A slot 9 = GetDeviceState
		PatchVtableSlot(*p_device, 9, (void*) TapGetDeviceState, (void**) &g_realGetDeviceState);
	Log("KEYS  CreateDevice(guid %08x) -> %08x device %08x", ((const DWORD*) &p_guid)[0], hr,
		p_device ? (DWORD) *p_device : 0);
	return hr;
}

// Scripted and fixed-step runs have no game controllers: what is plugged in must not change them.
HRESULT STDMETHODCALLTYPE TapEnumDevices(void*, DWORD p_class, void*, void*, DWORD)
{
	Log("KEYS  EnumDevices(class %lu): no controllers", p_class);
	return 0;
}

HRESULT WINAPI TapDirectInput8Create(HINSTANCE p_inst, DWORD p_version, REFIID p_iid, LPVOID* p_out, LPUNKNOWN p_outer)
{
	typedef HRESULT(WINAPI * tDI8C)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
	tDI8C real = (tDI8C) GetProcAddress(LoadLibraryA("dinput8.dll"), "DirectInput8Create");
	HRESULT hr = real(p_inst, p_version, p_iid, p_out, p_outer);
	if (hr == 0 && p_out && *p_out) // IDirectInput8A slot 3 = CreateDevice
		PatchVtableSlot(*p_out, 3, (void*) TapCreateDevice, (void**) &g_realCreateDevice);
	static void* s_realEnumDevices;
	if (hr == 0 && p_out && *p_out && (g_nKeys || g_fixedStep)) // slot 4 = EnumDevices
		PatchVtableSlot(*p_out, 4, (void*) TapEnumDevices, &s_realEnumDevices);
	Log("KEYS  DirectInput8Create tapped (keyboard state scripted)");
	return hr;
}

int PatchIat(char* p_image, const char* p_dll, const char* p_func, void* p_new, WORD p_ordinal = 0);

// --- screenshot tap (rt3; absorbs rt2's first version): LR2HOOK_SHOT_DIR (or LR2HOOK_SHOTDIR) = output dir;
// LR2HOOK_SHOTS="20,30,45" (seconds since the DLL loaded) or "every:N", LR2HOOK_SHOT_EVERY=<s>, LR2HOOK_SHOT_BURST="<n>:<ms>" (n frames per time point, ms apart; default 1).
// Window capture is black for this D3D8 renderer, so Direct3DCreate8 is tapped, CreateDevice/Reset ask for a
// lockable back buffer, and IDirect3DDevice8::Present copies the back buffer to <dir>\shot-<ms>-<k>.bmp (24-bit,
// the time label is the requested time point, not the frame's actual time) before presenting it.
struct sShotPoint {
	DWORD at;
	int taken;
};
sShotPoint g_shots[128];
int g_nShots = 0, g_burstN = 1;
DWORD g_burstMs = 100;
char g_shotDir[MAX_PATH];

typedef IDirect3D8*(WINAPI* tDirect3DCreate8)(UINT);
typedef HRESULT(STDMETHODCALLTYPE* tCreateDevice8)(IDirect3D8*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*,
	IDirect3DDevice8**);
typedef HRESULT(STDMETHODCALLTYPE* tReset8)(IDirect3DDevice8*, D3DPRESENT_PARAMETERS*);
typedef HRESULT(STDMETHODCALLTYPE* tPresent8)(IDirect3DDevice8*, CONST RECT*, CONST RECT*, HWND, CONST RGNDATA*);
tCreateDevice8 g_realCreateDevice8 = 0;
tReset8 g_realReset8 = 0;
tPresent8 g_realPresent8 = 0;

// (nd1) LR2HOOK_HEADLESS=1: Direct3DCreate8 returns hook/nulld3d8.cpp's null Direct3D (answers replayed from the
// capture file LR2HOOK_D3DDATA; no display needed). LR2HOOK_D3DCAPTURE=<file>: write that capture from the real one.
// g_d3dTaps: the CreateDevice / Present taps are wanted (shots, traces, fixed-step / active clocks, headless, capture).
bool g_headless = false, g_d3dTaps = false;
char g_d3dData[MAX_PATH] = "", g_d3dCapture[MAX_PATH] = "";

void AddShot(DWORD p_ms)
{
	for (int i = 0; i < g_nShots; i++)
		if (g_shots[i].at == p_ms)
			return;
	if (g_nShots < (int) (sizeof(g_shots) / sizeof(g_shots[0]))) {
		g_shots[g_nShots].at = p_ms;
		g_shots[g_nShots++].taken = 0;
	}
}

bool ParseShots()
{
	char buf[1024];
	bool any = GetEnvironmentVariableA("LR2HOOK_SHOTS", buf, sizeof(buf)) > 0;
	if (!GetEnvironmentVariableA("LR2HOOK_SHOT_DIR", g_shotDir, sizeof(g_shotDir))
		&& !GetEnvironmentVariableA("LR2HOOK_SHOTDIR", g_shotDir, sizeof(g_shotDir))) { // (rt2's name)
		if (!any)
			return false;
		lstrcpyA(g_shotDir, ".");
	}
	if (any && buf[0] == 'e') { // "every:N" (rt2's form) = LR2HOOK_SHOT_EVERY=N
		char* p = buf;
		while (*p && *p != ':')
			p++;
		DWORD every = *p ? ParseMs(p + 1) : 0;
		if (every < 200)
			every = 200;
		for (DWORD t = every; t <= 600000; t += every)
			AddShot(t);
	}
	else if (any) {
		for (char* p = buf; *p;) {
			AddShot(ParseMs(p));
			while (*p && *p != ',')
				p++;
			if (*p == ',')
				p++;
		}
	}
	if (GetEnvironmentVariableA("LR2HOOK_SHOT_EVERY", buf, sizeof(buf))) {
		DWORD every = ParseMs(buf);
		for (DWORD t = every; every && t <= 600000; t += every)
			AddShot(t);
	}
	if (GetEnvironmentVariableA("LR2HOOK_SHOT_BURST", buf, sizeof(buf))) {
		char* p = buf;
		g_burstN = 0;
		for (; *p >= '0' && *p <= '9'; p++)
			g_burstN = g_burstN * 10 + (*p - '0');
		if (g_burstN < 1)
			g_burstN = 1;
		if (g_burstN > 16)
			g_burstN = 16;
		if (*p == ':')
			g_burstMs = ParseMs(p + 1) / 1000;
	}
	Log("SHOTS %d time points, burst %d x %lu ms, dir %s", g_nShots, g_burstN, g_burstMs, g_shotDir);
	return true;
}

// One pixel of a locked surface row -> 8-bit r, g, b.
void ToRgb(D3DFORMAT p_fmt, const BYTE* p_src, int p_x, BYTE* p_out)
{
	if (p_fmt == D3DFMT_A8R8G8B8 || p_fmt == D3DFMT_X8R8G8B8) {
		const BYTE* s = p_src + p_x * 4;
		p_out[0] = s[0];
		p_out[1] = s[1];
		p_out[2] = s[2];
		return;
	}
	if (p_fmt == D3DFMT_R8G8B8) {
		const BYTE* s = p_src + p_x * 3;
		p_out[0] = s[0];
		p_out[1] = s[1];
		p_out[2] = s[2];
		return;
	}
	WORD v = ((const WORD*) p_src)[p_x];
	int r, g, b;
	if (p_fmt == D3DFMT_R5G6B5) {
		r = v >> 11;
		g = (v >> 5) & 63;
		b = v & 31;
		g = (g << 2) | (g >> 4);
	}
	else { // X1R5G5B5 / A1R5G5B5
		r = (v >> 10) & 31;
		g = (v >> 5) & 31;
		b = v & 31;
		g = (g << 3) | (g >> 2);
	}
	p_out[0] = (BYTE) ((b << 3) | (b >> 2)); // BMP order: b, g, r
	p_out[1] = (BYTE) g;
	p_out[2] = (BYTE) ((r << 3) | (r >> 2));
}

bool SaveSurface(IDirect3DSurface8* p_surf, const char* p_path)
{
	D3DSURFACE_DESC d;
	if (FAILED(p_surf->GetDesc(&d)))
		return false;
	if (d.Format != D3DFMT_A8R8G8B8 && d.Format != D3DFMT_X8R8G8B8 && d.Format != D3DFMT_R8G8B8
		&& d.Format != D3DFMT_R5G6B5 && d.Format != D3DFMT_X1R5G5B5 && d.Format != D3DFMT_A1R5G5B5) {
		Log("SHOT  back buffer format %d not supported", d.Format);
		return false;
	}
	D3DLOCKED_RECT lr;
	HRESULT hr = p_surf->LockRect(&lr, 0, D3DLOCK_READONLY);
	if (FAILED(hr)) {
		Log("SHOT  LockRect failed %08x", hr);
		return false;
	}
	int w = d.Width, h = d.Height, stride = (w * 3 + 3) & ~3;
	DWORD size = 54 + stride * h;
	BYTE* buf = (BYTE*) VirtualAlloc(0, size, MEM_COMMIT, PAGE_READWRITE);
	bool ok = false;
	if (buf) {
		BITMAPFILEHEADER* fh = (BITMAPFILEHEADER*) buf;
		BITMAPINFOHEADER* ih = (BITMAPINFOHEADER*) (buf + 14);
		fh->bfType = 'MB';
		fh->bfSize = size;
		fh->bfOffBits = 54;
		ih->biSize = sizeof(*ih);
		ih->biWidth = w;
		ih->biHeight = h; // bottom-up
		ih->biPlanes = 1;
		ih->biBitCount = 24;
		for (int y = 0; y < h; y++) {
			const BYTE* src = (const BYTE*) lr.pBits + y * lr.Pitch;
			BYTE* dst = buf + 54 + (h - 1 - y) * stride;
			for (int x = 0; x < w; x++)
				ToRgb(d.Format, src, x, dst + x * 3);
		}
		HANDLE f = CreateFileA(p_path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
		if (f != INVALID_HANDLE_VALUE) {
			DWORD wr;
			ok = WriteFile(f, buf, size, &wr, 0) && wr == size;
			CloseHandle(f);
		}
		VirtualFree(buf, 0, MEM_RELEASE);
	}
	p_surf->UnlockRect();
	return ok;
}

// --- state trace (rt4): LR2HOOK_TRACE=<spec file>, LR2HOOK_TRACEOUT=<output file>, LR2HOOK_TRACE_EVERY=N (frames,
// default 1). Spec: one item per line "<name> <expr> [count]"; expr as the launcher's --probe: "A" = address A,
// "A>OFF>OFF2" = dword at A, + OFF, dword there, + OFF2 ...; count dwords are read at the final address.
// Every N presented frames (Present tap, main thread, between two game frames) one line is appended:
// "<frame> <key clock ms> <hex dword>..." ("?" = unreadable). tools/rt.py statediff decodes and compares them.
struct sStateItem {
	DWORD base;
	DWORD offs[8];
	int nOffs;
	int count;
};
sStateItem g_stItems[96];
int g_nTrace = 0, g_traceDwords = 0;
DWORD g_traceEvery = 1, g_stFrame = 0;
HANDLE g_traceOut = INVALID_HANDLE_VALUE;

// Committed, readable memory (VirtualQuery: no exception, so the vectored handler records nothing).
bool Readable(DWORD p_addr, DWORD p_len)
{
	static DWORD s_lo = 0, s_hi = 0; // last readable region (cache)
	if (p_addr >= s_lo && p_addr + p_len <= s_hi && p_addr + p_len >= p_addr)
		return true;
	MEMORY_BASIC_INFORMATION mbi;
	if (p_addr < 0x10000 || !VirtualQuery((void*) p_addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT)
		return false;
	if ((mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) || !mbi.Protect)
		return false;
	DWORD lo = (DWORD) mbi.BaseAddress, hi = lo + mbi.RegionSize;
	if (p_addr + p_len > hi)
		return false;
	s_lo = lo;
	s_hi = hi;
	return true;
}

DWORD ParseMs(const char* p);

void ParseStateTrace()
{
	char path[MAX_PATH], out[MAX_PATH], buf[16];
	if (!GetEnvironmentVariableA("LR2HOOK_TRACE", path, sizeof(path)) ||
		!GetEnvironmentVariableA("LR2HOOK_TRACEOUT", out, sizeof(out)))
		return;
	if (GetEnvironmentVariableA("LR2HOOK_TRACE_EVERY", buf, sizeof(buf)))
		g_traceEvery = ParseMs(buf) / 1000;
	if (!g_traceEvery)
		g_traceEvery = 1;
	const char* p = ReadWholeFile(path);
	for (; p && *p && g_nTrace < 96; p = NextLine(p)) {
		char name[64], expr[160], cnt[16];
		const char* q = Token(p, name, sizeof(name));
		if (!name[0] || name[0] == '#')
			continue;
		q = Token(q, expr, sizeof(expr));
		Token(q, cnt, sizeof(cnt));
		sStateItem* t = &g_stItems[g_nTrace];
		t->nOffs = 0;
		t->count = cnt[0] ? (int) (ParseMs(cnt) / 1000) : 1;
		if (t->count < 1 || t->count > 64)
			t->count = 1;
		char* e = expr;
		char* gt = e;
		while (*gt && *gt != '>')
			gt++;
		char c = *gt;
		*gt = 0;
		if (!ParseHex(e, &t->base))
			continue;
		while (c == '>' && t->nOffs < 8) {
			e = gt + 1;
			for (gt = e; *gt && *gt != '>'; gt++)
				;
			c = *gt;
			*gt = 0;
			if (!ParseHex(e, &t->offs[t->nOffs++]))
				break;
		}
		g_traceDwords += t->count;
		g_nTrace++;
	}
	g_traceOut = CreateFileA(out, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	Log("TRACE %d items (%d dwords) every %lu frames -> %s", g_nTrace, g_traceDwords, g_traceEvery, out);
}

DWORD KeyClockMs();

// --- call trace (op321, portable build): LR2HOOK_CALLS=<file of function addresses, one hex per line>,
// LR2HOOK_CALLSOUT=<binary output>, LR2HOOK_CALLS_AT="N,M,..": while the game computes presented frame N every listed function
// has an int3 at its entry, and each call on the main thread appends one sCallRec: which function, the first dwords at
// ecx, the first stack arguments with what they point at, and the return address (a record with index 0 and ecx = N starts each frame). tools/port.py calls compares the original's with ours.
struct sCallRec {
	DWORD index, ecx, self[256]; // tools/port.py: SELF
	struct {
		DWORD value, at[16];
	} args[6];
	DWORD ret, cw; // return address, x87 control word
};
DWORD* g_callFn = 0;
BYTE* g_callByte = 0;
int g_nCallFn = 0;
DWORD g_callsAt[64], g_callTls = 0xffffffff, g_callThread = 0;
HANDLE g_callsOut = INVALID_HANDLE_VALUE;
sCallRec g_callBuf[256];
int g_nCallBuf = 0, g_nCallsAt = 0;

void CallsFlush()
{
	DWORD w;
	WriteFile(g_callsOut, g_callBuf, g_nCallBuf * sizeof(sCallRec), &w, 0);
	g_nCallBuf = 0;
}

void CallCopy(DWORD* p_to, DWORD p_from, int p_n)
{
	for (int i = 0; i < p_n; i++)
		p_to[i] = !(p_from & 3) && Readable(p_from + i * 4, 4) ? ((DWORD*) p_from)[i] : 0;
}

// (son429) LR2HOOK_CALLS_EXIT=1: also a record at each call's return (index | 0x80000000): the memory at the same
// pointers as at entry, ecx = eax, ret = ST0 as a float (0xffffffff: the x87 stack is empty). The return address on the
// stack is replaced by g_exitStub, an int3; the real one waits in g_shadow.
struct sShadow {
	DWORD fn, ecx, ret, args[6];
};
sShadow g_shadow[512];
int g_nShadow = 0;
BYTE* g_exitStub = 0;

DWORD St0(const CONTEXT* p_c)
{
	const FLOATING_SAVE_AREA* f = &p_c->FloatSave;
	if (((f->TagWord >> (2 * ((f->StatusWord >> 11) & 7))) & 3) == 3)
		return 0xffffffff;
	long double x = 0;
	memcpy(&x, f->RegisterArea, 10);
	union {
		float f;
		DWORD d;
	} u;
	u.f = (float) x;
	return u.d;
}

void CallExit(CONTEXT* p_c)
{
	sShadow* s = &g_shadow[--g_nShadow];
	sCallRec* r = &g_callBuf[g_nCallBuf];
	r->index = s->fn | 0x80000000;
	r->ecx = p_c->Eax;
	r->ret = St0(p_c);
	r->cw = 0;
	CallCopy(r->self, s->ecx, 256);
	for (int i = 0; i < 6; i++) {
		r->args[i].value = s->args[i];
		CallCopy(r->args[i].at, s->args[i], 16);
	}
	if (++g_nCallBuf == 256 || !g_callThread) // a call that outlives its frame returns when nothing flushes any more
		CallsFlush();
	p_c->Eip = s->ret;
}

LONG CALLBACK CallsVeh(EXCEPTION_POINTERS* p_ep)
{
	CONTEXT* c = p_ep->ContextRecord;
	DWORD code = p_ep->ExceptionRecord->ExceptionCode;
	if (code == EXCEPTION_SINGLE_STEP) {
		int i = (int) TlsGetValue(g_callTls);
		if (!i)
			return EXCEPTION_CONTINUE_SEARCH;
		TlsSetValue(g_callTls, 0);
		if (g_callThread)
			*(BYTE*) g_callFn[i - 1] = 0xcc;
		return EXCEPTION_CONTINUE_EXECUTION;
	}
	if (code != EXCEPTION_BREAKPOINT || !g_nCallFn)
		return EXCEPTION_CONTINUE_SEARCH;
	DWORD at = (DWORD) p_ep->ExceptionRecord->ExceptionAddress;
	if (at == (DWORD) g_exitStub && g_nShadow) {
		CallExit(c);
		return EXCEPTION_CONTINUE_EXECUTION;
	}
	int lo = 0, hi = g_nCallFn - 1; // the list is sorted
	while (lo < hi) {
		int m = (lo + hi) / 2;
		if (g_callFn[m] < at)
			lo = m + 1;
		else
			hi = m;
	}
	if (g_callFn[lo] != at)
		return EXCEPTION_CONTINUE_SEARCH;
	if (g_callThread == GetCurrentThreadId()) {
		sCallRec* r = &g_callBuf[g_nCallBuf];
		r->index = at;
		r->ecx = c->Ecx;
		r->ret = *(DWORD*) c->Esp;
		if (g_exitStub && g_nShadow && r->ret == (DWORD) g_exitStub) // a tail call
			r->ret = g_shadow[g_nShadow - 1].ret;
		// bit 16: ecx is on this thread's stack (a temporary or a local), so its address says nothing about which object it is
		bool local = c->Ecx >= c->Esp && c->Ecx < (DWORD) ((NT_TIB*) NtCurrentTeb())->StackBase;
		r->cw = (c->FloatSave.ControlWord & 0xffff) | (local ? 0x10000 : 0);
		CallCopy(r->self, c->Ecx, 256);
		for (int i = 0; i < 6; i++) {
			r->args[i].value = ((DWORD*) c->Esp)[i + 1];
			CallCopy(r->args[i].at, r->args[i].value, 16);
		}
		if (g_exitStub && g_nShadow < 512) {
			sShadow* s = &g_shadow[g_nShadow++];
			s->fn = at;
			s->ecx = c->Ecx;
			s->ret = *(DWORD*) c->Esp;
			for (int i = 0; i < 6; i++)
				s->args[i] = r->args[i].value;
			*(DWORD*) c->Esp = (DWORD) g_exitStub;
		}
		if (++g_nCallBuf == 256)
			CallsFlush();
	}
	*(BYTE*) at = g_callByte[lo];
	TlsSetValue(g_callTls, (void*) (lo + 1));
	c->Eip = at;
	c->EFlags |= 0x100; // TF: put the int3 back after this one instruction
	return EXCEPTION_CONTINUE_EXECUTION;
}

void ParseCalls()
{
	char path[MAX_PATH], out[MAX_PATH], buf[512];
	if (!GetEnvironmentVariableA("LR2HOOK_CALLS", path, sizeof(path)) ||
		!GetEnvironmentVariableA("LR2HOOK_CALLSOUT", out, sizeof(out)) ||
		!GetEnvironmentVariableA("LR2HOOK_CALLS_AT", buf, sizeof(buf)))
		return;
	for (char* q = buf; *q && g_nCallsAt < 64;) {
		char* e = q;
		while (*e && *e != ',')
			e++;
		char end = *e;
		*e = 0;
		g_callsAt[g_nCallsAt++] = ParseMs(q) / 1000;
		q = end ? e + 1 : e;
	}
	const char* text = ReadWholeFile(path);
	const char* p;
	int n = 0;
	for (p = text; p && *p; p = NextLine(p))
		n++;
	g_callFn = (DWORD*) VirtualAlloc(0, n * 4 + 4, MEM_COMMIT, PAGE_READWRITE);
	g_callByte = (BYTE*) VirtualAlloc(0, n + 1, MEM_COMMIT, PAGE_READWRITE);
	for (p = text; p && *p; p = NextLine(p)) {
		char a[16];
		Token(p, a, sizeof(a));
		if (a[0] && ParseHex(a, &g_callFn[g_nCallFn]))
			g_nCallFn++;
	}
	g_callTls = TlsAlloc();
	char ex[8];
	if (GetEnvironmentVariableA("LR2HOOK_CALLS_EXIT", ex, sizeof(ex))) {
		g_exitStub = (BYTE*) VirtualAlloc(0, 16, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
		*g_exitStub = 0xcc;
	}
	g_callsOut = CreateFileA(out, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	typedef PVOID(WINAPI * tAddVeh)(ULONG, LONG(CALLBACK*)(EXCEPTION_POINTERS*));
	tAddVeh add = (tAddVeh) GetProcAddress(GetModuleHandleA("kernel32.dll"), "AddVectoredExceptionHandler");
	add(1, CallsVeh);
	Log("CALLS %d functions in %d frames -> %s", g_nCallFn, g_nCallsAt, out);
}

// After presented frame N - 1 the int3s go in, after frame N they come out.
void CallsFrame(DWORD p_frame)
{
	bool on = false;
	for (int k = 0; k < g_nCallsAt; k++)
		on |= g_callsAt[k] == p_frame + 1;
	if (!g_nCallFn || (!on && !g_callThread))
		return;
	bool was = g_callThread != 0;
	if (was)
		CallsFlush();
	if (on) {
		memset(g_callBuf, 0, sizeof(sCallRec));
		g_callBuf[0].ecx = p_frame + 1;
		g_nCallBuf = 1;
	}
	if (on == was)
		return;
	g_callThread = on ? GetCurrentThreadId() : 0;
	for (int i = 0; i < g_nCallFn; i++) {
		BYTE* f = (BYTE*) g_callFn[i];
		DWORD old;
		if (on) {
			VirtualProtect(f, 1, PAGE_EXECUTE_READWRITE, &old);
			g_callByte[i] = *f;
		}
		*f = on ? 0xcc : g_callByte[i];
	}
	FlushInstructionCache(GetCurrentProcess(), 0, 0);
}

// --- state trace, the objects (son462; tools/rtobjects.py): LR2HOOK_OBJECTS=<table with this exe's addresses>. Every
// traced frame the main object list is walked; an object whose vtable is one of the table's classes adds the class's
// dwords to that class's hash. Appended to the trace line: (count, hash) per class in the table's order, then the
// number of objects of no class. A pointer counts as the pointee's place in the list (+1), 0 when null, ffffffff else.
// LR2HOOK_OBJDUMP=<frame> LR2HOOK_OBJDUMPOUT=<file>: that frame's dwords as "class# ordinal offset value" lines.
struct sObjWord {
	DWORD off, mask;
	bool pointer;
};
struct sObjClass {
	DWORD vtable;
	int first, n;				// its words in g_objWords
	DWORD end;					// past its last compared dword
	int nFollow;
	DWORD followOff[2], followN[2];
	char followName[2][48];
	int follow[2];				// class index
	char name[48];
	DWORD count, hash;
};
const int OBJ_CLASSES = 256, OBJ_WORDS = 1 << 18, OBJ_MAP = 1 << 15;
sObjClass g_objClass[OBJ_CLASSES];
sObjWord g_objWords[OBJ_WORDS];
int g_nObjClass = 0, g_nObjWords = 0;
DWORD g_objList = 0, g_objCount = 0, g_objDumpFrame = 0;
DWORD g_objKey[OBJ_MAP], g_objPos[OBJ_MAP]; // object address -> place in the list
HANDLE g_objDump = INVALID_HANDLE_VALUE;

const char* HexAt(const char* p, DWORD* p_out)
{
	DWORD v = 0;
	for (;; p++) {
		char c = *p;
		if (c >= '0' && c <= '9') v = v * 16 + c - '0';
		else if (c >= 'a' && c <= 'f') v = v * 16 + c - 'a' + 10;
		else break;
	}
	*p_out = v;
	return p;
}

void ParseObjects()
{
	char path[MAX_PATH], out[MAX_PATH], buf[16];
	if (!GetEnvironmentVariableA("LR2HOOK_OBJECTS", path, sizeof(path)))
		return;
	const char* p = ReadWholeFile(path);
	for (; p && *p; p = NextLine(p)) {
		char key[16], tok[64];
		const char* q = Token(p, key, sizeof(key));
		if (!lstrcmpA(key, "list")) {
			q = Token(q, tok, sizeof(tok));
			ParseHex(tok, &g_objList);
			Token(q, tok, sizeof(tok));
			ParseHex(tok, &g_objCount);
		}
		else if (!lstrcmpA(key, "class") && g_nObjClass < OBJ_CLASSES) {
			sObjClass* c = &g_objClass[g_nObjClass++];
			q = Token(q, c->name, sizeof(c->name));
			Token(q, tok, sizeof(tok));
			ParseHex(tok, &c->vtable);
			c->first = g_nObjWords;
		}
		else if (!lstrcmpA(key, "d") && g_nObjClass) {
			while (*q == ' ') {
				q++;
				bool pointer = *q == '*';
				if (pointer)
					q++;
				DWORD off, last, mask = 0xffffffff;
				q = HexAt(q, &off);
				last = off;
				if (*q == '-')
					q = HexAt(q + 1, &last);
				else if (*q == ':')
					q = HexAt(q + 1, &mask);
				for (; off <= last && g_nObjWords < OBJ_WORDS; off += 4) {
					sObjWord* w = &g_objWords[g_nObjWords++];
					w->off = off;
					w->mask = mask;
					w->pointer = pointer;
					g_objClass[g_nObjClass - 1].n++;
					if (off + 4 > g_objClass[g_nObjClass - 1].end)
						g_objClass[g_nObjClass - 1].end = off + 4;
				}
			}
		}
		else if (!lstrcmpA(key, "follow") && g_nObjClass) {
			sObjClass* c = &g_objClass[g_nObjClass - 1];
			if (c->nFollow < 2) {
				q = Token(q, tok, sizeof(tok));
				ParseHex(tok, &c->followOff[c->nFollow]);
				q = Token(q, tok, sizeof(tok));
				ParseHex(tok, &c->followN[c->nFollow]);
				Token(q, c->followName[c->nFollow], sizeof(c->followName[0]));
				c->nFollow++;
			}
		}
	}
	for (int i = 0; i < g_nObjClass; i++)
		for (int k = 0; k < g_objClass[i].nFollow; k++) {
			g_objClass[i].follow[k] = -1;
			for (int j = 0; j < g_nObjClass; j++)
				if (!lstrcmpA(g_objClass[j].name, g_objClass[i].followName[k]))
					g_objClass[i].follow[k] = j;
		}
	if (GetEnvironmentVariableA("LR2HOOK_OBJDUMP", buf, sizeof(buf)) &&
		GetEnvironmentVariableA("LR2HOOK_OBJDUMPOUT", out, sizeof(out))) {
		g_objDumpFrame = ParseMs(buf) / 1000;
		g_objDump = CreateFileA(out, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	}
	Log("OBJECTS %d classes, %d words", g_nObjClass, g_nObjWords);
}

DWORD ObjPlace(DWORD p_addr)
{
	if (!p_addr)
		return 0;
	for (DWORD i = (p_addr >> 3) & (OBJ_MAP - 1); g_objKey[i]; i = (i + 1) & (OBJ_MAP - 1))
		if (g_objKey[i] == p_addr)
			return g_objPos[i] + 1;
	return 0xffffffff;
}

void HashObject(sObjClass* c, DWORD p_obj, bool p_dump, DWORD p_frame)
{
	DWORD h = c->count ? c->hash : 0x811c9dc5;
	const sObjWord* w = &g_objWords[c->first];
	bool whole = Readable(p_obj, c->end);
	for (int i = 0; i < c->n; i++) {
		DWORD v = 0xbad0bad0;
		if (whole || Readable(p_obj + w[i].off, 4)) {
			v = *(DWORD*) (p_obj + w[i].off);
			v = w[i].pointer ? ObjPlace(v) : v & w[i].mask;
			if (v == 0x80000000) // -0 as 0: SSE2 rounds a product below the float range away, x87 sums it first
				v = 0;
		}
		h = (h ^ v) * 0x01000193;
		if (p_dump) {
			char line[96];
			DWORD done;
			int len = wsprintfA(line, "%lu %d %lu %lx %lx\n", p_frame, (int) (c - g_objClass), c->count, w[i].off, v);
			WriteFile(g_objDump, line, len, &done, 0);
		}
	}
	c->hash = h;
	c->count++;
	for (int k = 0; k < c->nFollow; k++) {
		if (c->follow[k] < 0)
			continue;
		for (DWORD j = 0; j < c->followN[k]; j++) {
			DWORD at = p_obj + c->followOff[k] + j * 4;
			if (Readable(at, 4) && *(DWORD*) at && Readable(*(DWORD*) at, 4))
				HashObject(&g_objClass[c->follow[k]], *(DWORD*) at, p_dump, p_frame);
		}
	}
}

char* ObjectsFrame(char* o, DWORD p_frame)
{
	if (!g_nObjClass)
		return o;
	for (int i = 0; i < g_nObjClass; i++)
		g_objClass[i].count = g_objClass[i].hash = 0;
	DWORD list = 0, n = 0, other = 0;
	if (Readable(g_objList, 4) && Readable(g_objCount, 4)) {
		list = *(DWORD*) g_objList;
		n = *(DWORD*) g_objCount;
	}
	if (n > OBJ_MAP / 2 || (n && !Readable(list, n * 4)))
		n = 0;
	for (int i = 0; i < OBJ_MAP; i++)
		g_objKey[i] = 0;
	for (DWORD k = 0; k < n; k++) {
		DWORD a = ((DWORD*) list)[k], i = (a >> 3) & (OBJ_MAP - 1);
		if (!a)
			continue;
		while (g_objKey[i] && g_objKey[i] != a)
			i = (i + 1) & (OBJ_MAP - 1);
		g_objKey[i] = a;
		g_objPos[i] = k;
	}
	bool dump = g_objDump != INVALID_HANDLE_VALUE && p_frame == g_objDumpFrame;
	for (DWORD k = 0; k < n; k++) {
		DWORD a = ((DWORD*) list)[k];
		sObjClass* c = 0;
		if (a && Readable(a, 4)) {
			DWORD vt = *(DWORD*) a;
			for (int i = 0; i < g_nObjClass && !c; i++)
				if (g_objClass[i].vtable == vt)
					c = &g_objClass[i];
		}
		if (c)
			HashObject(c, a, dump, p_frame);
		else
			other++;
	}
	for (int i = 0; i < g_nObjClass; i++)
		o += wsprintfA(o, " %lx %lx", g_objClass[i].count, g_objClass[i].hash);
	o += wsprintfA(o, " %lx", other);
	return o;
}

void StateTraceFrame()
{
	g_stFrame++;
	CallsFrame(g_stFrame);
	if (g_traceOut == INVALID_HANDLE_VALUE || g_stFrame % g_traceEvery)
		return;
	if (g_rt && g_rt->stopFrame && g_rt->frames > g_rt->stopFrame) // (perfA) past the frame-count stop: every
		return; // run's trace ends at the same frame, whatever the launcher's reaction time
	static char line[96 * 64 * 9 + 64 + 256 * 18];
	char* o = line + wsprintfA(line, "%lu %lu", g_stFrame, KeyClockMs());
	for (int i = 0; i < g_nTrace; i++) {
		sStateItem* t = &g_stItems[i];
		DWORD a = t->base;
		bool ok = true;
		for (int k = 0; k < t->nOffs; k++) {
			if (!Readable(a, 4)) {
				ok = false;
				break;
			}
			a = *(DWORD*) a + t->offs[k];
		}
		for (int j = 0; j < t->count; j++) {
			if (ok && Readable(a + j * 4, 4))
				o += wsprintfA(o, " %lx", *(DWORD*) (a + j * 4));
			else {
				*o++ = ' ';
				*o++ = '?';
			}
		}
	}
	o = ObjectsFrame(o, g_stFrame);
	*o++ = '\n';
	DWORD w;
	WriteFile(g_traceOut, line, (DWORD) (o - line), &w, 0);
}

// --- memory observation (lay9): read-only views of the ORIGINAL game's data, for unreferenced .bss regions.
// LR2HOOK_MEMDUMP="lo-hi,lo-hi,..." (hex, half-open), LR2HOOK_MEMDUMP_DIR=<dir>, LR2HOOK_MEMDUMP_EVERY=N presented
// frames (default 300): every N frames, and at the LR2HOOK_STOPFRAME frame, each range is written raw to
// <dir>/f<frame>_<lo>.bin, and one MEMDUMP log line gives the frame, game mode [0x554450] and the watch counters.
// LR2HOOK_WATCH="lo-hi,..." write watch: from DLL load (before the game's CRT start-up and static initialisers)
// the pages overlapping each range are read-only. A write fault inside a range is a hit: "WATCH hit" log line for
// the first fault of each distinct eip (up to 64 eips, then counted), with the address; a write elsewhere on a
// watched page counts as "other". The faulting instruction is single-stepped with its page writable, then the page
// is read-only again. Kernel-mode writes (ReadFile into the page) are not seen; they would fail instead.
struct sMemRange {
	DWORD lo, hi;
};
sMemRange g_dumpR[16], g_watchR[16];
int g_nDump = 0, g_nWatch = 0;
DWORD g_dumpEvery = 300;
char g_dumpDir[MAX_PATH];
struct sWatchHit {
	DWORD eip, count, lo, hi;
};
sWatchHit g_watchHits[64];
LONG g_nWatchHits = 0, g_watchHitTotal = 0, g_watchOther = 0, g_watchOverflow = 0;
DWORD g_watchTls = 0xffffffff, g_watchTls2 = 0xffffffff;
CRITICAL_SECTION g_watchLock;

int ParseRanges(const char* p_env, sMemRange* p_out, int p_max)
{
	char buf[1024];
	if (!GetEnvironmentVariableA(p_env, buf, sizeof(buf)))
		return 0;
	int n = 0;
	char* p = buf;
	while (*p && n < p_max) {
		char* a = p;
		while (*p && *p != '-')
			p++;
		if (!*p)
			break;
		*p++ = 0;
		char* b = p;
		while (*p && *p != ',')
			p++;
		char c = *p;
		*p = 0;
		if (ParseHex(a, &p_out[n].lo) && ParseHex(b, &p_out[n].hi) && p_out[n].hi > p_out[n].lo)
			n++;
		if (c)
			p++;
	}
	return n;
}

bool InWatchPage(DWORD p_addr)
{
	for (int i = 0; i < g_nWatch; i++)
		if (p_addr >= (g_watchR[i].lo & ~0xfffu) && p_addr < ((g_watchR[i].hi + 0xfff) & ~0xfffu))
			return true;
	return false;
}

bool InWatchRange(DWORD p_addr)
{
	for (int i = 0; i < g_nWatch; i++)
		if (p_addr >= g_watchR[i].lo && p_addr < g_watchR[i].hi)
			return true;
	return false;
}

void WatchProtect(DWORD p_page, DWORD p_prot)
{
	DWORD old;
	VirtualProtect((void*) p_page, 0x1000, p_prot, &old);
}

// Vectored handler, installed first: a write fault on a watched page -> record, unprotect, single-step.
LONG CALLBACK WatchVeh(EXCEPTION_POINTERS* p_ep)
{
	EXCEPTION_RECORD* er = p_ep->ExceptionRecord;
	if (er->ExceptionCode == EXCEPTION_SINGLE_STEP) {
		DWORD pg = (DWORD) TlsGetValue(g_watchTls), pg2 = (DWORD) TlsGetValue(g_watchTls2);
		if (!pg && !pg2)
			return EXCEPTION_CONTINUE_SEARCH;
		if (pg)
			WatchProtect(pg, PAGE_READONLY);
		if (pg2)
			WatchProtect(pg2, PAGE_READONLY);
		TlsSetValue(g_watchTls, 0);
		TlsSetValue(g_watchTls2, 0);
		return EXCEPTION_CONTINUE_EXECUTION;
	}
	if (er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || er->NumberParameters < 2 || er->ExceptionInformation[0] != 1)
		return EXCEPTION_CONTINUE_SEARCH;
	DWORD addr = (DWORD) er->ExceptionInformation[1];
	if (!InWatchPage(addr))
		return EXCEPTION_CONTINUE_SEARCH;
	DWORD eip = p_ep->ContextRecord->Eip;
	if (InWatchRange(addr)) {
		InterlockedIncrement(&g_watchHitTotal);
		EnterCriticalSection(&g_watchLock);
		int i;
		for (i = 0; i < g_nWatchHits && g_watchHits[i].eip != eip; i++)
			;
		if (i < g_nWatchHits) {
			sWatchHit* h = &g_watchHits[i];
			h->count++;
			if (addr < h->lo)
				h->lo = addr;
			if (addr > h->hi)
				h->hi = addr;
		}
		else if (g_nWatchHits < 64) {
			sWatchHit* h = &g_watchHits[g_nWatchHits++];
			h->eip = eip;
			h->count = 1;
			h->lo = h->hi = addr;
			Log("WATCH hit eip=%08x addr=%08x frame %lu thread %lu", eip, addr, g_rt ? g_rt->frames : 0,
				GetCurrentThreadId());
		}
		else
			g_watchOverflow++;
		LeaveCriticalSection(&g_watchLock);
	}
	else
		InterlockedIncrement(&g_watchOther);
	DWORD pg = addr & ~0xfffu;
	WatchProtect(pg, PAGE_READWRITE);
	if (!TlsGetValue(g_watchTls))
		TlsSetValue(g_watchTls, (void*) pg);
	else
		TlsSetValue(g_watchTls2, (void*) pg); // an access that spans two watched pages
	p_ep->ContextRecord->EFlags |= 0x100;  // TF: re-protect after this one instruction
	return EXCEPTION_CONTINUE_EXECUTION;
}

void ParseMemObserve()
{
	char buf[32];
	g_nDump = ParseRanges("LR2HOOK_MEMDUMP", g_dumpR, 16);
	if (g_nDump && !GetEnvironmentVariableA("LR2HOOK_MEMDUMP_DIR", g_dumpDir, sizeof(g_dumpDir)))
		g_nDump = 0;
	if (GetEnvironmentVariableA("LR2HOOK_MEMDUMP_EVERY", buf, sizeof(buf)))
		g_dumpEvery = ParseMs(buf) / 1000;
	if (!g_dumpEvery)
		g_dumpEvery = 300;
	if (g_nDump)
		Log("MEMDUMP %d ranges every %lu frames -> %s", g_nDump, g_dumpEvery, g_dumpDir);
	g_nWatch = ParseRanges("LR2HOOK_WATCH", g_watchR, 16);
	if (!g_nWatch)
		return;
	InitializeCriticalSection(&g_watchLock);
	g_watchTls = TlsAlloc();
	g_watchTls2 = TlsAlloc();
	typedef PVOID(WINAPI * tAddVeh)(ULONG, LONG(CALLBACK*)(EXCEPTION_POINTERS*));
	tAddVeh add = (tAddVeh) GetProcAddress(GetModuleHandleA("kernel32.dll"), "AddVectoredExceptionHandler");
	if (!add || g_watchTls == 0xffffffff || g_watchTls2 == 0xffffffff) {
		Log("WATCH not installed (no vectored handler / TLS)");
		g_nWatch = 0;
		return;
	}
	add(1, WatchVeh);
	DWORD pages = 0;
	for (int i = 0; i < g_nWatch; i++) {
		for (DWORD pg = g_watchR[i].lo & ~0xfffu; pg < g_watchR[i].hi; pg += 0x1000, pages++)
			WatchProtect(pg, PAGE_READONLY);
		Log("WATCH range %08x-%08x", g_watchR[i].lo, g_watchR[i].hi);
	}
	Log("WATCH %d ranges, %lu pages read-only", g_nWatch, pages);
}

void MemDumpFrame()
{
	if (!g_nDump && !g_nWatch)
		return;
	DWORD f = g_rt ? g_rt->frames : 0;
	bool last = g_rt && g_rt->stopFrame && f == g_rt->stopFrame;
	if (!last && (f % g_dumpEvery))
		return;
	DWORD mode = Readable(0x554450, 4) ? *(DWORD*) 0x554450 : 0xffffffff;
	Log("MEMDUMP frame %lu mode %lu watch hits %ld (%ld eips, %ld past the table) other %ld", f, mode,
		g_watchHitTotal, g_nWatchHits, g_watchOverflow, g_watchOther);
	for (int i = 0; i < g_nDump; i++) {
		char path[MAX_PATH + 40];
		wsprintfA(path, "%s\\f%06lu_%08lx.bin", g_dumpDir, f, g_dumpR[i].lo);
		HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
		if (h == INVALID_HANDLE_VALUE)
			continue;
		DWORD w;
		// page by page: a watched page is read-only, still readable
		for (DWORD a = g_dumpR[i].lo; a < g_dumpR[i].hi;) {
			DWORD n = ((a | 0xfff) + 1) - a;
			if (a + n > g_dumpR[i].hi)
				n = g_dumpR[i].hi - a;
			static BYTE zero[0x1000];
			WriteFile(h, Readable(a, n) ? (void*) a : (void*) zero, n, &w, 0);
			a += n;
		}
		CloseHandle(h);
	}
	if (g_nWatch)
		for (int k = 0; k < g_nWatchHits; k++)
			Log("WATCH eip=%08x count %lu addr %08x..%08x", g_watchHits[k].eip, g_watchHits[k].count,
				g_watchHits[k].lo, g_watchHits[k].hi);
}

// --- autosteer (rt7): LR2HOOK_AUTOSTEER=<file> drives the player's car round the track in a race. The file holds
// waypoints "x z" (integers, cm; a closed loop, e.g. an AI racer's path from a zero-hook trace) and optional lines
// "look N" (waypoints ahead to aim at, default 4), "dead D" (no steer while |cross| < D/1000 * dot, default 60),
// "from MS" (key clock ms before which autosteer is off, default 0). Each presented frame, in a race (mode 4, race
// state 2), it reads the player's position (+0x78) and velocity (+0x118) and holds UP plus LEFT or RIGHT towards
// the target waypoint; stuck (< 1 m/s for 2 s): DOWN with the opposite steer for 1.5 s. The decision is a
// function of the game state at Present only, so fixed-step runs stay deterministic. The keys are added to the
// keyboard's DirectInput state (needs a key script: the menu path to the race).
struct sWaypoint {
	float x, z;
};
sWaypoint* g_wp = 0;
int g_nWp = 0, g_wpLook = 4, g_wpAt = -1;
float g_wpDead = 0.06f;
DWORD g_autoFrom = 0, g_autoKeys = 0; // bits 1 UP, 2 LEFT, 4 RIGHT, 8 DOWN
DWORD g_autoSlow = 0, g_autoBackUntil = 0, g_autoFrames = 0;
int g_autoBackDir = 0;
// game mode, race state, player racer: original addresses; rt.py passes our exe's (LR2HOOK_STEER_AT) for --exe ours
char g_steerAt[3][96] = {"0x554450", "0x554474>0x58", "0x554474>0x64>0x140"};

void ParseAutosteer()
{
	char path[MAX_PATH];
	if (!GetEnvironmentVariableA("LR2HOOK_AUTOSTEER", path, sizeof(path)))
		return;
	const char* p = ReadWholeFile(path);
	if (!p) {
		Log("STEER cannot read %s", path);
		return;
	}
	int cap = 0;
	for (const char* q = p; *q; q = NextLine(q))
		cap++;
	g_wp = (sWaypoint*) VirtualAlloc(0, (cap + 1) * sizeof(sWaypoint), MEM_COMMIT, PAGE_READWRITE);
	for (; *p; p = NextLine(p)) {
		char a[32], b[32];
		const char* q = Token(p, a, sizeof(a));
		Token(q, b, sizeof(b));
		if (!a[0] || a[0] == '#')
			continue;
		if (StrEqI(a, "look"))
			g_wpLook = atoi(b);
		else if (StrEqI(a, "dead"))
			g_wpDead = atoi(b) / 1000.0f;
		else if (StrEqI(a, "from"))
			g_autoFrom = (DWORD) atoi(b);
		else if (g_wp && b[0])
			g_wp[g_nWp].x = atoi(a) / 100.0f, g_wp[g_nWp++].z = atoi(b) / 100.0f;
	}
	char at[300];
	if (GetEnvironmentVariableA("LR2HOOK_STEER_AT", at, sizeof(at))) {
		char* q = at;
		for (int i = 0; i < 3 && *q; i++) {
			int n = 0;
			while (*q && *q != ';' && n < 95)
				g_steerAt[i][n++] = *q++;
			g_steerAt[i][n] = 0;
			if (*q == ';')
				q++;
		}
	}
	Log("STEER %d waypoints, look %d, dead %d/1000, from %lu ms", g_nWp, g_wpLook, (int) (g_wpDead * 1000), g_autoFrom);
}

bool ReadDword(DWORD p_addr, DWORD* p_out)
{
	if (!Readable(p_addr, 4))
		return false;
	*p_out = *(DWORD*) p_addr;
	return true;
}

// "A>OFF>OFF2" (as the trace spec) -> the dword there; false when unreadable.
bool EvalChain(const char* p_expr, DWORD* p_out)
{
	char e[96];
	lstrcpynA(e, p_expr, sizeof(e));
	char* q = e;
	char* gt = q;
	while (*gt && *gt != '>')
		gt++;
	char c = *gt;
	*gt = 0;
	DWORD a;
	if (!ParseHex(q, &a))
		return false;
	while (c == '>') {
		q = gt + 1;
		for (gt = q; *gt && *gt != '>'; gt++)
			;
		c = *gt;
		*gt = 0;
		DWORD off;
		if (!ParseHex(q, &off) || !ReadDword(a, &a))
			return false;
		a += off;
	}
	return ReadDword(a, p_out);
}


void AutosteerFrame()
{
	g_autoKeys = 0;
	if (g_nWp < 3)
		return;
	DWORD mode, state, car;
	if (KeyClockMs() < g_autoFrom || !EvalChain(g_steerAt[0], &mode) || mode != 4 || !EvalChain(g_steerAt[1], &state) ||
		state != 2 || !EvalChain(g_steerAt[2], &car) || !Readable(car + 0x78, 12) || !Readable(car + 0x118, 12))
		return;
	float px = *(float*) (car + 0x78), pz = *(float*) (car + 0x80);
	float vx = *(float*) (car + 0x118), vz = *(float*) (car + 0x120);
	g_autoFrames++;
	// nearest waypoint: the whole loop once, then a window ahead of the last one
	int best = -1;
	float bd = 0;
	int from = g_wpAt < 0 ? 0 : g_wpAt, n = g_wpAt < 0 ? g_nWp : 40;
	for (int k = 0; k < n; k++) {
		int i = (from + k) % g_nWp;
		float dx = g_wp[i].x - px, dz = g_wp[i].z - pz, d = dx * dx + dz * dz;
		if (best < 0 || d < bd)
			best = i, bd = d;
	}
	g_wpAt = best;
	const sWaypoint* t = &g_wp[(best + g_wpLook) % g_nWp];
	float dx = t->x - px, dz = t->z - pz;
	float v2 = vx * vx + vz * vz;
	DWORD now = KeyClockMs();
	if (now < g_autoBackUntil) {
		g_autoKeys = 8 | (g_autoBackDir > 0 ? 4 : 2);
		return;
	}
	if (v2 < 1.0f) {
		if (!g_autoSlow)
			g_autoSlow = now;
		else if (now - g_autoSlow > 2000 && g_autoFrames > 300) {
			g_autoBackUntil = now + 1500;
			float cr = vx * dz - vz * dx;
			g_autoBackDir = cr > 0 ? -1 : 1; // reverse with the opposite lock
			g_autoSlow = 0;
			Log("STEER stuck at %lu ms (wp %d): reversing", now, best);
		}
	}
	else
		g_autoSlow = 0;
	g_autoKeys = 1;
	// heading: the velocity (moving), else straight at the target (no steer)
	if (v2 < 4.0f)
		return;
	float cross = vx * dz - vz * dx, dot = vx * dx + vz * dz;
	float lim = (g_wpDead < 0 ? -g_wpDead : g_wpDead) * (dot > 0 ? dot : -dot);
	if (dot < 0 || cross > lim || cross < -lim)
		g_autoKeys |= cross > 0 ? 2 : 4; // sign: checked on the track (rt7); swap with "dead -D"
	if (g_wpDead < 0 && (g_autoKeys & 6))
		g_autoKeys ^= 6;
}

// --- scripted actions (rt10): LR2HOOK_ACTIONS=<file> of lines "teleport MS X Y Z [W]" (cm, integers). At the first
// presented frame whose key clock is >= MS while the game is in the adventure world (game mode 3 and the foyer
// manager idle, state 1; with W: in world W, the game state's +0xc: 0 Sandy, 1 Arctic, 3 Mars), the player is placed at (X, Y, Z) through the game's own call: the player's AI object
// (foyer manager +0x64, cUnk0x53180c) slot 0x5c = 0x447a40 SetPos(pos, 1), the call the cutscene scripts'
// "$carposition" use. Each line fires once. Run from the Present tap (end of a frame), so a fixed-step run stays
// deterministic. Used to reach script triggers / jump points / foyer gates without driving across the map.
// Chains (original addresses; rt.py passes our exe's for --exe ours in LR2HOOK_ACT_AT "mode;fstate;aiobject;world").
struct sAction {
	DWORD at;
	float x, y, z;
	int world; // -1 any; for a weapon action: the weapon type (1..7)
	bool done;
	bool weapon; // (cov2) "weapon MS TYPE": give the player's racer that weapon (race), not a teleport
};
sAction g_act[16];
int g_nAct = 0;
char g_actAt[4][96] = {"0x554450", "0x55447c>0x58", "0x55447c>0x64", "0x53e3c0>0xc"};
// (cov2) weapon actions: race state, player racer, weapons manager (cWeaponsManager, the global at 0x5544a4) and its
// RacerDemandsAWeapon (thiscall: racer, type), original addresses; LR2HOOK_WEAPON_AT="state;racer;manager;fn" for --exe ours.
char g_wpnAt[3][96] = {"0x554474>0x58", "0x554474>0x64>0x140", "0x5544a4"};
DWORD g_wpnFn = 0x490100;
// SetPos' vtable offset. LR2HOOK_ACT_SLOT: the portable build's classes have a second destructor slot before it.
DWORD g_actSlot = 0x5c;

void ParseActions()
{
	char path[MAX_PATH];
	if (!GetEnvironmentVariableA("LR2HOOK_ACTIONS", path, sizeof(path)))
		return;
	const char* p = ReadWholeFile(path);
	if (!p) {
		Log("ACT   cannot read %s", path);
		return;
	}
	for (; *p && g_nAct < 16; p = NextLine(p)) {
		char w[6][32];
		const char* q = p;
		for (int i = 0; i < 6; i++)
			q = Token(q, w[i], sizeof(w[i]));
		if (!w[0][0] || w[0][0] == '#')
			continue;
		if (StrEqI(w[0], "teleport") && w[4][0]) {
			sAction* a = &g_act[g_nAct++];
			a->at = (DWORD) atoi(w[1]);
			a->x = atoi(w[2]) / 100.0f, a->y = atoi(w[3]) / 100.0f, a->z = atoi(w[4]) / 100.0f;
			a->world = w[5][0] ? atoi(w[5]) : -1;
			a->done = false;
		}
		else if (StrEqI(w[0], "weapon") && w[2][0]) {
			sAction* a = &g_act[g_nAct++];
			a->at = (DWORD) atoi(w[1]);
			a->x = a->y = a->z = 0;
			a->world = atoi(w[2]);
			a->weapon = true;
			a->done = false;
		}
		else
			Log("ACT   unknown line ignored: %s", w[0]);
	}
	char wat[300];
	if (GetEnvironmentVariableA("LR2HOOK_WEAPON_AT", wat, sizeof(wat))) {
		char* q = wat;
		for (int i = 0; i < 3 && *q; i++) {
			int n = 0;
			while (*q && *q != ';' && n < 95)
				g_wpnAt[i][n++] = *q++;
			g_wpnAt[i][n] = 0;
			if (*q == ';')
				q++;
		}
		if (*q)
			g_wpnFn = (DWORD) strtoul(q, 0, 0);
	}
	char slot[16];
	if (GetEnvironmentVariableA("LR2HOOK_ACT_SLOT", slot, sizeof(slot)))
		g_actSlot = (DWORD) strtoul(slot, 0, 0);
	char at[300];
	if (GetEnvironmentVariableA("LR2HOOK_ACT_AT", at, sizeof(at))) {
		char* q = at;
		for (int i = 0; i < 4 && *q; i++) {
			int n = 0;
			while (*q && *q != ';' && n < 95)
				g_actAt[i][n++] = *q++;
			g_actAt[i][n] = 0;
			if (*q == ';')
				q++;
		}
	}
	Log("ACT   %d actions from %s", g_nAct, path);
}

// --- (net1) LR2HOOK_NETMENU=<ms>: enable the network menu. The PC build never initialises its DirectPlay layer (nothing
// calls cNetwork slot 0x00 / 0x18, and the front end greys "Network" unless the net control object's state (+0x58) is
// 7). At the first presented frame whose key clock is >= <ms> in the front end (game mode 0) this calls the original's
// own functions: cNetwork::FUN_004b1550 (init: tables, DirectPlay8 peer + lobby, service-provider enumeration; the
// sNetInit sizes are a guess), FUN_004b1fa0 (select the TCP/IP provider, port "0" = default) and FUN_004b1db0 (devices),
// then stores 7 into the net control object. Memory only; no game source change. Logs `NET   ...` lines.
DWORD g_netMenuAt = 0xffffffff;
bool g_netMenuDone = false, g_netMenuRead = false;

// (net1) LR2HOOK_NETROLE=host|join drives the network menus from game memory (no fixed key times), from key time
// LR2HOOK_NETDRIVE (ms, default 16000; the key script takes the instance to HOST / JOIN): ENTER through the host's
// setup screens, ENTER through the joiner's name/racer/car/confirm screens, then at the session list UP + ENTER
// as soon as a session is listed (retrying), START GAME on the host once two players are in the lobby, and UP held
// in the race. LR2HOOK_NETNAME=ABC overwrites the profile name (gpGameData +4, wide chars) every frame so the
// two instances have different names. Net control object: +0x60 server state, +0x64 client state, +0xb58 number of
// sessions listed, +0x2800 players.
int g_netRole = 0; // 1 host, 2 join
DWORD g_netDriveAt = 16000, g_netLastEnter = 0, g_netLastUp = 0, g_netRaceT0 = 0;
bool g_netUpSent = false, g_netRoleRead = false;
wchar_t g_netName[8];
DWORD g_netLeaveAfter = 0;
char g_netLeaveKey[12] = "ESC";
bool s_startPressed = false;

void NetDrive(DWORD p_ctl)
{
	if (!g_netRoleRead) {
		g_netRoleRead = true;
		char v[32];
		if (GetEnvironmentVariableA("LR2HOOK_NETROLE", v, sizeof(v)))
			g_netRole = v[0] == 'h' ? 1 : v[0] == 'j' ? 2 : 0;
		if (GetEnvironmentVariableA("LR2HOOK_NETDRIVE", v, sizeof(v)))
			g_netDriveAt = (DWORD) atoi(v);
		if (GetEnvironmentVariableA("LR2HOOK_NETLEAVE", v, sizeof(v))) // ms in the lobby before leaving
			g_netLeaveAfter = (DWORD) atoi(v);
		if (GetEnvironmentVariableA("LR2HOOK_NETLEAVEKEY", v, sizeof(v)))
			lstrcpynA(g_netLeaveKey, v, sizeof(g_netLeaveKey));
		if (GetEnvironmentVariableA("LR2HOOK_NETNAME", v, sizeof(v)))
			for (int i = 0; i < 7 && v[i]; i++)
				g_netName[i] = v[i];
	}
	if (g_netName[0] && Readable(0x53e3bc, 4) && *(DWORD*) 0x53e3bc && Readable(*(DWORD*) 0x53e3bc + 4, 16))
		CopyMemory((void*) (*(DWORD*) 0x53e3bc + 4), g_netName, sizeof(g_netName));
	DWORD now = KeyClockMs();
	if (!g_netRole || now < g_netDriveAt || !Readable(p_ctl + 0x2804, 4))
		return;
	int ss = *(int*) (p_ctl + 0x60), cs = *(int*) (p_ctl + 0x64), nSess = *(int*) (p_ctl + 0xb58);
	int nPl = *(int*) (p_ctl + 0x2800);
	DWORD mode = *(DWORD*) 0x554450;
	static DWORD s_lastLog = 0;
	if (now - s_lastLog >= 5000) {
		s_lastLog = now;
		DWORD rm = *(DWORD*) 0x554474, st = (rm && Readable(rm + 0x58, 4)) ? *(DWORD*) (rm + 0x58) : 0xff;
		Log("NET   t=%lu mode %lu race %lu server %d client %d sessions %d players %d dpn players %d ids %d %d %d", now, mode,
			st, ss, cs, nSess, nPl, *(int*) (0x654768 + 0x14), *(int*) (p_ctl + 0xe50), *(int*) (p_ctl + 0xe50 + 0x334),
			*(int*) (p_ctl + 0xe50 + 0x668));
	}
	if (mode == 4) { // racing: hold UP
		if (!g_netRaceT0)
			g_netRaceT0 = now;
		DWORD st = 0;
		DWORD rm = *(DWORD*) 0x554474;
		if (rm && Readable(rm + 0x58, 4))
			st = *(DWORD*) (rm + 0x58);
		if (st == 2 && now - g_netLastUp > 2000) {
			g_netLastUp = now;
			InjectKey("UP", 2500);
		}
		return;
	}
	static DWORD s_lobbyT0 = 0;
	static DWORD s_hostT0 = 0;
	if (g_netRole == 1 && ss == 2 && !s_hostT0)
		s_hostT0 = now;
	// the host leaves once a second player is in, or after 75 s alone (the joiner never found it)
	bool inLobby = (g_netRole == 1 && ss == 2 && (nPl >= 2 || (s_hostT0 && now - s_hostT0 > 75000))) ||
		(g_netRole == 2 && cs == 4);
	if (inLobby && !s_lobbyT0)
		s_lobbyT0 = now;
	if (s_lobbyT0 && g_netLeaveAfter && now - s_lobbyT0 >= g_netLeaveAfter) { // leave: lobby EXIT / back out
		if (!inLobby) // left it: done (the game stays on the menus until the run ends)
			return;
		if (now - g_netLastEnter > 2500) { // UP once (wraps from the first row to EXIT), then ENTER until the lobby is left
			g_netLastEnter = now;
			static bool s_up = false;
			InjectKey(s_up ? "ENTER" : "UP", 250);
			s_up = true;
		}
		return;
	}
	if (g_netRole == 1) {
		if (ss == 2) {
			if (nPl >= 2 && !s_startPressed && now - g_netLastEnter > 3000) {
				s_startPressed = true;
				g_netLastEnter = now;
				InjectKey("ENTER", 250);
			}
		}
		else if (ss != 1 && now - g_netLastEnter > 3000) {
			g_netLastEnter = now;
			InjectKey("ENTER", 250);
		}
	}
	else if (cs == 0xd || cs == 0) {
		g_netUpSent = false;
		if (now - g_netLastEnter > 3000) {
			g_netLastEnter = now;
			InjectKey("ENTER", 250);
		}
	}
	else if (cs == 1) {
		static DWORD s_since = 0;
		static DWORD s_listT0 = 0;
		if (!s_listT0)
			s_listT0 = now;
		if (nSess <= 0)
			s_since = 0;
		else if (!s_since)
			s_since = now;
		if (nSess <= 0 && now - s_listT0 > 15000 && now - g_netLastEnter > 3000) { // nothing found for 15 s: back out (ENTER
			g_netLastEnter = now;                                                   // on EXIT) and open the list again
			s_listT0 = 0;
			InjectKey("ENTER", 250);
			return;
		}
		if (!s_since || (!g_netUpSent && now - s_since < 1000))
			return;
		if (!g_netUpSent) {
			g_netUpSent = true;
			g_netLastUp = now;
			InjectKey("UP", 250);
		}
		else if (now - g_netLastUp > 800 && now - g_netLastEnter > 1500) {
			g_netLastEnter = now;
			InjectKey("ENTER", 250);
		}
	}
}

void NetMenuFrame()
{
	if (!g_netMenuRead) {
		g_netMenuRead = true;
		char v[32];
		if (GetEnvironmentVariableA("LR2HOOK_NETMENU", v, sizeof(v)) && v[0])
			g_netMenuAt = (DWORD) atoi(v);
	}
	DWORD ctl = 0;
	if (g_netMenuDone && Readable(0x5544b0, 4) && (ctl = *(DWORD*) 0x5544b0) != 0)
		NetDrive(ctl);
	if (g_netMenuDone || g_netMenuAt == 0xffffffff || KeyClockMs() < g_netMenuAt)
		return;
	ctl = 0;
	if (!Readable(0x554450, 4) || *(DWORD*) 0x554450 != 0 || !Readable(0x5544b0, 4) || !(ctl = *(DWORD*) 0x5544b0) ||
		!Readable(ctl + 0x58, 4))
		return; // front end / net control object not up yet
	g_netMenuDone = true;
	DWORD net = 0x654768; // g_network
	int init[10] = {8 /*players*/, 5 /*sessions*/, 8 /*devices*/, 8 /*providers*/, 64 /*pool slots*/,
		64 /*sends*/, 0x200 /*large packet*/, 0x40 /*small packet*/, 0, 0x10000 /*receive queue*/};
	int* pInit = init;
	int ok = 0, sel = -1, nProv = 0;
	__try {
		DWORD fn = 0x4b1550;
		__asm {
			push 0
			push pInit
			mov ecx, net
			call fn
			mov ok, eax
		}
		nProv = *(int*) (net + 0x38);
		Log("NET   init (0x4b1550) -> %d, %d service providers, peer %08x lobby %08x", ok, nProv, *(DWORD*) (net + 4),
			*(DWORD*) (net + 8));
		DWORD provs = *(DWORD*) (net + 0x30);
		for (int i = 0; ok && i < nProv; i++) {
			char* p = (char*) (provs + i * 0x9c);
			Log("NET   provider %d: \"%s\" type %d params %d", i, p + 0x10, *(int*) (p + 0x90), *(int*) (p + 0x98));
			if (sel < 0 && *(int*) (p + 0x90) == 0)
				sel = i;
		}
		if (ok && sel >= 0) {
			static char port0[] = "0";
			char* vals[1] = {port0};
			char** pv = vals;
			int r2 = 0, r3 = 0;
			DWORD f2 = 0x4b1fa0, f3 = 0x4b1db0;
			__asm {
				push pv
				push 1
				push sel
				mov ecx, net
				call f2
				mov r2, eax
			}
			__asm {
				push sel
				mov ecx, net
				call f3
				mov r3, eax
			}
			Log("NET   select provider %d (0x4b1fa0) -> %d, devices (0x4b1db0) -> %d (%d devices)", sel, r2, r3,
				*(int*) (net + 0x68));
		}
		*(DWORD*) (ctl + 0x58) = 7;
		// the main menu's "2 PLAYER" (0x420de6: push 0x13 = tMenuSplitScreen) goes straight to the split-screen menu;
		// the multiplayer menu (type 3: SPLITSCREEN / NETWORK, whose Network row pushes type 0x14 at 0x420fe8) is
		// never pushed by the PC build. Point 2 PLAYER at it.
		if (Readable(0x420de6, 2) && *(BYTE*) 0x420de6 == 0x6a && *(BYTE*) 0x420de7 == 0x13) {
			BYTE three = 3;
			WriteBytes((void*) 0x420de7, &three, 1);
			Log("NET   2 PLAYER now opens the multiplayer menu (type 3) instead of the split-screen menu");
		}
		// with the hooks on, 0x420d30 (cMenuManager::SelectMenuItem) is a jmp into OUR copy: patch its first
		// push -1 / push 0x13 / mov ecx the same way
		if (Readable(0x420d30, 5) && *(BYTE*) 0x420d30 == 0xe9) {
			DWORD ours = 0x420d35 + *(int*) 0x420d31;
			if (Readable(ours, 0x600)) {
				for (BYTE* q = (BYTE*) ours; q < (BYTE*) ours + 0x5f0; q++) {
					if (q[0] == 0x6a && q[1] == 0xff && q[2] == 0x6a && q[3] == 0x13 && q[4] == 0x8b) {
						BYTE three = 3;
						WriteBytes(q + 3, &three, 1);
						Log("NET   ... and our SelectMenuItem copy at %08x (+%x)", (DWORD) q, (DWORD) q - ours);
						break;
					}
				}
			}
		}
		Log("NET   net control %08x state = 7: Network menu entry enabled", ctl);
	}
	__except (EXCEPTION_EXECUTE_HANDLER) {
		Log("NET   exception in the network set-up");
	}
}

void ActionsFrame()
{
	NetMenuFrame();
	if (!g_nAct)
		return;
	DWORD now = KeyClockMs(), mode, fstate, obj, world;
	for (int i = 0; i < g_nAct; i++) {
		sAction* a = &g_act[i];
		if (a->done || now < a->at)
			continue;
		if (a->weapon) {
			// in a race (game mode 4, race state 2, or 3 = demo, where the AI fires it) with the player's racer: RacerDemandsAWeapon(racer, type)
			DWORD rstate = 0xffff, racer = 0, mgr = 0;
			static DWORD s_lastDiag = 0;
			if (now - s_lastDiag >= 10000) { // diagnosis while waiting
				s_lastDiag = now;
				DWORD m = 0xffff;
				EvalChain(g_actAt[0], &m);
				EvalChain(g_wpnAt[0], &rstate);
				EvalChain(g_wpnAt[1], &racer);
				EvalChain(g_wpnAt[2], &mgr);
				Log("ACT   weapon wait at %lu ms: game mode %lu, race state %lu, racer %08lx, manager %08lx", now, m, rstate, racer, mgr);
			}
			if (!EvalChain(g_actAt[0], &mode) || mode != 4 || !EvalChain(g_wpnAt[0], &rstate) || (rstate != 2 && rstate != 3) ||
				!EvalChain(g_wpnAt[1], &racer) || !racer || !EvalChain(g_wpnAt[2], &mgr) || !mgr || !Readable(mgr, 4))
				continue; // not racing yet: try again next frame
			DWORD fn = g_wpnFn, wtype = (DWORD) a->world;
			DWORD ok;
			__asm {
				push wtype
				push racer
				mov ecx, mgr
				call fn
				mov ok, eax
			}
			if (!ok) { // the racer still holds a weapon: try again a second later (the next weapon waits for this one)
				a->at = now + 1000;
				// (cov2) a sent "PLAYER FIRES WEAPON" (manager VTable0x3c, name at 0x577010, racer) crashes in the corkscrew's
				// fire (null deref: a demanded weapon lacks the pickup's set-up); the scripted fire keys (DIK 2..7) did
				// not fire the armed weapon (item state stays 3) either. So the weapon only gets given, see notes/workers/cov2.md
				return;
			}
			a->done = true;
			Log("ACT   weapon type %lu to racer %08lx at %lu ms (frame %lu): %lu", wtype, racer, now,
				g_rt ? g_rt->frames : 0, ok);
			continue;
		}
		if (!EvalChain(g_actAt[0], &mode) || mode != 3 || !EvalChain(g_actAt[1], &fstate) || fstate != 1 ||
			!EvalChain(g_actAt[2], &obj) || !obj || !Readable(obj, 4) || !Readable(*(DWORD*) obj + g_actSlot, 4))
			return; // not in the adventure world (yet): try again next frame
		if (a->world >= 0 && (!EvalChain(g_actAt[3], &world) || (int) world != a->world))
			return; // not in that world (yet)
		float pos[3] = {a->x, a->y, a->z};
		DWORD fn = *(DWORD*) (*(DWORD*) obj + g_actSlot);
		float* pp = pos;
		__asm {
			push 1
			push pp
			mov ecx, obj
			call fn
		}
		a->done = true;
		Log("ACT   teleport at %lu ms (frame key clock, frame %lu): (%d, %d, %d) cm via %08lx", now,
			g_rt ? g_rt->frames : 0, (int) (a->x * 100), (int) (a->y * 100), (int) (a->z * 100), fn);
	}
}

// Capture clock: ms since the DLL loaded, or, with LR2HOOK_SCENE_DRAWS=K, ms since the first frame that had at
// least K draw calls (the scene came up: loading time varies a lot between runs and with machine load, so time
// points relative to the scene are far more repeatable). False while waiting for the scene.
DWORD g_sceneDraws = 0, g_sceneT0 = 0, g_frameDraws = 0;
bool g_sceneUp = false;

bool CaptureClock(DWORD* p_now)
{
	DWORD now = GetTickCount() - g_t0;
	if (!g_sceneDraws) {
		*p_now = now;
		return true;
	}
	if (!g_sceneUp)
		return false;
	*p_now = now - g_sceneT0;
	return true;
}

// Called at every Present, before the captures: closes the draw count of the frame being presented.
DWORD g_probeNext = 5000, g_maxDraws = 0;

void SceneFrameEnd()
{
	if (g_frameDraws > g_maxDraws)
		g_maxDraws = g_frameDraws;
	if (g_sceneDraws && !g_sceneUp && g_frameDraws >= g_sceneDraws) {
		g_sceneUp = true;
		g_sceneT0 = GetTickCount() - g_t0;
		Log("SCENE up at %lu ms (frame with %lu draws >= %lu): capture times count from here", g_sceneT0, g_frameDraws,
			g_sceneDraws);
	}
	g_frameDraws = 0;
}

void MaybeShoot(IDirect3DDevice8* p_dev)
{
	DWORD now;
	if (!CaptureClock(&now)) {
		// waiting for the scene: a probe shot every 5 s shows what is on screen instead (diagnosis)
		DWORD abs = GetTickCount() - g_t0;
		if (abs >= g_probeNext && g_shotDir[0]) {
			g_probeNext = abs + 5000;
			char path[MAX_PATH + 64];
			wsprintfA(path, "%s\\probe-%06lu.bmp", g_shotDir, abs);
			IDirect3DSurface8* bb = 0;
			if (SUCCEEDED(p_dev->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &bb)) && bb) {
				SaveSurface(bb, path);
				bb->Release();
			}
			Log("SCENE not up at %lu ms (most draws in one frame so far: %lu): probe %s", abs, g_maxDraws, path);
		}
		return;
	}
	for (int i = 0; i < g_nShots; i++) {
		sShotPoint* s = &g_shots[i];
		if (s->taken >= g_burstN || now < s->at + s->taken * g_burstMs)
			continue;
		char path[MAX_PATH + 64];
		wsprintfA(path, "%s\\shot-%06lu-%d.bmp", g_shotDir, s->at, s->taken);
		s->taken++;
		IDirect3DSurface8* bb = 0;
		HRESULT hr = p_dev->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &bb);
		bool ok = SUCCEEDED(hr) && bb && SaveSurface(bb, path);
		if (bb)
			bb->Release();
		Log("SHOT  %s at %lu ms: %s", path, now, ok ? "ok" : "FAILED");
		return; // at most one per frame
	}
}

void TraceFrameBoundary();
void ClockFrame();
void DrawHashFrame(DWORD p_frame);

// --- frame dumps by frame number (GRAPHICS.md step 4), to compare the port's backends. LR2_FRAMEDUMP="100,200,m50"
// (presented frames as LR2HOOK_STOPFRAME counts them; m<N>: the Nth picture of the movies), LR2_FRAMEDUMP_DIR=<dir>.
// This writes the Direct3D 8 back buffer; the port's other backends read the same variables and write their own.
const DWORD c_movieFrame = 0x80000000;
DWORD g_fdAt[64];
int g_nFd = 0;
DWORD g_movieFrames = 0;
char g_fdDir[MAX_PATH];

bool SaveSurface(IDirect3DSurface8* p_surf, const char* p_path);

bool ParseFrameDump()
{
	char buf[1024];
	if (!GetEnvironmentVariableA("LR2_FRAMEDUMP", buf, sizeof(buf))
		|| !GetEnvironmentVariableA("LR2_FRAMEDUMP_DIR", g_fdDir, sizeof(g_fdDir)))
		return false;
	for (char* p = buf; *p && g_nFd < 64;) {
		DWORD kind = 0, n = 0;
		if (*p == 'm') {
			kind = c_movieFrame;
			p++;
		}
		for (; *p >= '0' && *p <= '9'; p++)
			n = n * 10 + (*p - '0');
		g_fdAt[g_nFd++] = kind | n;
		while (*p && *p++ != ',')
			;
	}
	return g_nFd != 0;
}

void DumpFrame(IDirect3DDevice8* p_dev, DWORD p_frame)
{
	for (int i = 0; i < g_nFd; i++) {
		if (g_fdAt[i] != p_frame)
			continue;
		char path[MAX_PATH + 32];
		wsprintfA(path, "%s\\%s-%06lu.bmp", g_fdDir, p_frame & c_movieFrame ? "movie" : "frame", p_frame & ~c_movieFrame);
		IDirect3DSurface8* surface = 0;
		bool ok = SUCCEEDED(p_dev->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &surface)) && SaveSurface(surface, path);
		if (surface)
			surface->Release();
		Log("DUMP  %s: %s", path, ok ? "ok" : "FAILED");
	}
}

// The end of a game frame, before it is shown.
void FrameWork()
{
	if (g_rt) { // (perfA) frame count + the fixed-step frame-count stop (the launcher ends the run on `stopped`)
		g_rt->frames++;
		if (g_rt->stopFrame && g_rt->frames >= g_rt->stopFrame) {
			if (!g_rt->stopped)
				Log("STOP  frame %lu reached (LR2HOOK_STOPFRAME): the launcher ends the run here", g_rt->frames);
			g_rt->stopped = 1;
		}
	}
	StateTraceFrame(); // rt4 state trace: before the clock moves, the state the game just presented
	MemDumpFrame();    // lay9: raw dumps of chosen ranges + write-watch counters
	AutosteerFrame(); // rt7: keys for the next frame from the same state
	ActionsFrame();    // rt10: scripted teleports (adventure)
	ClockFrame();
	NdSoundFrame(g_rt ? g_rt->frames : 0);
	ActiveFrame();
	SceneFrameEnd();
}

// (nd1) past the stop frame the launcher closes the game on its own schedule; without a pause a fast frame loop
// (headless: ~2 ms a frame) ran 400+ frames further into the menus before the close (wall-time dependent end
// state). After this frame's samples are written (a pause before them lost the stop frame's state sample when the
// launcher ended the run meanwhile). SleepEx: Sleep itself is tapped by the fixed-step clock.
void FramePause()
{
	if (g_rt && g_rt->stopped)
		SleepEx(30, FALSE);
}

// gfx::FrameBoundary of the port, which its backends without Direct3D call at each present: the harness's frame work, and
// the frame's number (the frame dumps count by it). p_frame: the backend's own count, unused here.
unsigned long PlatformFrameBoundary(unsigned long p_frame)
{
	if (g_inMovie)
		return c_movieFrame | ++g_movieFrames;
	FrameWork();
	DWORD frame = g_rt ? g_rt->frames : p_frame;
	FramePause();
	return frame;
}

HRESULT STDMETHODCALLTYPE TapPresent8(IDirect3DDevice8* p_this, CONST RECT* p_src, CONST RECT* p_dst, HWND p_wnd,
	CONST RGNDATA* p_dirty)
{
	if (g_inMovie) { // TapMovieThrough
		if (g_nFd)
			DumpFrame(p_this, c_movieFrame | ++g_movieFrames);
		return g_realPresent8(p_this, p_src, p_dst, p_wnd, p_dirty);
	}
	FrameWork();
	DrawHashFrame(g_rt ? g_rt->frames : 0);
	if (g_nShots)
		MaybeShoot(p_this);
	if (g_nFd)
		DumpFrame(p_this, g_rt ? g_rt->frames : 0);
	TraceFrameBoundary();
	FramePause();
	return g_realPresent8(p_this, p_src, p_dst, p_wnd, p_dirty);
}

// --- draw-call trace (rt3): LR2HOOK_TRACE_DIR=<dir> enables it; LR2HOOK_TRACE_AT="45,50" (seconds since the DLL
// loaded) and/or LR2HOOK_TRACE_FRAMES="600,601" (Present count), LR2HOOK_TRACE_N=<consecutive frames per point,
// default 1>. A traced frame (Present to Present) goes to <dir>\trace-t<ms>-<k>.txt / trace-f<n>-<k>.txt, one line
// per call that matters:
//   clear <flags> <colour> <z> <stencil> / vp x y w h / xf <type> <16 floats> (changed transforms, at the next draw)
//   rs <state> <value> / ts <stage> <type> <value> (state CHANGED since the previous draw of the frame, at a draw)
//   tex <stage> <id>   (id = WxH/format/levels:content hash, never a pointer; "-" = none)
//   draw <DP|DIP|DPUP|DIPUP> prim <type> n <count> fvf <fvf> verts <n> bbox x0 y0 x1 y1 pos <h> col <h> uv <h>
//     v x,y,z|colour|u,v ... (the first 4 vertices; hashes cover every vertex the draw reads, positions
//     rounded to 1/4)
// The device's state is shadowed all the time (cheap) so each frame file is self-contained.
// LR2HOOK_TRACE_EXACT=1: transforms and every vertex read as hex (the other numbers are rounded for reading).
#define TR_BUF (64 << 20)
bool g_trExact = false;
char* g_trBuf = 0;
DWORD g_trLen = 0;
bool g_trOn = false, g_trEnabled = false;
DWORD g_frame = 0;
struct sTracePoint {
	DWORD at; // ms or frame number
	int isFrame;
	int taken;
};
sTracePoint g_trPts[64];
int g_nTrPts = 0, g_trN = 1;
char g_trDir[MAX_PATH], g_trPath[MAX_PATH + 64];

DWORD g_rs[256], g_rsP[256];
DWORD g_ts[4][32], g_tsP[4][32];
IDirect3DBaseTexture8* g_tex[4];
IDirect3DBaseTexture8* g_texP[4];
D3DMATRIX g_xf[4], g_xfP[4]; // world, view, projection, texture0
bool g_xfSet[4];
DWORD g_shader = 0, g_shaderP = 0xffffffff;
IDirect3DVertexBuffer8* g_vb = 0;
UINT g_vbStride = 0;
IDirect3DIndexBuffer8* g_ib = 0;
UINT g_ibBase = 0;
D3DVIEWPORT8 g_vp, g_vpP;
const DWORD UNSEEN = 0xfeedf00d;
IDirect3DDevice8* g_dev = 0;

struct sTexId {
	void* p;
	char id[64];
};
sTexId g_texIds[512];
int g_nTexIds = 0;

void TrAdd(const char* p_s)
{
	int n = lstrlenA(p_s);
	if (!g_trBuf || g_trLen + n + 2 > TR_BUF)
		return;
	CopyMemory(g_trBuf + g_trLen, p_s, n);
	g_trLen += n;
	g_trBuf[g_trLen++] = '\n';
}

// float -> "%.<dec>f" without the CRT ("nan", "big" outside +-1e8).
char* FmtF(char* p_out, float p_v, int p_dec)
{
	if (p_v != p_v) {
		lstrcpyA(p_out, "nan");
		return p_out + 3;
	}
	if (p_v > 1e8f || p_v < -1e8f) {
		lstrcpyA(p_out, p_v > 0 ? "big" : "-big");
		return p_out + lstrlenA(p_out);
	}
	char* o = p_out;
	if (p_v < 0) {
		*o++ = '-';
		p_v = -p_v;
	}
	DWORD scale = 1;
	for (int i = 0; i < p_dec; i++)
		scale *= 10;
	double r = (double) p_v * scale + 0.5;
	unsigned __int64 q = (unsigned __int64) r;
	DWORD ip = (DWORD) (q / scale), fp = (DWORD) (q % scale);
	o += wsprintfA(o, "%lu", ip);
	if (p_dec) {
		*o++ = '.';
		char tmp[16];
		wsprintfA(tmp, "%09lu", fp);
		lstrcpyA(o, tmp + 9 - p_dec);
		o += p_dec;
	}
	*o = 0;
	if (p_out[0] == '-' && ip == 0 && fp == 0) { // no "-0.00"
		lstrcpyA(p_out, p_out + 1);
		o--;
	}
	return o;
}

DWORD Fnv(DWORD p_h, const BYTE* p, DWORD p_n)
{
	for (DWORD i = 0; i < p_n; i++)
		p_h = (p_h ^ p[i]) * 16777619u;
	return p_h;
}

const char* TexId(IDirect3DBaseTexture8* p_t)
{
	if (!p_t)
		return "-";
	for (int i = 0; i < g_nTexIds; i++)
		if (g_texIds[i].p == p_t)
			return g_texIds[i].id;
	sTexId* e = &g_texIds[g_nTexIds < 512 ? g_nTexIds++ : 511];
	e->p = p_t;
	if (p_t->GetType() != D3DRTYPE_TEXTURE) {
		wsprintfA(e->id, "type%d/levels%lu", p_t->GetType(), p_t->GetLevelCount());
		return e->id;
	}
	IDirect3DTexture8* t = (IDirect3DTexture8*) p_t;
	D3DSURFACE_DESC d;
	t->GetLevelDesc(0, &d);
	if (g_headless) { // the same hash as the draw hashes use
		wsprintfA(e->id, "%lux%lu/f%d/l%lu:%08lx", d.Width, d.Height, d.Format, t->GetLevelCount(), NdTextureHash(p_t));
		return e->id;
	}
	D3DLOCKED_RECT lr;
	char h[16] = "nolock";
	IDirect3DSurface8* copy = 0;
	bool locked = SUCCEEDED(t->LockRect(0, &lr, 0, D3DLOCK_READONLY));
	if (!locked && g_dev) {
		// a D3DPOOL_DEFAULT texture: copy level 0 into a system-memory surface and hash that
		IDirect3DSurface8* src = 0;
		if (SUCCEEDED(t->GetSurfaceLevel(0, &src)) && SUCCEEDED(g_dev->CreateImageSurface(d.Width, d.Height, d.Format, &copy))
			&& SUCCEEDED(g_dev->CopyRects(src, 0, 0, copy, 0)) && SUCCEEDED(copy->LockRect(&lr, 0, D3DLOCK_READONLY)))
			locked = true;
		if (src)
			src->Release();
	}
	if (locked) {
		int bpp = (d.Format == D3DFMT_A8R8G8B8 || d.Format == D3DFMT_X8R8G8B8) ? 4
			: (d.Format == D3DFMT_DXT1 || d.Format == D3DFMT_DXT2 || d.Format == D3DFMT_DXT3 || d.Format == D3DFMT_DXT4
				|| d.Format == D3DFMT_DXT5) ? 0 : (d.Format == D3DFMT_P8 || d.Format == D3DFMT_A8 || d.Format == D3DFMT_L8) ? 1 : 2;
		DWORD hv = 2166136261u;
		if (bpp)
			for (UINT y = 0; y < d.Height; y++)
				hv = Fnv(hv, (const BYTE*) lr.pBits + y * lr.Pitch, d.Width * bpp);
		else
			hv = Fnv(hv, (const BYTE*) lr.pBits, d.Size < 0x100000 ? d.Size : 0x100000);
		if (copy)
			copy->UnlockRect();
		else
			t->UnlockRect(0);
		wsprintfA(h, "%08lx", hv);
	}
	if (copy)
		copy->Release();
	wsprintfA(e->id, "%lux%lu/f%d/l%lu:%s", d.Width, d.Height, d.Format, t->GetLevelCount(), h);
	return e->id;
}

int VertsFor(D3DPRIMITIVETYPE p_type, UINT p_count)
{
	switch (p_type) {
	case D3DPT_POINTLIST: return p_count;
	case D3DPT_LINELIST: return p_count * 2;
	case D3DPT_LINESTRIP: return p_count + 1;
	case D3DPT_TRIANGLELIST: return p_count * 3;
	default: return p_count + 2; // strip, fan
	}
}

// --- draw hashes (queue 24): LR2HOOK_DRAWHASH=<file>, headless only. One line per presented frame:
//   frame draws verts clear state transform vertex texture
// state / transform / texture are the values in effect at each draw (not the calls that set them); vertex covers the
// vertices the draw reads, exact bytes. Each column is chained over the frame's draws.
HANDLE g_drawOut = INVALID_HANDLE_VALUE;
enum { DH_CLEAR, DH_STATE, DH_XF, DH_VTX, DH_TEX, DH_N };
DWORD g_dh[DH_N], g_dhDraws = 0, g_dhVerts = 0, g_lastVtxHash = 0;
D3DMATRIX g_xfRest[8]; // texture transforms 1..7 and other world matrices
D3DMATERIAL8 g_material;
D3DLIGHT8 g_light[8];
BOOL g_lightOn[8];

DWORD Mix(DWORD p_h, const void* p, DWORD p_bytes)
{
	const DWORD* d = (const DWORD*) p;
	for (DWORD i = 0; i < p_bytes / 4; i++)
		p_h = (p_h ^ d[i]) * 16777619u;
	return Fnv(p_h, (const BYTE*) p + (p_bytes & ~3u), p_bytes & 3);
}

void HashDraw(D3DPRIMITIVETYPE p_type, UINT p_count, const BYTE* p_vtx, UINT p_stride, DWORD p_nVtxData,
	const void* p_idx, int p_idx32, UINT p_first)
{
	int nv = VertsFor(p_type, p_count);
	DWORD head[4] = {(DWORD) p_type, p_count, g_shader, p_stride};
	DWORD v = Mix(2166136261u, head, sizeof(head));
	for (int i = 0; p_vtx && i < nv; i++) {
		UINT vi = p_first + i;
		if (p_idx)
			vi = p_idx32 ? ((const DWORD*) p_idx)[vi] : ((const WORD*) p_idx)[vi];
		if ((vi + 1) * p_stride <= p_nVtxData)
			v = Mix(v, p_vtx + vi * p_stride, p_stride);
	}
	g_lastVtxHash = v;
	if (g_drawOut == INVALID_HANDLE_VALUE)
		return;
	g_dhDraws++;
	g_dhVerts += nv;
	g_dh[DH_VTX] = Mix(g_dh[DH_VTX], &v, 4);
	DWORD h = Mix(g_dh[DH_STATE], g_rs, sizeof(g_rs));
	h = Mix(h, g_ts, sizeof(g_ts));
	h = Mix(h, &g_vp, sizeof(g_vp));
	h = Mix(h, &g_material, sizeof(g_material));
	for (int i = 0; i < 8; i++)
		if (g_lightOn[i])
			h = Mix(h, &g_light[i], sizeof(g_light[i]));
	g_dh[DH_STATE] = h;
	g_dh[DH_XF] = Mix(Mix(g_dh[DH_XF], g_xf, sizeof(g_xf)), g_xfRest, sizeof(g_xfRest));
	for (int s = 0; s < 4; s++) {
		DWORD t = NdTextureHash(g_tex[s]);
		g_dh[DH_TEX] = Mix(g_dh[DH_TEX], &t, 4);
	}
}

void ResetDrawHash()
{
	g_dhDraws = g_dhVerts = 0;
	for (int i = 0; i < DH_N; i++)
		g_dh[i] = 2166136261u;
}

void DrawHashFrame(DWORD p_frame)
{
	if (g_drawOut == INVALID_HANDLE_VALUE)
		return;
	char line[160];
	int n = wsprintfA(line, "%lu %lu %lu %08lx %08lx %08lx %08lx %08lx\n", p_frame, g_dhDraws, g_dhVerts, g_dh[DH_CLEAR],
		g_dh[DH_STATE], g_dh[DH_XF], g_dh[DH_VTX], g_dh[DH_TEX]);
	DWORD w;
	WriteFile(g_drawOut, line, n, &w, 0);
	g_dhDraws = g_dhVerts = 0;
	for (int i = 0; i < DH_N; i++)
		g_dh[i] = 2166136261u;
}

// Logs the changed state, then the draw. p_vtx: vertex data (base of vertex 0) or 0; p_idx: indices or 0.
void TrDraw(const char* p_kind, D3DPRIMITIVETYPE p_type, UINT p_count, const BYTE* p_vtx, UINT p_stride, DWORD p_nVtxData,
	const void* p_idx, int p_idx32, UINT p_first)
{
	char line[1024];
	char* o;
	for (int i = 0; i < 256; i++)
		if (g_rs[i] != g_rsP[i]) {
			wsprintfA(line, "rs %d %08lx", i, g_rs[i]);
			TrAdd(line);
			g_rsP[i] = g_rs[i];
		}
	for (int s = 0; s < 4; s++) {
		for (int i = 0; i < 32; i++)
			if (g_ts[s][i] != g_tsP[s][i]) {
				wsprintfA(line, "ts %d %d %08lx", s, i, g_ts[s][i]);
				TrAdd(line);
				g_tsP[s][i] = g_ts[s][i];
			}
		if (g_tex[s] != g_texP[s]) {
			wsprintfA(line, "tex %d %s", s, TexId(g_tex[s]));
			TrAdd(line);
			g_texP[s] = g_tex[s];
		}
	}
	for (int m = 0; m < 4; m++)
		if (g_xfSet[m] && !RtlEqualMemory(&g_xf[m], &g_xfP[m], sizeof(D3DMATRIX))) {
			o = line + wsprintfA(line, "xf %d", m);
			for (int k = 0; k < 16; k++) {
				*o++ = ' ';
				if (g_trExact)
					o += wsprintfA(o, "%08lx", ((const DWORD*) &g_xf[m])[k]);
				else
					o = FmtF(o, (&g_xf[m]._11)[k], 3);
			}
			TrAdd(line);
			g_xfP[m] = g_xf[m];
		}
	if (!RtlEqualMemory(&g_vp, &g_vpP, sizeof(g_vp))) {
		wsprintfA(line, "vp %lu %lu %lu %lu", g_vp.X, g_vp.Y, g_vp.Width, g_vp.Height);
		TrAdd(line);
		g_vpP = g_vp;
	}
	DWORD fvf = g_shader;
	int nv = VertsFor(p_type, p_count);
	o = line + wsprintfA(line, "draw %s prim %d n %u fvf %08lx verts %d", p_kind, p_type, p_count, fvf, nv);
	bool isFvf = (fvf & 0xffff0000) == 0 && (fvf & D3DFVF_POSITION_MASK);
	if (p_vtx && isFvf && p_stride) {
		int posN = (fvf & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW ? 4 : 3;
		int off = posN * 4;
		if (fvf & D3DFVF_NORMAL)
			off += 12;
		if (fvf & D3DFVF_PSIZE)
			off += 4;
		int colOff = (fvf & D3DFVF_DIFFUSE) ? off : -1;
		if (fvf & D3DFVF_DIFFUSE)
			off += 4;
		if (fvf & D3DFVF_SPECULAR)
			off += 4;
		int uvOff = ((fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT) ? off : -1;
		float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
		DWORD hp = 2166136261u, hc = hp, hu = hp;
		char vs[400];
		char* vo = vs;
		*vo = 0;
		int shown = 0;
		for (int i = 0; i < nv; i++) {
			UINT vi;
			if (p_idx)
				vi = p_idx32 ? ((const DWORD*) p_idx)[p_first + i] : ((const WORD*) p_idx)[p_first + i];
			else
				vi = p_first + i;
			if ((vi + 1) * p_stride > p_nVtxData)
				continue;
			const BYTE* v = p_vtx + vi * p_stride;
			const float* pos = (const float*) v;
			if (pos[0] < x0) x0 = pos[0];
			if (pos[0] > x1) x1 = pos[0];
			if (pos[1] < y0) y0 = pos[1];
			if (pos[1] > y1) y1 = pos[1];
			for (int k = 0; k < 3; k++) {
				int q = (int) (pos[k] * 4.0f + (pos[k] < 0 ? -0.5f : 0.5f));
				hp = Fnv(hp, (const BYTE*) &q, 4);
			}
			if (colOff >= 0)
				hc = Fnv(hc, v + colOff, 4);
			if (uvOff >= 0) {
				const float* uv = (const float*) (v + uvOff);
				for (int k = 0; k < 2; k++) {
					int q = (int) (uv[k] * 4096.0f + (uv[k] < 0 ? -0.5f : 0.5f));
					hu = Fnv(hu, (const BYTE*) &q, 4);
				}
			}
			if (shown < 4) {
				shown++;
				*vo++ = ' ';
				vo = FmtF(vo, pos[0], 1);
				*vo++ = ',';
				vo = FmtF(vo, pos[1], 1);
				*vo++ = ',';
				vo = FmtF(vo, pos[2], 2);
				if (colOff >= 0)
					vo += wsprintfA(vo, "|%08lx", *(const DWORD*) (v + colOff));
				if (uvOff >= 0) {
					const float* uv = (const float*) (v + uvOff);
					*vo++ = '|';
					vo = FmtF(vo, uv[0], 3);
					*vo++ = ',';
					vo = FmtF(vo, uv[1], 3);
				}
			}
		}
		o += wsprintfA(o, " bbox ");
		o = FmtF(o, x0, 1);
		*o++ = ' ';
		o = FmtF(o, y0, 1);
		*o++ = ' ';
		o = FmtF(o, x1, 1);
		*o++ = ' ';
		o = FmtF(o, y1, 1);
		o += wsprintfA(o, " pos %08lx col %08lx uv %08lx v%s", hp, colOff >= 0 ? hc : 0, uvOff >= 0 ? hu : 0, vs);
	}
	else
		o += wsprintfA(o, " (vertices not read)");
	wsprintfA(o, " raw %08lx", g_lastVtxHash);
	if (g_trExact) { // the return addresses on the stack, in the exe's code: who drew this
		BYTE* base = (BYTE*) GetModuleHandleA(0);
		IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) (base + ((IMAGE_DOS_HEADER*) base)->e_lfanew);
		BYTE* lo = base + nt->OptionalHeader.BaseOfCode;
		BYTE* hi = lo + nt->OptionalHeader.SizeOfCode;
		char* w = line + lstrlenA(line);
		DWORD* sp = (DWORD*) &nt;
		DWORD* top = (DWORD*) __readfsdword(4);
		for (int shown = 0; sp < top && shown < 10; sp++) {
			BYTE* r = (BYTE*) *sp;
			if (r > lo + 8 && r < hi && (r[-5] == 0xe8 || r[-2] == 0xff || r[-3] == 0xff || r[-6] == 0xff)) {
				w += wsprintfA(w, " @%06lx", (DWORD) r);
				shown++;
			}
		}
	}
	TrAdd(line);
	if (g_trExact && p_vtx && isFvf && p_stride && p_stride <= 128)
		for (int i = 0; i < nv; i++) {
			UINT vi = p_idx ? (p_idx32 ? ((const DWORD*) p_idx)[p_first + i] : ((const WORD*) p_idx)[p_first + i]) : p_first + i;
			if ((vi + 1) * p_stride > p_nVtxData)
				continue;
			char* w = line + wsprintfA(line, " v%d", i);
			for (UINT k = 0; k + 4 <= p_stride; k += 4)
				w += wsprintfA(w, " %08lx", *(const DWORD*) (p_vtx + vi * p_stride + k));
			TrAdd(line);
		}
}

typedef HRESULT(STDMETHODCALLTYPE* tSetRS8)(IDirect3DDevice8*, D3DRENDERSTATETYPE, DWORD);
typedef HRESULT(STDMETHODCALLTYPE* tSetTSS8)(IDirect3DDevice8*, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD);
typedef HRESULT(STDMETHODCALLTYPE* tSetTex8)(IDirect3DDevice8*, DWORD, IDirect3DBaseTexture8*);
typedef HRESULT(STDMETHODCALLTYPE* tSetXf8)(IDirect3DDevice8*, D3DTRANSFORMSTATETYPE, CONST D3DMATRIX*);
typedef HRESULT(STDMETHODCALLTYPE* tSetVS8)(IDirect3DDevice8*, DWORD);
typedef HRESULT(STDMETHODCALLTYPE* tSetSS8)(IDirect3DDevice8*, UINT, IDirect3DVertexBuffer8*, UINT);
typedef HRESULT(STDMETHODCALLTYPE* tSetIdx8)(IDirect3DDevice8*, IDirect3DIndexBuffer8*, UINT);
typedef HRESULT(STDMETHODCALLTYPE* tSetVp8)(IDirect3DDevice8*, CONST D3DVIEWPORT8*);
typedef HRESULT(STDMETHODCALLTYPE* tClear8)(IDirect3DDevice8*, DWORD, CONST D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
typedef HRESULT(STDMETHODCALLTYPE* tDP8)(IDirect3DDevice8*, D3DPRIMITIVETYPE, UINT, UINT);
typedef HRESULT(STDMETHODCALLTYPE* tDIP8)(IDirect3DDevice8*, D3DPRIMITIVETYPE, UINT, UINT, UINT, UINT);
typedef HRESULT(STDMETHODCALLTYPE* tDPUP8)(IDirect3DDevice8*, D3DPRIMITIVETYPE, UINT, CONST void*, UINT);
typedef HRESULT(STDMETHODCALLTYPE* tDIPUP8)(IDirect3DDevice8*, D3DPRIMITIVETYPE, UINT, UINT, UINT, CONST void*, D3DFORMAT,
	CONST void*, UINT);
tSetRS8 g_rSetRS = 0;
tSetTSS8 g_rSetTSS = 0;
tSetTex8 g_rSetTex = 0;
tSetXf8 g_rSetXf = 0;
tSetVS8 g_rSetVS = 0;
tSetSS8 g_rSetSS = 0;
tSetIdx8 g_rSetIdx = 0;
tSetVp8 g_rSetVp = 0;
tClear8 g_rClear = 0;
tDP8 g_rDP = 0;
tDIP8 g_rDIP = 0;
tDPUP8 g_rDPUP = 0;
tDIPUP8 g_rDIPUP = 0;

HRESULT STDMETHODCALLTYPE TapSetRS(IDirect3DDevice8* p_d, D3DRENDERSTATETYPE p_s, DWORD p_v)
{
	if ((DWORD) p_s < 256)
		g_rs[p_s] = p_v;
	return g_rSetRS(p_d, p_s, p_v);
}

HRESULT STDMETHODCALLTYPE TapSetTSS(IDirect3DDevice8* p_d, DWORD p_st, D3DTEXTURESTAGESTATETYPE p_t, DWORD p_v)
{
	if (p_st < 4 && (DWORD) p_t < 32)
		g_ts[p_st][p_t] = p_v;
	return g_rSetTSS(p_d, p_st, p_t, p_v);
}

HRESULT STDMETHODCALLTYPE TapSetTex(IDirect3DDevice8* p_d, DWORD p_st, IDirect3DBaseTexture8* p_t)
{
	if (p_st < 4)
		g_tex[p_st] = p_t;
	return g_rSetTex(p_d, p_st, p_t);
}

HRESULT STDMETHODCALLTYPE TapSetXf(IDirect3DDevice8* p_d, D3DTRANSFORMSTATETYPE p_t, CONST D3DMATRIX* p_m)
{
	int m = p_t == D3DTS_WORLD ? 0 : p_t == D3DTS_VIEW ? 1 : p_t == D3DTS_PROJECTION ? 2 : p_t == D3DTS_TEXTURE0 ? 3 : -1;
	if (m >= 0 && p_m) {
		g_xf[m] = *p_m;
		g_xfSet[m] = true;
	}
	else if (p_m)
		g_xfRest[(DWORD) p_t & 7] = *p_m;
	return g_rSetXf(p_d, p_t, p_m);
}

HRESULT STDMETHODCALLTYPE TapSetVS(IDirect3DDevice8* p_d, DWORD p_h)
{
	g_shader = p_h;
	return g_rSetVS(p_d, p_h);
}

HRESULT STDMETHODCALLTYPE TapSetSS(IDirect3DDevice8* p_d, UINT p_n, IDirect3DVertexBuffer8* p_vb, UINT p_stride)
{
	if (p_n == 0) {
		g_vb = p_vb;
		g_vbStride = p_stride;
	}
	return g_rSetSS(p_d, p_n, p_vb, p_stride);
}

HRESULT STDMETHODCALLTYPE TapSetIdx(IDirect3DDevice8* p_d, IDirect3DIndexBuffer8* p_ib, UINT p_base)
{
	g_ib = p_ib;
	g_ibBase = p_base;
	return g_rSetIdx(p_d, p_ib, p_base);
}

HRESULT STDMETHODCALLTYPE TapSetVp(IDirect3DDevice8* p_d, CONST D3DVIEWPORT8* p_vp)
{
	if (p_vp)
		g_vp = *p_vp;
	return g_rSetVp(p_d, p_vp);
}

HRESULT STDMETHODCALLTYPE TapClear(IDirect3DDevice8* p_d, DWORD p_n, CONST D3DRECT* p_r, DWORD p_f, D3DCOLOR p_c, float p_z,
	DWORD p_s)
{
	DWORD args[6] = {p_n, p_f, p_c, *(DWORD*) &p_z, p_s, p_n && p_r ? Mix(0, p_r, p_n * sizeof(D3DRECT)) : 0};
	g_dh[DH_CLEAR] = Mix(g_dh[DH_CLEAR], args, sizeof(args));
	if (g_trOn) {
		char line[128];
		char* o = line + wsprintfA(line, "clear %lu %08lx %08lx ", p_n, p_f, p_c);
		o = FmtF(o, p_z, 3);
		wsprintfA(o, " %lu", p_s);
		TrAdd(line);
	}
	return g_rClear(p_d, p_n, p_r, p_f, p_c, p_z, p_s);
}

bool DrawWanted() { return g_trOn || g_drawOut != INVALID_HANDLE_VALUE; }

void OnDraw(const char* p_kind, D3DPRIMITIVETYPE p_type, UINT p_count, const BYTE* p_vtx, UINT p_stride,
	DWORD p_nVtxData, const void* p_idx, int p_idx32, UINT p_first)
{
	HashDraw(p_type, p_count, p_vtx, p_stride, p_nVtxData, p_idx, p_idx32, p_first);
	if (g_trOn)
		TrDraw(p_kind, p_type, p_count, p_vtx, p_stride, p_nVtxData, p_idx, p_idx32, p_first);
}

typedef HRESULT(STDMETHODCALLTYPE* tSetMat8)(IDirect3DDevice8*, CONST D3DMATERIAL8*);
typedef HRESULT(STDMETHODCALLTYPE* tSetLight8)(IDirect3DDevice8*, DWORD, CONST D3DLIGHT8*);
typedef HRESULT(STDMETHODCALLTYPE* tLightOn8)(IDirect3DDevice8*, DWORD, BOOL);
tSetMat8 g_rSetMat = 0;
tSetLight8 g_rSetLight = 0;
tLightOn8 g_rLightOn = 0;

HRESULT STDMETHODCALLTYPE TapSetMat(IDirect3DDevice8* p_d, CONST D3DMATERIAL8* p_m)
{
	if (p_m)
		g_material = *p_m;
	return g_rSetMat(p_d, p_m);
}

HRESULT STDMETHODCALLTYPE TapSetLight(IDirect3DDevice8* p_d, DWORD p_i, CONST D3DLIGHT8* p_l)
{
	if (p_i < 8 && p_l)
		g_light[p_i] = *p_l;
	return g_rSetLight(p_d, p_i, p_l);
}

HRESULT STDMETHODCALLTYPE TapLightOn(IDirect3DDevice8* p_d, DWORD p_i, BOOL p_on)
{
	if (p_i < 8)
		g_lightOn[p_i] = p_on;
	return g_rLightOn(p_d, p_i, p_on);
}

HRESULT STDMETHODCALLTYPE TapDP(IDirect3DDevice8* p_d, D3DPRIMITIVETYPE p_t, UINT p_start, UINT p_count)
{
	g_frameDraws++;
	if (DrawWanted()) {
		BYTE* data = 0;
		D3DVERTEXBUFFER_DESC d;
		d.Size = 0;
		if (g_vb && SUCCEEDED(g_vb->GetDesc(&d)) && FAILED(g_vb->Lock(0, 0, &data, D3DLOCK_READONLY)))
			data = 0;
		OnDraw("DP", p_t, p_count, data, g_vbStride, d.Size, 0, 0, p_start);
		if (data)
			g_vb->Unlock();
	}
	return g_rDP(p_d, p_t, p_start, p_count);
}

HRESULT STDMETHODCALLTYPE TapDIP(IDirect3DDevice8* p_d, D3DPRIMITIVETYPE p_t, UINT p_min, UINT p_nv, UINT p_start, UINT p_count)
{
	g_frameDraws++;
	if (DrawWanted()) {
		BYTE* data = 0;
		BYTE* idx = 0;
		D3DVERTEXBUFFER_DESC d;
		D3DINDEXBUFFER_DESC id;
		d.Size = 0;
		if (g_vb && SUCCEEDED(g_vb->GetDesc(&d)) && FAILED(g_vb->Lock(0, 0, &data, D3DLOCK_READONLY)))
			data = 0;
		if (g_ib && SUCCEEDED(g_ib->GetDesc(&id)) && FAILED(g_ib->Lock(0, 0, &idx, D3DLOCK_READONLY)))
			idx = 0;
		// the base vertex index offsets every index: shift the vertex data pointer instead
		if (data && idx) {
			DWORD shift = g_ibBase * g_vbStride;
			OnDraw("DIP", p_t, p_count, data + shift, g_vbStride, d.Size > shift ? d.Size - shift : 0, idx,
				id.Format == D3DFMT_INDEX32, p_start);
		}
		else
			OnDraw("DIP", p_t, p_count, 0, 0, 0, 0, 0, 0);
		if (data)
			g_vb->Unlock();
		if (idx)
			g_ib->Unlock();
	}
	return g_rDIP(p_d, p_t, p_min, p_nv, p_start, p_count);
}

HRESULT STDMETHODCALLTYPE TapDPUP(IDirect3DDevice8* p_d, D3DPRIMITIVETYPE p_t, UINT p_count, CONST void* p_v, UINT p_stride)
{
	g_frameDraws++;
	if (DrawWanted())
		OnDraw("DPUP", p_t, p_count, (const BYTE*) p_v, p_stride, 0xffffffff, 0, 0, 0);
	return g_rDPUP(p_d, p_t, p_count, p_v, p_stride);
}

HRESULT STDMETHODCALLTYPE TapDIPUP(IDirect3DDevice8* p_d, D3DPRIMITIVETYPE p_t, UINT p_min, UINT p_nv, UINT p_count,
	CONST void* p_idx, D3DFORMAT p_fmt, CONST void* p_v, UINT p_stride)
{
	g_frameDraws++;
	if (DrawWanted())
		OnDraw("DIPUP", p_t, p_count, (const BYTE*) p_v, p_stride, (p_min + p_nv) * p_stride, p_idx, p_fmt == D3DFMT_INDEX32, 0);
	return g_rDIPUP(p_d, p_t, p_min, p_nv, p_count, p_idx, p_fmt, p_v, p_stride);
}

bool ParseTrace()
{
	char buf[1024];
	if (!GetEnvironmentVariableA("LR2HOOK_TRACE_DIR", g_trDir, sizeof(g_trDir)))
		return false;
	for (int pass = 0; pass < 2; pass++) {
		if (!GetEnvironmentVariableA(pass ? "LR2HOOK_TRACE_FRAMES" : "LR2HOOK_TRACE_AT", buf, sizeof(buf)))
			continue;
		for (char* p = buf; *p && g_nTrPts < 64;) {
			DWORD v = ParseMs(p);
			g_trPts[g_nTrPts].at = pass ? v / 1000 : v;
			g_trPts[g_nTrPts].isFrame = pass;
			g_trPts[g_nTrPts++].taken = 0;
			while (*p && *p != ',')
				p++;
			if (*p == ',')
				p++;
		}
	}
	if (GetEnvironmentVariableA("LR2HOOK_TRACE_N", buf, sizeof(buf))) {
		g_trN = ParseMs(buf) / 1000;
		if (g_trN < 1)
			g_trN = 1;
	}
	g_trExact = GetEnvironmentVariableA("LR2HOOK_TRACE_EXACT", buf, sizeof(buf)) != 0;
	g_trBuf = (char*) VirtualAlloc(0, TR_BUF, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	g_trEnabled = g_trBuf != 0;
	Log("TRACE %d points x %d frames, dir %s", g_nTrPts, g_trN, g_trDir);
	return g_trEnabled;
}

// At each Present: finish a traced frame (write its file), then decide whether the next frame is traced.
void TraceFrameBoundary()
{
	if (!g_trEnabled)
		return;
	g_frame++;
	if (g_trOn) {
		g_trOn = false;
		HANDLE f = CreateFileA(g_trPath, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
		if (f != INVALID_HANDLE_VALUE) {
			DWORD wr;
			WriteFile(f, g_trBuf, g_trLen, &wr, 0);
			CloseHandle(f);
		}
		Log("TRACE %s: %lu bytes", g_trPath, g_trLen);
	}
	DWORD now = 0;
	bool clock = CaptureClock(&now);
	for (int i = 0; i < g_nTrPts; i++) {
		sTracePoint* s = &g_trPts[i];
		if (s->taken >= g_trN || (s->isFrame ? g_frame < s->at + s->taken : !clock || now < s->at))
			continue;
		if (s->isFrame)
			wsprintfA(g_trPath, "%s\\trace-f%06lu-%d.txt", g_trDir, s->at, s->taken);
		else
			wsprintfA(g_trPath, "%s\\trace-t%06lu-%d.txt", g_trDir, s->at, s->taken);
		s->taken++;
		g_trOn = true;
		g_trLen = 0;
		g_nTexIds = 0;
		char line[128];
		wsprintfA(line, "frame %lu at %lu ms", g_frame, now);
		TrAdd(line);
		for (int k = 0; k < 256; k++)
			g_rsP[k] = UNSEEN;
		for (int st = 0; st < 4; st++) {
			for (int k = 0; k < 32; k++)
				g_tsP[st][k] = UNSEEN;
			g_texP[st] = (IDirect3DBaseTexture8*) UNSEEN;
		}
		for (int m = 0; m < 4; m++)
			FillMemory(&g_xfP[m], sizeof(D3DMATRIX), 0xff);
		FillMemory(&g_vpP, sizeof(g_vpP), 0xff);
		return;
	}
}

void InstallTraceTaps(IDirect3DDevice8* p_dev)
{
	g_dev = p_dev;
	for (int i = 0; i < 256; i++)
		g_rs[i] = UNSEEN;
	for (int s = 0; s < 4; s++)
		for (int i = 0; i < 32; i++)
			g_ts[s][i] = UNSEEN;
	PatchVtableSlot(p_dev, 36, (void*) TapClear, (void**) &g_rClear);
	PatchVtableSlot(p_dev, 37, (void*) TapSetXf, (void**) &g_rSetXf);
	PatchVtableSlot(p_dev, 40, (void*) TapSetVp, (void**) &g_rSetVp);
	PatchVtableSlot(p_dev, 42, (void*) TapSetMat, (void**) &g_rSetMat);
	PatchVtableSlot(p_dev, 44, (void*) TapSetLight, (void**) &g_rSetLight);
	PatchVtableSlot(p_dev, 46, (void*) TapLightOn, (void**) &g_rLightOn);
	PatchVtableSlot(p_dev, 50, (void*) TapSetRS, (void**) &g_rSetRS);
	PatchVtableSlot(p_dev, 61, (void*) TapSetTex, (void**) &g_rSetTex);
	PatchVtableSlot(p_dev, 63, (void*) TapSetTSS, (void**) &g_rSetTSS);
	PatchVtableSlot(p_dev, 70, (void*) TapDP, (void**) &g_rDP);
	PatchVtableSlot(p_dev, 71, (void*) TapDIP, (void**) &g_rDIP);
	PatchVtableSlot(p_dev, 72, (void*) TapDPUP, (void**) &g_rDPUP);
	PatchVtableSlot(p_dev, 73, (void*) TapDIPUP, (void**) &g_rDIPUP);
	PatchVtableSlot(p_dev, 76, (void*) TapSetVS, (void**) &g_rSetVS);
	PatchVtableSlot(p_dev, 83, (void*) TapSetSS, (void**) &g_rSetSS);
	PatchVtableSlot(p_dev, 85, (void*) TapSetIdx, (void**) &g_rSetIdx);
	Log("TRACE device %08x tapped", (DWORD) p_dev);
}

HRESULT STDMETHODCALLTYPE TapReset8(IDirect3DDevice8* p_this, D3DPRESENT_PARAMETERS* p_pp)
{
	if (p_pp && p_pp->MultiSampleType == D3DMULTISAMPLE_NONE)
		p_pp->Flags |= D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
	return g_realReset8(p_this, p_pp);
}

HRESULT STDMETHODCALLTYPE TapCreateDevice8(IDirect3D8* p_this, UINT p_adapter, D3DDEVTYPE p_type, HWND p_wnd,
	DWORD p_flags, D3DPRESENT_PARAMETERS* p_pp, IDirect3DDevice8** p_dev)
{
	if (p_pp && p_pp->MultiSampleType == D3DMULTISAMPLE_NONE)
		p_pp->Flags |= D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
	HRESULT hr = g_realCreateDevice8(p_this, p_adapter, p_type, p_wnd, p_flags, p_pp, p_dev);
	if (SUCCEEDED(hr) && p_dev && *p_dev && g_d3dCapture[0] && !g_headless)
		NdCaptureDevice(*p_dev);
	if (SUCCEEDED(hr) && p_dev && *p_dev) { // IDirect3DDevice8 slot 14 = Reset, 15 = Present
		PatchVtableSlot(*p_dev, 14, (void*) TapReset8, (void**) &g_realReset8);
		PatchVtableSlot(*p_dev, 15, (void*) TapPresent8, (void**) &g_realPresent8);
		if (g_trEnabled || g_sceneDraws || g_drawOut != INVALID_HANDLE_VALUE) // (draw counting for LR2HOOK_SCENE_DRAWS uses the same taps)
			InstallTraceTaps(*p_dev);
	}
	unsigned short fpucw;
	__asm fnstcw fpucw
	Log("SHOTS CreateDevice -> %08x, back buffer %ux%u format %d, Present tapped; flags %08x, FPU cw %04x after", hr,
		p_pp ? p_pp->BackBufferWidth : 0, p_pp ? p_pp->BackBufferHeight : 0, p_pp ? p_pp->BackBufferFormat : 0, p_flags,
		fpucw);
	return hr;
}

// (nd1) What the real runtime reports, logged on every launch: with the display asleep cDisplay::Init finds no
// usable adapter (EnumAdapters keeps none) and the game quits with exit 0 after ~1.5 s; this line says which query
// failed (adapter count 0, or GetDeviceCaps / GetAdapterIdentifier failing).
void LogAdapters(IDirect3D8* p_d3d)
{
	if (!p_d3d) {
		Log("D3D8  Direct3DCreate8 returned 0");
		return;
	}
	UINT n = p_d3d->GetAdapterCount();
	Log("D3D8  real runtime: %u adapters", n);
	for (UINT a = 0; a < n && a < 4; a++) {
		D3DCAPS8 caps;
		D3DADAPTER_IDENTIFIER8 id;
		ZeroMemory(&caps, sizeof(caps));
		ZeroMemory(&id, sizeof(id));
		HRESULT hc = p_d3d->GetDeviceCaps(a, D3DDEVTYPE_HAL, &caps);
		HRESULT hi = p_d3d->GetAdapterIdentifier(a, D3DENUM_NO_WHQL_LEVEL, &id);
		D3DDISPLAYMODE m;
		ZeroMemory(&m, sizeof(m));
		HRESULT hm = p_d3d->GetAdapterDisplayMode(a, &m);
		id.Description[63] = 0;
		Log("D3D8  adapter %u: GetDeviceCaps(HAL) %08lx DevCaps %08lx, GetAdapterIdentifier %08lx \"%s\", display mode "
			"%08lx %ux%u fmt %d, %u modes", a, hc, caps.DevCaps, hi, id.Description, hm, m.Width, m.Height, m.Format,
			p_d3d->GetAdapterModeCount(a));
	}
}

IDirect3D8* WINAPI TapDirect3DCreate8(UINT p_version)
{
	IDirect3D8* d3d;
	if (g_headless) {
		d3d = NdCreate(g_d3dData, Log);
		if (!d3d)
			Log("ND    headless mode without a capture: Direct3DCreate8 returns 0 (the game quits)");
	}
	else {
		tDirect3DCreate8 real = (tDirect3DCreate8) GetProcAddress(LoadLibraryA("d3d8.dll"), "Direct3DCreate8");
		d3d = real(p_version);
		LogAdapters(d3d);
		if (d3d && g_d3dCapture[0])
			NdCaptureD3D(d3d, g_d3dCapture, Log);
	}
	if (d3d && g_d3dTaps) // IDirect3D8 slot 15 = CreateDevice
		PatchVtableSlot(d3d, 15, (void*) TapCreateDevice8, (void**) &g_realCreateDevice8);
	return d3d;
}

// (rt3) CreateFileA tap. The game opens its music streams (game data\music\menu.1 ...) read-only but with share
// mode 0; a second instance started at the same moment then fails to open the menu music and sits on black frames
// with no draw call for good (seen as "the zero-hook reference never reaches the menu" under parallel launches).
// Read-only opens get FILE_SHARE_READ (no effect on a single instance; nothing is written). Failures are logged.
HANDLE WINAPI TapCreateFileA(LPCSTR p_name, DWORD p_access, DWORD p_share, LPSECURITY_ATTRIBUTES p_sa, DWORD p_disp,
	DWORD p_flags, HANDLE p_template)
{
	typedef HANDLE(WINAPI * tCreateFileA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
	static tCreateFileA real = 0;
	if (!real)
		real = (tCreateFileA) GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateFileA");
	if (!(p_access & (GENERIC_WRITE | GENERIC_ALL)) && p_disp == OPEN_EXISTING)
		p_share |= FILE_SHARE_READ;
	HANDLE h = real(p_name, p_access, p_share, p_sa, p_disp, p_flags, p_template);
	if (h == INVALID_HANDLE_VALUE) {
		DWORD err = GetLastError();
		Log("FILE  CreateFileA(\"%s\", access %08lx, share %lx, disp %lu) failed: error %lu", p_name ? p_name : "", p_access,
			p_share, p_disp, err);
		SetLastError(err);
	}
	return h;
}

// (rt10) LR2HOOK_DOCS=<dir>: the game's "My Documents" (SHGetFolderPathA, CSIDL_PERSONAL; it appends
// \Games\LEGO Racers 2\Saved Games\ for GameSave and LR2.cfg) is that directory instead. tools/rt.py fills it per
// launch from a save fixture (LR2_SAVES), so a scenario can start from a saved game, every launch reads the same
// bytes, and a save the game writes lands in the run directory, never in the user's documents.
// Our source (gamemgr.cpp 0x40a7d0) imports it from SHFOLDER.dll like the original (lay12: import library built
// from cmake/shfolder/), so lr2hook.dll's own import slot is patched too. Older builds resolved it with
// GetProcAddress, so GetProcAddress stays tapped, in the game image and in lr2hook.dll, for that one name.
char g_docsDir[MAX_PATH] = "";
typedef FARPROC(WINAPI* tGetProcAddress)(HMODULE, LPCSTR);
tGetProcAddress g_realGetProcAddress = 0;

HRESULT WINAPI TapSHGetFolderPathA(HWND p_wnd, int p_csidl, HANDLE p_token, DWORD p_flags, LPSTR p_path);

FARPROC WINAPI TapGetProcAddress(HMODULE p_module, LPCSTR p_name)
{
	if (g_docsDir[0] && HIWORD((DWORD) p_name) && StrEqI(p_name, "SHGetFolderPathA")) {
		Log("DOCS  GetProcAddress(SHGetFolderPathA) -> tap");
		return (FARPROC) TapSHGetFolderPathA;
	}
	return g_realGetProcAddress(p_module, p_name);
}

HRESULT WINAPI TapSHGetFolderPathA(HWND p_wnd, int p_csidl, HANDLE p_token, DWORD p_flags, LPSTR p_path)
{
	typedef HRESULT(WINAPI * tSHGFPA)(HWND, int, HANDLE, DWORD, LPSTR);
	static tSHGFPA real = 0;
	if (g_docsDir[0] && (p_csidl & 0xff) == 5) { // CSIDL_PERSONAL (+ CSIDL_FLAG_CREATE)
		lstrcpynA(p_path, g_docsDir, MAX_PATH);
		static int s_logged = 0;
		if (s_logged++ < 4)
			Log("DOCS  SHGetFolderPathA(csidl %x) -> %s", p_csidl, g_docsDir);
		return 0;
	}
	if (!real)
		real = (tSHGFPA) g_realGetProcAddress(LoadLibraryA("shfolder.dll"), "SHGetFolderPathA");
	return real ? real(p_wnd, p_csidl, p_token, p_flags, p_path) : E_FAIL;
}

int InstallShotTaps()
{
	PatchIat((char*) 0x400000, "kernel32.dll", "CreateFileA", (void*) TapCreateFileA);
	PatchIat(g_base, "kernel32.dll", "CreateFileA", (void*) TapCreateFileA);
	if (GetEnvironmentVariableA("LR2HOOK_DOCS", g_docsDir, sizeof(g_docsDir))) {
		// the game imports it from SHFOLDER.dll (the redistributable wrapper); shell32 too, in case a build links that
		g_realGetProcAddress = (tGetProcAddress) GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetProcAddress");
		int n = PatchIat((char*) 0x400000, "shfolder.dll", "SHGetFolderPathA", (void*) TapSHGetFolderPathA)
			+ PatchIat((char*) 0x400000, "shell32.dll", "SHGetFolderPathA", (void*) TapSHGetFolderPathA)
			+ PatchIat(g_base, "shfolder.dll", "SHGetFolderPathA", (void*) TapSHGetFolderPathA);
		int g = PatchIat((char*) 0x400000, "kernel32.dll", "GetProcAddress", (void*) TapGetProcAddress)
			+ PatchIat(g_base, "kernel32.dll", "GetProcAddress", (void*) TapGetProcAddress);
		Log("DOCS  documents dir %s (%d SHGetFolderPathA + %d GetProcAddress import slots)", g_docsDir, n, g);
		if (!n && !g)
			Log("DOCS  WARNING: nothing patched: the game uses the real documents dir");
	}
	char drawPath[MAX_PATH];
	if (GetEnvironmentVariableA("LR2HOOK_DRAWHASH", drawPath, sizeof(drawPath))) {
		g_drawOut = CreateFileA(drawPath, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
		DrawHashFrame(0); // resets the columns
		SetFilePointer(g_drawOut, 0, 0, FILE_BEGIN);
		SetEndOfFile(g_drawOut);
	}
	bool shots = ParseShots();
	bool trace = ParseTrace();
	if (ParseFrameDump())
		g_d3dTaps = true;
	if (shots || trace) {
		g_d3dTaps = true;
		char buf[16];
		if (GetEnvironmentVariableA("LR2HOOK_SCENE_DRAWS", buf, sizeof(buf))) {
			g_sceneDraws = ParseMs(buf) / 1000;
			Log("SCENE capture times count from the first frame with >= %lu draw calls", g_sceneDraws);
		}
	}
	// (nd1) headless / capture; the Direct3DCreate8 import is tapped on every launch (LogAdapters), its CreateDevice
	// only when g_d3dTaps
	char hl[8];
	g_headless = GetEnvironmentVariableA("LR2HOOK_HEADLESS", hl, sizeof(hl)) && hl[0] == '1';
	GetEnvironmentVariableA("LR2HOOK_D3DDATA", g_d3dData, sizeof(g_d3dData));
	GetEnvironmentVariableA("LR2HOOK_D3DCAPTURE", g_d3dCapture, sizeof(g_d3dCapture));
	if (g_headless || g_d3dCapture[0])
		g_d3dTaps = true;
	if (g_headless)
		Log("ND    headless: null Direct3D 8 from %s", g_d3dData);
	return PatchIat((char*) 0x400000, "d3d8.dll", "Direct3DCreate8", (void*) TapDirect3DCreate8)
		+ PatchIat(g_base, "d3d8.dll", "Direct3DCreate8", (void*) TapDirect3DCreate8);
}

// Replaces the game's CRT _amsg_exit (0x51a443): a CRT runtime error R60nn. The original then exits
// through a path that re-runs the C++ initialisers (seen as 3x hit counts and a factory-list overflow),
// so the harness logs the number and terminates cleanly with 0xE2000000 | nn.
void __cdecl TapAmsgExit(int p_rterr)
{
	Log("CRTERR runtime error R60%02d (_amsg_exit): terminating with %08x", p_rterr, 0xe2000000 | p_rterr);
	if (g_rt) {
		lstrcpynA(g_rt->lastMsgBox, "CRT runtime error (_amsg_exit)", RT_MSG_LEN);
		g_rt->exitCode = 0xe2000000 | p_rterr;
	}
	if (g_log != INVALID_HANDLE_VALUE)
		FlushFileBuffers(g_log);
	TerminateProcess(GetCurrentProcess(), 0xe2000000 | p_rterr);
}

// Replaces the game's 0x4ab310 (debug-file writer: message, fatal flag).
void __cdecl TapDebugWrite(const char* p_msg, int p_fatal)
{
	if (g_rt) {
		DWORD n = InterlockedIncrement((LONG*) &g_rt->nMsg) - 1;
		lstrcpynA(g_rt->msg[n % RT_MAX_MSG], p_msg ? p_msg : "", RT_MSG_LEN);
	}
	Log("%s %s", p_fatal ? "FATAL" : "DBG  ", p_msg ? p_msg : "");
	if (p_fatal && g_log != INVALID_HANDLE_VALUE)
		FlushFileBuffers(g_log);
}

// Points an IAT entry of p_image (import p_func from p_dll) at p_new. Returns the number patched.
int PatchIat(char* p_image, const char* p_dll, const char* p_func, void* p_new, WORD p_ordinal)
{
	IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) (p_image + ((IMAGE_DOS_HEADER*) p_image)->e_lfanew);
	IMAGE_DATA_DIRECTORY* dd = &nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
	if (!dd->VirtualAddress)
		return 0;
	int n = 0;
	for (IMAGE_IMPORT_DESCRIPTOR* d = (IMAGE_IMPORT_DESCRIPTOR*) (p_image + dd->VirtualAddress); d->Name; d++) {
		if (!StrEqI(p_image + d->Name, p_dll) || !d->OriginalFirstThunk)
			continue;
		IMAGE_THUNK_DATA* names = (IMAGE_THUNK_DATA*) (p_image + (DWORD) d->OriginalFirstThunk);
		IMAGE_THUNK_DATA* iat = (IMAGE_THUNK_DATA*) (p_image + d->FirstThunk);
		for (; names->u1.AddressOfData; names++, iat++) {
			bool match;
			if ((DWORD) names->u1.Ordinal & IMAGE_ORDINAL_FLAG)
				match = p_ordinal && IMAGE_ORDINAL(names->u1.Ordinal) == p_ordinal;
			else
				match = StrEqI((const char*) ((IMAGE_IMPORT_BY_NAME*) (p_image + (DWORD) names->u1.AddressOfData))->Name, p_func);
			if (match) {
				DWORD v = (DWORD) p_new;
				if (WriteBytes(&iat->u1.Function, &v, 4))
					n++;
			}
		}
	}
	return n;
}

// --- game clock: LR2HOOK_SPEED=<x> (e.g. 8 or 0.5) runs the game's clocks x times faster than wall time;
// LR2HOOK_FIXEDSTEP=<us> makes them a deterministic fake clock instead: +<us> per presented frame, +1 us per read
// on the main thread (so busy-wait loops end), Sleep(n) on the main thread advances it by n ms (and sleeps 0).
// Tapped in the game's and our IATs: QueryPerformanceCounter, timeGetTime, GetTickCount, Sleep, timeSetEvent.
// Our own GetTickCount calls go through the tap too, so scripted key times and shot times are game time.
int g_speedMilli = 1000;   // speed x 1000
DWORD g_fixedStep = 0;     // us per frame, 0 = off
DWORD g_mainThread = 0;
LONGLONG g_qpcFreq = 1, g_qpcBase = 0, g_fakeUs = 0;
DWORD g_readsInFrame = 0;
DWORD g_clockReads = 0, g_busyReads = 0, g_sleeps = 0, g_sleepMs = 0; // fixed-step diagnostics (CLOCK log lines)
void RunSyncTimers();
extern bool g_syncTimersOn;
DWORD g_msBase = 0;

typedef BOOL(WINAPI* tQPC)(LARGE_INTEGER*);
typedef DWORD(WINAPI* tTicks)(void);
typedef void(WINAPI* tSleep)(DWORD);
typedef UINT(WINAPI* tTimeSetEvent)(UINT, UINT, LPTIMECALLBACK, DWORD, UINT);
tQPC g_realQpc = 0;
tTicks g_realTgt = 0, g_realGtc = 0;
tSleep g_realSleep = 0;
tTimeSetEvent g_realTse = 0;

// Fake microseconds since the clock taps went in.
LONGLONG ClockUs()
{
	if (g_fixedStep) {
		// main thread only: deterministic sequence. The first 4096 reads of a frame see the frame's time (so
		// the code may read the clock a different number of times without changing what it computes, rt4);
		// after that +1 us per read so busy-wait loops end.
		if (GetCurrentThreadId() == g_mainThread) {
			g_clockReads++;
			if (++g_readsInFrame > 4096) {
				g_busyReads++;
				return ++g_fakeUs;
			}
		}
		return g_fakeUs;
	}
	LARGE_INTEGER q;
	g_realQpc(&q);
	return (q.QuadPart - g_qpcBase) * 1000000 / g_qpcFreq * g_speedMilli / 1000;
}

BOOL WINAPI TapQpc(LARGE_INTEGER* p_out)
{
	p_out->QuadPart = g_qpcBase + ClockUs() * g_qpcFreq / 1000000;
	return TRUE;
}

DWORD WINAPI TapTimeGetTime()
{
	return g_msBase + (DWORD) (ClockUs() / 1000);
}

void WINAPI TapSleep(DWORD p_ms)
{
	if (g_fixedStep) {
		if (GetCurrentThreadId() == g_mainThread) {
			g_fakeUs += (LONGLONG) p_ms * 1000;
			g_sleeps++;
			g_sleepMs += p_ms;
			p_ms = 0;
			if (g_syncTimersOn)
				RunSyncTimers(); // a main-thread wait for the poll (start-up) must see it run
		}
	}
	else if (p_ms != INFINITE && p_ms)
		p_ms = (DWORD) ((LONGLONG) p_ms * 1000 / g_speedMilli);
	g_realSleep(p_ms);
}

// Fixed step (rt4): multimedia timers (the controller poll, PollInputTimerProc) do not get a thread of their own;
// their callbacks run on the main thread from the Present tap, once per period of fake time that elapsed.
// Input is then sampled at the same game frames on every run. LR2HOOK_SYNCTIMERS=0 keeps real timers.
struct sSyncTimer {
	LPTIMECALLBACK cb;
	DWORD user, periodUs, flags;
	LONGLONG next;
	bool live;
};
sSyncTimer g_syncTimers[8];
bool g_syncTimersOn = false;

UINT WINAPI TapTimeKillEvent(UINT p_id)
{
	if (p_id >= 0x7f000001 && p_id <= 0x7f000008) {
		g_syncTimers[p_id - 0x7f000001].live = false;
		return 0;
	}
	typedef UINT(WINAPI * tTke)(UINT);
	static tTke real = 0;
	if (!real)
		real = (tTke) GetProcAddress(LoadLibraryA("winmm.dll"), "timeKillEvent");
	return real(p_id);
}

void RunSyncTimers()
{
	static bool s_in = false; // a callback that sleeps must not re-enter
	if (s_in)
		return;
	s_in = true;
	for (int i = 0; i < 8; i++) {
		sSyncTimer* t = &g_syncTimers[i];
		for (int n = 0; t->live && g_fakeUs >= t->next && n < 16; n++) {
			t->next += t->periodUs;
			if (!(t->flags & TIME_PERIODIC))
				t->live = false;
			t->cb(0x7f000001 + i, 0, t->user, 0, 0);
		}
		if (t->live && g_fakeUs >= t->next) // more than 16 periods behind: drop them
			t->next = g_fakeUs + t->periodUs;
	}
	s_in = false;
}

// After a movie took its time back: a timer started or run during it would wait for that time to come again.
void RebaseSyncTimers()
{
	for (int i = 0; i < 8; i++) {
		sSyncTimer* t = &g_syncTimers[i];
		if (t->live && t->next > g_fakeUs + t->periodUs)
			t->next = g_fakeUs + t->periodUs;
	}
}

UINT WINAPI TapTimeSetEvent(UINT p_delay, UINT p_res, LPTIMECALLBACK p_cb, DWORD p_user, UINT p_flags)
{
	if (g_syncTimersOn && !(p_flags & TIME_CALLBACK_EVENT_SET) && !(p_flags & TIME_CALLBACK_EVENT_PULSE)) {
		for (int i = 0; i < 8; i++)
			if (!g_syncTimers[i].live) {
				sSyncTimer* t = &g_syncTimers[i];
				t->cb = p_cb;
				t->user = p_user;
				t->periodUs = (p_delay ? p_delay : 1) * 1000;
				t->flags = p_flags;
				t->next = g_fakeUs + t->periodUs;
				t->live = true;
				Log("CLOCK timeSetEvent(%u ms, flags %x) runs on the main thread (sync timer %d)", p_delay, p_flags, i);
				return 0x7f000001 + i;
			}
	}
	if (!g_fixedStep && g_speedMilli > 1000) {
		p_delay = (UINT) ((LONGLONG) p_delay * 1000 / g_speedMilli);
		if (p_delay < 1)
			p_delay = 1;
	}
	return g_realTse(p_delay, p_res, p_cb, p_user, p_flags);
}

// Called once per presented frame (Present tap).
void ClockFrame()
{
	if (g_fixedStep) {
		g_fakeUs += g_fixedStep;
		g_readsInFrame = 0;
		static DWORD s_frames = 0;
		s_frames++;
		if (s_frames <= 64 || !(s_frames % 250))
			Log("CLOCK frame %lu fake %lu us, reads %lu (busy %lu), sleeps %lu (%lu ms)", s_frames, (DWORD) g_fakeUs,
				g_clockReads, g_busyReads, g_sleeps, g_sleepMs);
		if (g_syncTimersOn)
			RunSyncTimers();
	}
}

// --- the portable build's platform layer (platform/Platform.h): its clock, timers and window state are replaced at their entry
// points, given in LR2TAP_SYMS as p_<name>. SDL is linked into that exe and keeps the real clock: the import slots, which
// it shares with the game, stay as they are, so that its own reads never count as the game's.
struct sPlatformTap {
	const char* name;
	DWORD at; // 0 = not given
	void* to;
};

LONGLONG ClockUs();

unsigned int PlatformMs()
{
	return TapTimeGetTime();
}

unsigned __int64 PlatformCounter() // the same 1 GHz counter as FakeTsc
{
	return (unsigned __int64) ClockUs() * 1000;
}

// The original's timer measures its counter for a quarter of a second when it is built; the measured frequency (a few
// millionths too high on this clock) and the time that passes are in every frame time after it. Ours just asks for the
// frequency, so it gets the original's: the same reads in the same order (cMDTimer's constructor, 0x4b29b0).
unsigned __int64 PlatformFrequency()
{
	static unsigned __int64 s_measured = 0;
	if (!s_measured) {
		LARGE_INTEGER freq, a, b;
		QueryPerformanceFrequency(&freq);
		TapQpc(&a);
		do {
			TapQpc(&b);
		} while (b.QuadPart == a.QuadPart);
		unsigned __int64 start = PlatformCounter();
		LONGLONG end = b.QuadPart + freq.QuadPart / 4;
		while (a.QuadPart < end)
			TapQpc(&a);
		s_measured = (PlatformCounter() - start) * 4;
		PlatformCounter(); // its processor speed test: a start and a stop
		PlatformCounter();
	}
	return s_measured;
}

void PlatformDelay(unsigned int p_ms)
{
	TapSleep(p_ms);
}

void CALLBACK PlatformTimerThunk(UINT, UINT, DWORD p_user, DWORD, DWORD)
{
	void** t = (void**) p_user;
	((void (*)(void*)) t[0])(t[1]);
}

int PlatformAddTimer(unsigned int p_ms, void (*p_callback)(void*), void* p_user)
{
	static void* s_timers[16][2];
	static int s_n = 0;
	if (s_n == 16)
		return 0;
	s_timers[s_n][0] = (void*) p_callback;
	s_timers[s_n][1] = p_user;
	return (int) TapTimeSetEvent(p_ms, 0, PlatformTimerThunk, (DWORD) s_timers[s_n++], TIME_PERIODIC);
}

void PlatformRemoveTimer(int p_id)
{
	TapTimeKillEvent((UINT) p_id);
}

int PlatformWindowVisible() // see TapGetActiveWindow
{
	return 1;
}

// The platform layer's input functions: the script, as TapGetDeviceState and TapGetAsyncKeyState give the original.
void PlatformReadKeyboard(unsigned char* p_keys)
{
	for (int i = 0; i < 256; i++)
		p_keys[i] = 0;
	for (int k = 0; k < g_nKeys; k++)
		if (ScriptedDown(-1, g_keys[k].dik, 0))
			p_keys[g_keys[k].dik] = 0x80;
	if (g_autoKeys & 1) p_keys[0xc8] = 0x80;
	if (g_autoKeys & 2) p_keys[0xcb] = 0x80;
	if (g_autoKeys & 4) p_keys[0xcd] = 0x80;
	if (g_autoKeys & 8) p_keys[0xd0] = 0x80;
}

void PlatformReadMouse(void* p_mouse) // Platform::sMouse, 16 bytes
{
	for (int i = 0; i < 4; i++)
		((DWORD*) p_mouse)[i] = 0;
}

int PlatformKeyHit(int p_key) // Platform::eKey_Escape or eKey_F10
{
	return TapGetAsyncKeyState(p_key == 0x01 ? VK_ESCAPE : p_key == 0x44 ? VK_F10 : 0) & 1;
}

int PlatformGamepadCount()
{
	return 0;
}

// My Documents: LR2HOOK_DOCS, as TapSHGetFolderPathA gives the original (InstallDocsTap).
HRESULT WINAPI TapSHGetFolderPathA(HWND p_wnd, int p_csidl, HANDLE p_token, DWORD p_flags, LPSTR p_path);
// Ours asks the platform layer for the sound device: give it the null one, like the original's DirectSoundCreate8.
HRESULT PlatformSoundCreate(IDirectSound8** p_out) { return NdDirectSoundCreate8(0, p_out, 0); }

void PlatformUserPath(char* p_out, int p_size)
{
	TapSHGetFolderPathA(0, 5 /* CSIDL_PERSONAL */, 0, 0, p_out);
}

const int c_clockTaps = 7, c_inputTaps = 4;
sPlatformTap g_platformTaps[c_clockTaps + c_inputTaps + 3] = {{"p_ms", 0, (void*) PlatformMs}, {"p_counter", 0, (void*) PlatformCounter},
	{"p_frequency", 0, (void*) PlatformFrequency}, {"p_delay", 0, (void*) PlatformDelay},
	{"p_addtimer", 0, (void*) PlatformAddTimer}, {"p_removetimer", 0, (void*) PlatformRemoveTimer},
	{"p_visible", 0, (void*) PlatformWindowVisible}, {"p_keys", 0, (void*) PlatformReadKeyboard},
	{"p_mouse", 0, (void*) PlatformReadMouse}, {"p_keyhit", 0, (void*) PlatformKeyHit},
	{"p_padcount", 0, (void*) PlatformGamepadCount}, {"p_userpath", 0, (void*) PlatformUserPath}, {"p_sound", 0, (void*) PlatformSoundCreate},
	{"p_frame", 0, (void*) PlatformFrameBoundary}};
bool g_platformClock = false;

int InstallPlatformClock()
{
	int n = 0;
	if (!g_fixedStep)
		return 0;
	for (int i = 0; i < c_clockTaps; i++)
		if (g_platformTaps[i].at && WriteJmp(g_platformTaps[i].at, (DWORD) g_platformTaps[i].to))
			n++;
	sPlatformTap* frame = &g_platformTaps[c_clockTaps + c_inputTaps + 2];
	if (frame->at && !WriteJmp(frame->at, (DWORD) frame->to))
		Log("CLOCK platform layer: the frame boundary was not replaced");
	g_platformClock = n == 7;
	if (n)
		Log("CLOCK platform layer: %d of 7 functions replaced%s", n, n == 7 ? "" : ": WARNING, the clock is mixed");
	return n;
}

// Scripted and fixed-step runs: call after ParseKeys().
int InstallPlatformInput()
{
	int n = 0;
	if (!g_nKeys && !g_fixedStep)
		return 0;
	for (int i = c_clockTaps; i < c_clockTaps + c_inputTaps; i++)
		if (g_platformTaps[i].at && WriteJmp(g_platformTaps[i].at, (DWORD) g_platformTaps[i].to))
			n++;
	if (n)
		Log("KEYS  platform layer: %d of 4 input functions replaced%s", n, n == c_inputTaps ? "" : ": WARNING");
	return n;
}

// The portable build asks the layer for the documents directory: call after LR2HOOK_DOCS has been read.
int InstallPlatformDocs()
{
	sPlatformTap* docs = &g_platformTaps[c_clockTaps + c_inputTaps];
	if (!g_docsDir[0] || !docs->at || !WriteJmp(docs->at, (DWORD) docs->to))
		return 0;
	Log("DOCS  platform layer: UserPath replaced");
	return 1;
}

// "8" -> 8000, "0.5" -> 500
int ParseMilli(const char* p)
{
	return (int) ParseMs(p);
}

int InstallClock(char* p_game)
{
	char buf[32];
	if (GetEnvironmentVariableA("LR2HOOK_FIXEDSTEP", buf, sizeof(buf)))
		g_fixedStep = (DWORD) ParseMilli(buf) / 1000;
	if (GetEnvironmentVariableA("LR2HOOK_SPEED", buf, sizeof(buf)))
		g_speedMilli = ParseMilli(buf);
	if (g_speedMilli < 10)
		g_speedMilli = 10;
	if (!g_fixedStep && g_speedMilli == 1000)
		return 0;
	HMODULE k32 = GetModuleHandleA("kernel32.dll"), mm = LoadLibraryA("winmm.dll");
	g_realQpc = (tQPC) GetProcAddress(k32, "QueryPerformanceCounter");
	g_realGtc = (tTicks) GetProcAddress(k32, "GetTickCount");
	g_realSleep = (tSleep) GetProcAddress(k32, "Sleep");
	g_realTgt = (tTicks) GetProcAddress(mm, "timeGetTime");
	g_realTse = (tTimeSetEvent) GetProcAddress(mm, "timeSetEvent");
	LARGE_INTEGER f, q;
	QueryPerformanceFrequency(&f);
	g_realQpc(&q);
	g_qpcFreq = f.QuadPart ? f.QuadPart : 1;
	g_qpcBase = q.QuadPart;
	g_msBase = g_realTgt();
	if (g_fixedStep) { // rt4: the same absolute clock values on every run (time-seeded state)
		g_qpcBase = (LONGLONG) 1000 * g_qpcFreq;
		g_msBase = 1000000;
	}
	g_mainThread = GetCurrentThreadId();
	int n = 0;
	n += InstallPlatformClock();
	char* images[2] = {p_game, g_base};
	for (int i = g_platformClock ? 1 : 0; i < 2; i++) {
		n += PatchIat(images[i], "kernel32.dll", "QueryPerformanceCounter", (void*) TapQpc);
		n += PatchIat(images[i], "kernel32.dll", "GetTickCount", (void*) TapTimeGetTime);
		n += PatchIat(images[i], "kernel32.dll", "Sleep", (void*) TapSleep);
		n += PatchIat(images[i], "winmm.dll", "timeGetTime", (void*) TapTimeGetTime);
		n += PatchIat(images[i], "winmm.dll", "timeSetEvent", (void*) TapTimeSetEvent);
		n += PatchIat(images[i], "winmm.dll", "timeKillEvent", (void*) TapTimeKillEvent);
	}
	if (g_fixedStep && !(GetEnvironmentVariableA("LR2HOOK_SYNCTIMERS", buf, sizeof(buf)) && buf[0] == '0'))
		g_syncTimersOn = true;
	Log("CLOCK speed x%d/1000, fixed step %lu us per frame, %d import slots", g_speedMilli, g_fixedStep, n);
	return n;
}

typedef PVOID(WINAPI* tAddVeh)(ULONG, LONG(CALLBACK*)(EXCEPTION_POINTERS*));

// --- zeroed game heap (son462), for the object part of the state trace: many members are never written before they
// are compared, and hold what the block held before (stale pointers, which differ with the heap's address). Every
// block of cMemorySystem::InternalMalloc (tap "zalloc") is cleared, in both exes. `check --dirty-heap`: not.
typedef void*(__fastcall* tInternalMalloc)(void* p_this, void* p_edx, DWORD p_size, DWORD p_front);
tInternalMalloc g_internalMalloc = 0;

void* __fastcall TapInternalMalloc(void* p_this, void* p_edx, DWORD p_size, DWORD p_front)
{
	void* p = g_internalMalloc(p_this, p_edx, p_size, p_front);
	if (p)
		for (DWORD i = 0, n = (p_size + 15) / 16 * 4; i < n; i++)
			((volatile DWORD*) p)[i] = 0;
	return p;
}

bool InstallZeroAlloc(DWORD p_at)
{
	// Move the first instructions aside: only register pushes and `mov r32, [esp + n]` begin the function.
	const BYTE* code = (const BYTE*) p_at;
	int n = 0;
	while (n < 5) {
		if ((code[n] & 0xf8) == 0x50)
			n++;
		else if (code[n] == 0x8b && (code[n + 1] & 0xc7) == 0x44 && code[n + 2] == 0x24)
			n += 4;
		else
			return false;
	}
	BYTE* tramp = (BYTE*) VirtualAlloc(0, 64, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
	if (!tramp)
		return false;
	for (int i = 0; i < n; i++)
		tramp[i] = code[i];
	tramp[n] = 0xe9;
	*(DWORD*) (tramp + n + 1) = p_at + n - (DWORD) (tramp + n + 5);
	g_internalMalloc = (tInternalMalloc) tramp;
	return WriteJmp(p_at, (DWORD) TapInternalMalloc);
}

void InstallTaps()
{
	char* game = (char*) 0x400000;
	int n = 0;
	n += PatchIat(game, "kernel32.dll", "SetUnhandledExceptionFilter", (void*) TapSetUnhandledExceptionFilter);
	n += PatchIat(g_base, "kernel32.dll", "SetUnhandledExceptionFilter", (void*) TapSetUnhandledExceptionFilter);
	n += PatchIat(game, "user32.dll", "MessageBoxA", (void*) TapMessageBoxA);
	n += PatchIat(game, "kernel32.dll", "CreateMutexA", (void*) TapCreateMutexA);
	n += PatchIat(g_base, "kernel32.dll", "CreateMutexA", (void*) TapCreateMutexA);
	n += PatchIat(game, "kernel32.dll", "OpenMutexA", (void*) TapOpenMutexA);
	n += PatchIat(g_base, "kernel32.dll", "OpenMutexA", (void*) TapOpenMutexA);
	n += InstallClock(game);
	g_t0 = GetTickCount(); // through the clock tap when one is installed: key and shot times are game time
	ParseKeys();
	n += InstallPlatformInput();
	// GetAsyncKeyState always (without a script it passes the real key through, plus the pending-close ESC)
	n += PatchIat(game, "user32.dll", "GetAsyncKeyState", (void*) TapGetAsyncKeyState);
	n += PatchIat(g_base, "user32.dll", "GetAsyncKeyState", (void*) TapGetAsyncKeyState);
	if (g_nKeys || g_fixedStep) { // (rt8) fixed step without a key script: no input, not the real devices
		n += PatchIat(game, "dinput8.dll", "DirectInput8Create", (void*) TapDirectInput8Create);
		n += PatchIat(g_base, "dinput8.dll", "DirectInput8Create", (void*) TapDirectInput8Create);
	}
	if (g_fixedStep) { // (rt8) the window counts as active: cDisplay::VTable0x00c draws only then
		n += PatchIat(game, "user32.dll", "GetActiveWindow", (void*) TapGetActiveWindow);
		n += PatchIat(g_base, "user32.dll", "GetActiveWindow", (void*) TapGetActiveWindow);
	}
	char soundPath[MAX_PATH];
	if (GetEnvironmentVariableA("LR2HOOK_SOUNDLOG", soundPath, sizeof(soundPath))) { // null DirectSound (queue 24)
		g_soundOut = CreateFileA(soundPath, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
		g_soundStepUs = g_fixedStep;
		int s = PatchIat(game, "dsound.dll", "DirectSoundCreate8", (void*) NdDirectSoundCreate8, 11);
		Log("SOUND null DirectSound, log %s (%d import slots)", soundPath, s);
		sPlatformTap* sound = &g_platformTaps[c_clockTaps + c_inputTaps + 1];
		if (sound->at && WriteJmp(sound->at, (DWORD) sound->to)) {
			Log("SOUND platform layer: SoundCreate replaced");
			n++;
		}
		g_d3dTaps = true; // the Present tap flushes the log
		n += s;
	}
	ParseStateTrace(); // rt4 state trace
	ParseObjects();
	ParseAutosteer();  // rt7
	ParseActions();    // rt10
	char kc[16];
	// (perfA) LR2HOOK_STOPFRAME=N (fixed-step runs, tools/rt.py): the run ends at presented frame N instead of at a
	// wall-clock timeout, so a busy machine makes the run slower but never shorter
	if (g_rt && g_fixedStep && GetEnvironmentVariableA("LR2HOOK_STOPFRAME", kc, sizeof(kc))) {
		g_rt->stopFrame = ParseMs(kc) / 1000;
		Log("STOP  the run ends at frame %lu", g_rt->stopFrame);
	}
	g_activeClock = g_nKeys && GetEnvironmentVariableA("LR2HOOK_KEYCLOCK", kc, sizeof(kc)) && kc[0] == 'a';
	if (g_activeClock)
		Log("KEYS  key times are active time (frames, at most 50 ms each)");
	// the Present tap also drives the fixed-step and the active key clocks
	// (screenshots / draw trace / headless: InstallShotTaps, which also patches the Direct3DCreate8 import)
	if (g_fixedStep || g_activeClock || g_traceOut != INVALID_HANDLE_VALUE)
		g_d3dTaps = true;
	if (GetEnvironmentVariableA("LR2HOOK_MEMDUMP", kc, sizeof(kc)) || GetEnvironmentVariableA("LR2HOOK_WATCH", kc, 0))
		g_d3dTaps = true; // lay9: the dumps and watch counters are taken in the Present tap
	n += PatchIat(g_base, "user32.dll", "MessageBoxA", (void*) TapMessageBoxA);
	n += InstallShotTaps();
	n += InstallPlatformDocs();
	// AddVectoredExceptionHandler is XP+ and not in the VC6 headers.
	tAddVeh add = (tAddVeh) GetProcAddress(GetModuleHandleA("kernel32.dll"), "AddVectoredExceptionHandler");
	if (add)
		add(1, Veh);
	ParseMemObserve(); // lay9: after Veh, so the watch handler is called first
	ParseCalls();
	SetUnhandledExceptionFilter(TopFilter);
	Log("lr2hook: taps: %d import slots patched, vectored handler %s", n, add ? "installed" : "MISSING");
}

// Signature guard for the code-writing taps (hg1, after tm1's cTimer finding): a tap writes a 5-byte jmp, so a wrong
// address (symbols from another link than the exe) corrupts code. Before patching, the target must start with the
// bytes of the function it should be (the original and our matching build agree on them; 0x100 in a mask byte
// position = any byte). On mismatch nothing is patched and one clear line is logged. In the hooked game
// (not LR2_TAPONLY) the hook table may already have put a jmp (E9) at the entry: that is accepted.
bool SigAt(DWORD p_at, const short* p_sig, int p_n, const char* p_what)
{
	const BYTE* p = (const BYTE*) p_at;
	bool ok = p_at && !IsBadReadPtr(p, p_n);
#ifdef __MINGW32__ // clang's code has other bytes; tools/port.py takes the addresses from the map of the exe it launches
	return ok;
#endif
	for (int i = 0; ok && i < p_n; i++)
		if (p_sig[i] < 0x100 && p[i] != (BYTE) p_sig[i])
			ok = false;
#ifndef LR2_TAPONLY
	if (!ok && p_at && !IsBadReadPtr(p, 1) && p[0] == 0xe9)
		ok = true;
#endif
	if (!ok)
		Log("TAP WARNING %s at %08x does not look like the expected function (bytes %02x %02x %02x %02x): stale symbols? "
			"tap NOT installed", p_what, p_at, p_at && !IsBadReadPtr(p, 4) ? p[0] : 0, p_at && !IsBadReadPtr(p, 4) ? p[1] : 0,
			p_at && !IsBadReadPtr(p, 4) ? p[2] : 0, p_at && !IsBadReadPtr(p, 4) ? p[3] : 0);
	return ok;
}

// sub esp,0x18; call ...   (debug-file writer, orig 0x4ab310)
bool LooksLikeDebugWrite(DWORD p_at)
{
	static const short sig[] = {0x83, 0xec, 0x18, 0xe8};
	return SigAt(p_at, sig, 4, "debug writer");
}

// sub esp,0x34c; mov ecx,[esp+0x350]   (movie player, orig 0x499500)
bool LooksLikeMoviePlay(DWORD p_at)
{
	static const short sig[] = {0x81, 0xec, 0x4c, 0x03, 0x00, 0x00, 0x8b, 0x8c, 0x24};
	return SigAt(p_at, sig, 9, "movie player");
}

// cmp dword [mem],1 ; jne +5   (_amsg_exit body, orig 0x51a443)
bool LooksLikeAmsgExit(DWORD p_at)
{
	static const short sig[] = {0x83, 0x3d, 0x100, 0x100, 0x100, 0x100, 0x01, 0x75};
	return SigAt(p_at, sig, 8, "_amsg_exit");
}

DWORD DEBUG_WRITE = 0x4ab310; // standalone tap mode (LR2_TAPONLY): our exe's address, from LR2TAP_SYMS

// --- fast start: LR2HOOK_FASTSTART=1 makes the movie player 0x499500 (FUN_00499500(file, skippable), plays a
// movie through DirectShow and returns 1 when it ends) return 1 at once, at the original address and at our
// copy (our cGmMoviePlayer calls our copy directly). The intro movies then take no time at all.
DWORD MOVIE_PLAY = 0x499500;
DWORD g_moviePlayOurs = 0;

extern DWORD g_fixedStep, g_readsInFrame; // the clock section below
extern LONGLONG g_fakeUs;

int __cdecl TapMovieSkip(const char* p_file, int)
{
	Log("FAST  movie skipped: %s", p_file ? p_file : "?");
	return 1;
}

bool WriteJmp(DWORD p_from, DWORD p_to);

// PORT: fixed step without fast start (the intro scenario): the movies play, but outside the check. The original's
// (DirectShow) runs on the wall clock, ours (pl_mpeg) on the game's, so they present other numbers of frames. While one
// plays, frames are not counted, and a scripted run holds ESC down (the keys' own clock stands too), which ends the
// skippable ones. The fake clock runs (ours needs it to reach the end) and is set back afterwards.
void ResetDrawHash();
void RebaseSyncTimers();

BYTE g_movieCode[5], g_movieJmp[5]; // the movie player's first bytes: its own, and the jump to TapMovieThrough

void PatchMovie(const BYTE* p_bytes)
{
	DWORD old;
	VirtualProtect((void*) MOVIE_PLAY, 5, PAGE_EXECUTE_READWRITE, &old);
	for (int i = 0; i < 5; i++)
		((BYTE*) MOVIE_PLAY)[i] = p_bytes[i];
	FlushInstructionCache(GetCurrentProcess(), (void*) MOVIE_PLAY, 5);
}

int __cdecl TapMovieThrough(const char* p_file, int p_skippable)
{
	PatchMovie(g_movieCode);
	Log("MOVIE start: %s", p_file ? p_file : "?");
	LONGLONG fake = g_fakeUs;
	DWORD reads = g_readsInFrame;
	g_inMovie = g_fixedStep != 0;
	int r = ((int(__cdecl*)(const char*, int)) MOVIE_PLAY)(p_file, p_skippable);
	if (g_inMovie) {
		g_inMovie = false;
		g_fakeUs = fake;
		g_readsInFrame = reads;
		RebaseSyncTimers();
		ResetDrawHash();
	}
	PatchMovie(g_movieJmp);
	return r;
}

void InstallFastStart()
{
	char buf[8];
	if (!GetEnvironmentVariableA("LR2HOOK_FASTSTART", buf, sizeof(buf)) || buf[0] == '0') {
		if (MOVIE_PLAY && (MOVIE_PLAY != 0x499500 || LooksLikeMoviePlay(MOVIE_PLAY))) {
			for (int i = 0; i < 5; i++)
				g_movieCode[i] = ((BYTE*) MOVIE_PLAY)[i];
			if (WriteJmp(MOVIE_PLAY, (DWORD) TapMovieThrough))
				for (int i = 0; i < 5; i++)
					g_movieJmp[i] = ((BYTE*) MOVIE_PLAY)[i];
		}
		return;
	}
	// PORT: an address other than the original's came from our map (LR2TAP_SYMS), for code of its own: no bytes to check.
	bool a = (MOVIE_PLAY != 0x499500 || LooksLikeMoviePlay(MOVIE_PLAY)) && WriteJmp(MOVIE_PLAY, (DWORD) TapMovieSkip);
	bool b = g_moviePlayOurs && LooksLikeMoviePlay(g_moviePlayOurs) && WriteJmp(g_moviePlayOurs, (DWORD) TapMovieSkip);
	Log("lr2hook: fast start: movie player skipped (original %s, ours %s)", a ? "ok" : "FAILED", b ? "ok" : "-");
}

// --- fake time-stamp counter (rt4). The game clock is cTimer (timer.cpp), which reads RDTSC directly
// (0x4b2b90 push a start mark, 0x4b2bc0 pop it and return the ticks since, 0x4b2c00 read the counter); only its
// calibration uses QueryPerformanceCounter. With LR2HOOK_FIXEDSTEP the three are replaced (at the original
// address and at our copy, our code calls its copies directly) by versions that read the fake clock as a
// 1 GHz counter, so the game's frame time is exactly the fixed step.
const DWORD TSC_PUSH = 0x4b2b90, TSC_POP = 0x4b2bc0, TSC_READ = 0x4b2c00;
DWORD c_fixedAt[3] = {TSC_PUSH, TSC_POP, TSC_READ};
DWORD g_tscOurs[3] = {0, 0, 0};

LONGLONG ClockUs();

__int64 FakeTsc()
{
	return (__int64) ClockUs() * 1000;
}

// thiscall without stack arguments == fastcall with `this` in ecx; edx:eax return in both.
void __fastcall FakeTscPush(char* p_this)
{
	int depth = (*(int*) (p_this + 4))++;
	*(__int64*) (p_this + 8 + depth * 8) = FakeTsc();
}

__int64 __fastcall FakeTscPop(char* p_this)
{
	int depth = --(*(int*) (p_this + 4));
	return FakeTsc() - *(__int64*) (p_this + 8 + depth * 8);
}

__int64 __fastcall FakeTscRead(char*)
{
	return FakeTsc();
}

// All three cTimer entry points read RDTSC (0f 31) within their first 0x14 bytes. A wrong address would get a jmp
// written into the middle of other code: tm1 (2026-11-17) traced a standalone crash "in cTimer::VTable0x00" to
// lr2tap.syms 0x10 below the real functions (the pop's jmp landed inside the push). Refuse such an address.
bool LooksLikeTscRead(DWORD p_at)
{
	const BYTE* p = (const BYTE*) p_at;
	int range = 0x14;
#ifdef __MINGW32__
	range = 0x40;
#endif
	if (IsBadReadPtr(p, range + 1))
		return false;
	for (int b = 0; b < range; b++)
		if (p[b] == 0x0f && p[b + 1] == 0x31)
			return true;
	return false;
}

bool WriteTscJmp(DWORD p_from, DWORD p_to)
{
	if (!LooksLikeTscRead(p_from)) {
		Log("CLOCK WARNING no rdtsc at %08x: stale symbols? not patched (that read stays real)", p_from);
		return false;
	}
	return WriteJmp(p_from, p_to);
}

void InstallFakeTsc()
{
	if (!g_fixedStep)
		return;
	DWORD to[3] = {(DWORD) FakeTscPush, (DWORD) FakeTscPop, (DWORD) FakeTscRead};
	int n = 0;
	for (int c = 0; c < 3; c++) // all or nothing: a real push with a fake pop would mix two clocks
		if (!LooksLikeTscRead(c_fixedAt[c]) || (g_tscOurs[c] && !LooksLikeTscRead(g_tscOurs[c]))) {
			Log("CLOCK WARNING entry %d (%08x / %08x) has no rdtsc: stale symbols? fixed-step clock NOT installed", c,
				c_fixedAt[c], g_tscOurs[c]);
			return;
		}
	for (int i = 0; i < 3; i++) {
		n += WriteTscJmp(c_fixedAt[i], to[i]);
		if (g_tscOurs[i])
			n += WriteTscJmp(g_tscOurs[i], to[i]);
	}
	Log("CLOCK cTimer RDTSC reads replaced by the fixed-step clock (%d entry points)", n);
}

struct sCounts {
	int hooked, backToOrig, skipped, relocs, crt, failed;
};

int TryInit(PVFV p_fn, DWORD* p_code, DWORD* p_eip)
{
	__try {
		p_fn();
	}
	__except (*p_code = GetExceptionCode(), *p_eip = ((EXCEPTION_POINTERS*) GetExceptionInformation())->ContextRecord->Eip,
		EXCEPTION_EXECUTE_HANDLER) {
		return 0;
	}
	return 1;
}

void RunInitialisers(PVFV* p_fns, int p_n)
{
	int run = 0, failed = 0;
	for (int i = 0; i < p_n; i++) {
		if (!p_fns[i])
			continue;
		DWORD code = 0, eip = 0;
		if (TryInit(p_fns[i], &code, &eip))
			run++;
		else {
			failed++;
			Log("INIT  static initialiser %08x (rva %08x) faulted: %08x at rva %08x; skipped", (DWORD) p_fns[i],
				(DWORD) p_fns[i] - (DWORD) g_base, code, eip - (DWORD) g_base);
		}
	}
	Log("lr2hook: %d C++ static initialisers run, %d faulted (dead copies only unless the global is a source gap)", run,
		failed);
}

void OpenLog()
{
	char path[MAX_PATH];
	InitializeCriticalSection(&g_logLock);
	ConfigPath("LR2HOOK_LOG", "lr2hook.log", path);
	g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
	Log("lr2hook: dll at 0x%08x", (DWORD) g_base);
}

void Apply()
{
	char path[MAX_PATH];
	CreateShared();

	if (*(WORD*) 0x400000 != 'ZM') {
		Log("lr2hook: no image at 0x400000, nothing patched");
		return;
	}
	TextRange((char*) 0x400000, &g_gameTextLo, &g_gameTextHi);
	TextRange(g_base, &g_dllTextLo, &g_dllTextHi);
	InstallTaps();

	ConfigPath("LR2HOOK_LIST", "lr2hook.txt", path);
	g_list = ReadWholeFile(path);
	Log("lr2hook: list %s%s", path, g_list ? "" : " (missing: every function stays original)");
	ConfigPath("LR2HOOK_TABLE", "lr2hook.tbl", path);
	char* table = ReadWholeFile(path);
	if (!table) {
		Log("lr2hook: table %s missing, nothing patched", path);
		return;
	}
	Log("lr2hook: table %s", path);
	char env[8];
	bool noCopy = GetEnvironmentVariableA("LR2HOOK_NOCOPY", env, sizeof(env)) && env[0] == '1';
	if (noCopy)
		Log("lr2hook: LR2HOOK_NOCOPY=1: only calls entering via the original address are counted");
	g_tramp =(BYTE*) VirtualAlloc(0, RT_MAX_HOOKS * TRAMP_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);

	// The table's checksum line must match this DLL's link timestamp, or every RVA is stale.
	IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) (g_base + ((IMAGE_DOS_HEADER*) g_base)->e_lfanew);
	DWORD stamp = nt->FileHeader.TimeDateStamp;

	sCounts n = {0, 0, 0, 0, 0, 0};
	bool stampOk = false;
	char kind[8], a1[16], a2[16], a3[16], a4[16], unit[MAX_PATH], name[256];
	// Two passes: data references first (R), then code (F/S/C), so nothing jumps into our code
	// before its globals point at the game's.
	for (int pass = 0; pass < 2; pass++) {
		for (const char* p = table; *p; p = NextLine(p)) {
			const char* q = Token(p, kind, sizeof(kind));
			if (kind[0] == '#' || !kind[0])
				continue;
			DWORD v1 = 0, v2 = 0, v3 = 0, v4 = 0;
			q = Token(q, a1, sizeof(a1));
			ParseHex(a1, &v1);
			if (kind[0] == 'T') {
				stampOk = v1 == stamp;
				if (!stampOk) {
					Log("lr2hook: table is for dll timestamp %08x, this dll is %08x: rerun tools/hook_gen.py", v1, stamp);
					return;
				}
				continue;
			}
			if (!stampOk) {
				Log("lr2hook: table has no T line, refusing");
				return;
			}
			if (kind[0] == 'R') {
				// R <site rva> <new absolute value> : rewrite one absolute reference
				if (pass != 0)
					continue;
				q = Token(q, a2, sizeof(a2));
				ParseHex(a2, &v2);
				if (WriteBytes(g_base + v1, &v2, 4)) n.relocs++;
				else n.failed++;
				continue;
			}
			if (pass != 1)
				continue;
			q = Token(q, a2, sizeof(a2));
			q = Token(q, a3, sizeof(a3));
			q = Token(q, a4, sizeof(a4));
			DWORD prologue = 0;
			if (kind[0] == 'F') {
				char a5[16];
				q = Token(q, a5, sizeof(a5));
				ParseHex(a5, &prologue);
			}
			q = Token(q, unit, sizeof(unit));
			Token(q, name, sizeof(name));
			ParseHex(a2, &v2);
			ParseHex(a3, &v3);
			ParseHex(a4, &v4);
			DWORD orig = v1, ours = (DWORD) g_base + v2;
			for (int ti = 0; ti < 3; ti++) // rt4 fixed step: our copies of the replaced functions
				if (orig == c_fixedAt[ti])
					g_tscOurs[ti] = ours;
			if (orig == MOVIE_PLAY)
				g_moviePlayOurs = ours;
			// F <orig> <our rva> <hookable 1/0> <our size> <unit> <name>
			//   hookable && enabled: game -> trampoline -> ours. Otherwise ours -> game (so our callers
			//   and our vtables still reach the original) when our body has room.
			// S <orig> <our rva> 0 <our size> <unit> <name> : stub, library, CRT: ours -> game.
			if (kind[0] == 'F' && v3 && orig != DEBUG_WRITE && Enabled(orig, unit) && g_tramp
				&& g_rt->nHooks < RT_MAX_HOOKS) {
				int slot = g_rt->nHooks;
				g_rt->hooks[slot].orig = orig;
				g_rt->hooks[slot].hits = 0;
				bool ok;
				if (!noCopy && (prologue & 0xff) >= 5 && (prologue & 0xff) <= 16) {
					// count at our own entry (also our code's direct calls): game -> ours,
					// ours -> trampoline (inc; copied prologue; jmp back)
					DWORD t = MakeCopyTrampoline(slot, ours, prologue);
					ok = WriteJmp(orig, ours) && WriteJmp(ours, t);
				}
				else
					ok = WriteJmp(orig, MakeTrampoline(slot, ours));
				if (ok) {
					g_rt->nHooks++;
					n.hooked++;
					Log("HOOK  %08x -> %08x %s %s", orig, ours, unit, name);
				}
				else {
					n.failed++;
					Log("FAIL  %08x %s", orig, name);
				}
				continue;
			}
			if (v4 < 5) {
				n.skipped++;
				continue;
			}
			if (WriteJmp(ours, orig)) {
				if (kind[0] == 'C') n.crt++;
				else n.backToOrig++;
			}
			else {
				n.failed++;
				Log("FAIL  %08x %s", ours, name);
			}
		}
	}
	// The debug-file writer is replaced by the tap (after the table, so it wins over a hook).
	if (LooksLikeDebugWrite(DEBUG_WRITE) && WriteJmp(DEBUG_WRITE, (DWORD) TapDebugWrite))
		Log("lr2hook: debug tap at %08x", DEBUG_WRITE);
	if (LooksLikeAmsgExit(0x51a443) && WriteJmp(0x51a443, (DWORD) TapAmsgExit)) // `cmp dword [..], 1`
		Log("lr2hook: _amsg_exit tap at 0051a443");
	InstallFastStart();
	InstallFakeTsc();
	g_rt->stage = 2;
	Log("lr2hook: %d game functions hooked, %d dll bodies sent back to the original, %d crt bodies unified, "
		"%d references to globals/vtables redirected, %d skipped (under 5 bytes), %d failed",
		n.hooked, n.backToOrig, n.crt, n.relocs, n.skipped, n.failed);
}

#ifdef LR2_TAPONLY
// Standalone tap mode (lr2tap.dll, tools/sb.py): the exe at 0x400000 is OUR build, not the original. Nothing is
// hooked; only the observation / control taps are installed (crash logger, message boxes, mutex names, input
// script, clock, screenshots, draw and state traces). The address-based taps need our exe's addresses of the
// functions the original has at 0x4ab310 / 0x51a443 / 0x499500 / 0x4b2b90 / 0x4b2bc0 / 0x4b2c00: tools/sb.py writes
// them from our .map into the file named by LR2TAP_SYMS (lines `debugwrite|amsgexit|movieplay|tscpush|tscpop|
// tscread <hex>`). A missing line leaves that tap off.
void ApplyTap()
{
	CreateShared();
	if (*(WORD*) 0x400000 != 'ZM') {
		Log("lr2tap: no image at 0x400000");
		return;
	}
	TextRange((char*) 0x400000, &g_gameTextLo, &g_gameTextHi);
	TextRange(g_base, &g_dllTextLo, &g_dllTextHi);
	DEBUG_WRITE = MOVIE_PLAY = 0;
	DWORD amsg = 0, zalloc = 0;
	for (int k = 0; k < 3; k++)
		c_fixedAt[k] = 0;
	char path[MAX_PATH];
	ConfigPath("LR2TAP_SYMS", "lr2tap.syms", path);
	char* syms = ReadWholeFile(path);
	char key[32], val[16];
	for (const char* p = syms; p && *p; p = NextLine(p)) {
		const char* q = Token(p, key, sizeof(key));
		Token(q, val, sizeof(val));
		DWORD v = 0;
		if (!ParseHex(val, &v) || !v)
			continue;
		if (StrEqI(key, "debugwrite")) DEBUG_WRITE = v;
		else if (StrEqI(key, "amsgexit")) amsg = v;
		else if (StrEqI(key, "zalloc")) zalloc = v;
		else if (StrEqI(key, "movieplay")) MOVIE_PLAY = v;
		else if (StrEqI(key, "tscpush")) c_fixedAt[0] = v;
		else if (StrEqI(key, "tscpop")) c_fixedAt[1] = v;
		else if (StrEqI(key, "tscread")) c_fixedAt[2] = v;
		for (int t = 0; t < c_clockTaps + c_inputTaps + 3; t++)
			if (StrEqI(key, g_platformTaps[t].name)) g_platformTaps[t].at = v;
	}
	Log("lr2tap: syms %s%s: debugwrite %08x amsgexit %08x movieplay %08x tsc %08x %08x %08x", path,
		syms ? "" : " (missing)", DEBUG_WRITE, amsg, MOVIE_PLAY, c_fixedAt[0], c_fixedAt[1], c_fixedAt[2]);
	InstallTaps();
	if (DEBUG_WRITE && LooksLikeDebugWrite(DEBUG_WRITE) && WriteJmp(DEBUG_WRITE, (DWORD) TapDebugWrite))
		Log("lr2tap: debug tap at %08x", DEBUG_WRITE);
	if (amsg && LooksLikeAmsgExit(amsg) && WriteJmp(amsg, (DWORD) TapAmsgExit))
		Log("lr2tap: _amsg_exit tap at %08x", amsg);
	if (zalloc && !InstallZeroAlloc(zalloc))
		Log("lr2tap: zalloc tap NOT installed at %08x", zalloc);
	if (MOVIE_PLAY)
		InstallFastStart();
	if (c_fixedAt[0] && c_fixedAt[1] && c_fixedAt[2])
		InstallFakeTsc();
	g_rt->stage = 2;
}
#endif

} // namespace

extern "C" BOOL WINAPI HookEntry(HINSTANCE p_inst, DWORD p_reason, LPVOID p_reserved)
{
#ifdef LR2_TAPONLY
	// The tap DLL holds no game code: its CRT is its own and simply runs (all reasons forwarded).
	if (p_reason == DLL_PROCESS_ATTACH) {
		g_base = (char*) p_inst;
		OpenLog();
		if (!_DllMainCRTStartup(p_inst, p_reason, p_reserved))
			return FALSE;
		ApplyTap();
		if (g_log != INVALID_HANDLE_VALUE)
			FlushFileBuffers(g_log);
		return TRUE;
	}
	if (p_reason == DLL_PROCESS_DETACH) {
		if (g_rt)
			g_rt->stage = 9;
		Log("lr2tap: process detach");
		if (g_headless)
			Log("ND    %d queries were not in the capture", NdUnseen());
	}
	return _DllMainCRTStartup(p_inst, p_reason, p_reserved);
#endif
	if (p_reason == DLL_PROCESS_ATTACH) {
		g_base = (char*) p_inst;
		OpenLog();
		// Our C++ static initialisers only build the DLL's own copies of globals, which are dead once
		// redirected; some of them fault because they allocate through our (unpatched, uninitialised)
		// copy of the game's memory manager. So the CRT start-up runs with the C++ initialiser table
		// emptied, and each initialiser is then run on its own under SEH; faults are logged and skipped.
		int nInit = __xc_z - __xc_a;
		PVFV* saved = (PVFV*) VirtualAlloc(0, (nInit + 1) * sizeof(PVFV), MEM_COMMIT, PAGE_READWRITE);
		for (int i = 0; i < nInit; i++) {
			saved[i] = __xc_a[i];
			PVFV none = 0;
			WriteBytes(&__xc_a[i], &none, sizeof(none));
		}
		// While our initialisers run, our operator new/delete (the game's cMemManager, which needs the
		// game's app object to size its heap) go to our CRT's malloc/free; restored before patching.
		void* (*pNew)(size_t) = &::operator new;
		void (*pDelete)(void*) = &::operator delete;
		BYTE savedNew[5], savedDelete[5];
		CopyMemory(savedNew, (void*) pNew, 5);
		CopyMemory(savedDelete, (void*) pDelete, 5);
		WriteJmp((DWORD) pNew, (DWORD) &malloc);
		WriteJmp((DWORD) pDelete, (DWORD) &free);
		BOOL ok = FALSE;
		DWORD code = 0, eip = 0;
		__try {
			ok = _DllMainCRTStartup(p_inst, p_reason, p_reserved);
			char want[8];
			if (ok && GetEnvironmentVariableA("LR2HOOK_RUN_INIT", want, sizeof(want)) && want[0] == '1')
				RunInitialisers(saved, nInit);
			else if (ok)
				Log("lr2hook: our %d C++ static initialisers NOT run (they only build dead copies; "
					"LR2HOOK_RUN_INIT=1 runs them under SEH)", nInit);
		}
		__except (code = GetExceptionCode(), eip = ((EXCEPTION_POINTERS*) GetExceptionInformation())->ContextRecord->Eip, EXCEPTION_EXECUTE_HANDLER) {
			ok = FALSE;
		}
		if (!ok) {
			// a static initialiser of ours failed: the DLL is not loaded (the launcher reports the
			// load error); look the address up in build-hook/lr2hook.map
			Log("lr2hook: our CRT start-up failed: exception %08x at %08x (dll rva %08x)", code, eip,
				eip - (DWORD) g_base);
			FlushFileBuffers(g_log);
			return FALSE;
		}
		WriteBytes((void*) pNew, savedNew, 5);
		WriteBytes((void*) pDelete, savedDelete, 5);
		Apply();
		if (g_log != INVALID_HANDLE_VALUE)
			FlushFileBuffers(g_log);
		return TRUE;
	}
	if (p_reason == DLL_PROCESS_DETACH) {
		if (g_rt)
			g_rt->stage = 9;
		// (nd1) the game's last Direct3D HRESULT (cDisplay g_createDeviceResult): says which query ended a failed start-up
		Log("lr2hook: process detach; last D3D result %08lx", *(DWORD*) 0x653078);
		if (g_headless)
			Log("ND    %d queries were not in the capture", NdUnseen());
		if (g_log != INVALID_HANDLE_VALUE)
			CloseHandle(g_log);
		return TRUE;
	}
	// Thread attach/detach are not forwarded to our CRT: after patching its allocator entry points
	// are the game's, and blocks it allocated before patching came from its own heap. Per-thread
	// data our CRT creates lazily is leaked instead.
	return TRUE;
}
