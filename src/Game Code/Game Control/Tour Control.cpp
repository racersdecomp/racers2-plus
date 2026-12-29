// PLUS: the tour mode (Tour Control.h, PLUS.md). Its own draws of tracks and cards do not touch the game's random
// generators. The stats go through the race setup (Secondaries.cpp) as adventure's upgrades do, but for the shield;
// the rest is asked for by the car's code.

#include "Game Code/Game Control/Tour Control.h"

#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Weather/Rain.h"
#include "Game Code/Weather/Snow.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/AI/Berg AI.h" // sAIEventData
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Game Code/Weapons/Lego Weapons.h"
#include "Game Code/Weapons/Weapons Manager.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace
{
struct sTourCardInfo {
	const char* m_Name;
	int m_Max;
};

const sTourCardInfo s_Cards[tTourCardCount] = {
	{"POWER", 5},
	{"SHIELD", 5},
	{"GRIP", 5},
	{"TURBO", 3},
	{"OIL SLICK", 3},
	{"ICE SPIKES", 3},
	{"MARS SHIELD", 2},
	{"OFF-ROAD TYRES", 2},
	{"SCRAPPER", 2},
	{"LUCKY DIP", 2},
	{"HEAD START", 2},
	{"DOUBLE SHOT", 2},
	{"LUCKY BRICKS", 2},
	{"TRIGGER HAPPY", 2},
	{"CLEAN RUN", 2},
	{"BRICK ARMOUR", 2},
	{"HOARDER", 2},
	{"SLIPSTREAM", 2},
	{"BIG AIR", 2},
	{"DRIFTER", 2},
	{"BATTERING RAM", 2},
};

int s_Active;
unsigned int s_Random;
int s_Net;
unsigned int s_NetSeed; // of the race: online the lobby draws
int s_NetRound;
int s_Cards_[Tour::Players][tTourCardCount]; // one player: the first row
int s_Points[Tour::Players]; // of the standings
int s_Gained[Tour::Players]; // of those, in the last race
int s_Earned[Tour::Players]; // points to spend, all told
int s_Places[Tour::Players]; // in the last race
int s_Racers;
int s_Shopper;
int s_Couch;
int s_Length = Tour::UsualRaces;
int s_LengthSet;    // /tourraces has been looked at
float s_DropWait[Tour::Players];  // until the next oil or ice drop
float s_BlockLeft[Tour::Players]; // the shield is up
float s_BlockWait[Tour::Players]; // until it is charged again
int s_IceNext[Tour::Players];     // with both oil and ice, which is next
float s_RamWait[Tour::Players];   // until BATTERING RAM hits again
// All of these are game state: the netcode's snapshots take them back with the rest.
int s_Started[Tour::Players];      // HEAD START has seen the race
int s_Lap[Tour::Players];          // the highest it has seen
float s_Clean[Tour::Players];      // seconds of CLEAN RUN
float s_ScrapWait[Tour::Players];  // until SCRAPPER pays again
float s_Guard[Tour::Players];      // BRICK ARMOUR has just paid for a hit
int s_Shots[Tour::Players];        // weapons fired, for DOUBLE SHOT
int s_Again[Tour::Players];        // the kind it is about to hand back (0: none)
float s_AgainWait[Tour::Players];  // how long it keeps trying
int s_Spare[Tour::Players];        // the weapon held is that one: it does not count
int s_Dropping[Tour::Players];     // an oil or ice card is firing: not a weapon of the player's own
float s_Lit[Tour::Players][tTourCardCount]; // for how long each card's mark stays lit

// A card that works all the time it is called lights for a little longer than a tick.
void Light(int p_player, int p_card, float p_seconds = 0.15f)
{
	s_Lit[p_player][p_card] = p_seconds > s_Lit[p_player][p_card] ? p_seconds : s_Lit[p_player][p_card];
}

float Capped(float p_value)
{
	return p_value > 1.0f ? 1.0f : p_value;
}

// By the level held. The car's torque bonus is twice an engine upgrade.
float Power(int p_held) { return 0.08f * (float) p_held; }
float Grip(int p_held) { return 0.15f * (float) p_held; }
float Armour(int p_held) { return 0.12f * (float) p_held; } // of all damage
float Steady(int p_held) { return 0.15f * (float) p_held; } // of a weapon's shove
float BoostFill(int p_held) { return 60.0f / (float) p_held; } // seconds
float DropEvery(int p_held) { return 8.0f / (float) p_held; }
float BlockEvery(int p_held) { return 12.0f / (float) p_held; }
float Hoarder(int p_held) { return p_held > 1 ? 0.35f : p_held ? 0.2f : 0.0f; }
float CleanRate(int p_held) { return p_held > 1 ? 0.03f : 0.02f; }
float CleanMost(int p_held) { return p_held > 1 ? 0.5f : 0.3f; }
float Trigger(int p_held) { return p_held > 1 ? 0.4f : p_held ? 0.25f : 0.0f; }
float BrickCost(int p_held) { return p_held > 1 ? 0.06f : 0.1f; } // of the meter, per point of damage
int DoubleEvery(int p_held) { return p_held > 1 ? 2 : 3; }
// Of the boost meter a second.
float Slipstream(int p_held) { return p_held > 1 ? 0.2f : 0.12f; }
float BigAir(int p_held) { return p_held > 1 ? 0.6f : 0.35f; }
float Drifter(int p_held) { return p_held > 1 ? 0.3f : 0.18f; }
float RamEvery(int p_held) { return p_held > 1 ? 1.5f : 3.0f; } // seconds

// Power and the engine cards together.
const float c_mostTorque = 1.2f;

int Rounded(float p_value) { return (int) (p_value + 0.5f); }

cLegoCar* CarOf(cLegoRacer* p_racer)
{
	return p_racer->m_RacerType == tRacerTypeNormal ? ((cLegoNormalRacer*) p_racer)->m_pCar : 0;
}

} // namespace

