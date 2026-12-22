#ifndef FOYER_H
#define FOYER_H

#include "Engine/Objects/Positional Object.h"
#include "Game Code/Overlay/hud.h"
#include "Engine/Core/ClassRegister.h"

// Unit 0x43a0d0 - 0x43b370: the foyer (the hub the player walks around in between races): its
// start positions (cFoyerStartPos), the hot spots registered with it (cFoyerHotSpot, in
// Hotspots.h) and the foyer controller object that the pointer at 0x55447c points at. The
// UNSURE-NAME: member names are from behaviour.

class cFoyerHotSpot;
class cEventList;

// Pieces of other units: the game state gpRaceData (Game Data.h sRaceData), the saved game
// gTheGameManager.m_pStoryManager (Story Control.h cStoryManager), the SecondaryFX manager gTheGameManager.m_pSecondaryEffectsManager (Secondary Effects Manager.h;
// its +0x58 is Secondary Effects Manager.h cEffectScreenFades) and the HUD manager gTheGameManager.m_pHUDManager (hud.h cHUDManager)
// are Game Manager members (Game Data.h).

// The object at +0x64 of the controller is the racer (Lego Racer.h cLegoRacer).
class cLegoRacer;

// The script object played on the foyer's characters is Scripted Event List.h's cEventList (foyer.cpp includes it).

// The object names of the foyer (0x55e568): Story Control.h SandyStoryScriptNames.

class cFoyerStartPos;

// Vector cleared by its constructor.
struct sFoyerVec3Zero : public Vector {
	sFoyerVec3Zero()
	{
		x = 0;
		y = 0;
		z = 0;
	}
	void operator=(const Vector& p_other)
	{
		Vector::operator=(p_other);
	}
};

// A position plus a rotation; base of cFoyerStartPos (cRaceStartPos derives from cPositionalObj directly).
// SIZE 0x74
// VTABLE: LEGORACERS2 0x530e00
class cDirectionalObj : public cPositionalObj {
public:
	// UNSURE-SIG: ctor absent from the PS2 function list (inlined).
	cDirectionalObj(sInitCObject* p_desc, const Vector& p_pos, const Quaternion& p_rot) : cPositionalObj(p_desc, p_pos), m_Rot(p_rot) {}

	// FUNCTION: LEGORACERS2 0x40ed50 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); }

	Quaternion m_Rot; // 0x64
};

// A cFoyerStartPos's description: the common head, position, rotation, then the start slot in the dword the placement
// reader calls CoF. UNSURE-NAME
struct sInitFoyerStartPos : public sInitCObject {
	Vector m_Pos;     // 0x34
	Quaternion m_Rot; // 0x40
	int m_Slot;       // 0x50 eFoyerHotSpotType index (cFoyerManager::RegisterStartPos)
};

// A place the player can start in the foyer; registers itself with the controller by slot.
// SIZE 0x78
// VTABLE: LEGORACERS2 0x530dac
class cFoyerStartPos : public cDirectionalObj {
public:
	cFoyerStartPos(sInitFoyerStartPos* p_desc) : cDirectionalObj(p_desc, p_desc->m_Pos, p_desc->m_Rot), m_Slot(p_desc->m_Slot) {}

	// FUNCTION: LEGORACERS2 0x43a2a0 FOLDED
	int GetObjectSize() { return sizeof(*this); }
	void InitialiseObject();
	void ShutDownObject();

	int m_Slot; // 0x74
};

// VTABLE: LEGORACERS2 0x530d9c
class cRegisterFoyerStartPos : public cObjectFactory {
public:
	cRegisterFoyerStartPos(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x43a200
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		((sInitFoyerStartPos*) p_desc)->State.SetUpdateSleep(1);

		return new cFoyerStartPos((sInitFoyerStartPos*) p_desc);
	}
};

// The controller's description: an sInitCObject head built as a temporary and copied in. UNSURE-NAME
struct sInitFoyerManager : public sInitCObject {
	sInitFoyerManager(const sInitCObject& p_head) : sInitCObject(p_head) {}
};

// The state machine's states. UNSURE-NAME: the enumerators are from what UpdateObject does in each.
enum eFoyerStateType {
	tFoyerStateStart = 0,
	tFoyerStateIdle = 1,
	tFoyerStateScript = 2,
	tFoyerStateFade = 3,
	tFoyerStateStartRace = 4,
	tFoyerStateTeleport = 5,
	tFoyerStateStartBonus = 6,
	tFoyerStatePrompt = 7,
	tFoyerStateQuit = 8,
	tFoyerStateNone = 9
};

