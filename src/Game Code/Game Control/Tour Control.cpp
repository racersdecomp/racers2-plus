// PLUS: the tour mode (Tour Control.h, PLUS.md). Its own draws of tracks and cards do not touch the game's random
// generators. The card effects: the three upgrade values go through the race setup (Secondaries.cpp) as adventure's
// do; the rest is asked for by the car's code.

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
// What an offer of three is made of: one of each, as far as there are any left.
enum eGroup { eBasic, eSpecial /* trade-offs and situational */, eSynergy };

struct sTourCardInfo {
	const char* m_Name;
	const char* m_Text; // how it is used, where the player has to do something
	int m_Max;
	int m_Group;
};

const sTourCardInfo s_Cards[tTourCardCount] = {
	{"ENGINE", "", 4, eBasic},
	{"GRIP TYRES", "", 2, eBasic},
	{"ARMOUR", "", 3, eBasic},
	{"TURBO", "", 3, eBasic},
	{"OIL SLICK", "", 3, eBasic},
	{"ICE SPIKES", "", 3, eBasic},
	{"MARS SHIELD", "", 2, eBasic},
	{"TURBO ENGINE", "", 2, eSpecial},
	{"OFF-ROAD TYRES", "", 2, eSpecial},
	{"NITRO", "", 2, eSpecial},
	{"SCRAPPER", "", 2, eSpecial},
	{"LUCKY DIP", "", 2, eSpecial},
	{"UNDERDOG", "", 2, eSpecial},
	{"HEAD START", "", 2, eSpecial},
	{"DOUBLE SHOT", "", 2, eSpecial},
	{"LUCKY BRICKS", "", 2, eSynergy},
	{"TRIGGER HAPPY", "", 2, eSynergy},
	{"CLEAN RUN", "", 2, eSynergy},
	{"BRICK ARMOUR", "", 2, eSynergy},
	{"HOARDER", "", 2, eSynergy},
};

int s_Active;
unsigned int s_Random;
int s_Net;
int s_Cards_[Tour::Players][tTourCardCount]; // one player: the first row
int s_Offered[Tour::CardsOffered];
int s_NumOffered = Tour::CardsOffered;
int s_Rerolled[2];  // by picker, before this race
int s_Place, s_Racers; // of the first player in the last race
int s_Couch;
int s_Length = Tour::UsualRaces;
int s_LengthSet;    // /tourraces has been looked at
int s_Pickers[3];   // both of a couch tour, and the one behind once more
int s_NumPickers, s_Turn;
int s_LastRaceWon;
float s_DropWait[Tour::Players];  // until the next oil or ice drop
float s_BlockLeft[Tour::Players]; // the shield is up
float s_BlockWait[Tour::Players]; // until it is charged again
int s_IceNext[Tour::Players];     // with both oil and ice, which is next
int s_OfferRace;   // the race the offered cards were drawn before (0: none)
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

int Draw(int p_count)
{
	s_Random = s_Random * 1103515245u + 12345u;
	return (int) ((s_Random >> 16) % (unsigned int) p_count);
}

float Capped(float p_value)
{
	return p_value > 1.0f ? 1.0f : p_value;
}

// By the number of cards held. The car's torque bonus is twice an engine upgrade; "+20" on a card is 0.2 of torque.
float Engine(int p_held) { return 0.1f * (float) p_held; }
float TurboEngine(int p_held) { return 0.175f * (float) p_held; }
float OffRoadEngine(int p_held) { return -0.05f * (float) p_held; }
float Grip(int p_held) { return 0.3f * (float) p_held; }
float Armour(int p_held) { return 0.25f * (float) p_held; } // of all damage
float BoostFill(int p_held) { return 60.0f / (float) p_held; } // seconds
float DropEvery(int p_held) { return 8.0f / (float) p_held; }
float BlockEvery(int p_held) { return 12.0f / (float) p_held; }
float Underdog(int p_held) { return p_held > 1 ? 0.5f : p_held ? 0.3f : 0.0f; }
float Hoarder(int p_held) { return p_held > 1 ? 0.35f : p_held ? 0.2f : 0.0f; }
float CleanRate(int p_held) { return p_held > 1 ? 0.03f : 0.02f; }
float CleanMost(int p_held) { return p_held > 1 ? 0.5f : 0.3f; }
float Trigger(int p_held) { return p_held > 1 ? 0.4f : p_held ? 0.25f : 0.0f; }
float BrickCost(int p_held) { return p_held > 1 ? 0.06f : 0.1f; } // of the meter, per point of damage
int DoubleEvery(int p_held) { return p_held > 1 ? 2 : 3; }