void Tour::ResetRace()
{
	memset(s_DropWait, 0, sizeof(s_DropWait));
	memset(s_BlockLeft, 0, sizeof(s_BlockLeft));
	memset(s_BlockWait, 0, sizeof(s_BlockWait));
	memset(s_IceNext, 0, sizeof(s_IceNext));
	memset(s_RamWait, 0, sizeof(s_RamWait));
	memset(s_Started, 0, sizeof(s_Started));
	memset(s_Lap, 0, sizeof(s_Lap));
	memset(s_Clean, 0, sizeof(s_Clean));
	memset(s_ScrapWait, 0, sizeof(s_ScrapWait));
	memset(s_Guard, 0, sizeof(s_Guard));
	memset(s_Shots, 0, sizeof(s_Shots));
	memset(s_Again, 0, sizeof(s_Again));
	memset(s_AgainWait, 0, sizeof(s_AgainWait));
	memset(s_Spare, 0, sizeof(s_Spare));
	memset(s_Dropping, 0, sizeof(s_Dropping));
	memset(s_Lit, 0, sizeof(s_Lit));
}

int Tour::Couch()
{
	return s_Couch;
}

int Tour::Races()
{
	if (!s_LengthSet) {
		s_LengthSet = 1;
		if (HasCommandLineSwitch("/tourraces")) {
			const int races = GetCommandLineSwitchInt("/tourraces");
			s_Length = races < LeastRaces ? (int) LeastRaces : races > MostRaces ? (int) MostRaces : races;
		}
	}
	return s_Length;
}

void Tour::ChangeRaces(int p_step)
{
	const int kinds = MostRaces - LeastRaces + 1;
	s_Length = LeastRaces + (Races() - LeastRaces + p_step + kinds) % kinds;
}

void Tour::NetStart(const int (*p_cards)[tTourCardCount], unsigned int p_seed, int p_round)
{
	s_NetSeed = p_seed;
	s_NetRound = p_round;
	s_Net = 1;
	memcpy(s_Cards_, p_cards, sizeof(s_Cards_));
	ResetRace();
}

void Tour::NetEnd()
{
	if (s_Net) {
		s_Net = 0;
		memset(s_Cards_, 0, sizeof(s_Cards_));
	}
}

int Tour::Net()
{
	return s_Net;
}

int Tour::Player(cLegoRacer* p_racer)
{
	// Online every racer is a person; alone the computer's cars have stats and cards of their own.
	if (s_Net && p_racer->m_ControlType != tRacerControlHuman) {
		return -1;
	}
	if (p_racer->m_ControlType != tRacerControlHuman && p_racer->m_ControlType != tRacerControlComputer) {
		return -1;
	}
	for (int i = 0; i < gpRaceData->NumberOfRacers && i < Players; i++) {
		if (gpRaceData->m_pRacer[i] == p_racer) {
			return i;
		}
	}
	return -1;
}

int Tour::CardMax(int p_card)
{
	return s_Cards[p_card].m_Max;
}

int Tour::StatCost(int p_level)
{
	return p_level + 1;
}

int Tour::Spent(const int* p_held)
{
	int sum = 0;
	for (int i = 0; i < Stats; i++) {
		sum += p_held[i] * (p_held[i] + 1) / 2;
	}
	for (int i = Stats; i < tTourCardCount; i++) {
		sum += p_held[i] * CardCost;
	}
	return sum;
}

int Tour::FinalWorth(int p_races)
{
	return (p_races + 1) / 2;
}

void Tour::Award(const int* p_order, int p_count, int p_worth, int* p_points, int* p_earned)
{
	// Finishing higher never gets less of anything. Catch-up is for beating whoever leads the tour, not for losing.
	static const int c_points[Players] = {10, 8, 6, 5, 4, 3, 2, 1};
	int most = 0;
	for (int i = 0; i < Players; i++) {
		most = p_points[i] > most ? p_points[i] : most;
	}
	int leads[Players], first = p_count; // where the best placed leader finished; a leader not there is last
	for (int i = 0; i < Players; i++) {
		leads[i] = most > 0 && p_points[i] == most;
	}
	for (int k = p_count - 1; k >= 0; k--) {
		if (leads[p_order[k]]) {
			first = k;
		}
	}
	for (int k = 0; k < p_count && k < Players; k++) {
		const int player = p_order[k];
		p_earned[player] += 5 + (k == 0 ? 2 : k == 1 ? 1 : 0) + (most > 0 && !leads[player] && k < first ? 2 : 0);
		p_points[player] += c_points[k] * p_worth;
	}
}

void Tour::Deal(unsigned int p_seed, int p_round, int p_player, int p_reroll, const int* p_held, int* p_offered)
{
	int cards = 0;
	for (int i = Stats; i < tTourCardCount; i++) {
		cards += p_held[i];
	}
	unsigned int random = p_seed + 0x9e3779b9u * (unsigned int) (((p_round * 64 + cards) * 2 + p_reroll) * Players + p_player + 1);
	const auto draw = [&random](int p_most) {
		random = random * 1103515245u + 12345u;
		return (int) ((random >> 16) % (unsigned int) p_most);
	};
	int taken[tTourCardCount] = {};
	for (int slot = 0; slot < CardsOffered; slot++) {
		int pool[tTourCardCount];
		int count = 0;
		// The third, half of the time, is the next level of a card held.
		const int again = slot == 2 && draw(2);
		for (int pass = again ? 0 : 1; pass < 2 && !count; pass++) {
			for (int i = Stats; i < tTourCardCount; i++) {
				if (!taken[i] && p_held[i] < s_Cards[i].m_Max && (pass || p_held[i] > 0)) {
					pool[count++] = i;
				}
			}
		}
		p_offered[slot] = count ? pool[draw(count)] : -1;
		if (count) {
			taken[p_offered[slot]] = 1;
		}
	}
}

int Tour::Active()
{
	if (s_Net) {
		return gpRaceData->GameType == tGameTypeSplitScreen;
	}
	return s_Active && gpRaceData->RaceType == tRaceTypeLeague &&
		   gpRaceData->GameType == (s_Couch ? tGameTypeSplitScreen : tGameTypeOnePlayer);
}

