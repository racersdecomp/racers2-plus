#ifndef NETPLAY_H
#define NETPLAY_H

// PLUS: what the game asks of rollback netplay (port/netplay.cpp, NETWORKING.md "Plus: rollback netplay"). A build
// without that unit leaves gpNetplay null.

class cObjectList;
class cGameLoopTimeController;
class cMenuManager;

class cNetplayHooks {
public:
	virtual void Frame() = 0; // every main loop pass, before the ticks
	// 1: netplay ran this pass's ticks; p_dt is for drawing
	virtual int RunTicks(cObjectList* p_list, cGameLoopTimeController* p_timer, float p_tickTime, float& p_dt) = 0;
	virtual void BeforeTick(cGameLoopTimeController* p_timer) = 0; // the ordinary loop's ticks
	virtual int AfterTick(cGameLoopTimeController* p_timer) = 0;   // 1: no more ticks in this pass
	virtual int Resimulating() = 0; // a tick is run again: what leaves the game's memory is not done a second time
	virtual int Ticking() = 0;      // a tick by netplay's own count, which may be ahead of or behind this machine's clock
	virtual int Hold(void* p_unknown) = 0; // 1: netplay keeps this sound buffer, a rolled back tick may want it again
	virtual int Active() = 0;       // no pause
	virtual int LocalRacer() = 0;   // in a race of netplay: which racer this machine's player drives; else -1
	virtual int Racers() = 0;             // how many players race; 0: no race of netplay
	virtual int GridPlace(int p_racer) = 0; // from 1
	virtual float FinishLimit() = 0;      // seconds the others have after the first has finished; 0: no limit
	virtual void Draw() = 0;              // over everything else: messages, the countdown, the emotes
	// The lobby: a page of the game's menu (port/lobby.cpp).
	virtual int InLobbyRace() = 0;  // the race was started from the lobby: it goes back there
	virtual void MenuText(cMenuManager* p_menu) = 0;
	virtual void MenuLayout(cMenuManager* p_menu) = 0;
	virtual int MenuSelect(cMenuManager* p_menu, int p_item) = 0;
	virtual int MenuSide(cMenuManager* p_menu, int p_item, int p_step) = 0; // left (-1) or right (1) on a row; 1: done
	virtual int MenuBack(cMenuManager* p_menu) = 0;                         // 1: it was a sub-page
	virtual int MenuVertical(int p_item, int p_step) = 0; // up (-1) or down (1) from a row -> the row; -1: the next one
	virtual void MenuRemove(cMenuManager* p_menu) = 0;
	virtual int BackToLobby() = 0;        // the front end starts, and its first page is the lobby's
	virtual int GoOnline() = 0;           // from the menu: the page where a room is opened or a code entered. 0: not possible
	virtual int WantsText() = 0;          // a code or a name is being entered: typed characters go to Typed
	virtual void Typed(unsigned int p_char) = 0;
	virtual wchar_t* NameToEnter() = 0;   // the page for a name is there for the one online: what it begins with, else 0
	virtual void NameEntered(const wchar_t* p_name) = 0;
	virtual const char* RacerName(int p_racer) = 0; // in a race of netplay
};

extern cNetplayHooks* gpNetplay;

inline int NetResim()
{
	return gpNetplay && gpNetplay->Resimulating();
}

inline int NetTicking()
{
	return gpNetplay && gpNetplay->Ticking();
}

inline int NetHold(void* p_unknown)
{
	return gpNetplay && gpNetplay->Hold(p_unknown);
}

// Which racer this machine's player drives in a netplay race, else -1. Such a race is of the split screen's type (its rules
// for people without computer drivers), but each machine shows only its own player's view: one camera and one HUD, number 0.
inline int NetLocalRacer()
{
	return gpNetplay ? gpNetplay->LocalRacer() : -1;
}

inline int NetRacers()
{
	return gpNetplay ? gpNetplay->Racers() : 0;
}

inline int NetGridPlace(int p_racer)
{
	return gpNetplay->GridPlace(p_racer);
}

inline float NetFinishLimit()
{
	return gpNetplay ? gpNetplay->FinishLimit() : 0.0f;
}

// The racer that "the player" is where the original means racer 0.
inline int LocalRacer()
{
	int racer = NetLocalRacer();
	return racer < 0 ? 0 : racer;
}

// Put one at the start of what a tick does for this machine's view only (HUD, weather around the camera, film cameras):
// it then draws from a random stream of its own. The cosmetic stream must stay the same on all machines, whatever each of
// them shows: loose bricks are placed with it, and those are physical objects.
class cLocalView {
public:
	cLocalView() : m_on(NetLocalRacer() >= 0) { if (m_on) Swap(); }
	~cLocalView() { if (m_on) Swap(); }

private:
	static void Swap(); // Object Control.cpp
	int m_on;
};

#endif // NETPLAY_H
