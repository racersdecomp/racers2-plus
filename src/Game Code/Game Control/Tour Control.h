#ifndef TOUR_CONTROL_H
#define TOUR_CONTROL_H

// PLUS: the tour (PLUS.md). One random track from each of Sandy Bay, Arctic, Dino and Mars, then Rocket Racer's boss
// race, run as a league of the game's, for one player or two on a split screen; after each race but the last each
// picks one of three upgrade cards. The state is this unit's own: nothing is written to the adventure or the save.

class cLegoRacer;
class Vector;

enum eTourCard {
	tTourCardEngine,
	tTourCardGrip,
	tTourCardShield,
	tTourCardTurbo,
	tTourCardOil,
	tTourCardIce,
	tTourCardBlock,
	tTourCardTurboEngine,
	tTourCardOffRoad,
	tTourCardNitro,
	tTourCardScrapper,
	tTourCardLuckyDip,
	tTourCardUnderdog,
	tTourCardHeadStart,
	tTourCardDoubleShot,
	tTourCardLuckyBricks,
	tTourCardTrigger,
	tTourCardCleanRun,
	tTourCardBrickArmour,
	tTourCardHoarder,
	tTourCardCount
};

namespace Tour
{
// Races of a tour, the last one Rocket Racer's. The game's league tables hold no more than the most.
const int LeastRaces = 3;
const int UsualRaces = 6;
const int MostRaces = 10;
const int CardsOffered = 3;

int Active();  // the race data is a tour's

// Netplay (port/netplay.cpp): a tour for up to eight players, who race alone, with each one's own cards. The series,
// the points and the picks are the lobby's (port/lobby.cpp); here only what the cards do in the race.
const int Players = 8;
void NetStart(const int (*p_cards)[tTourCardCount]); // a row for each racer; before the race is set up
void NetEnd();
int Net();
int Player(cLegoRacer* p_racer); // whose cards the car uses: 0 to 7; -1: nobody's
int CardMax(int p_card);
// The cards offered to a player before race p_round (counted from 0): the same for the same arguments.
void NetOffer(unsigned int p_seed, int p_round, int p_player, const int* p_held, int* p_offered);
int Finale();  // ... and its world and track are Rocket Racer's (with several players he is not there)
void Start(int p_couch); // draws the tracks, fills the league arrays, clears the cards; p_couch: two on a split screen
int Couch();   // the tour that was started is that one
int Races();   // how long the next tour is
void ChangeRaces(int p_step);
// The tracks of a tour of p_count races: the worlds in a random order, then again with other tracks, or some of them left out; last
// Rocket Racer's. No world twice in a row and no race twice. p_random is the draw's own generator.
void DrawRaces(unsigned int& p_random, int p_count, int* p_worlds, int* p_tracks);
void ResetRace(); // the cards' timers, at every start of a race (also a restart or an action replay)

int Cards(int p_card, int p_player = 0); // how many of this card the player holds
void Offer();          // draws the first picker's three cards, after a race
int Picker();          // whose turn it is
// The picks go by standing: the bottom third takes two cards a race, whoever leads chooses from two only.
int BottomThird(int p_racers); // how many that is
const int CardsForLeader = 2;
int OfferedCount();
int OfferedCard(int p_slot);
int CanReroll();       // once a race for each player
void Reroll();
int Pick(int p_slot);  // 1: there is another pick, and its cards are drawn
const char* CardName(int p_card);
const char* CardText(int p_card);
// What taking one more does, for one who holds p_held: two short lines, the second what it comes to with it or what it was.
const int StatLength = 40;
void CardStats(int p_card, int p_held, char* p_gain, char* p_total);
const char* NextRaceName(int p_race);
void Summary(char* p_out, int p_size); // the cards held

float EngineUpgrade(int p_player = 0); // the upgrade values of the race setup; the engine's may be below 0
float WheelUpgrade(int p_player = 0);

void RaceFinished(int p_playerWon, int p_place, int p_racers); // p_place: the first player's
int LastRaceWon();     // by the first player
int Winner();          // of a couch tour: the last race decides
float RivalUpgrade();  // what the computer's engines gain as a tour goes on

// Per frame and per event, for the player's car (every one does nothing outside a tour).
void UpdateRacer(cLegoRacer* p_racer, float p_time);
void Drop(cLegoRacer* p_racer);      // the talk button: drops oil or ice, whatever weapon is held
// For the ring on the screen: what the card drops next, and how much of the wait for it is left (0 or less: none).
// 0: no such card.
int DropState(cLegoRacer* p_racer, const char*& p_name, float& p_left);
float EngineBonus(cLegoRacer* p_racer, float p_bonus); // added to the car's torque bonus p_bonus: what comes and goes in a race
float BoostBonus(cLegoRacer* p_racer);  // added to the torque while boosting
float BoostDrain(cLegoRacer* p_racer);  // boost meter used per second of boost
float Drag(cLegoRacer* p_racer, float p_drag); // of the surface under the car
float CrashDamage(cLegoRacer* p_racer, float p_damage);
void Crashed(cLegoRacer* p_racer);      // after a crash that counted
// A weapon that damages is about to hit: what is left of p_damage; below 0: the boost meter took the hit.
float WeaponDamage(cLegoRacer* p_racer, float p_damage);
int PowerupShift(cLegoRacer* p_racer);  // places further back that pickups are rolled for
void Used(cLegoRacer* p_racer, int p_weapon); // fired a held weapon
int BlockHit(cLegoRacer* p_racer);   // 1: a weapon hit is absorbed
int Blocking(cLegoRacer* p_racer);   // the MARS SHIELD is up
// What the player's car stands on (the wheels' contacts with anything fixed): where a slick or a spike goes. 0: in the
// air, or not the player's car in a tour.
int GroundUnder(cLegoRacer* p_racer, Vector& p_point, Vector& p_normal);
} // namespace Tour

#endif // TOUR_CONTROL_H
