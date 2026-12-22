#include "Engine/Objects/LapTimer.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Objects/Object Flags.h"

#include <stdio.h>

// 0x4c1630 / 0x4c1640: maths.h initialiser thunk (not annotated).

// FUNCTION: LEGORACERS2 0x4c1650
cTimerText::cTimerText(float p_time, unsigned char p_separator)
{
	m_Text[5] = p_separator;
	m_Text[2] = p_separator;
	m_Text[8] = 0;
	ConvertTimeToText(p_time);
}

// FUNCTION: LEGORACERS2 0x4c1680
void cTimerText::SetBlankTime(char p_c)
{
	m_Text[1] = p_c;
	m_Text[0] = p_c;
	m_Text[4] = p_c;
	m_Text[3] = p_c;
	m_Text[7] = p_c;
	m_Text[6] = p_c;
}

// FUNCTION: LEGORACERS2 0x4c16a0
void cTimerText::ConvertTimeToText(float p_time)
{
	if (p_time < 0.0f) {
		SetBlankTime('-');
		return;
	}

	int seconds = FloatToInt(p_time - 0.49f);
	int minutes = seconds / 60;
	seconds -= minutes * 60;
	int hundredths = FloatToInt(p_time * 100.0f) % 100;

	m_Text[0] = (minutes / 10) % 10 + '0';
	m_Text[1] = minutes % 10 + '0';
	m_Text[3] = (seconds / 10) % 10 + '0';
	m_Text[4] = seconds % 10 + '0';
	m_Text[6] = (hundredths / 10) % 10 + '0';
	m_Text[7] = hundredths % 10 + '0';
}

// FUNCTION: LEGORACERS2 0x4c17b0
cLapTimer::cLapTimer(sInitLapTimer* p_desc)
	: cObject(tGeneral, p_desc, 0), Paused(1), RaceTime(0, 0), CurrentLapTime(0, 0), PreviousLapTime(0),
	  SplitTime(0), MaxLapTimesToStore(p_desc->m_maxLaps), NumLapTimes(0), pLapTimes(0),
	  MaxBestLapTimesToStore(p_desc->m_maxBest), NumBestLapTimes(0), pBestLapTimes(0)
{
}

// 0x4c18c0: cLapTimer's scalar deleting destructor (compiler-generated).

// FUNCTION: LEGORACERS2 0x4c18e0
void cLapTimer::InitialiseObject()
{
	cObject::InitialiseObject();
	Paused = 1;
	PreviousLapTime = 0;
	SplitTime = 0;
	NumLapTimes = 0;
	NumBestLapTimes = 0;
	pLapTimes = 0;
	pBestLapTimes = 0;
	// PORT: were read from pDesc, a local of cLapTimerManager::InitialiseObject that is gone by now; both are 0 there
	MaxBestLapTimesToStore = 0;
	MaxLapTimesToStore = 0;
}

