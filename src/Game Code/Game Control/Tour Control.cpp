// PLUS: the tour mode (Tour Control.h, PLUS.md). Its own draws of tracks and cards do not touch the game's random
// generators. The stats go through the race setup (Secondaries.cpp) as adventure's upgrades do, but for the shield;
// the rest is asked for by the car's code.

#include "Game Code/Game Control/Tour Control.h"

#include "Engine/Objects/CheckPoint.h"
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

#include <stdio.h>
#include <string.h>
#include <time.h>

namespace
{
struct sTourCardInfo {
	const char* m_Name;
	const char* m_Text; // how it is used, where the player has to do something
	int m_Max;
};

const sTourCardInfo s_Cards[tTourCardCount] = {
	{"POWER", "", 5},
	{"SHIELD", "", 5},
	{"GRIP", "", 5},
	{"TURBO", "", 3},
	{"OIL SLICK", "", 3},
	{"ICE SPIKES", "", 3},
	{"MARS SHIELD", "", 2},
	{"OFF-ROAD TYRES", "", 2},
	{"SCRAPPER", "", 2},
	{"LUCKY DIP", "", 2},
	{"HEAD START", "", 2},
	{"DOUBLE SHOT", "", 2},
	{"LUCKY BRICKS", "", 2},
	{"TRIGGER HAPPY", "", 2},
	{"CLEAN RUN", "", 2},
	{"BRICK ARMOUR", "", 2},
	{"HOARDER", "", 2},
	{"SLIPSTREAM", "", 2},
	{"BIG AIR", "", 2},
	{"DRIFTER", "", 2},
	{"BATTERING RAM", "", 2},
};

int s_Active;
unsigned int s_Random;
int s_Net;
int s_Cards_[Tour::Players][tTourCardCount]; // one player: the first row
int s_Points[Tour::Players]; // of the standings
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

float Capped(float p_value)
{
	return p_value > 1.0f ? 1.0f : p_value;
}

// By the level held. The car's torque bonus is twice an engine upgrade.
float Power(int p_held) { return 0.08f * (float) p_held; }
float Grip(int p_held) { return 0.15f * (float) p_held; }
float Armour(int p_held) { return 0.12f * (float) p_held; } // of all damage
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

void Tour::NetStart(const int (*p_cards)[tTourCardCount])
{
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

int Tour::Income(int p_place, int p_racers)
{
	// First 4, last 8.
	return p_racers > 1 ? 4 + (8 * (p_place - 1) + (p_racers - 1)) / (2 * (p_racers - 1)) : 4;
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

const char* Tour::CardName(int p_card)
{
	return s_Cards[p_card].m_Name;
}

const char* Tour::CardText(int p_card)
{
	return s_Cards[p_card].m_Text;
}

void Tour::CardStats(int p_card, int p_held, char* p_gain, char* p_total)
{
	// No "%" in these: the menu's font has none.
	const int next = p_held + 1;
	const auto say = [&](const char* p_first, const char* p_second) {
		snprintf(p_gain, StatLength, "%s", p_first);
		snprintf(p_total, StatLength, "%s", p_second);
	};
	switch (p_card) {
	case tTourStatPower:
		say("MORE ENGINE", "");
		break;
	case tTourStatShield:
		say("LESS DAMAGE", "");
		break;
	case tTourStatGrip:
		say("MORE GRIP", "");
		break;
	case tTourCardOffRoad:
		say(next > 1 ? "NO DRAG" : "HALF THE DRAG", "OFF THE ROAD");
		break;
	case tTourCardScrapper:
		say(next > 1 ? "+40 BOOST PER CRASH" : "+20 BOOST PER CRASH", "+100 CRASH DAMAGE");
		break;
	case tTourCardLuckyDip:
		say("BETTER POWERUPS", next > 1 ? "AS IF 2 BACK" : "AS IF 1 PLACE BACK");
		break;
	case tTourCardHeadStart:
		say("FULL BOOST", next > 1 ? "EVERY LAP" : "AT THE START");
		break;
	case tTourCardDoubleShot:
		say(next > 1 ? "EVERY 2ND WEAPON" : "EVERY 3RD WEAPON", "FIRES TWICE");
		break;
	case tTourCardLuckyBricks:
		say(next > 1 ? "EVEN BETTER" : "FULLER BOOST METER", next > 1 ? "POWERUPS" : "BETTER POWERUPS");
		break;
	case tTourCardTrigger:
		say(next > 1 ? "+40 BOOST" : "+25 BOOST", "PER WEAPON FIRED");
		break;
	case tTourCardCleanRun:
		say(next > 1 ? "ENGINE BUILDS FASTER" : "ENGINE BUILDS UP", "UNTIL YOU ARE HIT");
		break;
	case tTourCardBrickArmour:
		say(next > 1 ? "HITS COST LESS" : "WEAPON HITS USE", next > 1 ? "BOOST" : "BOOST NOT BRICKS");
		break;
	case tTourCardHoarder:
		say(next > 1 ? "BIG ENGINE BONUS" : "ENGINE BONUS", "HOLDING A WEAPON");
		break;
	case tTourCardSlipstream:
		say(next > 1 ? "BOOST FILLS FAST" : "BOOST FILLS", "BEHIND A RIVAL");
		break;
	case tTourCardBigAir:
		say(next > 1 ? "BOOST FILLS FAST" : "BOOST FILLS", "IN THE AIR");
		break;
	case tTourCardDrifter:
		say(next > 1 ? "BOOST FILLS FAST" : "BOOST FILLS", "WHILE SLIDING");
		break;
	case tTourCardRam:
		say("BOOST INTO RIVALS", next > 1 ? "HITS TWICE AS OFTEN" : "TO HIT THEM");
		break;
	case tTourCardTurbo:
		snprintf(p_gain, StatLength, "BOOST FILLS IN %d S", Rounded(BoostFill(next)));
		if (p_held) {
			snprintf(p_total, StatLength, "NOW %d S", Rounded(BoostFill(p_held)));
		}
		else {
			snprintf(p_total, StatLength, "BY ITSELF");
		}
		break;
	case tTourCardOil:
	case tTourCardIce:
	case tTourCardBlock: {
		const float every = p_card == tTourCardBlock ? BlockEvery(next) : DropEvery(next);
		if (p_held) {
			const float now = p_card == tTourCardBlock ? BlockEvery(p_held) : DropEvery(p_held);
			snprintf(p_gain, StatLength, "EVERY %d S", Rounded(every));
			snprintf(p_total, StatLength, "NOW %d S", Rounded(now));
		}
		else {
			snprintf(p_gain, StatLength, p_card == tTourCardBlock ? "BLOCKS A WEAPON" : "TALK DROPS IT");
			snprintf(p_total, StatLength, "EVERY %d S", Rounded(every));
		}
		break;
	}
	}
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
	// The last race counts as much as the tour has races: whoever wins that one can still win it all.
	const int last = gpRaceData->CurrLeagueRace >= gpRaceData->NumLeagueRaces;
	const int worth = last ? gpRaceData->NumLeagueRaces : 1;
	s_Racers = p_racers < Players ? p_racers : Players;
	for (int i = 0; i < s_Racers; i++) {
		s_Places[i] = p_places[i];
		s_Points[i] += (s_Racers - p_places[i]) * worth;
		s_Earned[i] += Income(p_places[i], s_Racers);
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
	int turbo = Cards(tTourCardTurbo, player);
	if (turbo && p_racer->m_RageBoost == 0.0f) {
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
	if (air && !wheels) {
		p_racer->UpdateRage(p_time * BigAir(air));
	}
	const int drift = Tour::Cards(tTourCardDrifter, p_player);
	if (drift && wheels >= 2 && speed > 20.0f) {
		const float along = velocity.x * forward.x + velocity.z * forward.z;
		if (speed * speed - along * along > 64.0f) { // 8 a second sideways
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
		}
	}
	if (slip && drafting) {
		p_racer->UpdateRage(p_time * Slipstream(slip));
	}
	if (computer && behind) {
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
	}
	const int hoard = Cards(tTourCardHoarder, player);
	if (hoard) {
		cLegoWeapon* held = gTheGameManager.pWeaponsManager->DoesRacerHaveAWeapon(p_racer);
		if (held && held->m_State == tWeaponStateReady) {
			bonus += Hoarder(hoard);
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
		s_Clean[player] *= 0.5f;
		p_racer->TriggerShield(0.0f);
		return -1.0f;
	}
	s_Clean[player] = 0.0f;
	return p_damage;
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