void Tour::Start(int p_couch)
{
	s_Active = 1;
	s_Couch = p_couch;
	s_Net = 0;
	s_Random = HasCommandLineSwitch("/tourseed") ? (unsigned int) GetCommandLineSwitchInt("/tourseed")
												 : (unsigned int) time(0);
	memset(s_Cards_, 0, sizeof(s_Cards_));
	memset(s_Points, 0, sizeof(s_Points));
	memset(s_Earned, 0, sizeof(s_Earned));
	memset(s_Places, 0, sizeof(s_Places));
	s_Racers = 0;
	s_Shopper = 0;
	ResetRace();

	const int races = Races();
	int worlds[MostRaces], tracks[MostRaces];
	DrawRaces(s_Random, races, worlds, tracks);
	for (int i = 0; i < races; i++) {
		gpRaceData->LeagueWorldIDs[i] = worlds[i];
		gpRaceData->LeagueTrackIDs[i] = tracks[i];
		gpRaceData->LeagueNumLaps[i] = DefaultNumberOfLapsPerTrack[worlds[i] * 5 + tracks[i] - 1];
	}
	gpRaceData->RaceType = tRaceTypeLeague;
	gpRaceData->NumLeagueRaces = races;
	gpRaceData->CurrLeagueRace = 0;
	gpRaceData->NumLeagueWins = 0;
	gpRaceData->WorldID = gpRaceData->LeagueWorldIDs[0];
	gpRaceData->TrackID = gpRaceData->LeagueTrackIDs[0];
	gpRaceData->NumberOfLaps = gpRaceData->LeagueNumLaps[0];
}

void Tour::DrawRaces(unsigned int& p_random, int p_count, int* p_worlds, int* p_tracks)
{
	static const int Worlds[5] = {tWorldSandyBay, tWorldArctic, tWorldDino, tWorldMars, tWorldXalax};
	const int xalax = 4; // of those
	const auto draw = [&p_random](int p_most) {
		p_random = p_random * 1103515245u + 12345u;
		return (int) ((p_random >> 16) % (unsigned int) p_most);
	};
	const int plain = p_count - 1;
	int visited[5] = {0, 0, 0, 0, 0}; // the track of a world's first turn
	int bag[5], before = -1;
	for (int i = 0; i < plain; i++) {
		if (i % 5 == 0) {
			// Every world once, in a new order: not one twice in a row, and not Xalax right before Rocket Racer's there.
			const int last = plain - i <= 5 ? plain - i - 1 : -1;
			do {
				for (int k = 0; k < 5; k++) {
					const int other = draw(k + 1);
					bag[k] = bag[other];
					bag[other] = k;
				}
			} while (bag[0] == before || (last >= 0 && bag[last] == xalax));
		}
		const int world = bag[i % 5];
		// Tracks 1 to 4; 5 is a boss race. A second turn is on another one, so no race comes twice.
		const int track = visited[world] ? 1 + (visited[world] + draw(3)) % 4 : 1 + draw(4);
		visited[world] = track;
		p_worlds[i] = Worlds[world];
		p_tracks[i] = track;
		before = world;
	}
	p_worlds[plain] = tWorldXalax;
	p_tracks[plain] = 5;
}

int Tour::Cards(int p_card, int p_player)
{
	return Active() && p_player >= 0 && p_player < Players ? s_Cards_[p_player][p_card] : 0;
}

namespace
{
// A rival spends what it has: now and then a card of the simple ones, else the cheapest stat.
void RivalShop(int p_racer)
{
	static const int Simple[4] = {tTourCardOil, tTourCardIce, tTourCardTurbo, tTourCardHeadStart}; // none that has to be seen on the car
	int* held = s_Cards_[p_racer];
	for (int turn = 0; turn < 20; turn++) {
		const int money = s_Earned[p_racer] - Tour::Spent(held);
		int cards = 0, i;
		for (i = 0; i < 4; i++) {
			cards += held[Simple[i]];
		}
		const int card = Simple[(p_racer + cards) % 4];
		// A card for about every third stat level.
		if (money >= Tour::CardCost && held[card] < s_Cards[card].m_Max &&
			3 * cards < held[tTourStatPower] + held[tTourStatShield] + held[tTourStatGrip]) {
			held[card]++;
			continue;
		}
		int stat = -1;
		for (i = 0; i < Tour::Stats; i++) {
			const int which = (p_racer + i) % Tour::Stats;
			if (held[which] < s_Cards[which].m_Max && (stat < 0 || held[which] < held[stat])) {
				stat = which;
			}
		}
		if (stat < 0 || money < Tour::StatCost(held[stat])) {
			return;
		}
		held[stat]++;
	}
}
} // namespace

void Tour::OpenShop()
{
	s_Shopper = 0;
}

int Tour::Shopper()
{
	return s_Shopper;
}

int Tour::NextShopper()
{
	if (!s_Couch || s_Shopper) {
		return 0;
	}
	s_Shopper = 1;
	return 1;
}

int* Tour::Held(int p_player)
{
	return s_Cards_[p_player];
}

int Tour::Earned(int p_player)
{
	return s_Earned[p_player];
}

unsigned int Tour::Seed()
{
	return s_Random;
}

int Tour::RacePoints(int p_player)
{
	return s_Points[p_player];
}

int Tour::Standing(int p_player)
{
	int place = 1;
	for (int i = 0; i < s_Racers; i++) {
		place += s_Points[i] > s_Points[p_player];
	}
	return place;
}

int Tour::Racers()
{
	return s_Racers;
}

int Tour::Gained(int p_player)
{
	return s_Gained[p_player];
}

const char* Tour::CardName(int p_card)
{
	return s_Cards[p_card].m_Name;
}

