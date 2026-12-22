// lr2launch: start LEGO Racers 2 with lr2hook.dll loaded before the exe's entry point.
//
//   lr2launch [--dll <path>] [--nodll] [--timeout <seconds>] [--result <file>] [--shot <file.bmp>]
//             [--lockwait <seconds>] <game exe> [game args...]
//
// The game is created suspended. A new 32-bit process's main thread starts in ntdll with the exe
// entry point in EAX; after the loader has run every imported DLL's initialiser, it calls that
// address. We point EAX at a 20-byte stub in the child that calls LoadLibraryA(dll) and then
// jumps to the real entry point, so the hooks are in place before mainCRTStartup and therefore
// before the game's static initialisers. The exe on disk is never modified.
//
// Safety: the game is put in a job object that kills it when the launcher's handle closes (also
// when the launcher itself is killed), so no game process outlives the launcher. Error-mode flags
// inherited by the child suppress the Windows crash dialog. A named mutex makes concurrent launches
// (two agents) wait for each other (--lockwait, default 600 s; exit 3 if it never frees). A game
// instance that is already running (not ours) is reported and left alone (exit 2).
//
// --timeout N: after N seconds the game is killed and the outcome is ALIVE. Without it the
// launcher waits for the game to exit.
// --result F: machine-readable result file (outcome, exit code, windows seen, hook hit counts,
// exception records, debug messages; read by tools/rt.py). It is read from the shared mapping the
// DLL creates (hook/rtshared.h), which the launcher keeps open so it survives the game.
// --close S: at the timeout first close the game normally (WM_CLOSE to its window = the game's own quit
// path) and wait up to S seconds; result line `close CLEAN|EXIT-CRASH|HANG <exit code> <ms> <exceptions
// recorded before the close>`. The outcome stays ALIVE (alive at the timeout); a hang is killed as before.
// --shot F: a 24-bit BMP of the game's largest visible window just before the kill.
// Exit code: 0 the run completed (whatever the game did), 2 harness error, 3 lock not obtained.
// The working directory is the exe's directory. No network code.

#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>

#include "rtshared.h"

// Job objects are Windows 2000+; the VC6 headers and import libraries do not have them.
struct sJobExtLimits {               // JOBOBJECT_EXTENDED_LIMIT_INFORMATION (32-bit)
	LARGE_INTEGER perProcessUserTime, perJobUserTime;
	DWORD limitFlags;
	DWORD minWs, maxWs, activeProcessLimit, affinity, priorityClass, schedulingClass;
	DWORD pad;                         // LARGE_INTEGER alignment of the IO_COUNTERS that follow
	unsigned __int64 io[6];
	DWORD processMemoryLimit, jobMemoryLimit, peakProcessMemory, peakJobMemory;
};
typedef HANDLE(WINAPI* tCreateJob)(LPSECURITY_ATTRIBUTES, LPCSTR);
typedef BOOL(WINAPI* tSetJob)(HANDLE, int, LPVOID, DWORD);
typedef BOOL(WINAPI* tAssignJob)(HANDLE, HANDLE);

struct sWin {
	char title[128], cls[64];
	int visible, w, h;
	DWORD firstMs;
	HWND hwnd;
	char text[256]; // dialogs: the text of their child controls
};

static BOOL CALLBACK CollectText(HWND p_wnd, LPARAM p_out)
{
	char* out = (char*) p_out;
	char t[200];
	int n = GetWindowTextA(p_wnd, t, sizeof(t));
	int len = strlen(out);
	if (n > 0 && len + n + 3 < 256) {
		if (len)
			strcat(out, " | ");
		strcat(out, t);
	}
	return TRUE;
}

static sWin g_wins[64];
static int g_nWins = 0;
static DWORD g_t0;

struct sEnum {
	DWORD pid;
	HWND best;
	int bestArea;
};

static BOOL CALLBACK CollectWindow(HWND p_wnd, LPARAM p_param)
{
	sEnum* e = (sEnum*) p_param;
	DWORD pid = 0;
	GetWindowThreadProcessId(p_wnd, &pid);
	if (pid != e->pid)
		return TRUE;
	char title[128], cls[64];
	GetWindowTextA(p_wnd, title, sizeof(title));
	GetClassNameA(p_wnd, cls, sizeof(cls));
	RECT r;
	GetWindowRect(p_wnd, &r);
	int vis = IsWindowVisible(p_wnd) ? 1 : 0, w = r.right - r.left, h = r.bottom - r.top;
	if (vis && w * h > e->bestArea) {
		e->bestArea = w * h;
		e->best = p_wnd;
	}
	for (int i = 0; i < g_nWins; i++) {
		if (!strcmp(g_wins[i].title, title) && !strcmp(g_wins[i].cls, cls)) {
			if (vis && !g_wins[i].visible) { g_wins[i].visible = 1; }
			if (vis) { g_wins[i].w = w; g_wins[i].h = h; }
			return TRUE;
		}
	}
	if (g_nWins < 64) {
		sWin* x = &g_wins[g_nWins++];
		strcpy(x->title, title);
		strcpy(x->cls, cls);
		x->visible = vis;
		x->w = w;
		x->h = h;
		x->firstMs = GetTickCount() - g_t0;
		x->hwnd = p_wnd;
		x->text[0] = 0;
		if (!strcmp(cls, "#32770")) // a dialog / message box: keep the text of its controls
			EnumChildWindows(p_wnd, CollectText, (LPARAM) x->text);
	}
	return TRUE;
}