// UNSURE-NAME: one index space for the hot spots
// and the start positions: races (track = spot - Race + 1; the fifth is the boss), bonus games, then one jump point
// per world. Each name is the first of its group.
enum eFoyerHotSpotType {
	tFoyerHotSpotRace = 0,
	tFoyerHotSpotBossRace = 4,
	tFoyerHotSpotBonus = 5,
	tFoyerHotSpotJumpPoint = 8
};

// UNSURE-NAME: the values of cFoyerManager::m_script above eStoryScript (Story Control.h). JumpShort .. DefeatBosses
// follow ScriptNames; the last two name the event lists UpdateObject loads for them.
enum eFoyerScript {
	tFoyerScriptJumpShort = 7,
	tFoyerScriptJumpFull = 8,
	tFoyerScriptGoAway = 9,
	tFoyerScriptNoJump = 10,
	tFoyerScriptDefeatBosses = 11,
	tFoyerScriptIntro = 12,
	tFoyerScriptWorldCompleted = 13
};

// The foyer controller (the Game Manager's m_pFoyerManager): a state machine over eFoyerStateType.
// SIZE 0x15c
// VTABLE: LEGORACERS2 0x530e54
class cFoyerManager : public cObject {
public:
	cFoyerManager(sInitFoyerManager* p_desc);
	virtual ~cFoyerManager();

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18: 0x43a480: the state machine
	// FUNCTION: LEGORACERS2 0x4954a0 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); } // 0x4954a0 (shared)

	void RegisterHotSpot(const cFoyerHotSpot* p_spot); // m_hotSpots[p_spot->m_index] = p_spot
	void UnregisterHotSpot(const cFoyerHotSpot* p_spot); // m_hotSpots[p_spot->m_index] = 0
	void RegisterStartPos(const cFoyerStartPos* p_pos); // m_startPos[p_pos->m_slot] = p_pos (slot in range)
	void UnregisterStartPos(const cFoyerStartPos* p_pos); // clear it


	void Begin();
	void EndFoyer();
	void QuitFoyer();
	void GoToWorld(int p_a);
	void GoToRace(int p_a);
	void GoToBonus(int p_a, int p_b);
	void DoScreenFade(eFoyerStateType p_nextState);
	void FreezePlayers(int p_a);
	int GetTargetPos(Vector& p_out);
	void SetTargetPos(int p_a);
	void SetFoyerTargetTrigger(int p_i);
	void SetFoyerTargetHotSpot(eFoyerHotSpotType p_i);
	void LoadJumpPointScripts(int p_a);
	void DestroyJumpPointScripts(int p_a);
	void GetJumpPointScriptFileName(sFileName& p_out, int p_a, int p_b, int p_c);
	void NotifyScriptHasStarted(int p_i);
	void ActivateJumpPointScript(int p_i);
	void SetBossGate();
	void SetChallengePositions(int p_a);

	eFoyerStateType m_State;                 // 0x58
	eFoyerStateType m_NextState;             // 0x5c
	int m_HotSpot;               // 0x60 eFoyerHotSpotType under the player (UNSURE-NAME)
	cLegoRacer* m_pRacer;      // 0x64 the player walking around the foyer. UNSURE-NAME
	cFoyerHotSpot* m_HotSpots[13]; // 0x68
	cFoyerStartPos* m_StartPos[13]; // 0x9c
	sFoyerVec3Zero m_Pos;        // 0xd0
	int m_HasPos;                // 0xdc
	int m_TeleportWorld;         // 0xe0 destination of the teleport state. UNSURE-NAME
	int m_ExploreMode;           // 0xe4 this visit is an "Explore" visit: no story targets or boss gate. UNSURE-NAME
	int m_ExploreRequested;      // 0xe8 the next visit should be an "Explore" one. UNSURE-NAME
	cEventList* m_Jumps[5][5];    // 0xec [world][GetStartOfFoyerScript result - tFoyerScriptJumpShort]
	cEventList* m_pScriptList;     // 0x150 the running script (UNSURE-NAME)
	int m_Script;                // 0x154 its id: eStoryScript / eFoyerScript (UNSURE-NAME)
	float m_Countdown;            // 0x158. UNSURE-NAME
	void FollowTheArrow(); // PS2 (no PC body; return type assumed)
};

// gTheGameManager.m_pFoyerManager (the Game Manager's pFoyerManager): Game Data.h.

#endif // FOYER_H