void Tour::CardAbout(int p_card, int p_level, char* p_text)
{
	// No "%" in these: the menu's font has none.
	const int second = p_level > 1;
	const auto say = [&](const char* p_first, const char* p_next) {
		snprintf(p_text, AboutLength, "%s", second ? p_next : p_first);
	};
	switch (p_card) {
	case tTourStatPower:
		snprintf(p_text, AboutLength, "A STRONGER ENGINE.");
		break;
	case tTourStatShield:
		snprintf(p_text, AboutLength, "LESS DAMAGE, AND WEAPONS THROW YOU AROUND LESS.");
		break;
	case tTourStatGrip:
		snprintf(p_text, AboutLength, "BETTER GRIP IN THE CORNERS.");
		break;
	case tTourCardTurbo:
		snprintf(p_text, AboutLength, "YOUR BOOST METER FILLS BY ITSELF, FULL IN %d SECONDS.", Rounded(BoostFill(p_level)));
		break;
	case tTourCardOil:
		snprintf(p_text, AboutLength, "YOU DROP AN OIL SLICK BEHIND YOU EVERY %d SECONDS.", Rounded(DropEvery(p_level)));
		break;
	case tTourCardIce:
		snprintf(p_text, AboutLength, "YOU DROP ICE SPIKES BEHIND YOU EVERY %d SECONDS.", Rounded(DropEvery(p_level)));
		break;
	case tTourCardBlock:
		snprintf(p_text, AboutLength, "BLOCKS A WEAPON THAT HITS YOU, THEN RECHARGES FOR %d SECONDS.", Rounded(BlockEvery(p_level)));
		break;
	case tTourCardOffRoad:
		say("LEAVING THE ROAD SLOWS YOU HALF AS MUCH.", "LEAVING THE ROAD DOES NOT SLOW YOU AT ALL.");
		break;
	case tTourCardScrapper:
		say("A CRASH GIVES YOU A BOOST BRICK, BUT DOES DOUBLE DAMAGE.", "A CRASH GIVES YOU TWO BOOST BRICKS, BUT DOES DOUBLE DAMAGE.");
		break;
	case tTourCardLuckyDip:
		say("PICKUPS ARE AS GOOD AS IF YOU WERE ONE PLACE FURTHER BACK.", "PICKUPS ARE AS GOOD AS IF YOU WERE TWO PLACES FURTHER BACK.");
		break;
	case tTourCardHeadStart:
		say("START THE RACE WITH FULL BOOST.", "START EVERY LAP WITH FULL BOOST.");
		break;
	case tTourCardDoubleShot:
		say("EVERY THIRD WEAPON YOU FIRE COMES BACK TO FIRE AGAIN.", "EVERY SECOND WEAPON YOU FIRE COMES BACK TO FIRE AGAIN.");
		break;
	case tTourCardLuckyBricks:
		say("BETTER PICKUPS WHILE YOUR BOOST METER IS HALF FULL OR MORE.", "MUCH BETTER PICKUPS WHILE YOUR BOOST METER IS HALF FULL OR MORE.");
		break;
	case tTourCardTrigger:
		say("EVERY WEAPON YOU FIRE FILLS A QUARTER OF YOUR BOOST METER.", "EVERY WEAPON YOU FIRE GIVES YOU TWO BOOST BRICKS.");
		break;
	case tTourCardCleanRun:
		say("YOUR ENGINE GROWS STRONGER UNTIL YOU CRASH OR ARE HIT.", "YOUR ENGINE GROWS STRONGER, AND FASTER, UNTIL YOU CRASH OR ARE HIT.");
		break;
	case tTourCardBrickArmour:
		say("A WEAPON HIT COSTS BOOST INSTEAD OF BRICKS, IF YOU HAVE ENOUGH.", "A WEAPON HIT COSTS A LITTLE BOOST INSTEAD OF BRICKS.");
		break;
	case tTourCardHoarder:
		say("MORE ENGINE WHILE YOU HOLD A WEAPON.", "MUCH MORE ENGINE WHILE YOU HOLD A WEAPON.");
		break;
	case tTourCardSlipstream:
		say("FOLLOW A RIVAL CLOSELY TO FILL YOUR BOOST METER.", "FOLLOW A RIVAL CLOSELY TO FILL YOUR BOOST METER FAST.");
		break;
	case tTourCardBigAir:
		say("YOUR BOOST METER FILLS WHILE YOU ARE IN THE AIR.", "YOUR BOOST METER FILLS FAST WHILE YOU ARE IN THE AIR.");
		break;
	case tTourCardDrifter:
		say("YOUR BOOST METER FILLS WHILE YOU SLIDE.", "YOUR BOOST METER FILLS FAST WHILE YOU SLIDE.");
		break;
	case tTourCardRam:
		say("BOOST INTO A RIVAL TO HIT THEM LIKE A WEAPON.", "BOOST INTO RIVALS TO HIT THEM, TWICE AS OFTEN.");
		break;
	default:
		p_text[0] = 0;
		break;
	}
}

namespace
{
enum { eClear, eRain, eSnow };

struct sConditions {
	int weather, mirrored, reversed;
	int sky; // the world's first or second; -1: the track's own
};

// Half the races are clear; a third are mirrored and a third run backwards. No rain over the Arctic's snow, and no weather on Mars or in Xalax, where neither shows. Each world but
// Xalax has a second sky; the Dino one is rain cloud, so rain always has it.
sConditions Draw(unsigned int p_seed, int p_round, int p_world, int p_track)
{
	unsigned int random = p_seed + 0x6c8e9cf5u * (unsigned int) (p_round + 1);
	random ^= random >> 15;
	random *= 0x2c1b3c6du;
	random ^= random >> 13;
	const unsigned int roll = random % 4;
	sConditions drawn;
	drawn.weather = roll == 2 ? (p_world == tWorldArctic ? eSnow : eRain) : roll == 3 ? eSnow : eClear;
	if (p_world == tWorldMars || p_world == tWorldXalax) {
		drawn.weather = eClear;
	}
	drawn.mirrored = (random >> 8) % 3 == 0;
	// Not the boss races' tracks; on the Arctic's second the drivers cannot get round backwards.
	drawn.reversed = (random >> 16) % 3 == 0 && p_track <= 4 && !(p_world == tWorldArctic && p_track == 2);
	drawn.sky = p_world == tWorldXalax ? -1 : p_world == tWorldDino && drawn.weather == eRain ? 1 : (int) (random >> 24 & 1);
	return drawn;
}

// The race that is on. A switch forces each: /weather 1 or 2, /sky 0 or 1, /reverse.
sConditions Drawn()
{
	sConditions drawn = {eClear, 0, 0, -1};
	if (Tour::Active()) {
		const unsigned int seed = s_Net ? s_NetSeed : Tour::Seed();
		drawn = Draw(seed, s_Net ? s_NetRound : gpRaceData->CurrLeagueRace, gpRaceData->WorldID, gpRaceData->TrackID);
	}
	if (HasCommandLineSwitch("/weather")) {
		drawn.weather = GetCommandLineSwitchInt("/weather");
	}
	if (HasCommandLineSwitch("/sky")) {
		drawn.sky = GetCommandLineSwitchInt("/sky");
	}
	drawn.reversed |= HasCommandLineSwitch("/reverse") != 0;
	return drawn;
}

int Same(const char* p_a, const char* p_b) // whatever the case
{
	while (*p_a && toupper((unsigned char) *p_a) == toupper((unsigned char) *p_b)) {
		p_a++;
		p_b++;
	}
	return !*p_a && !*p_b;
}

// The two sky models of each world that has two.
const char* const Skies[4][2] = {{"SANDYBOX.MD2", "SANDYBOX_ALT.MD2"}, {"ARCTIC_SKYBOX.MD2", "ARCTIC_SKYBOXDRK.MD2"},
								 {"ADVENTURERS.MD2", "ADVENTURERS_RAIN.MD2"}, {"LOM_SKYBOX.MD2", "LOMNIGHT_SKYBOX.MD2"}};
} // namespace

