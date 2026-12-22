#ifndef BONUSPEOPLE_H
#define BONUSPEOPLE_H

#include "Game Code/Bonus Games/Bonus Games Common.h"

// cSandyBonusGame::m_taxiState, named after the PS2 State* methods. UNSURE-NAME
enum eTaxiState {
	tTaxiStateDrivingSolo = 0,
	tTaxiStateDrivingWithPassenger = 1,
	tTaxiStatePickingUp = 2,
	tTaxiStateDroppingOff = 3
};

// Bonus game in which people ("pickup%i" objects) are collected at the pickup points and carried
// to their drop-off targets ("target%i", "dropoff%i"), with the "people full/grey" HUD graphics.
// Vtable 0x534780 (36 slots), objects are at least 0x208 bytes.
// VTABLE: LEGORACERS2 0x534780
class cSandyBonusGame : public cBonusGameManager {
public:
	cSandyBonusGame();          // 0x4985e0
	virtual ~cSandyBonusGame(); // 0x498630 (body), 0x498610 (deleting)
	void Render();                  // 0x499450 (cObject slot 0x30)
	virtual void Begin(int p_flag);  // 0x498640
	virtual void Restart();            // 0x4986b0
	virtual void LoadTextures();            // 0x498720
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void ProcessPickup(void* p_pickup) {} // 0x403930
	virtual void StaticCollision(float) {} // PS2 overrides it here; slot 0x70: 0x403930
	virtual void DropAllPickups();            // 0x499410
	virtual int StateActive(float p_time); // 0x498770
	virtual void UpdateMapHUDItems();            // 0x498e70
	virtual void LoadPickups();            // 0x498db0

	void StateDrivingSolo(float p_time);
	void StateDrivingWithPassenger(float p_time);
	void StatePickingUp(float p_time);
	void StateDroppingOff(float p_time);
	void PutThePassengerInTheTaxi();
	void MakeThePassengerSitDown();
	void MakeThePassengerStandUpAgain();
	void PutThePassengerByTheStopSign();
	void RemoveMinifigAndUpdateScore();
	void PingThePassengerOutOfTheTaxi();

	cBonusPerson* m_Targets[16]; // 0x15c drop-off targets, one per passenger. UNSURE-NAME
	char m_pad0x19c[0x1a0 - 0x19c]; // 0x19c
	int m_PassengerCount;                 // 0x1a0 only ever cleared UNSURE-NAME
	float m_StateTime;              // 0x1a4 time in the pick-up / drop-off state. UNSURE-NAME
	float m_EjectedTime;            // 0x1a8 countdown after the passenger is knocked out. UNSURE-NAME
	cBonusSound* m_pPickupEvents;    // 0x1ac "pickup%i" event list. UNSURE-NAME
	cBonusSound* m_pDropoffEvents;   // 0x1b0 "dropoff%i" event list. UNSURE-NAME
	int m_StateStep;                // 0x1b4 0: start the event, 1: wait for it to end. UNSURE-NAME
	int m_PersonState[16];          // 0x1b8 0 waiting, 1 knocked out, 2 picked up, 3 being dropped off. UNSURE-NAME
	int m_Passenger;                // 0x1f8 current person, -1 for none. UNSURE-NAME
	float m_BlinkTime;              // 0x1fc blink timer of the target dot. UNSURE-NAME
	int m_TaxiState;                // 0x200 eTaxiState. UNSURE-NAME
	int m_NearestPerson;            // 0x204 waiting person in reach, -1 for none. UNSURE-NAME
};

#endif // BONUSPEOPLE_H