// All the engine cards together.
const float c_mostTorque = 1.2f;

int Rounded(float p_value) { return (int) (p_value + 0.5f); }

} // namespace

void Tour::ResetRace()
{
	memset(s_DropWait, 0, sizeof(s_DropWait));
	memset(s_BlockLeft, 0, sizeof(s_BlockLeft));
	memset(s_BlockWait, 0, sizeof(s_BlockWait));
	memset(s_IceNext, 0, sizeof(s_IceNext));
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
	if (p_racer->m_ControlType != tRacerControlHuman) {
		return -1;
	}
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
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

namespace
{
// Three different cards for one who holds p_held: a basic, a trade-off or situational one, and one that builds on what he
// has (the next level of a card of his, or a synergy card). p_random is the draw's own generator.
void DrawCards(unsigned int& p_random, const int* p_held, int* p_offered)
{
	int taken[tTourCardCount] = {};
	const auto draw = [&p_random](int p_most) {
		p_random = p_random * 1103515245u + 12345u;
		return (int) ((p_random >> 16) % (unsigned int) p_most);
	};
	const int followUp = draw(2);
	for (int slot = 0; slot < Tour::CardsOffered; slot++) {
		int pool[tTourCardCount];
		int count = 0;
		// What the place is for; if nothing of that is left, any card.
		for (int pass = 0; pass < 3 && !count; pass++) {
			for (int i = 0; i < tTourCardCount; i++) {
				if (taken[i] || p_held[i] >= s_Cards[i].m_Max) {
					continue;
				}
				const int fits = pass == 2 || (slot < 2 ? s_Cards[i].m_Group == slot
													: pass == 0 && followUp ? p_held[i] > 0 : s_Cards[i].m_Group == eSynergy);
				if (fits) {
					pool[count++] = i;
				}
			}
		}
		p_offered[slot] = pool[draw(count)]; // twenty kinds: the picks of the longest tour cannot use them up
		taken[p_offered[slot]] = 1;
	}
}
} // namespace

void Tour::NetOffer(unsigned int p_seed, int p_round, int p_player, const int* p_held, int* p_offered)
{
	unsigned int random = p_seed + 0x9e3779b9u * (unsigned int) (p_round * Players + p_player + 1);
	DrawCards(random, p_held, p_offered);
}

int Tour::Active()
{
	if (s_Net) {
		return gpRaceData->GameType == tGameTypeSplitScreen;
	}
	return s_Active && gpRaceData->RaceType == tRaceTypeLeague &&
		   gpRaceData->GameType == (s_Couch ? tGameTypeSplitScreen : tGameTypeOnePlayer);
}

int Tour::Finale()
{
	return Active() && gpRaceData->WorldID == tWorldXalax && gpRaceData->TrackID == 5;
}

void Tour::Start(int p_couch)
{
	s_Active = 1;
	s_Couch = p_couch;
	s_Net = 0;
	s_Random = HasCommandLineSwitch("/tourseed") ? (unsigned int) GetCommandLineSwitchInt("/tourseed")
												 : (unsigned int) time(0);
	memset(s_Cards_, 0, sizeof(s_Cards_));
	s_LastRaceWon = 0;
	s_OfferRace = 0;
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

int Tour::BottomThird(int p_racers)
{
	return p_racers > 1 ? (p_racers + 1) / 3 : 0;
}

namespace
{
// The cards of the turn: whoever leads sees two of the three.
void DrawTurn()
{
	const int picker = s_Pickers[s_Turn];
	DrawCards(s_Random, s_Cards_[picker], s_Offered);
	int leads;
	if (s_Couch) {
		const int first = gpRaceData->NumLeagueWins, second = gpRaceData->CurrLeagueRace - first;
		leads = picker == (first > second ? 0 : second > first ? 1 : !s_LastRaceWon);
	}
	else {
		leads = s_Place == 1;
	}
	s_NumOffered = Tour::CardsOffered;
	if (leads) {
		s_Offered[1] = s_Offered[1 + (gpRaceData->CurrLeagueRace & 1)]; // the one that builds on others, every other race
		s_NumOffered = Tour::CardsForLeader;
	}
}
} // namespace

void Tour::Offer()
{
	if (s_OfferRace == gpRaceData->CurrLeagueRace) {
		return; // the same cards after an action replay
	}
	s_OfferRace = gpRaceData->CurrLeagueRace;
	s_Turn = 0;
	s_NumPickers = 1;
	s_Pickers[0] = 0;
	memset(s_Rerolled, 0, sizeof(s_Rerolled));
	if (s_Couch) {
		const int first = gpRaceData->NumLeagueWins, second = gpRaceData->CurrLeagueRace - first;
		s_Pickers[1] = 1;
		s_Pickers[2] = first > second ? 1 : second > first ? 0 : s_LastRaceWon ? 1 : 0; // whoever is behind, once more
		s_NumPickers = 3;
	}
	else if (s_Place > s_Racers - BottomThird(s_Racers)) {
		s_Pickers[1] = 0;
		s_NumPickers = 2;
	}
	DrawTurn();
}

int Tour::Picker()
{
	return s_Pickers[s_Turn];
}

int Tour::OfferedCount()
{
	return s_NumOffered;
}

int Tour::CanReroll()
{
	return !s_Rerolled[Picker()];
}

void Tour::Reroll()
{
	if (CanReroll()) {
		s_Rerolled[Picker()] = 1;
		DrawTurn();
	}
}

int Tour::OfferedCard(int p_slot)
{
	return s_Offered[p_slot];
}

int Tour::Pick(int p_slot)
{
	s_Cards_[Picker()][s_Offered[p_slot]]++;
	if (s_Turn + 1 >= s_NumPickers) {
		return 0;
	}
	s_Turn++;
	DrawTurn();
	return 1;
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
	case tTourCardEngine:
		say("+20 ENGINE", "");
		snprintf(p_total, StatLength, "+%d IN ALL", Rounded(200.0f * Engine(next)));
		break;
	case tTourCardTurboEngine:
		say("+35 ENGINE", "+150 CRASH DAMAGE");
		break;
	case tTourCardOffRoad:
		say("-40 OFF-ROAD DRAG", "-10 ENGINE");
		break;
	case tTourCardNitro:
		say("+30 BOOST POWER", next > 1 ? "BOOST LASTS 3 S" : "BOOST LASTS 4 S");
		break;
	case tTourCardScrapper:
		say("+20 BOOST PER CRASH", "+100 CRASH DAMAGE");
		break;
	case tTourCardLuckyDip:
		say("BETTER POWERUPS", next > 1 ? "AS IF 2 BACK" : "AS IF 1 PLACE BACK");
		break;
	case tTourCardUnderdog:
		say(next > 1 ? "+50 ENGINE" : "+30 ENGINE", "IN THE BACK HALF");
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
		say(next > 1 ? "+3 ENGINE A SECOND" : "+2 ENGINE A SECOND", next > 1 ? "UNTIL HIT MAX +50" : "UNTIL HIT MAX +30");
		break;
	case tTourCardBrickArmour:
		say(next > 1 ? "HITS COST LESS" : "WEAPON HITS USE", next > 1 ? "-40 BOOST USED" : "BOOST NOT BRICKS");
		break;
	case tTourCardHoarder:
		say(next > 1 ? "+35 ENGINE" : "+20 ENGINE", "HOLDING A WEAPON");
		break;
	case tTourCardGrip: { // the surface's grip, about 1 on a road, gets half the upgrade, no further than 1.2 (GetSurfaceGrip)
		const int gain = Rounded(50.0f * (Grip(next) - Grip(p_held)));
		const int before = Rounded(50.0f * Grip(p_held)), after = Rounded(50.0f * Grip(next));
		const int road = (after < 20 ? after : 20) - (before < 20 ? before : 20);
		if (road == gain) {
			snprintf(p_gain, StatLength, "+%d GRIP", gain);
			snprintf(p_total, StatLength, "+%d IN ALL", after);
		}
		else {
			snprintf(p_gain, StatLength, "+%d OFF ROAD", gain);
			snprintf(p_total, StatLength, road ? "+%d ON ROAD" : "NONE ON ROAD", road);
		}
		break;
	}
	case tTourCardShield:
		say("-25 ALL DAMAGE", "");
		snprintf(p_total, StatLength, "-%d IN ALL", Rounded(100.0f * Armour(next)));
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
		return "ROCKET RACER";
	}
	return Names[gpRaceData->LeagueWorldIDs[p_race]]; // eWorld counts in this order
}

void Tour::Summary(char* p_out, int p_size)
{
	const int* held = s_Cards_[Picker()];
	int length = snprintf(p_out, p_size, "Yours:");
	int any = 0;
	for (int i = 0; i < tTourCardCount; i++) {
		if (held[i] && length < p_size) {
			length += snprintf(p_out + length, p_size - length, held[i] > 1 ? "%s %s x%d" : "%s %s",
				any ? "," : "", s_Cards[i].m_Name, held[i]);
			any = 1;
		}
	}
	if (!any) {
		snprintf(p_out, p_size, "Yours: no cards yet");
	}
}

float Tour::EngineUpgrade(int p_player)
{
	ResetRace(); // the race setup asks once per race
	const float upgrade = Engine(Cards(tTourCardEngine, p_player)) + TurboEngine(Cards(tTourCardTurboEngine, p_player)) +
						  OffRoadEngine(Cards(tTourCardOffRoad, p_player));
	return upgrade > 0.5f * c_mostTorque ? 0.5f * c_mostTorque : upgrade;
}

float Tour::WheelUpgrade(int p_player)
{
	return Grip(Cards(tTourCardGrip, p_player));
}

void Tour::RaceFinished(int p_playerWon, int p_place, int p_racers)
{
	s_LastRaceWon = p_playerWon;
	s_Place = p_place;
	s_Racers = p_racers;
}

int Tour::LastRaceWon()
{
	return s_LastRaceWon;
}

int Tour::Winner()
{
	// The last race is worth enough that whoever is behind can still win: with two, that is all of it.
	return s_LastRaceWon ? 0 : 1;
}

float Tour::RivalUpgrade()
{
	return Active() && !s_Net ? 0.03f * (float) gpRaceData->CurrLeagueRace : 0.0f;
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

// The terrain mesh is only part of a track: bridges and raised road are objects, so the weapons' own terrain test
// fails on them.
int Tour::GroundUnder(cLegoRacer* p_racer, Vector& p_point, Vector& p_normal)
{
	if (!Active() || p_racer->m_ControlType != tRacerControlHuman || p_racer->m_RacerType != tRacerTypeNormal) {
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
	const int under = Cards(tTourCardUnderdog, player);
	if (under && p_racer->m_pRaceProgress && 2 * p_racer->m_pRaceProgress->GetRacePosition() > gpRaceData->NumberOfRacers) {
		bonus += Underdog(under);
	}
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

float Tour::BoostBonus(cLegoRacer* p_racer)
{
	const int player = Active() ? Player(p_racer) : -1;
	return player < 0 ? 0.0f : 0.3f * (float) Cards(tTourCardNitro, player);
}

float Tour::BoostDrain(cLegoRacer* p_racer)
{
	const int player = Active() ? Player(p_racer) : -1;
	const int nitro = player < 0 ? 0 : Cards(tTourCardNitro, player);
	return nitro > 1 ? 1.0f / 3.0f : nitro ? 0.25f : 0.2f;
}

float Tour::Drag(cLegoRacer* p_racer, float p_drag)
{
	const int player = Active() ? Player(p_racer) : -1;
	const int tyres = player < 0 ? 0 : Cards(tTourCardOffRoad, player);
	return tyres ? p_drag * (1.0f - 0.4f * (float) tyres) : p_drag;
}

float Tour::CrashDamage(cLegoRacer* p_racer, float p_damage)
{
	const int player = Active() ? Player(p_racer) : -1;
	if (player < 0) {
		return p_damage;
	}
	const float more = 1.0f + 1.5f * (float) Cards(tTourCardTurboEngine, player) + 1.0f * (float) Cards(tTourCardScrapper, player);
	return p_damage * more * (1.0f - Armour(Cards(tTourCardShield, player)));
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
	p_damage *= 1.0f - Armour(Cards(tTourCardShield, player));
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
