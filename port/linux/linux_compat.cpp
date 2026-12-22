// The Linux build's part of port/web/include/windows.h that needs threads, and Microsoft's random numbers. The rest is in
// port/web/web_compat.cpp.
#include <windows.h>

#include <SDL3/SDL.h>

#include <execinfo.h>
#include <signal.h>
#include <unistd.h>

// The C runtime's generator of the original and the Windows builds, from seed 1. (Several threads: each has its own there;
// only the game's thread draws numbers.)
static unsigned int s_randSeed = 1;

extern "C" void ms_srand(unsigned int p_seed)
{
	s_randSeed = p_seed;
}

extern "C" int ms_rand(void)
{
	s_randSeed = s_randSeed * 214013 + 2531011;
	return (s_randSeed >> 16) & 0x7fff;
}

// SDL_malloc, not new: that is the game's heap, which takes one thread.
struct sHandle {
	SDL_Semaphore* m_Event; // at most 1: an event that resets itself when a wait returns
	SDL_Thread* m_Thread;
	DWORD(WINAPI* m_Proc)(void*);
	void* m_Param;
};

static sHandle* NewHandle()
{
	return (sHandle*) SDL_calloc(1, sizeof(sHandle));
}

HANDLE CreateEvent(void*, BOOL, BOOL p_initialState, const char*)
{
	sHandle* handle = NewHandle();
	if (handle) {
		handle->m_Event = SDL_CreateSemaphore(p_initialState ? 1 : 0);
	}
	return handle;
}

// Called from the mixer's thread. Two at once may leave the count at 2: the wait returns once more, as if the second had
// come a moment later.
BOOL SetEvent(HANDLE p_event)
{
	sHandle* handle = (sHandle*) p_event;
	if (!handle) {
		return FALSE;
	}
	if (!SDL_GetSemaphoreValue(handle->m_Event)) {
		SDL_SignalSemaphore(handle->m_Event);
	}
	return TRUE;
}

static int SDLCALL ThreadMain(void* p_handle)
{
	sHandle* handle = (sHandle*) p_handle;
	SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
	return (int) handle->m_Proc(handle->m_Param);
}

HANDLE CreateThread(void*, size_t, DWORD(WINAPI* p_proc)(void*), void* p_param, DWORD, DWORD* p_id)
{
	sHandle* handle = NewHandle();
	if (!handle) {
		return 0;
	}
	handle->m_Proc = p_proc;
	handle->m_Param = p_param;
	handle->m_Thread = SDL_CreateThread(ThreadMain, "music", handle);
	if (!handle->m_Thread) {
		SDL_free(handle);
		return 0;
	}
	*p_id = (DWORD) SDL_GetThreadID(handle->m_Thread);
	return handle;
}

BOOL SetThreadPriority(HANDLE, int) // a thread sets its own (ThreadMain)
{
	return TRUE;
}

DWORD WaitForSingleObject(HANDLE p_handle, DWORD p_ms) // (a thread: always until its end)
{
	sHandle* handle = (sHandle*) p_handle;
	if (handle->m_Thread) {
		SDL_WaitThread(handle->m_Thread, NULL);
		handle->m_Thread = NULL;
	}
	else if (!SDL_WaitSemaphoreTimeout(handle->m_Event, p_ms == INFINITE ? -1 : (Sint32) p_ms)) {
		return WAIT_TIMEOUT;
	}
	return WAIT_OBJECT_0;
}

BOOL CloseHandle(HANDLE p_handle)
{
	sHandle* handle = (sHandle*) p_handle;
	if (!handle) {
		return FALSE;
	}
	if (handle->m_Event) {
		SDL_DestroySemaphore(handle->m_Event);
	}
	SDL_free(handle);
	return TRUE;
}

// A crash writes the program's own addresses to the error output, for tools/linux.py symbolize; then the system goes on as
// it would have (core dump, exit code).
static void Crash(int p_signal)
{
	static const char c_head[] = "LEGORacers2 crashed. Addresses for tools/linux.py symbolize:\n";
	void* stack[64];
	int count = backtrace(stack, 64);
	if (write(STDERR_FILENO, c_head, sizeof(c_head) - 1) >= 0) {
		backtrace_symbols_fd(stack, count, STDERR_FILENO);
	}
	raise(p_signal); // the handler is gone (SA_RESETHAND)
}

__attribute__((constructor)) static void CatchCrashes()
{
	void* first[1];
	backtrace(first, 1); // loads what it needs now, not in the handler
	static char s_stack[65536]; // the program's own may be what ran out
	stack_t stack;
	SDL_zero(stack);
	stack.ss_sp = s_stack;
	stack.ss_size = sizeof(s_stack);
	sigaltstack(&stack, NULL);
	struct sigaction action;
	SDL_zero(action);
	action.sa_handler = Crash;
	action.sa_flags = SA_RESETHAND | SA_NODEFER | SA_ONSTACK;
	const int c_signals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGTRAP};
	for (size_t i = 0; i < SDL_arraysize(c_signals); i++) {
		sigaction(c_signals[i], &action, NULL);
	}
}
