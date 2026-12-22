// The Linux build's part of port/web/include/windows.h that needs threads, and Microsoft's random numbers. The rest is in
// port/web/web_compat.cpp.
#include <windows.h>

#include <SDL3/SDL.h>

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

DWORD WaitForSingleObject(HANDLE p_handle, DWORD)
{
	sHandle* handle = (sHandle*) p_handle;
	if (handle->m_Thread) {
		SDL_WaitThread(handle->m_Thread, NULL);
		handle->m_Thread = NULL;
	}
	else {
		SDL_WaitSemaphore(handle->m_Event);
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
