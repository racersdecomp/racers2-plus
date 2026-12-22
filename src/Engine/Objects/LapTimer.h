#ifndef LAPTIMES_H
#define LAPTIMES_H

#include "Engine/Objects/Object Control.h"

// Unit 0x4c1630 - 0x4c1cb0: lap timers. cLapTimerManager owns eight cLapTimer objects ("Lap Timer %d")
// and a shared pool of floats ("LapTimesMemStore") from which each timer gets its lap list and
// its sorted best-times list. The class names are guesses based on those strings.

// Time formatted as "MM:SS:HH" (the separator is chosen by the caller).
// SIZE 0x09
struct cTimerText {
	cTimerText(float p_time, unsigned char p_separator);
	void SetBlankTime(char p_c);    // fill all digits with p_c
	void ConvertTimeToText(float p_time); // format

	char m_Text[9]; // 0x00
};

// Description of a lap timer: the sInitCObject head and the sizes of its two lists. UNSURE-NAME: PS2 names no
// cLapTimer ctor or desc type; sInit<Class> deriving sInitCObject is the PS2 pattern (sInitAmbientLight DWARF).
// SIZE 0x3c
struct sInitLapTimer : public sInitCObject {
	sInitLapTimer(const sInitCObject& p_head) : sInitCObject(p_head) {}

	int m_maxLaps;              // 0x34
	int m_maxBest;              // 0x38
};

// Running time split into whole seconds and the fraction of the current second.
// SIZE 0x08
struct sLapTime {
	sLapTime(float p_sec, float p_frac) : Sec(p_sec), Frac(p_frac) {}
	void Clear() // stores through the clock's own this: the reset keeps the paused-flag load below them
	{
		Frac = 0;
		Sec = 0;
	}

	float Sec;  // 0x00
	float Frac; // 0x04
};

// SIZE 0x8c
// VTABLE: LEGORACERS2 0x5363d8
class cLapTimer : public cObject {
public:
	cLapTimer(sInitLapTimer* p_desc);
	~cLapTimer();

	void InitialiseObject();        // vtable+0x10: reset
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14: vtable+0x14: 0x403910
	int UpdateObject(float p_dt); // VTable0x18 (inline, below)
	// FUNCTION: LEGORACERS2 0x4c1820
	virtual int GetObjectSize() { return sizeof(cLapTimer); }

	int NewLap(); // end of lap: record it, returns nonzero for a new best

	// UNSURE-NAME: invented helper name.
	void Reset() // the checkpoint supervisor's restart
	{
		RaceTime.Clear();
		CurrentLapTime.Clear();
		NumBestLapTimes = 0;
		NumLapTimes = 0;
	}

	int Paused;      // 0x58
	sLapTime RaceTime; // 0x5c race time
	sLapTime CurrentLapTime;   // 0x64 time of the current lap
	float PreviousLapTime;   // 0x6c
	float SplitTime;     // 0x70
	int MaxLapTimesToStore;     // 0x74
	int NumLapTimes;     // 0x78
	float* pLapTimes;     // 0x7c
	int MaxBestLapTimesToStore;     // 0x80
	int NumBestLapTimes;     // 0x84
	float* pBestLapTimes;     // 0x88 sorted, fastest first
};

// FUNCTION: LEGORACERS2 0x4c1830
inline int cLapTimer::UpdateObject(float p_dt)
{
	if (Paused) {
		return 0;
	}

	RaceTime.Frac += p_dt;
	while (RaceTime.Frac > 1.0f) {
		RaceTime.Frac -= 1.0f;
		RaceTime.Sec += 1.0f;
	}

	CurrentLapTime.Frac += p_dt;
	while (CurrentLapTime.Frac > 1.0f) {
		CurrentLapTime.Frac -= 1.0f;
		CurrentLapTime.Sec += 1.0f;
	}

	return 1;
}

struct sInitCObject;
// SIZE 0x80
// VTABLE: LEGORACERS2 0x53642c
class cLapTimerManager : public cObject {
public:
	cLapTimerManager(sInitCObject* p_desc);

	void InitialiseObject();           // vtable+0x10: create the timers on first use
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14: vtable+0x14: 0x403910
	void ShutDownObject();           // vtable+0x1c: destroy the timers
	// FUNCTION: LEGORACERS2 0x4c1a50
	virtual int GetObjectSize() { return sizeof(cLapTimerManager); }

	cLapTimer* GetLapTimer(int p_maxLaps, int p_maxBest); // get a free timer
	void RequestLapTimesMemStore(cLapTimer* p_timer, int p_maxLaps, int p_maxBest);

	cLapTimer* m_Timers[8]; // 0x58
	float* m_pPool;          // 0x78
	int m_PoolUsed;         // 0x7c
	void FreeLapTimer(cLapTimer*); // PS2, dead-stripped; STAND-IN body
	void FreeLapTimesMemStore(cLapTimer*); // PS2, dead-stripped; STAND-IN body
};

#endif // LAPTIMES_H
