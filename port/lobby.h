// PLUS: the multiplayer lobby (port/lobby.cpp): what the players choose, and its pages in the game's menu.
// port/netplay_room.cpp sends it to the others, port/netplay.cpp starts the race from it. Not rolled back: nothing here
// changes while a race runs.
#ifndef PLUS_LOBBY_H
#define PLUS_LOBBY_H

#include "Game Code/Bricks/Brick Creation.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Game Code/Game Objects/Character Info.h"
#include "port/player_name.h"

class cMenuManager;

namespace TourShop
{
struct sShop;
}

namespace Lobby
{
int IsCharacter(const sCharacterInfo& p_who); // its parts are among the game's
// Two words, as for a player who has typed no name; by any number.
void MadeName(unsigned int p_words, char* p_name, int p_size);
enum eMode { eModeRace, eModeLeague, eModeTour, eModeCount };
enum { c_maxRaces = 10, c_players = 8, c_nameWords = 24 };

// A car and its driver. Plain 32-bit data: it goes over the wire as it is, and Valid() is asked of what arrives.
struct sLoadout {
	sBrickCreationWrapper bricks;
	sCharacterInfo character;
	int male;
	int alien; // 1: shown as one, whoever character is
	char name[::PlayerName::c_size]; // what he typed, "" for none. Only shown: LoadoutHash leaves it out, so it is the last one here
};

// One player's part of the lobby.
struct sPlayer {
	int present;
	int known;   // loadout is his, and Valid() took it
	sLoadout loadout;
	int ready;
	int round;   // the series round this player is ready for
	int cards[tTourCardCount]; // tour: the stat levels and cards bought in the running series
	int away;    // still in the last race
	int linked, rtt;
	int rating;  // port/rating.h; 0: not known yet
	int left;    // he said goodbye
};

struct sRace {
	int world, track, laps;
};

// The leader's part: the choice, and the running series. It goes over the wire as it is.
struct sSeries {
	int mode, world, track; // the choice; a race uses world and track, a league the world
	int count, round;       // races of the running series and those done; count 0: none running
	int tourRaces;          // the choice: how long a tour is
	sRace races[c_maxRaces];
	unsigned int seed;
	int points[c_players];  // by slot
	int earned[c_players];  // the tour: points to spend on stats and cards, all told; by slot
};

enum { c_code = 6 }; // letters of a room code
enum eWish { eWishNothing, eWishOpen, eWishJoin, eWishCancel /* on the way into a room */ };

struct sState {
	sPlayer players[c_players]; // by slot
	int me, leader;
	sSeries series;
	int connected;    // in a room; until then a page says so and has CANCEL
	int locked;       // a race is about to start: nothing may change
	const char* note; // a line about the connection, or 0
	const char* detail; // a smaller one below it, or 0
	int leave;        // the player chose LEAVE
	int kick, promote; // the leader chose this slot, or -1
	int autoReady;    // /netauto
	int solo;         // not online: the page is where a tour alone is set up
	// Online by room code: the page before the room.
	int door;         // it is up
	eWish wish;       // what the player chose there
	char code[c_code + 1]; // as far as it is entered
	const char* room; // the code of the room this player is in or on the way to, or 0
	int opening;      // on the way into a room of his own
};

sState& State();
inline sPlayer& Mine() { return State().players[State().me]; }
int Leads();
int Count();

// 1: safe to build a car and a driver from. Needs the front end (the brick list); 0 without it.
int Valid(const sLoadout& p_loadout);
int ValidSeries(const sSeries& p_series);
void TakeSeries(const sSeries& p_series); // the leader's
int FrontEnd(); // the front end is up
// The loadout of this player's profile, which is made from what there is if he has none yet: the name from plus.cfg, the driver last built, a car
// by p_random. p_car: another one for this run: a prebuilt car's number, 100 and up: a special vehicle, -1: none.
void Default(sLoadout& p_loadout, int p_car, unsigned int p_random);
// The leader: the races of a new series from the choice, unless one is running.
void StartSeries(sSeries& p_series, unsigned int p_seed, int p_laps);
int SeriesRunning(const sSeries& p_series);
int ValidCards(const int* p_cards);
// The tour, after a race: points to spend, more the further back. p_order: the slots of those still here, the winner first.
void Pay(sSeries& p_series, const int* p_order, int p_count, int p_last); // a tour's race: points and money
// This player has not yet finished in the shop before the next race.
int Picking();
int ShopNow(TourShop::sShop& p_shop); // the own shop, filled in; 1: it is still to do
void Shopped();                       // done with it
void Shop(); // does the shopping by itself (/netauto)

void Move(int p_slot); // the own player's slot is this one from now on
void Come(int p_slot);
void Go(int p_slot);
void Reset();          // no series, nobody ready
const char* NameOf(int p_slot); // as shown
wchar_t* NameToEnter();             // the page for the name is up, or about to be: what it begins with; else 0
void NameEntered(const wchar_t* p_name);

// The menu page.
void OpenSolo(); // the next one is a tour's setup, for one player: pushed by the 1 PLAYER menu
void MenuText(cMenuManager* p_menu);   // the rows, before the menu lays them out
void MenuLayout(cMenuManager* p_menu); // places them and makes the models
int MenuSelect(cMenuManager* p_menu, int p_item);
int MenuSide(cMenuManager* p_menu, int p_item, int p_step);
int MenuBack(cMenuManager* p_menu);
int MenuVertical(int p_item, int p_step);
void Refresh(cMenuManager* p_menu); // every frame the page is up
void Remove(cMenuManager* p_menu);  // the page goes: frees the models, text sizes as they were
void Close();                       // frees the models
int Choosing();                     // the driver's or the car's screens are up instead of the page
void Draw();                        // the list of players, over the page
void Door();                        // to the page before the room
int Typing();                       // the code's row is selected there
int ChoosingDriver();
// The profile's car, if it was built by the player and the save in play no longer has it: a place for it beside p_world's cars.
int OfferKeptCar(int p_world);
sBrickCreationWrapper* KeptCar();   // where it then is
int Naming();                       // the page for the name is up
void Typed(unsigned int p_char);
} // namespace Lobby

#endif