namespace
{
const char* Words(const sConditions& p_drawn, int p_world)
{
	static char s_text[64];
	const sConditions& drawn = p_drawn;
	const char* sky = 0;
	if (drawn.sky == 1) {
		sky = p_world == tWorldSandyBay ? "SUNSET" : p_world == tWorldArctic ? "OVERCAST" : p_world == tWorldMars ? "NIGHT"
			: drawn.weather != eRain ? "STORM CLOUDS" : 0;
	}
	const char* parts[4] = {drawn.weather == eRain ? "RAIN" : drawn.weather == eSnow ? "SNOW" : 0, sky,
							drawn.mirrored ? "MIRRORED" : 0, drawn.reversed ? "REVERSED" : 0};
	s_text[0] = 0;
	for (int i = 0; i < 4; i++) {
		if (parts[i]) {
			strcat(s_text, s_text[0] ? ", " : " - ");
			strcat(s_text, parts[i]);
		}
	}
	return s_text;
}
} // namespace

const char* Tour::Conditions(unsigned int p_seed, int p_round, int p_world, int p_track)
{
	return Words(Draw(p_seed, p_round, p_world, p_track), p_world);
}

const char* Tour::Now()
{
	sConditions drawn = Drawn();
	drawn.mirrored = Mirrored();
	const char* text = Words(drawn, gpRaceData->WorldID);
	return *text ? text + 3 : text;
}

int Tour::Race()
{
	return (s_Net ? s_NetRound : gpRaceData->CurrLeagueRace) + 1;
}

int Tour::Mirrored()
{
	return Drawn().mirrored || ((gTheGameManager.pSecondaryManager->m_pCheatDetector->m_CheatsActivated >> tLegoCheatMirrorMode) & 1);
}

int Tour::Reversed()
{
	return Drawn().reversed;
}

const char* Tour::SkyModel(const char* p_model)
{
	static char s_name[0x80];
	const int sky = Drawn().sky;
	if (sky < 0 || sky > 1 || strlen(p_model) >= sizeof(s_name) - 24) {
		return p_model;
	}
	strcpy(s_name, p_model);
	char* file = strrchr(s_name, '\\');
	file = file ? file + 1 : s_name;
	for (int i = 0; i < 4; i++) {
		if (Same(file, Skies[i][0]) || Same(file, Skies[i][1])) {
			strcpy(file, Skies[i][sky]);
			return s_name;
		}
	}
	return p_model;
}

namespace
{
cObject* s_Weather; // what AddWeather made
}

void Tour::RemoveWeather()
{
	if (s_Weather) {
		s_Weather->ShutDownObject();
		delete s_Weather;
		s_Weather = 0;
	}
}

