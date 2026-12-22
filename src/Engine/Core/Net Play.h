#ifndef NETPLAY_H
#define NETPLAY_H

// PLUS: what the game asks of rollback netplay (port/netplay.cpp, NETWORKING.md "Plus: rollback netplay"). A build
// without that unit leaves gpNetplay null.

class cObjectList;
class cGameLoopTimeController;

class cNetplayHooks {
public:
	virtual void Frame() = 0; // every main loop pass, before the ticks
	// 1: netplay ran this pass's ticks; p_dt is for drawing
	virtual int RunTicks(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_tickTime, float& p_dt) = 0;
	virtual void BeforeTick(cGameLoopTimeController* p_timer) = 0; // the ordinary loop's ticks
	virtual int AfterTick(cGameLoopTimeController* p_timer) = 0;   // 1: no more ticks in this pass
	virtual int Resimulating() = 0; // a tick is run again: what leaves the game's memory is not done a second time
	virtual int Hold(void* p_unknown) = 0; // 1: netplay keeps this sound buffer, a rolled back tick may want it again
	virtual int Active() = 0;       // no pause
};

extern cNetplayHooks* gpNetplay;

inline int NetResim()
{
	return gpNetplay && gpNetplay->Resimulating();
}

inline int NetHold(void* p_unknown)
{
	return gpNetplay && gpNetplay->Hold(p_unknown);
}

#endif // NETPLAY_H
