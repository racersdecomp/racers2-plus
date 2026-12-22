#ifndef TOUR_CONTROL_H
#define TOUR_CONTROL_H

// PLUS: the tour (PLUS.md). One random track from each of Sandy Bay, Arctic, Dino and Mars, then Rocket Racer's boss
// race, run as a one-player league; after each race but the last the player picks one of three upgrade cards. The
// state is this unit's own: nothing is written to the adventure or the save. Turned on by /tour (the menu entry then
// replaces Arcade). Without it every function here answers "no tour".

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
	tTourCardCount
};

namespace Tour
{
const int RaceCount = 5;
const int CardsOffered = 3;

int Offered(); // /tour was given
int Active();  // the race data is a tour's
int Finale();  // ... and its world and track are Rocket Racer's
void Start();  // draws the tracks, fills the league arrays, clears the cards
void ResetRace(); // the cards' timers, at every start of a race (also a restart or an action replay)

int Cards(int p_card); // how many of this card the player holds
void Offer();          // draws the next three cards
int OfferedCard(int p_slot);
void Pick(int p_slot);
const char* CardName(int p_card);
const char* CardText(int p_card);
const char* NextRaceName(int p_race);
void Summary(char* p_out, int p_size); // the cards held

float EngineUpgrade(); // the three upgrade values of the race setup, 0..1
float WheelUpgrade();
float ShieldUpgrade();

void RaceFinished(int p_playerWon);
int LastRaceWon();

// Per frame and per event, for the player's car (every one does nothing outside a tour).
void UpdateRacer(cLegoRacer* p_racer, float p_time);
void Fire(cLegoRacer* p_racer);      // the fire button: drops oil or ice when no weapon is held
int BlockHit(cLegoRacer* p_racer);   // 1: a weapon hit is absorbed
int Blocking();                      // the MARS SHIELD is up
// What the player's car stands on (the wheels' contacts with anything fixed): where a slick or a spike goes. 0: in the
// air, or not the player's car in a tour.
int GroundUnder(cLegoRacer* p_racer, Vector& p_point, Vector& p_normal);
} // namespace Tour

#endif // TOUR_CONTROL_H