void Tour::AddWeather()
{
	const int weather = Drawn().weather;
	if (weather == eClear) {
		return;
	}
	// No layer of the track has it, so the track's unloading leaves it: RemoveWeather.
	const cObjectControl state(1, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	if (weather == eRain) {
		static sInitRain desc;
		desc.State = state;
		desc.m_numDrops = 500;
		s_Weather = new cWorldRainManager(&desc);
	}
	else {
		static sInitSnow desc;
		desc.State = state;
		desc.m_numFlakes = 400;
		desc.m_Mode = 0;
		s_Weather = new cWorldSnowManager(&desc);
	}
	s_Weather->InitialiseObject();
}

const char* Tour::NextRaceName(int p_race)
{
	static const char* const Names[5] = {"SANDY BAY", "ARCTIC", "DINO", "MARS", "XALAX"};
	if (p_race == gpRaceData->NumLeagueRaces - 1) {
		return "XALAX ARENA";
	}
	return Names[gpRaceData->LeagueWorldIDs[p_race]]; // eWorld counts in this order
}

float Tour::EngineUpgrade(int p_player)
{
	ResetRace(); // the race setup asks once per race
	return Power(Cards(tTourStatPower, p_player));
}

float Tour::WheelUpgrade(int p_player)
{
	return Grip(Cards(tTourStatGrip, p_player));
}

void Tour::RaceFinished(const int* p_places, int p_racers)
{
	const int last = gpRaceData->CurrLeagueRace >= gpRaceData->NumLeagueRaces;
	s_Racers = p_racers < Players ? p_racers : Players;
	int order[Players];
	for (int i = 0; i < s_Racers; i++) {
		s_Places[i] = p_places[i];
		order[i] = i;
		for (int k = i; k > 0 && p_places[order[k - 1]] > p_places[order[k]]; k--) {
			const int swapped = order[k];
			order[k] = order[k - 1];
			order[k - 1] = swapped;
		}
	}
	memcpy(s_Gained, s_Points, sizeof(s_Gained));
	Award(order, s_Racers, last ? FinalWorth(gpRaceData->NumLeagueRaces) : 1, s_Points, s_Earned);
	for (int i = 0; i < Players; i++) {
		s_Gained[i] = s_Points[i] - s_Gained[i];
	}
	for (int i = 0; i < s_Racers; i++) {
		if (!s_Couch && i && !last) {
			RivalShop(i);
		}
	}
}

int Tour::Winner()
{
	int best = 0;
	for (int i = 1; i < s_Racers; i++) {
		if (s_Points[i] > s_Points[best] || (s_Points[i] == s_Points[best] && s_Places[i] < s_Places[best])) {
			best = i;
		}
	}
	return best;
}

namespace
{
void Drive(cLegoRacer* p_racer, int p_player, float p_time);
}

int Tour::Blocking(cLegoRacer* p_racer)
{
	int player = Active() ? Player(p_racer) : -1;
	return player >= 0 && s_BlockLeft[player] > 0.0f;
}

void Tour::UpdateRacer(cLegoRacer* p_racer, float p_time)
{
	int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return;
	}
	for (int i = 0; i < tTourCardCount; i++) {
		if (s_Lit[player][i] > 0.0f) {
			s_Lit[player][i] -= p_time;
		}
	}
	if (s_DropWait[player] > 0.0f) {
		s_DropWait[player] -= p_time;
	}
	if (s_ScrapWait[player] > 0.0f) {
		s_ScrapWait[player] -= p_time;
	}
	if (s_Guard[player] > 0.0f) {
		s_Guard[player] -= p_time;
	}
	const int clean = Cards(tTourCardCleanRun, player);
	if (clean && CleanRate(clean) * s_Clean[player] < CleanMost(clean)) {
		s_Clean[player] += p_time;
	}
	if (s_RamWait[player] > 0.0f) {
		s_RamWait[player] -= p_time;
	}
	Drive(p_racer, player, p_time);
	const int start = Cards(tTourCardHeadStart, player);
	if (start && p_racer->m_pRaceProgress) {
		const int lap = p_racer->m_pRaceProgress->GetLap();
		if (!s_Started[player] || (start > 1 && lap > s_Lap[player])) {
			p_racer->UpdateRage(1.0f);
			Light(player, tTourCardHeadStart, 2.0f);
			s_Started[player] = 1;
			s_Lap[player] = lap;
		}
	}
	if (s_Again[player]) { // DOUBLE SHOT: the same again, once the first shot is gone
		cWeaponsManager* weapons = gTheGameManager.pWeaponsManager;
		s_AgainWait[player] -= p_time;
		if (!weapons->DoesRacerHaveAWeapon(p_racer)) {
			sAIEventData data;
			data.m_pRacer = p_racer;
			data.m_WeaponType = s_Again[player];
			weapons->ProcessMessage(LRMSG_PlayerDemandsWeapon, &data);
			if (weapons->DoesRacerHaveAWeapon(p_racer)) {
				s_Again[player] = 0;
				s_Spare[player] = 1;
			}
		}
		if (s_AgainWait[player] <= 0.0f) {
			s_Again[player] = 0;
		}
	}
	if (s_BlockLeft[player] > 0.0f) {
		s_BlockLeft[player] -= p_time;
	}
	else if (s_BlockWait[player] > 0.0f) {
		s_BlockWait[player] -= p_time;
	}
	if (s_BlockLeft[player] > 0.0f) {
		Light(player, tTourCardBlock);
	}
	if (s_Again[player] || s_Spare[player]) {
		Light(player, tTourCardDoubleShot);
	}
	if (p_racer->GetRage() >= 0.5f && Cards(tTourCardLuckyBricks, player)) {
		Light(player, tTourCardLuckyBricks);
	}
	int turbo = Cards(tTourCardTurbo, player);
	if (turbo && p_racer->m_RageBoost == 0.0f) {
		if (p_racer->GetRage() < 1.0f) {
			Light(player, tTourCardTurbo);
		}
		p_racer->UpdateRage(p_time / BoostFill(turbo));
	}
}

namespace
{
// The cards that are about how the car is driven, and what a rival does with its own.
void Drive(cLegoRacer* p_racer, int p_player, float p_time)
{
	cLegoCar* car = CarOf(p_racer);
	if (!car || p_racer->GetCurrentMobile() != car) {
		return;
	}
	int wheels = 0;
	for (int i = 0; i < 4; i++) {
		wheels += car->m_Wheels[i]->m_pTouchedObject != 0;
	}
	Vector velocity = car->GetVel();
	velocity.y = 0.0f;
	const float speed = velocity.GetLength();
	Vector forward(0.0f, 0.0f, 0.0f);
	car->GetRotationMat()->Column(2, forward);
	forward.y = 0.0f;
	const float length = forward.GetLength();
	if (length > 0.0f) {
		forward *= 1.0f / length;
	}

	const int air = Tour::Cards(tTourCardBigAir, p_player);
	const int room = p_racer->GetRage() < 1.0f; // a card that fills the boost meter does nothing for a full one
	if (air && !wheels) {
		if (room) {
			Light(p_player, tTourCardBigAir);
		}
		p_racer->UpdateRage(p_time * BigAir(air));
	}
	const int drift = Tour::Cards(tTourCardDrifter, p_player);
	if (drift && wheels >= 2 && speed > 20.0f) {
		const float along = velocity.x * forward.x + velocity.z * forward.z;
		if (speed * speed - along * along > 64.0f) { // 8 a second sideways
			if (room) {
				Light(p_player, tTourCardDrifter);
			}
			p_racer->UpdateRage(p_time * Drifter(drift));
		}
	}

	const int slip = Tour::Cards(tTourCardSlipstream, p_player);
	const int ram = Tour::Cards(tTourCardRam, p_player);
	const int computer = p_racer->m_ControlType == tRacerControlComputer;
	int behind = 0; // somebody is close behind
	int drafting = 0;
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		cLegoRacer* other = gpRaceData->m_pRacer[i];
		if (other == p_racer) {
			continue;
		}
		Vector away = *other->GetPosition();
		away -= *p_racer->GetPosition();
		const float far2 = away.x * away.x + away.y * away.y + away.z * away.z;
		if (far2 > 35.0f * 35.0f) {
			continue;
		}
		const float ahead = away.x * forward.x + away.z * forward.z;
		drafting |= ahead > 0.0f && ahead * ahead > 0.72f * far2 && speed > 25.0f;
		behind |= ahead < -5.0f && ahead * ahead > 0.5f * far2;
		if (ram && s_RamWait[p_player] <= 0.0f && p_racer->GetRageBoost() > 0.0f && far2 < 7.0f * 7.0f && ahead > 0.0f) {
			other->HitRacerWithWeapon(tWeaponSlizerDisk, 0.0f, 0);
			s_RamWait[p_player] = RamEvery(ram);
			Light(p_player, tTourCardRam, 1.5f);
		}
	}
	if (slip && drafting) {
		if (room) {
			Light(p_player, tTourCardSlipstream);
		}
		p_racer->UpdateRage(p_time * Slipstream(slip));
	}
	// The players' oil and ice drop by themselves as soon as they are there; the rivals wait for somebody to drop them on.
	if (computer ? behind != 0 : speed > 10.0f) {
		Tour::Drop(p_racer);
	}
}
} // namespace

