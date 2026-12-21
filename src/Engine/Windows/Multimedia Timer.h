#ifndef MMTIMER_H
#define MMTIMER_H

#include <windows.h>

#include "platform/Platform.h"

// The controller polling timer and its mutex (0x4f4a00 - 0x4f4c30). g_pTimer points at the only instance, g_timer,
// while it is started. The class name is a guess.
// PORT: the timer and the lock are the platform layer's (the original's mutex was a named Windows one).
class cMMTimer {
public:
	static int Start(); // point g_pTimer at g_timer
	static void Stop(); // clear g_pTimer
	int StartPeriodicEvent(int* p_id, void (*p_callback)(void*), unsigned int p_delay); // calls it every p_delay ms
	void KillPeriodicEvent(int* p_id);
	int CreateNamedMutex(LPCSTR p_name, Platform::sLock** p_mutex);
	void CloseMutex(Platform::sLock** p_mutex);
	Platform::sLock* LockNamedMutex(LPCSTR p_name, int p_wait); // 0 if it could not be taken
	void UnlockNamedMutex(Platform::sLock** p_mutex);
};

extern cMMTimer g_timer;
extern cMMTimer* g_pTimer;

#endif // MMTIMER_H
