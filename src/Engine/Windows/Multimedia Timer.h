#ifndef MMTIMER_H
#define MMTIMER_H

#include <windows.h>

// The controller polling timer and its named mutex (0x4f4a00 - 0x4f4c30). g_pTimer points at the only instance, g_timer,
// while it is started. The class name is a guess.
// PORT: the timer is the platform layer's, which also sets the timer resolution; the mutexes go with the input step.
class cMMTimer {
public:
	static int Start(); // point g_pTimer at g_timer
	static void Stop(); // clear g_pTimer
	int StartPeriodicEvent(int* p_id, void (*p_callback)(void*), unsigned int p_delay); // calls it every p_delay ms
	void KillPeriodicEvent(int* p_id);
	int CreateNamedMutex(LPCSTR p_name, HANDLE* p_mutex);                            // CreateMutexA
	void CloseMutex(HANDLE* p_mutex);                                                // CloseHandle
	HANDLE LockNamedMutex(LPCSTR p_name, int p_wait); // open and wait; 0 if it could not be taken
	void UnlockNamedMutex(HANDLE* p_mutex);           // release and close
};

extern cMMTimer g_timer;
extern cMMTimer* g_pTimer;

#endif // MMTIMER_H
