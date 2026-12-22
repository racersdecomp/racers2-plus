#ifndef RACEMANAGER_H
#define RACEMANAGER_H

#include "Engine/Objects/Object Control.h"

// Unit 0x40b8c0 - 0x40eb60: the "Race Manager" (the Game Manager's member at +0x7c, gTheGameManager.m_pRaceManager;
// constructor 0x40b9c0, vtable 0x52f740, 0x7c bytes). It is the game mode object of the race
// itself: it owns the checkpoint supervisor (0x64), the AI supervisor (0x68) and the start lights
// (0x6c), and its per frame update (0x40bb20) walks the race through its states:
//   0 setup, 1 wait for the start lights, 2 racing, 3 (winner cutscene wait, 60 s limit),
//   4 finish delay, 5 network wait, 6 finish (choose a cutscene), 7 cutscene, 8 leave,
//   9 fade out then leave, 10 shut down, 12 restart.
// PS2 cRaceManager.

// cRaceManager::m_state (UNSURE-NAME: names derived from what UpdateObject does in each state; no PS2 enum found)
enum eRaceManagerState {
	tRaceManagerStateStart = 0,        // restart: set up the race, then Countdown
	tRaceManagerStateCountdown = 1,    // start lights running
	tRaceManagerStateRacing = 2,
	tRaceManagerStateDemo = 3,         // demo race (attract mode)
	tRaceManagerStateFinishing = 4,    // delay after the race ends
	tRaceManagerStateNetWaitEnd = 5,   // network: wait for CanEndRace
	tRaceManagerStatePostRaceWait = 6, // wait for a button, then end-of-race script or menu
	tRaceManagerStateEndScript = 7,    // end-of-race script playing
	tRaceManagerStatePostRaceMenu = 8,
	tRaceManagerStateDemoEnd = 9,
	tRaceManagerStateEnded = 10,       // EndRace done (also the constructor value)
	tRaceManagerStateCredits = 12
};

class cStartOfRace;
class cCheckPointSupervisor;
class cAISupervisor;
class cEventList;
struct sInitCObject;

class cLegoRacer;

// PS2 sInitRaceManager (cRaceManager::cRaceManager(sInitRaceManager*)): the description is an sInitCObject head built as a temporary and copied in.
struct sInitRaceManager : public sInitCObject {
	sInitRaceManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// SIZE 0x7c
// VTABLE: LEGORACERS2 0x52f740
struct cRaceManager : public cObject {
	int CheckHumanRacersForButtonPress(int p_mask); // same body as cBattleManager's (FOLDED 0x406810)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cRaceManager(sInitRaceManager* p_desc); // 0x40b9c0
	~cRaceManager();                         // 0x40ba30 (deleting destructor 0x40ba10)

	void InitialiseObject();           // 0x40ba40: create the start lights manager
	int UpdateObject(float p_time);  // VTable0x18: 0x40bb20: the race state machine
	void ShutDownObject();           // 0x40baf0: destroy the start lights manager
	// FUNCTION: LEGORACERS2 0x40ba00
	virtual int GetObjectSize() { return sizeof(*this); }

	void AdjustDynamicDifficulty();           // adjust the saved rubber banding value by how the human did
	void AdjustDynamicCatchup();           // rubber banding of the cars
	void EndRace(int p_flag); // shut the race down
	void RestartRace(int p_a);    // restart
	void NextRace(int p_a, int p_b, int p_c); // start a given cup / track
	void QuitRace(int p_a);    // leave the race
	void QuitRaceToBonus(int p_a);    // go to track p_a + 1 of the cup
	cEventList* GetEndOfRaceScript(int p_won); // the cutscene to play after the race
	int PriorToUpdatingCarUpgradeStatusDecideWhetherOrNotToPlayEndOfRaceScripts();
	void StopRacersAndWeapons();
	void SetCinematicsEnabled(int p_a);
	void LoadSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();
	void RemoveSoundsThatNeedLoadingLastCosOfThePoxyPCSoundEngineGrrrrrrr();

	int m_State;                             // 0x58 eRaceManagerState (kept int: stores mix in arithmetic)
	float m_Time;                            // 0x5c
	int m_IsReplay;                           // 0x60 non-zero: replay / second pass (no human control) (UNSURE-NAME)
	cCheckPointSupervisor* m_pCheckPointSupervisor;        // 0x64 the "CP Supervisor"
	cAISupervisor* m_pAiSupervisor;                // 0x68 the "AI Supervisor"
	cStartOfRace* m_pStartOfRace;          // 0x6c "Start of Race Manager"
	cLegoRacer* m_pWinner;          // 0x70 first place, from InformRaceHasFinished (UNSURE-NAME)
	cEventList* m_pEndOfRaceEvents;                    // 0x74 the end-of-race script (UNSURE-NAME)
	int m_EndOfRaceScript;                           // 0x78
	float m_SinceWinner; // PLUS: seconds since the first player finished; -1: nobody has
};

#endif // RACEMANAGER_H