// The terrain mesh is only part of a track: bridges and raised road are objects, so the weapons' own terrain test
// fails on them.
int Tour::GroundUnder(cLegoRacer* p_racer, Vector& p_point, Vector& p_normal)
{
	if (!Active() || Player(p_racer) < 0 || p_racer->m_RacerType != tRacerTypeNormal) {
		return 0;
	}
	cLegoCar* car = ((cLegoNormalRacer*) p_racer)->m_pCar;
	Vector point(0.0f, 0.0f, 0.0f);
	Vector normal(0.0f, 0.0f, 0.0f);
	int count = 0;
	for (int i = 0; i < 4; i++) {
		cLegoWheel* wheel = car->m_Wheels[i];
		cObject* ground = wheel->m_pTouchedObject;
		if (!ground || ground->pPhysicsObject->IsMobile(0)) {
			continue;
		}
		int end = wheel->m_Ends[0].m_pBody == car->pPhysicsObject ? 1 : 0;
		Vector contact;
		wheel->m_Ends[end].GetWorldPos(contact);
		point += contact;
		normal += wheel->m_ContactNormal;
		count++;
	}
	float length = normal.GetLength();
	if (!count || length == 0.0f) {
		return 0;
	}
	p_point = point;
	p_point *= 1.0f / (float) count;
	p_normal = normal;
	p_normal *= 1.0f / length;
	return 1;
}

int Tour::DropState(cLegoRacer* p_racer, const char*& p_name, float& p_left)
{
	const int player = Active() ? Player(p_racer) : -1;
	const int oil = player < 0 ? 0 : Cards(tTourCardOil, player);
	const int ice = player < 0 ? 0 : Cards(tTourCardIce, player);
	if (!oil && !ice) {
		return 0;
	}
	// With both, they take turns.
	p_name = oil && (!ice || !(s_IceNext[player] & 1)) ? "OIL" : "ICE";
	// The wait that is running is the one of the last drop's kind.
	const int last = oil && (!ice || s_IceNext[player] & 1) ? oil : ice;
	p_left = s_DropWait[player] / DropEvery(last);
	return 1;
}

void Tour::Drop(cLegoRacer* p_racer)
{
	int player = Active() ? Player(p_racer) : -1;
	if (player < 0 || p_racer->m_RacerType != tRacerTypeNormal || s_DropWait[player] > 0.0f) {
		return;
	}
	int oil = Cards(tTourCardOil, player);
	int ice = Cards(tTourCardIce, player);
	if (!oil && !ice) {
		return;
	}
	Vector point;
	Vector normal;
	if (!GroundUnder(p_racer, point, normal)) {
		return; // in the air: nothing to drop onto, and nothing is used up
	}
	int drop = oil && (!ice || !(s_IceNext[player] & 1)) ? tWeaponOilSlick : tWeaponIceCrystal;
	cWeaponsManager* weapons = gTheGameManager.pWeaponsManager;
	// A racer has one weapon at a time: the one held is set aside while this one is made and used.
	cLegoWeapon* held = weapons->DoesRacerHaveAWeapon(p_racer);
	if (held) {
		weapons->WeaponIsStolen(held, p_racer);
	}
	sAIEventData data;
	data.m_pRacer = p_racer;
	data.m_WeaponType = drop;
	weapons->ProcessMessage(LRMSG_PlayerDemandsWeapon, &data);
	if (weapons->DoesRacerHaveAWeapon(p_racer)) {
		s_Dropping[player] = 1;
		for (int i = 0; i < 2 && weapons->DoesRacerHaveAWeapon(p_racer); i++) {
			weapons->ProcessMessage(LRMSG_PlayerFiresWeapon, p_racer); // a first one may only choose it
		}
		s_Dropping[player] = 0;
		s_IceNext[player]++;
		Light(player, drop == tWeaponOilSlick ? tTourCardOil : tTourCardIce, 1.0f);
		s_DropWait[player] = DropEvery(drop == tWeaponOilSlick ? oil : ice);
	}
	if (held) {
		weapons->GiveRacerStolenWeapon(held, p_racer);
	}
}

int Tour::BlockHit(cLegoRacer* p_racer)
{
	int player = Active() ? Player(p_racer) : -1;
	int count = player < 0 ? 0 : Cards(tTourCardBlock, player);
	if (!count) {
		return 0;
	}
	if (s_BlockLeft[player] <= 0.0f) {
		if (s_BlockWait[player] > 0.0f) {
			return 0;
		}
		s_BlockLeft[player] = 2.5f;
		s_BlockWait[player] = BlockEvery(count);
	}
	p_racer->TriggerShield(0.0f);
	return 1;
}

