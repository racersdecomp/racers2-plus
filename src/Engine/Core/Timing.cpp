#include "Engine/Core/Timing.h"

#include "Engine/Core/maths.h"
#include "platform/Platform.h"

// 0x4b2940 (jmp thunk) / 0x4b2950: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x654c1c), from maths.h. Not annotated.

// FUNCTION: LEGORACERS2 0x4b2960
cMDTimer* gpTimer()
{
	static cMDTimer MDTimer;
	return &MDTimer;
}

// 0x4b29a0: compiler-generated destructor thunk for MDTimer, registered with atexit.

// FUNCTION: LEGORACERS2 0x4b29b0
// PORT: the platform's clock has a known frequency; the original measured the time stamp counter's for 250 ms.
cMDTimer::cMDTimer()
{
	m_Depth = 0;
	m_TicksPerSec = Platform::CounterFrequency();
	// PORT: 10000 is what the original's float loop gives when it takes no measurable time. Only the first detail level is
	// chosen from it, and every machine that runs the port is fast enough for the highest.
	m_Speed = 10000;
	ResetTimers();
}

// FUNCTION: LEGORACERS2 0x4b2b70
void cMDTimer::ResetTimers()
{
	m_Last = ReadTimeStampCounter();
	m_Start = m_Last;
}

// PORT: these read the platform's clock, not the time stamp counter.
// FUNCTION: LEGORACERS2 0x4b2b90
void cMDTimer::StartTiming()
{
	m_Stack[m_Depth++] = Platform::Counter();
}

// FUNCTION: LEGORACERS2 0x4b2bc0
__int64 cMDTimer::StopTiming()
{
	return Platform::Counter() - m_Stack[--m_Depth];
}

// FUNCTION: LEGORACERS2 0x4b2c00
__int64 cMDTimer::ReadTimeStampCounter()
{
	return Platform::Counter();
}

// FUNCTION: LEGORACERS2 0x4b2c30
unsigned long cMDTimer::GetTimeInMilliSeconds()
{
	return Platform::Milliseconds();
}

// FUNCTION: LEGORACERS2 0x4b2c40
void cMDTimer::GetTimeInMicroSeconds(unsigned int* p_sec, unsigned int* p_usec)
{
	__int64 ticks = ReadTimeStampCounter() - m_Start;
	__int64 sec = ticks / m_TicksPerSec;
	__int64 usec = (ticks - sec * m_TicksPerSec) * 1000000 / m_TicksPerSec;
	*p_sec = (unsigned int) sec;
	*p_usec = (unsigned int) usec;
}

// FUNCTION: LEGORACERS2 0x4b2cc0
__int64 cMDTimer::GetRelativeTimeInMicroSeconds()
{
	__int64 now = ReadTimeStampCounter();
	__int64 usec = (now - m_Last) * 1000000 / m_TicksPerSec;
	m_Last = now;
	return usec;
}