static HWND PollWindows(DWORD p_pid)
{
	sEnum e = {p_pid, 0, 0};
	EnumWindows(CollectWindow, (LPARAM) &e);
	return e.best;
}

static bool SaveShot(HWND p_wnd, const char* p_path)
{
	RECT r;
	if (!p_wnd || !GetWindowRect(p_wnd, &r))
		return false;
	int w = r.right - r.left, h = r.bottom - r.top;
	if (w <= 0 || h <= 0 || w > 8192 || h > 8192)
		return false;
	HDC screen = GetDC(0);
	HDC mem = CreateCompatibleDC(screen);
	BITMAPINFO bi;
	memset(&bi, 0, sizeof(bi));
	bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth = w;
	bi.bmiHeader.biHeight = h;
	bi.bmiHeader.biPlanes = 1;
	bi.bmiHeader.biBitCount = 24;
	void* bits = 0;
	HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, 0, 0);
	bool ok = false;
	if (bmp) {
		HGDIOBJ old = SelectObject(mem, bmp);
		// PrintWindow with PW_RENDERFULLCONTENT (2, Windows 8.1+) also captures Direct3D content;
		// a plain screen BitBlt is the fallback (black for exclusive full screen).
		typedef BOOL(WINAPI* tPrintWindow)(HWND, HDC, UINT);
		tPrintWindow pw = (tPrintWindow) GetProcAddress(GetModuleHandleA("user32.dll"), "PrintWindow");
		if (!pw || !pw(p_wnd, mem, 2))
			BitBlt(mem, 0, 0, w, h, screen, r.left, r.top, SRCCOPY);
		SelectObject(mem, old);
		int stride = (w * 3 + 3) & ~3;
		BITMAPFILEHEADER fh;
		memset(&fh, 0, sizeof(fh));
		fh.bfType = 'MB';
		fh.bfOffBits = sizeof(fh) + sizeof(bi.bmiHeader);
		fh.bfSize = fh.bfOffBits + stride * h;
		FILE* f = fopen(p_path, "wb");
		if (f) {
			fwrite(&fh, sizeof(fh), 1, f);
			fwrite(&bi.bmiHeader, sizeof(bi.bmiHeader), 1, f);
			fwrite(bits, stride, h, f);
			fclose(f);
			ok = true;
		}
		DeleteObject(bmp);
	}
	DeleteDC(mem);
	ReleaseDC(0, screen);
	return ok;
}

// Another LEGO Racers 2 process (not started by us)?
static DWORD FindRunningGame()
{
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snap == INVALID_HANDLE_VALUE)
		return 0;
	PROCESSENTRY32 pe;
	pe.dwSize = sizeof(pe);
	DWORD found = 0;
	for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe)) {
		if (!_stricmp(pe.szExeFile, "LEGO Racers 2.exe")) {
			found = pe.th32ProcessID;
			break;
		}
	}
	CloseHandle(snap);
	return found;
}

static void Esc(FILE* f, const char* s)
{
	fputc('"', f);
	for (; *s; s++) {
		unsigned char c = (unsigned char) *s;
		if (c == '"' || c == '\\') fprintf(f, "\\%c", c);
		else if (c < 32 || c > 126) fprintf(f, "\\x%02x", c);
		else fputc(c, f);
	}
	fputc('"', f);
}

// --- main-thread sampling: where is the game (ours or original code)? ---
#define SAMPLE_MAX 4096
#define SAMPLE_STACK 2048
static DWORD g_sampleEip[SAMPLE_MAX];
static DWORD g_sampleMs[SAMPLE_MAX];
static int g_nSamples = 0;
static DWORD g_lastStack[SAMPLE_STACK];
static DWORD g_lastEip = 0, g_lastStackN = 0;

