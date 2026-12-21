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

// The one lock of this kind, the controller poll's. PORT: kept once made, so that a poll running late finds it.
static Platform::sLock* s_pollLock;
static Platform::sLock* s_openLock; // null before CreateNamedMutex and after CloseMutex

// FUNCTION: LEGORACERS2 0x4f4b60
int cMMTimer::CreateNamedMutex(LPCSTR p_name, Platform::sLock** p_mutex)
{
	if (!s_pollLock) {
		s_pollLock = Platform::NewLock();
	}
	s_openLock = s_pollLock;
	*p_mutex = s_openLock;
	return s_openLock != NULL;
}

// FUNCTION: LEGORACERS2 0x4f4b90
void cMMTimer::CloseMutex(Platform::sLock** p_mutex)
{
	if (*p_mutex) {
		s_openLock = NULL;
	}
	*p_mutex = 0;
}

// FUNCTION: LEGORACERS2 0x4f4bb0
Platform::sLock* cMMTimer::LockNamedMutex(LPCSTR p_name, int p_wait)
{
	Platform::sLock* lock = s_openLock;
	return Platform::TryLock(lock) ? lock : 0; // PORT: nothing asks to wait
}

// FUNCTION: LEGORACERS2 0x4f4c00
void cMMTimer::UnlockNamedMutex(Platform::sLock** p_mutex)
{
	if (*p_mutex) {
		Platform::Unlock(*p_mutex);
		*p_mutex = 0;
	}
}