float Tour::EngineBonus(cLegoRacer* p_racer, float p_bonus)
{
	const int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return 0.0f;
	}
	float bonus = 0.0f;
	const int clean = Cards(tTourCardCleanRun, player);
	if (clean) {
		const float built = CleanRate(clean) * s_Clean[player];
		bonus += built > CleanMost(clean) ? CleanMost(clean) : built;
		if (built >= 0.02f) {
			Light(player, tTourCardCleanRun);
		}
	}
	const int hoard = Cards(tTourCardHoarder, player);
	if (hoard) {
		cLegoWeapon* held = gTheGameManager.pWeaponsManager->DoesRacerHaveAWeapon(p_racer);
		if (held && held->m_State == tWeaponStateReady) {
			bonus += Hoarder(hoard);
			Light(player, tTourCardHoarder);
		}
	}
	const float room = c_mostTorque - p_bonus;
	return bonus < room ? bonus : room > 0.0f ? room : 0.0f;
}

float Tour::BoostDrain(cLegoRacer*)
{
	return 0.2f;
}

float Tour::Drag(cLegoRacer* p_racer, float p_drag)
{
	const int player = Active() ? Player(p_racer) : -1;
	const int tyres = player < 0 ? 0 : Cards(tTourCardOffRoad, player);
	if (tyres && p_drag > 0.05f) {
		Light(player, tTourCardOffRoad, 0.25f);
	}
	return tyres ? p_drag * (1.0f - 0.5f * (float) tyres) : p_drag;
}

float Tour::CrashDamage(cLegoRacer* p_racer, float p_damage)
{
	const int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return p_damage;
	}
	const float more = 1.0f + 1.0f * (float) Cards(tTourCardScrapper, player);
	return p_damage * more * (1.0f - Armour(Cards(tTourStatShield, player)));
}

void Tour::Crashed(cLegoRacer* p_racer)
{
	const int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return;
	}
	s_Clean[player] = 0.0f;
	const int scrapper = Cards(tTourCardScrapper, player);
	if (scrapper && s_ScrapWait[player] <= 0.0f) {
		p_racer->UpdateRage(0.2f * (float) scrapper);
		s_ScrapWait[player] = 1.0f;
		Light(player, tTourCardScrapper, 1.5f);
	}
}

float Tour::WeaponDamage(cLegoRacer* p_racer, float p_damage)
{
	const int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return p_damage;
	}
	if (s_Guard[player] > 0.0f) {
		return -1.0f;
	}
	p_damage *= 1.0f - Armour(Cards(tTourStatShield, player));
	const int brick = Cards(tTourCardBrickArmour, player);
	const float cost = brick ? BrickCost(brick) * p_damage : 0.0f;
	if (brick && p_racer->GetRage() >= cost) {
		p_racer->UpdateRage(-cost);
		s_Guard[player] = 1.5f;
		Light(player, tTourCardBrickArmour, 1.5f);
		s_Clean[player] *= 0.5f;
		p_racer->TriggerShield(0.0f);
		return -1.0f;
	}
	s_Clean[player] = 0.0f;
	return p_damage;
}

float Tour::Knock(cLegoRacer* p_racer)
{
	const int player = Active() ? Player(p_racer) : -1;
	return player < 0 ? 1.0f : 1.0f - Steady(Cards(tTourStatShield, player));
}

int Tour::PowerupShift(cLegoRacer* p_racer)
{
	const int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return 0;
	}
	int shift = Cards(tTourCardLuckyDip, player);
	const int bricks = Cards(tTourCardLuckyBricks, player);
	if (bricks) {
		const float meter = p_racer->GetRage();
		shift += meter >= 1.0f ? bricks + 1 : meter >= 0.5f ? bricks : 0;
	}
	if (Cards(tTourCardLuckyDip, player)) {
		Light(player, tTourCardLuckyDip, 2.0f);
	}
	const int most = gpRaceData->NumberOfRacers <= 4 ? 2 : 3;
	return shift > most ? most : shift;
}

void Tour::Used(cLegoRacer* p_racer, int p_weapon)
{
	const int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return;
	}
	const int trigger = Cards(tTourCardTrigger, player);
	if (trigger) {
		p_racer->UpdateRage(s_Dropping[player] ? 0.25f * Trigger(trigger) : Trigger(trigger));
		Light(player, tTourCardTrigger, 1.5f);
	}
	if (s_Dropping[player]) {
		return;
	}
	const int twice = Cards(tTourCardDoubleShot, player);
	if (s_Spare[player]) {
		s_Spare[player] = 0;
	}
	else if (twice && ++s_Shots[player] >= DoubleEvery(twice)) {
		s_Shots[player] = 0;
		s_Again[player] = p_weapon;
		s_AgainWait[player] = 5.0f;
	}
}

int Tour::Working(cLegoRacer* p_racer, int p_card, char* p_value)
{
	p_value[0] = 0;
	const int player = Active() ? Player(p_racer) : -1;
	const int held = player < 0 ? 0 : Cards(p_card, player);
	if (!held) {
		return 0;
	}
	const int lit = s_Lit[player][p_card] > 0.0f;
	if (p_card == tTourCardCleanRun && lit) {
		const float built = CleanRate(held) * s_Clean[player];
		snprintf(p_value, ValueLength, "X%.2f", 1.0f + (built > CleanMost(held) ? CleanMost(held) : built));
	}
	else if (p_card == tTourCardHoarder && lit) {
		snprintf(p_value, ValueLength, "X%.2f", 1.0f + Hoarder(held));
	}
	else if (p_card == tTourCardLuckyDip || p_card == tTourCardLuckyBricks) {
		const int full = p_card == tTourCardLuckyBricks && p_racer->GetRage() >= 1.0f;
		snprintf(p_value, ValueLength, "+%d", held + full);
	}
	else if (p_card == tTourCardDoubleShot) {
		snprintf(p_value, ValueLength, "%d/%d", s_Shots[player], DoubleEvery(held));
	}
	else if ((p_card == tTourCardOil || p_card == tTourCardIce) && s_DropWait[player] > 0.0f) {
		snprintf(p_value, ValueLength, "%dS", (int) s_DropWait[player] + 1);
	}
	else if (p_card == tTourCardBlock && s_BlockLeft[player] <= 0.0f && s_BlockWait[player] > 0.0f) {
		snprintf(p_value, ValueLength, "%dS", (int) s_BlockWait[player] + 1);
	}
	else if (held > 1) {
		snprintf(p_value, ValueLength, "X%d", held);
	}
	return lit;
}