static void Sample(HANDLE p_process, HANDLE p_thread)
{
	if (SuspendThread(p_thread) == (DWORD) -1)
		return;
	CONTEXT ctx;
	ctx.ContextFlags = CONTEXT_CONTROL;
	if (GetThreadContext(p_thread, &ctx)) {
		if (g_nSamples < SAMPLE_MAX) {
			g_sampleEip[g_nSamples] = ctx.Eip;
			g_sampleMs[g_nSamples] = GetTickCount() - g_t0;
			g_nSamples++;
		}
		g_lastEip = ctx.Eip;
		SIZE_T got = 0;
		if (ReadProcessMemory(p_process, (void*) ctx.Esp, g_lastStack, sizeof(g_lastStack), &got))
			g_lastStackN = got / 4;
		else
			g_lastStackN = 0;
	}
	ResumeThread(p_thread);
}

// --- threads of the game: id and start address (seen during the run) ---
struct sThr {
	DWORD id, start, firstMs;
};
static sThr g_thr[256];
static int g_nThr = 0;

static void PollThreads(DWORD p_pid)
{
	typedef LONG(WINAPI * tNtQIT)(HANDLE, int, PVOID, ULONG, PULONG);
	typedef HANDLE(WINAPI * tOpenThread)(DWORD, BOOL, DWORD);
	static tNtQIT q = (tNtQIT) GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread");
	static tOpenThread ot = (tOpenThread) GetProcAddress(GetModuleHandleA("kernel32.dll"), "OpenThread");
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
	if (snap == INVALID_HANDLE_VALUE || !q || !ot)
		return;
	THREADENTRY32 te;
	te.dwSize = sizeof(te);
	for (BOOL ok = Thread32First(snap, &te); ok; ok = Thread32Next(snap, &te)) {
		if (te.th32OwnerProcessID != p_pid)
			continue;
		int k;
		for (k = 0; k < g_nThr && g_thr[k].id != te.th32ThreadID; k++)
			;
		if (k < g_nThr || g_nThr >= 256)
			continue;
		DWORD start = 0;
		HANDLE h = ot(0x0040 /* THREAD_QUERY_INFORMATION */, FALSE, te.th32ThreadID);
		if (h) {
			q(h, 9 /* ThreadQuerySetWin32StartAddress */, &start, sizeof(start), 0);
			CloseHandle(h);
		}
		g_thr[g_nThr].id = te.th32ThreadID;
		g_thr[g_nThr].start = start;
		g_thr[g_nThr].firstMs = GetTickCount() - g_t0;
		g_nThr++;
	}
	CloseHandle(snap);
}

static const char* g_closeState = 0;
static DWORD g_closeCode = 0, g_closeMs = 0, g_closeExc = 0;

// --probe "0x554450;0x554474>0x58": game memory read at the timeout (before the close). "A" = dword at A,
// "A>OFF" = dword at (dword at A) + OFF. Result lines `probe <expr> <value>` ("?" when unreadable).
static char g_probeOut[1024];

static void Probe(HANDLE p_proc, const char* p_spec)
{
	char* o = g_probeOut;
	*o = 0;
	while (p_spec && *p_spec) {
		char expr[64];
		int n = 0;
		while (*p_spec && *p_spec != ';' && n < 63)
			expr[n++] = *p_spec++;
		expr[n] = 0;
		if (*p_spec == ';')
			p_spec++;
		char* gt = strchr(expr, '>');
		DWORD a = strtoul(expr, 0, 0), v = 0;
		SIZE_T got = 0;
		bool ok = ReadProcessMemory(p_proc, (void*) a, &v, 4, &got) && got == 4;
		if (ok && gt) {
			a = v + strtoul(gt + 1, 0, 0);
			ok = ReadProcessMemory(p_proc, (void*) a, &v, 4, &got) && got == 4;
		}
		if (o + 96 < g_probeOut + sizeof(g_probeOut)) {
			if (ok)
				o += sprintf(o, "probe %s 0x%08lx\n", expr, v);
			else
				o += sprintf(o, "probe %s ?\n", expr);
		}
	}
}

// (perfA) accounting: slot wait, CPU time of the game and of this launcher (user + kernel ms), frames presented
static DWORD g_slotWaitMs = 0, g_gameCpuMs = 0, g_launchCpuMs = 0, g_frames = (DWORD) -1, g_stopFrame = 0;
static const char* g_stopState = 0;

static DWORD CpuMs(HANDLE p_proc)
{
	FILETIME c, e, k, u;
	if (!GetProcessTimes(p_proc, &c, &e, &k, &u))
		return 0;
	ULONGLONG t = ((ULONGLONG) k.dwHighDateTime << 32 | k.dwLowDateTime)
		+ ((ULONGLONG) u.dwHighDateTime << 32 | u.dwLowDateTime);
	return (DWORD) (t / 10000);
}