// SYNTHETIC: LEGORACERS2 0x4c18c0
// cLapTimer::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4c1920
cLapTimer::~cLapTimer()
{
}

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN, size fitted: PS2 cLapTimerManager::FreeLapTimer is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (96 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cLapTimerManager::FreeLapTimer(cLapTimer* p_timer)
{
	volatile int fill;

	fill++; fill++; fill++; fill++; fill++; fill++;

	FreeLapTimesMemStore(p_timer);
	p_timer->GetControl().SetUpdateSleep(1);
}

// FUNCTION: LEGORACERS2 0x4c1930
int cLapTimer::NewLap()
{
	float time = CurrentLapTime.Sec + CurrentLapTime.Frac;
	int best = 0;

	if (NumBestLapTimes == 0 || time < pBestLapTimes[0]) {
		best = 1;
	}

	if (NumLapTimes < MaxLapTimesToStore) {
		pLapTimes[NumLapTimes] = time;
		NumLapTimes++;
	}

	if (NumBestLapTimes < MaxBestLapTimesToStore || (NumBestLapTimes > 0 && time < pBestLapTimes[NumBestLapTimes - 1])) {
		float* dst = &pBestLapTimes[NumBestLapTimes];
		if (NumBestLapTimes == MaxBestLapTimesToStore) {
			dst--;
		}

		float* src = dst - 1;
		while (src >= pBestLapTimes && time < *src) {
			*dst-- = *src--;
		}

		*dst = time;
		if (NumBestLapTimes < MaxBestLapTimesToStore) {
			NumBestLapTimes++;
		}
	}

	PreviousLapTime = time;
	CurrentLapTime = sLapTime(0, 0);
	return best;
}

// FUNCTION: LEGORACERS2 0x4c1a10
cLapTimerManager::cLapTimerManager(sInitCObject* p_desc) : cObject(tGeneral, p_desc, 0)
{
	m_pPool = 0;
	m_PoolUsed = 0;
	for (int i = 0; i < 8; i++) {
		m_Timers[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4c1a60
void cLapTimerManager::InitialiseObject()
{
	if (!GetControl().GetMemAlloced()) {
		char name[16];
		m_pPool = (float*) cMemorySystem::GetMemorySys()->GetMemory(0x1e0, "LapTimesMemStore");

		sInitCObject header(cObjectControl(1, 1, 1, 0, 0, 0, 0, 0, 0, 0), &String24(""), &Name);
		sInitLapTimer desc(header);
		desc.m_maxLaps = 0;
		desc.m_maxBest = 0;

		for (int i = 0; i < 8; i++) {
			sprintf(name, "Lap Timer %d", i);
			desc.ObjName = String24(name);
			m_Timers[i] = new cLapTimer(&desc);
			m_Timers[i]->GetControl().SetNoAutoDelete(1);
		}
	}

	cObject::InitialiseObject();

	for (int i = 0; i < 8; i++) {
		m_Timers[i]->InitialiseObject();
	}
}

// STAND-IN, size fitted: PS2 cLapTimerManager::FreeLapTimesMemStore is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (160 bytes, 12 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cLapTimerManager::FreeLapTimesMemStore(cLapTimer* p_timer)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	rand(); rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++;

	m_PoolUsed -= p_timer->MaxLapTimesToStore;
	m_PoolUsed -= p_timer->MaxBestLapTimesToStore;
	p_timer->pLapTimes = 0;
	p_timer->pBestLapTimes = 0;
	p_timer->MaxLapTimesToStore = 0;
	p_timer->MaxBestLapTimesToStore = 0;
}

// FUNCTION: LEGORACERS2 0x4c1b80
void cLapTimerManager::ShutDownObject()
{
	int i;
	for (i = 7; i >= 0; i--) {
		m_Timers[i]->ShutDownObject();
	}

	cObject::ShutDownObject();

	for (i = 7; i >= 0; i--) {
		delete m_Timers[i];
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_pPool);
}

// FUNCTION: LEGORACERS2 0x4c1be0
cLapTimer* cLapTimerManager::GetLapTimer(int p_maxLaps, int p_maxBest)
{
	cLapTimer** p = m_Timers;
	int i = 0;
	for (; i < 8; i++, p++) {
		cLapTimer* timer = *p;
		if (timer->GetControl().EditorSleepAll | timer->GetControl().GetUpdateSleep()) {
			RequestLapTimesMemStore(timer, p_maxLaps, p_maxBest);
			timer->RaceTime.Frac = 0;
			timer->RaceTime.Sec = 0;
			timer->CurrentLapTime.Frac = 0;
			timer->CurrentLapTime.Sec = 0;
			timer->NumBestLapTimes = 0;
			timer->NumLapTimes = 0;
			timer->GetControl().SetUpdateSleep(0);
			return timer;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4c1c50
void cLapTimerManager::RequestLapTimesMemStore(cLapTimer* p_timer, int p_maxLaps, int p_maxBest)
{
	if (p_maxLaps > 0) {
		p_timer->pLapTimes = m_pPool + m_PoolUsed;
		m_PoolUsed += p_maxLaps;
	}

	if (p_maxBest > 0) {
		p_timer->pBestLapTimes = m_pPool + m_PoolUsed;
		m_PoolUsed += p_maxBest;
	}

	p_timer->MaxLapTimesToStore = p_maxLaps;
	p_timer->MaxBestLapTimesToStore = p_maxBest;
}
