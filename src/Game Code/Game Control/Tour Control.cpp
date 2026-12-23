// PLUS: the tour mode (Tour Control.h, PLUS.md). Its own draws of tracks and cards do not touch the game's random
// generators. The card effects: the three upgrade values go through the race setup (Secondaries.cpp) as adventure's
// do; the rest is asked for by the car's code.

#include "Game Code/Game Control/Tour Control.h"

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
#include "Game Code/Game Objects/Plus Vehicle.h"
#include "Game Code/Weapons/Lego Weapons.h"
#include "Game Code/Weapons/Weapons Manager.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

namespace
{
struct sTourCardInfo {
	const char* m_Name;
	const char* m_Text;
	int m_Max;
};

const sTourCardInfo s_Cards[tTourCardCount] = {
	{"ENGINE", "Stronger acceleration", 5},
	{"GRIP TYRES", "Holds the road better in corners", 4},
	{"ARMOUR", "Crashes knock far fewer bricks off", 3},
	{"TURBO", "Your boost meter fills by itself", 3},
	{"OIL SLICK", "Fire with no weapon to drop oil", 3},
	{"ICE SPIKES", "Fire with no weapon to raise ice", 3},
	{"MARS SHIELD", "Blocks a weapon hit, then recharges", 2},
};

int s_Active;
unsigned int s_Random;
int s_Net;
int s_Cards_[Tour::Players][tTourCardCount]; // one player: the first row
int s_Offered[Tour::CardsOffered];
int s_LastRaceWon;
float s_DropWait[Tour::Players];  // until the next oil or ice drop
float s_BlockLeft[Tour::Players]; // the shield is up
float s_BlockWait[Tour::Players]; // until it is charged again
int s_IceNext[Tour::Players];     // with both oil and ice, which is next
int s_OfferRace;   // the race the offered cards were drawn before (0: none)

int Draw(int p_count)
{
	s_Random = s_Random * 1103515245u + 12345u;
	return (int) ((s_Random >> 16) % (unsigned int) p_count);
}

float Capped(float p_value)
{
	return p_value > 1.0f ? 1.0f : p_value;
}

} // namespace

void Tour::ResetRace()
{
	memset(s_DropWait, 0, sizeof(s_DropWait));
	memset(s_BlockLeft, 0, sizeof(s_BlockLeft));
	memset(s_BlockWait, 0, sizeof(s_BlockWait));
	memset(s_IceNext, 0, sizeof(s_IceNext));
}

