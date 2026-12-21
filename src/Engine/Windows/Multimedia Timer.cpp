#include "Engine/Core/maths.h"
#include "Engine/Windows/Multimedia Timer.h"
#include "platform/Platform.h"

// Compilation unit 0x4f4a00 - 0x4f4c30. The compiler-generated initialisers of TWOPI (from maths.h)
// and g_timer come first and are not annotated.

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4e64
cMMTimer g_timer;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4e6c
cMMTimer* g_pTimer = 0;

// FUNCTION: LEGORACERS2 0x4f4a40
int cMMTimer::Start()
{
	if (!g_pTimer) {
		g_pTimer = &g_timer;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f4ad0
void cMMTimer::Stop()
{
	g_pTimer = 0;
}

// FUNCTION: LEGORACERS2 0x4f4b10
int cMMTimer::StartPeriodicEvent(int* p_id, void (*p_callback)(void*), unsigned int p_delay)
{
	*p_id = Platform::AddTimer(p_delay, p_callback, 0);
	return *p_id != 0;
}

// FUNCTION: LEGORACERS2 0x4f4b40
void cMMTimer::KillPeriodicEvent(int* p_id)
{
	if (*p_id) {
		Platform::RemoveTimer(*p_id);
		*p_id = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f4b60
int cMMTimer::CreateNamedMutex(LPCSTR p_name, HANDLE* p_mutex)
{
	HANDLE mutex = CreateMutexA(NULL, FALSE, p_name);
	*p_mutex = mutex;
	return mutex != NULL;
}

// FUNCTION: LEGORACERS2 0x4f4b90
void cMMTimer::CloseMutex(HANDLE* p_mutex)
{
	if (*p_mutex) {
		CloseHandle(*p_mutex);
	}
	*p_mutex = 0;
}

// FUNCTION: LEGORACERS2 0x4f4bb0
HANDLE cMMTimer::LockNamedMutex(LPCSTR p_name, int p_wait)
{
	DWORD timeout = 0;
	HANDLE mutex = OpenMutexA(MUTEX_ALL_ACCESS, FALSE, p_name);
	if (mutex) {
		if (p_wait) {
			timeout = INFINITE;
		}

		if (WaitForSingleObject(mutex, timeout) != WAIT_OBJECT_0) {
			ReleaseMutex(mutex);
			CloseHandle(mutex);
			return 0;
		}
	}

	return mutex;
}

// FUNCTION: LEGORACERS2 0x4f4c00
void cMMTimer::UnlockNamedMutex(HANDLE* p_mutex)
{
	if (*p_mutex) {
		ReleaseMutex(*p_mutex);
		CloseHandle(*p_mutex);
		*p_mutex = 0;
	}
}