static void WriteResult(const char* p_path, const char* p_outcome, DWORD p_code, DWORD p_ms, sRtShared* rt,
	const char* p_shot)
{
	FILE* f = fopen(p_path, "w");
	if (!f)
		return;
	fprintf(f, "outcome %s\nexitcode 0x%08lx\nelapsed_ms %lu\n", p_outcome, p_code, p_ms);
	fprintf(f, "slotwait_ms %lu\ncpu_ms %lu\nlauncher_cpu_ms %lu\n", g_slotWaitMs, g_gameCpuMs, g_launchCpuMs);
	if (g_frames != (DWORD) -1)
		fprintf(f, "frames %lu\n", g_frames);
	if (g_stopState)
		fprintf(f, "stop %s %lu\n", g_stopState, g_stopFrame);
	if (g_closeState)
		fprintf(f, "close %s 0x%08lx %lu %lu\n", g_closeState, g_closeCode, g_closeMs, g_closeExc);
	fputs(g_probeOut, f);
	for (int t = 0; t < g_nThr; t++)
		fprintf(f, "thread %lu start 0x%08lx at_ms %lu\n", g_thr[t].id, g_thr[t].start, g_thr[t].firstMs);
	// main-thread samples (every 100 ms): eip and time; then the last sample's raw stack
	for (int s = 0; s < g_nSamples; s++)
		fprintf(f, "sample %lu 0x%08lx\n", g_sampleMs[s], g_sampleEip[s]);
	if (g_lastStackN) {
		fprintf(f, "laststack 0x%08lx", g_lastEip);
		for (DWORD s = 0; s < g_lastStackN; s++)
			fprintf(f, " 0x%08lx", g_lastStack[s]);
		fprintf(f, "\n");
	}
	if (p_shot)
		fprintf(f, "shot %s\n", p_shot);
	for (int k = 0; k < g_nWins; k++) {
		fprintf(f, "window ");
		Esc(f, g_wins[k].title);
		fprintf(f, " %s %s %dx%d at_ms %lu", g_wins[k].cls, g_wins[k].visible ? "visible" : "hidden", g_wins[k].w,
			g_wins[k].h, g_wins[k].firstMs);
		if (g_wins[k].text[0]) {
			fprintf(f, " text ");
			Esc(f, g_wins[k].text);
		}
		fprintf(f, "\n");
	}
	if (!rt || rt->magic != RT_MAGIC) {
		fprintf(f, "shared none\n");
		fclose(f);
		return;
	}
	fprintf(f, "stage %lu\ndllbase 0x%08lx\nhooks %lu\n", rt->stage, rt->dllBase, rt->nHooks);
	DWORD nh = rt->nHooks < RT_MAX_HOOKS ? rt->nHooks : RT_MAX_HOOKS;
	DWORD i;
	for (i = 0; i < nh; i++)
		if (rt->hooks[i].hits)
			fprintf(f, "hit 0x%08lx %lu\n", rt->hooks[i].orig, rt->hooks[i].hits);
	fprintf(f, "exceptions %lu\n", rt->nCrash);
	DWORD nc = rt->nCrash < RT_MAX_CRASH ? rt->nCrash : RT_MAX_CRASH;
	for (i = 0; i < nc; i++) {
		sRtCrash* c = &rt->crash[i];
		fprintf(f, "exc %lu code 0x%08lx eip 0x%08lx info 0x%lx 0x%08lx unhandled %lu thread %lu eax 0x%08lx ebx 0x%08lx "
			"ecx 0x%08lx edx 0x%08lx esi 0x%08lx edi 0x%08lx ebp 0x%08lx esp 0x%08lx stack",
			i, c->code, c->eip, c->info0, c->info1, c->unhandled, c->thread, c->eax, c->ebx, c->ecx, c->edx, c->esi,
			c->edi, c->ebp, c->esp);
		for (DWORD k = 0; k < c->nstack && k < RT_STACK; k++)
			fprintf(f, " 0x%08lx", c->stack[k]);
		fprintf(f, "\n");
	}
	fprintf(f, "msgboxes %lu\n", rt->nMsgBox);
	if (rt->nMsgBox) {
		rt->lastMsgBox[RT_MSG_LEN - 1] = 0;
		fprintf(f, "msgbox ");
		Esc(f, rt->lastMsgBox);
		fprintf(f, "\n");
	}
	fprintf(f, "messages %lu\n", rt->nMsg);
	DWORD first = rt->nMsg > RT_MAX_MSG ? rt->nMsg - RT_MAX_MSG : 0;
	for (i = first; i < rt->nMsg; i++) {
		char* m = rt->msg[i % RT_MAX_MSG];
		m[RT_MSG_LEN - 1] = 0;
		fprintf(f, "msg %lu ", i);
		Esc(f, m);
		fprintf(f, "\n");
	}
	fclose(f);
}