int Tour::Offered()
{
	return HasCommandLineSwitch("/tour") != 0;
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
	if (!s_Net) {
		return 0;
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

void Tour::NetOffer(unsigned int p_seed, int p_round, int p_player, const int* p_held, int* p_offered)
{
	unsigned int random = p_seed + 0x9e3779b9u * (unsigned int) (p_round * Players + p_player + 1);
	int pool[tTourCardCount];
	int count = 0;
	for (int i = 0; i < tTourCardCount; i++) {
		if (p_held[i] < s_Cards[i].m_Max) {
			pool[count++] = i;
		}
	}
	for (int slot = 0; slot < CardsOffered; slot++) {
		random = random * 1103515245u + 12345u;
		int pick = count ? (int) ((random >> 16) % (unsigned int) count) : 0;
		p_offered[slot] = count ? pool[pick] : 0;
		if (count) {
			pool[pick] = pool[--count];
		}
	}
}

int Tour::Active()
{
	if (s_Net) {
		return gpRaceData->GameType == tGameTypeSplitScreen;
	}
	return s_Active && gpRaceData->RaceType == tRaceTypeLeague && gpRaceData->GameType == tGameTypeOnePlayer;
}

int Tour::Finale()
{
	return Active() && gpRaceData->WorldID == tWorldXalax && gpRaceData->TrackID == 5;
}

void Tour::Start()
{
	s_Active = 1;
	s_Net = 0;
	s_Random = HasCommandLineSwitch("/tourseed") ? (unsigned int) GetCommandLineSwitchInt("/tourseed")
												 : (unsigned int) time(0);
	memset(s_Cards_, 0, sizeof(s_Cards_));
	s_LastRaceWon = 0;
	s_OfferRace = 0;
	ResetRace();

	static const int Worlds[RaceCount] = {tWorldSandyBay, tWorldArctic, tWorldDino, tWorldMars, tWorldXalax};
	for (int i = 0; i < RaceCount; i++) {
		int track = i == RaceCount - 1 ? 5 : 1 + Draw(4); // track 5 is a boss race (Sandy Bay has none)
		gpRaceData->LeagueWorldIDs[i] = Worlds[i];
		gpRaceData->LeagueTrackIDs[i] = track;
		gpRaceData->LeagueNumLaps[i] = DefaultNumberOfLapsPerTrack[Worlds[i] * 5 + track - 1];
	}
	gpRaceData->RaceType = tRaceTypeLeague;
	gpRaceData->NumLeagueRaces = RaceCount;
	gpRaceData->CurrLeagueRace = 0;
	gpRaceData->NumLeagueWins = 0;
	gpRaceData->WorldID = gpRaceData->LeagueWorldIDs[0];
	gpRaceData->TrackID = gpRaceData->LeagueTrackIDs[0];
	gpRaceData->NumberOfLaps = gpRaceData->LeagueNumLaps[0];
}

int Tour::Cards(int p_card, int p_player)
{
	return Active() && p_player >= 0 && p_player < Players ? s_Cards_[p_player][p_card] : 0;
}

void Tour::Offer()
{
	if (s_OfferRace == gpRaceData->CurrLeagueRace) {
		return; // the same cards after an action replay
	}
	s_OfferRace = gpRaceData->CurrLeagueRace;
	int pool[tTourCardCount];
	int count = 0;
	for (int i = 0; i < tTourCardCount; i++) {
		if (s_Cards_[0][i] < s_Cards[i].m_Max) {
			pool[count++] = i;
		}
	}
	// Four picks cannot use up the pool: at least CardsOffered kinds are left.
	for (int slot = 0; slot < CardsOffered; slot++) {
		int pick = Draw(count);
		s_Offered[slot] = pool[pick];
		pool[pick] = pool[--count];
	}
}

int Tour::OfferedCard(int p_slot)
{
	return s_Offered[p_slot];
}

void Tour::Pick(int p_slot)
{
	s_Cards_[0][s_Offered[p_slot]]++;
}

const char* Tour::CardName(int p_card)
{
	return s_Cards[p_card].m_Name;
}

const char* Tour::CardText(int p_card)
{
	return s_Cards[p_card].m_Text;
}

const char* Tour::NextRaceName(int p_race)
{
	static const char* const Names[RaceCount] = {"SANDY BAY", "ARCTIC", "DINO", "MARS", "ROCKET RACER"};
	return Names[p_race];
}

void Tour::Summary(char* p_out, int p_size)
{
	int length = snprintf(p_out, p_size, "Yours:");
	int any = 0;
	for (int i = 0; i < tTourCardCount; i++) {
		if (s_Cards_[0][i] && length < p_size) {
			length += snprintf(p_out + length, p_size - length, s_Cards_[0][i] > 1 ? "%s %s x%d" : "%s %s",
				any ? "," : "", s_Cards[i].m_Name, s_Cards_[0][i]);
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
	return Capped(0.2f * (float) Cards(tTourCardEngine, p_player));
}

float Tour::WheelUpgrade(int p_player)
{
	return Capped(0.3f * (float) Cards(tTourCardGrip, p_player));
}

float Tour::ShieldUpgrade(int p_player)
{
	return Capped(0.4f * (float) Cards(tTourCardShield, p_player));
}

void Tour::RaceFinished(int p_playerWon)
{
	s_LastRaceWon = p_playerWon;
}

int Tour::LastRaceWon()
{
	return s_LastRaceWon;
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
	if (s_BlockLeft[player] > 0.0f) {
		s_BlockLeft[player] -= p_time;
	}
	else if (s_BlockWait[player] > 0.0f) {
		s_BlockWait[player] -= p_time;
	}
	int turbo = Cards(tTourCardTurbo, player);
	if (turbo && p_racer->m_RageBoost == 0.0f) {
		p_racer->UpdateRage(p_time * 0.04f * (float) turbo); // full after 25 s with one card
	}
}

// The terrain mesh is only part of a track: bridges and raised road are objects, so the weapons' own terrain test
// fails on them.
int Tour::GroundUnder(cLegoRacer* p_racer, Vector& p_point, Vector& p_normal)
{
	if ((!Active() && !PlusVehicle::IsBerg(p_racer)) || p_racer->m_ControlType != tRacerControlHuman
		|| p_racer->m_RacerType != tRacerTypeNormal) {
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

void Tour::Fire(cLegoRacer* p_racer)
{
	int player = Active() ? Player(p_racer) : -1;
	if (player < 0 || p_racer->m_RacerType != tRacerTypeNormal || s_DropWait[player] > 0.0f) {
		return;
	}
	int oil = Cards(tTourCardOil, player);
	int ice = Cards(tTourCardIce, player);
	cWeaponsManager* weapons = gTheGameManager.pWeaponsManager;
	if ((!oil && !ice) || weapons->DoesRacerHaveAWeapon(p_racer)) {
		return;
	}
	Vector point;
	Vector normal;
	if (!GroundUnder(p_racer, point, normal)) {
		return; // in the air: nothing to drop onto, and nothing is used up
	}
	// With both, they take turns.
	int drop = oil && ice ? (s_IceNext[player]++ & 1 ? tWeaponIceCrystal : tWeaponOilSlick) : oil ? tWeaponOilSlick
																						  : tWeaponIceCrystal;
	sAIEventData data;
	data.m_pRacer = p_racer;
	data.m_WeaponType = drop;
	weapons->ProcessMessage(LRMSG_PlayerDemandsWeapon, &data);
	weapons->ProcessMessage(LRMSG_PlayerFiresWeapon, p_racer);
	s_DropWait[player] = 8.0f / (float) (drop == tWeaponOilSlick ? oil : ice);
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
		s_BlockWait[player] = 12.0f / (float) count;
	}
	p_racer->TriggerShield(0.0f);
	return 1;
}
