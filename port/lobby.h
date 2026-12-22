// PLUS: the multiplayer lobby (port/lobby.cpp): what the two players choose, and its page in the game's menu.
// port/netplay.cpp sends it to the other side and starts the race from it. Not rolled back: nothing here changes while
// a race runs.
#ifndef PLUS_LOBBY_H
#define PLUS_LOBBY_H

#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Game Code/Game Objects/Character Info.h"

class cMenuManager;

namespace Lobby
{
enum eMode { eModeRace, eModeLeague, eModeTour, eModeCount };
enum { c_maxRaces = 5, c_players = 2, c_nameSize = 9 };

// A car and its driver. Plain 32-bit data: it goes over the wire as it is, and Valid() is asked of what arrives.
struct sLoadout {
	sBrickCreationWrapper bricks;
	sCharacterInfo character;
	int male;
	char name[12];
};

// One player's part of the lobby.
struct sPlayer {
	sLoadout loadout;
	int ready;
	int round; // the series round this player is ready for
	int cards[tTourCardCount]; // tour: the upgrade cards picked in the running series
};

struct sRace {
	int world, track, laps;
};

// The host's part: the choice, and the running series.
struct sSeries {
	int mode, world, track; // the choice; a race uses world and track, a league the world
	int count, round;       // races of the running series and those done; count 0: none running
	sRace races[c_maxRaces];
	unsigned int seed;
	int points[c_players + 1]; // host, joiner, Rocket Racer
};

struct sState {
	sPlayer me, peer;
	sSeries series;
	int host;
	int connected;  // the other side answers
	int peerLoadout; // peer.loadout is one that Valid() took
	const char* note; // a line about the connection, or 0
	int leave;        // the player chose LEAVE
	int autoReady;    // /netauto
};

sState& State();

// 1: safe to build a car and a driver from. Needs the front end (the brick list); 0 without it.
int Valid(const sLoadout& p_loadout);
int ValidSeries(const sSeries& p_series);
int FrontEnd(); // the front end is up
// The loadout of a player who chose nothing; p_car: a prebuilt car's number, -1 for the place's usual.
void Default(sLoadout& p_loadout, int p_place, int p_car);
// The host: the races of a new series from the choice, unless one is running.
void StartSeries(sSeries& p_series, unsigned int p_seed, int p_laps);
int SeriesRunning(const sSeries& p_series);
int ValidCards(const int* p_cards);
// This player has a tour card to pick before the next race.
int Picking();
void Pick(int p_slot); // one of the three offered

// The menu page.
void MenuText(cMenuManager* p_menu);   // the rows, before the menu lays them out
void MenuLayout(cMenuManager* p_menu); // places them and makes the models
int MenuSelect(cMenuManager* p_menu, int p_item);
void Refresh(cMenuManager* p_menu); // every frame the page is up
void Remove(cMenuManager* p_menu);  // the page goes: frees the models, text sizes as they were
void Close();                       // frees the models
} // namespace Lobby

#endif