static void Usage()
{
	printf("usage: lr2launch [--dll <path>] [--nodll] [--timeout <s>] [--result <file>] [--shot <file.bmp>]"
		" [--lockwait <s>] <game exe> [args...]\n");
}

int main(int argc, char** argv)
{
	char dll[MAX_PATH];
	GetModuleFileNameA(0, dll, MAX_PATH);
	char* slash = strrchr(dll, '\\');
	strcpy(slash ? slash + 1 : dll, "lr2hook.dll");
	bool noDll = false;
	int timeout = -1, lockWait = 600, slots = 1, closeWait = -1;
	const char* probeSpec = 0;
	bool noSample = GetEnvironmentVariableA("LR2LAUNCH_NOSAMPLE", 0, 0) > 0;
	const char* resultPath = 0;
	const char* shotPath = 0;
	const char* cwd = 0; // --cwd: the game's working directory (default: the exe's directory)
	int i = 1;
	for (; i < argc && argv[i][0] == '-' && argv[i][1] == '-'; i++) {
		if (!strcmp(argv[i], "--dll") && i + 1 < argc)
			GetFullPathNameA(argv[++i], MAX_PATH, dll, 0);
		else if (!strcmp(argv[i], "--nodll"))
			noDll = true;
		else if (!strcmp(argv[i], "--timeout") && i + 1 < argc)
			timeout = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--probe") && i + 1 < argc)
			probeSpec = argv[++i];
		else if (!strcmp(argv[i], "--close") && i + 1 < argc)
			closeWait = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--lockwait") && i + 1 < argc)
			lockWait = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--slots") && i + 1 < argc)
			slots = atoi(argv[++i]);
		else if (!strcmp(argv[i], "--result") && i + 1 < argc)
			resultPath = argv[++i];
		else if (!strcmp(argv[i], "--shot") && i + 1 < argc)
			shotPath = argv[++i];
		else if (!strcmp(argv[i], "--cwd") && i + 1 < argc)
			cwd = argv[++i];
		else {
			Usage();
			return 2;
		}
	}
	if (i >= argc) {
		Usage();
		return 2;
	}
	setvbuf(stdout, 0, _IONBF, 0);
	char exe[MAX_PATH];
	GetFullPathNameA(argv[i], MAX_PATH, exe, 0);
	char dir[MAX_PATH];
	strcpy(dir, exe);
	slash = strrchr(dir, '\\');
	if (slash)
		*slash = 0;
	if (cwd) // standalone build (tools/sb.py): our exe runs from the build tree with the install dir as cwd
		GetFullPathNameA(cwd, MAX_PATH, dir, 0);
	char cmd[4096];
	sprintf(cmd, "\"%s\"", exe);
	for (i++; i < argc; i++) {
		strcat(cmd, " ");
		strcat(cmd, argv[i]);
	}
	if (!noDll && GetFileAttributesA(dll) == (DWORD) -1) {
		printf("lr2launch: %s not found\n", dll);
		return 2;
	}

	// Machine-wide pool of `--slots` concurrent games (all agents share the desktop session): one
	// named mutex per slot. The kernel releases a mutex when its owner dies (WAIT_ABANDONED), so a
	// killed launcher never leaves a stale slot. Every caller must pass the same --slots (tools/rt.py
	// does); a smaller value only uses the low slots, so it can never exceed the pool.
	if (slots < 1)
		slots = 1;
	if (slots > 32)
		slots = 32;
	HANDLE lock = 0;
	int slot = -1;
	DWORD waitStart = GetTickCount();
	bool said = false;
	while (slot < 0) {
		for (int k = 0; k < slots && slot < 0; k++) {
			char name[64];
			sprintf(name, "Local\\lr2launch_slot_%d", k);
			HANDLE m = CreateMutexA(0, FALSE, name);
			if (!m) {
				printf("lr2launch: cannot create the slot mutex, error %lu\n", GetLastError());
				return 2;
			}
			DWORD lw = WaitForSingleObject(m, 0);
			if (lw == WAIT_OBJECT_0 || lw == WAIT_ABANDONED) {
				lock = m;
				slot = k;
			}
			else
				CloseHandle(m);
		}
		if (slot >= 0)
			break;
		if (GetTickCount() - waitStart >= (DWORD) lockWait * 1000) {
			printf("lr2launch: all %d game slots busy for %d s\n", slots, lockWait);
			return 3;
		}
		if (!said) {
			printf("lr2launch: all %d game slots busy; waiting (up to %d s)\n", slots, lockWait);
			said = true;
		}
		Sleep(250);
	}
	g_slotWaitMs = GetTickCount() - waitStart;
	printf("lr2launch: slot %d of %d (waited %lu ms)\n", slot, slots, g_slotWaitMs);
	DWORD other = FindRunningGame();
	if (other && slots == 1) {
		// with one slot, a running game is not ours: most likely the user's own
		printf("lr2launch: note: LEGO Racers 2 is already running (pid %lu); not touching it\n", other);
	}

	HMODULE k32 = GetModuleHandleA("kernel32.dll");
	tCreateJob createJob = (tCreateJob) GetProcAddress(k32, "CreateJobObjectA");
	tSetJob setJob = (tSetJob) GetProcAddress(k32, "SetInformationJobObject");
	tAssignJob assignJob = (tAssignJob) GetProcAddress(k32, "AssignProcessToJobObject");
	HANDLE job = createJob ? createJob(0, 0) : 0;
	sJobExtLimits jl;
	memset(&jl, 0, sizeof(jl));
	jl.limitFlags = 0x2000 | 0x400; // KILL_ON_JOB_CLOSE | DIE_ON_UNHANDLED_EXCEPTION
	if (!job || !setJob || !assignJob || !setJob(job, 9 /* JobObjectExtendedLimitInformation */, &jl, sizeof(jl))) {
		printf("lr2launch: job object setup failed, error %lu\n", GetLastError());
		return 2;
	}
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

	STARTUPINFOA si;
	PROCESS_INFORMATION pi;
	memset(&si, 0, sizeof(si));
	si.cb = sizeof(si);
	// A test run off the screen: the game gets a desktop of its own, so its window (full screen: topmost) neither covers
	// the user's screen nor takes the mouse or the focus. This thread moves there too, to find the window for --close.
	// Only with the null Direct3D: the real one cannot go full screen there.
	char hidden[8];
	char headless[8];
	if (GetEnvironmentVariableA("LR2HOOK_HIDDEN_DESKTOP", hidden, sizeof(hidden)) && hidden[0] == '1' &&
		GetEnvironmentVariableA("LR2HOOK_HEADLESS", headless, sizeof(headless)) && headless[0] == '1') {
		HDESK desktop = CreateDesktopA("lr2launch", 0, 0, 0, GENERIC_ALL, 0);
		if (!desktop || !SetThreadDesktop(desktop)) {
			printf("lr2launch: cannot make the hidden desktop, error %lu; not starting it\n", GetLastError());
			return 2;
		}
		si.lpDesktop = (LPSTR) "lr2launch";
	}
	if (!CreateProcessA(exe, cmd, 0, 0, FALSE, CREATE_SUSPENDED, 0, dir, &si, &pi)) {
		printf("lr2launch: CreateProcess(%s) failed, error %lu\n", exe, GetLastError());
		return 2;
	}
	if (!assignJob(job, pi.hProcess)) {
		printf("lr2launch: AssignProcessToJobObject failed, error %lu; not starting it\n", GetLastError());
		TerminateProcess(pi.hProcess, 1);
		WaitForSingleObject(pi.hProcess, 5000);
		return 2;
	}
	printf("lr2launch: started pid %lu: %s\n", pi.dwProcessId, cmd);

	if (!noDll) {
		// Injection by patching the exe's entry point in memory (never the thread context: rewriting
		// the suspended initial thread's EAX made Windows thread-pool workers occasionally run the
		// loader stub and with it the whole CRT start-up a second time). The entry gets `jmp stub`;
		// the stub loads the DLL, restores the 5 original bytes and jumps back to the entry with all
		// registers and the stack as the loader left them. The exe has no relocations: base 0x400000.
		BYTE hdr[0x400];
		SIZE_T got = 0;
		if (!ReadProcessMemory(pi.hProcess, (void*) 0x400000, hdr, sizeof(hdr), &got) || got != sizeof(hdr)) {
			printf("lr2launch: cannot read the exe headers, error %lu\n", GetLastError());
			TerminateProcess(pi.hProcess, 1);
			return 2;
		}
		IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*) (hdr + ((IMAGE_DOS_HEADER*) hdr)->e_lfanew);
		DWORD entry = 0x400000 + nt->OptionalHeader.AddressOfEntryPoint;
		BYTE saved[5];
		if (!ReadProcessMemory(pi.hProcess, (void*) entry, saved, 5, &got)) {
			printf("lr2launch: cannot read the entry point, error %lu\n", GetLastError());
			TerminateProcess(pi.hProcess, 1);
			return 2;
		}
		HMODULE k32 = GetModuleHandleA("kernel32.dll"); // same address in every 32-bit process of this boot
		DWORD loadLib = (DWORD) GetProcAddress(k32, "LoadLibraryA");
		DWORD getErr = (DWORD) GetProcAddress(k32, "GetLastError");
		DWORD exitProc = (DWORD) GetProcAddress(k32, "ExitProcess");
		DWORD vprot = (DWORD) GetProcAddress(k32, "VirtualProtect");
		BYTE* remote = (BYTE*) VirtualAllocEx(pi.hProcess, 0, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
		BYTE buf[4096];
		memset(buf, 0, sizeof(buf));
		DWORD r = (DWORD) remote;
		strcpy((char*) buf + 0x200, dll);
		memcpy(buf + 0x1e0, saved, 5);
		BYTE* s = buf;
		*s++ = 0x60;                                      // pushad
		*s++ = 0x68; *(DWORD*) s = r + 0x200; s += 4;     // push dll path
		*s++ = 0xb8; *(DWORD*) s = loadLib; s += 4;      // mov eax, LoadLibraryA
		*s++ = 0xff; *s++ = 0xd0;                         // call eax
		*s++ = 0x85; *s++ = 0xc0;                         // test eax, eax
		*s++ = 0x75; *s++ = 0x14;                         // jnz +20
		*s++ = 0xb8; *(DWORD*) s = getErr; s += 4;        // mov eax, GetLastError
		*s++ = 0xff; *s++ = 0xd0;                         // call eax
		*s++ = 0x0d; *(DWORD*) s = 0xe1000000; s += 4;    // or eax, 0xe1000000: "DLL did not load" + error
		*s++ = 0x50;                                      // push eax
		*s++ = 0xb8; *(DWORD*) s = exitProc; s += 4;      // mov eax, ExitProcess
		*s++ = 0xff; *s++ = 0xd0;                         // call eax
		*s++ = 0x68; *(DWORD*) s = r + 0x1f0; s += 4;     // push &oldProtect
		*s++ = 0x6a; *s++ = 0x40;                         // push PAGE_EXECUTE_READWRITE
		*s++ = 0x6a; *s++ = 0x05;                         // push 5
		*s++ = 0x68; *(DWORD*) s = entry; s += 4;         // push entry
		*s++ = 0xb8; *(DWORD*) s = vprot; s += 4;         // mov eax, VirtualProtect
		*s++ = 0xff; *s++ = 0xd0;                         // call eax
		*s++ = 0xbe; *(DWORD*) s = r + 0x1e0; s += 4;     // mov esi, saved bytes
		*s++ = 0xbf; *(DWORD*) s = entry; s += 4;         // mov edi, entry
		*s++ = 0xb9; *(DWORD*) s = 5; s += 4;             // mov ecx, 5
		*s++ = 0xf3; *s++ = 0xa4;                         // rep movsb
		*s++ = 0x61;                                      // popad
		*s++ = 0xe9; *(DWORD*) s = entry - (r + (s - buf) + 4); s += 4; // jmp entry
		DWORD w;
		BYTE jmp[5];
		jmp[0] = 0xe9;
		*(DWORD*) (jmp + 1) = r - (entry + 5);
		if (!remote || !WriteProcessMemory(pi.hProcess, remote, buf, sizeof(buf), &w)
			|| !WriteProcessMemory(pi.hProcess, (void*) entry, jmp, 5, &w)) {
			printf("lr2launch: could not write the loader stub, error %lu\n", GetLastError());
			TerminateProcess(pi.hProcess, 1);
			return 2;
		}
		FlushInstructionCache(pi.hProcess, remote, sizeof(buf));
		FlushInstructionCache(pi.hProcess, (void*) entry, 5);
	}
	g_t0 = GetTickCount();
	ResumeThread(pi.hThread);

	char mapName[64];
	sprintf(mapName, "Local\\lr2hook_%lu", pi.dwProcessId);
	HANDLE map = 0;
	sRtShared* rt = 0;
	DWORD deadline = timeout < 0 ? INFINITE : (DWORD) timeout * 1000;
	DWORD lastPoll = 0, lastFrames = 0, lastFrameMs = 0, lastThreads = 0;
	const DWORD STALL_MS = 90000;
	HWND best = 0;
	bool alive = false;
	for (;;) {
		DWORD wait = WaitForSingleObject(pi.hProcess, 100);
		if (!map) {
			map = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, mapName);
			if (map)
				rt = (sRtShared*) MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(sRtShared));
		}
		DWORD now = GetTickCount() - g_t0;
		if (wait == WAIT_OBJECT_0)
			break;
		if (!noSample)
			Sample(pi.hProcess, pi.hThread);
		// (perfA) a thread snapshot covers every thread of the machine (~50-100 ms of CPU each here): at 10 per
		// second it cost this launcher ~0.65 of a core (3-4x the game's own CPU, measured with GetProcessTimes on a
		// busy machine). Threads are polled every 0.5 s for the first 5 s, then every 10 s (first-seen times are
		// only diagnostic; result.txt `thread` lines).
		if (now - lastThreads >= (now < 5000 ? 500u : 10000u)) {
			lastThreads = now;
			PollThreads(pi.dwProcessId);
		}
		if (now - lastPoll >= 500) {
			lastPoll = now;
			HWND b = PollWindows(pi.dwProcessId);
			if (b)
				best = b;
		}
		if (rt && rt->magic == RT_MAGIC && rt->stopFrame) {
			// (perfA) fixed-step frame-count stop: the DLL says the stop frame was presented -> end the run as at a
			// timeout. Frames not advancing for STALL_MS = the game hangs (a real failure, not a slow machine).
			if (rt->stopped) {
				g_stopState = "REACHED";
				alive = true;
				break;
			}
			if (rt->frames != lastFrames) {
				lastFrames = rt->frames;
				lastFrameMs = now;
			}
			else if (lastFrames && now - lastFrameMs >= STALL_MS) {
				g_stopState = "STALLED";
				alive = true;
				break;
			}
		}
		if (deadline != INFINITE && now >= deadline) {
			if (rt && rt->magic == RT_MAGIC && rt->stopFrame)
				g_stopState = "WALL-TIMEOUT"; // still presenting frames, just slowly: no verdict
			alive = true;
			break;
		}
	}
	if (rt && rt->magic == RT_MAGIC) {
		g_frames = rt->frames;
		g_stopFrame = rt->stopFrame;
	}
	DWORD ms = GetTickCount() - g_t0;
	DWORD code = 0;
	const char* outcome;
	const char* shot = 0;
	if (alive) {
		HWND b = PollWindows(pi.dwProcessId);
		if (b)
			best = b;
		if (shotPath && SaveShot(best, shotPath))
			shot = shotPath;
		Probe(pi.hProcess, probeSpec);
		if (closeWait >= 0 && best) {
			// the game's own quit path (WndProc WM_CLOSE): exercises the shutdown code and atexit destructors
			g_closeExc = rt && rt->magic == RT_MAGIC ? rt->nCrash : 0;
			DWORD c0 = GetTickCount();
			PostMessageA(best, WM_CLOSE, 0, 0);
			// keep sampling the main thread while it shuts down (a HANG then shows where it waits)
			DWORD w = WAIT_TIMEOUT;
			while (GetTickCount() - c0 < (DWORD) closeWait * 1000
				&& (w = WaitForSingleObject(pi.hProcess, 100)) == WAIT_TIMEOUT) {
				if (!noSample)
					Sample(pi.hProcess, pi.hThread);
			}
			if (w == WAIT_OBJECT_0) {
				GetExitCodeProcess(pi.hProcess, &g_closeCode);
				g_closeState = g_closeCode >= 0x80000000 ? "EXIT-CRASH" : "CLEAN";
			}
			else
				g_closeState = "HANG";
			g_closeMs = GetTickCount() - c0;
			printf("lr2launch: close %s exit 0x%08lx after %lu ms\n", g_closeState, g_closeCode, g_closeMs);
		}
		TerminateProcess(pi.hProcess, 0xdead);
		// several instances tearing down Direct3D / DirectSound at once can take tens of seconds
		WaitForSingleObject(pi.hProcess, 90000);
		outcome = "ALIVE";
		code = 0xdead;
	}
	else {
		GetExitCodeProcess(pi.hProcess, &code);
		outcome = (code & 0xff000000) == 0xe1000000 ? "DLLFAIL" : (code & 0xff000000) == 0xe2000000 ? "RTERR" : code >= 0x80000000 ? "CRASH" : "EXIT";
	}
	DWORD still = WaitForSingleObject(pi.hProcess, 0);
	g_gameCpuMs = CpuMs(pi.hProcess);
	g_launchCpuMs = CpuMs(GetCurrentProcess());
	printf("lr2launch: outcome %s exit 0x%08lx after %lu ms, %d windows seen, game %s\n", outcome, code, ms, g_nWins,
		still == WAIT_OBJECT_0 ? "reaped" : "STILL RUNNING");
	if (resultPath)
		WriteResult(resultPath, outcome, code, ms, rt, shot);
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	CloseHandle(job); // kills anything left in the job
	ReleaseMutex(lock);
	return still == WAIT_OBJECT_0 ? 0 : 2;
}
