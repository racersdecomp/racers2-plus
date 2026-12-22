#ifndef BONUSGAME_H
#define BONUSGAME_H

#include "Game Code/Bonus Games/Bonus Support.h"
#include "Game Code/Game Control/Game Data.h"

#include "Engine/Objects/Object Control.h"
#include "Game Code/NPC/NPC Text Manager.h"

class cGeneralMobile;
struct cOverlay;
class cTextString;
class cSoundVoice;

class cWalkerSkeleton; // Walker Skeleton.h
typedef cWalkerSkeleton cBonusPerson; // (Bonus Support.h)
// The object behind gTheGameManager.m_pNPCTextManager is cNPCTextManager (NPC Text.h).

// Unit 0x4964d0 - 0x4982a0: the base class of the bonus games ("cBonusGame" is a guess; the name
// of its vtable 0x534574 is unknown) and its shared HUD, state machine and pickup handling. The
// derived games (0x495480 ..., 0x4985e0 ...) live in other units. The unit starts with the
// maths.h 2 pi initialiser (0x4964d0 / 0x4964e0).

// gTheGameManager.m_pNPCTextManager: cNPCTextManager (NPC Text Manager.h).

// The racer the bonus games drive: cLegoNormalRacer (Lego Normal Racer.h; PS2 cBonusGameManager::m_pRacer).
class cLegoNormalRacer;




// gTheGameManager.m_pHUDManager is the HUD manager cHUDManager (hud.h; m_positions at 0x64 is its cHUDPositions).


// gTheGameManager.m_pSecondaryManager: cSecondaryManager (Scripted Event List.h). gTheGameManager.m_pStoryManager: cStoryManager (Story Control.h).
// gTheGameManager.m_pSecondaryEffectsManager: cSecondaryEffectsManager (its m_targetScore is the cEffectScreenFades). cEventList::GetEventList returns the
// cEventList (cBonusSound, Bonus Support.h).


class cBonusPickup; // Bonus Game Pickups.h

// The HUD items the HUD hands to cBonusGameManager::SetUpHUD (PS2 sBonusGameHUDItems, passed by reference; built by
// cHUD::SetUpHUD 0x42f620). Members named after the manager members they are copied to.
// SIZE 0x20
struct sBonusGameHUDItems {
	cOverlay** m_ppCarriedOverlays; // 0x00
	cOverlay* m_pMapOverlay;        // 0x04
	cOverlay** m_ppPickupOverlays;  // 0x08
	cOverlay* m_pPlayerOverlay;     // 0x0c
	cOverlay* m_pTargetOverlay;     // 0x10
	cOverlay* m_pScoreOverlay;      // 0x14
	cTextString* m_pScoreString;    // 0x18
	int m_MapTexture;               // 0x1c
};

// UNSURE-NAME: states of cBonusGameManager::m_state, named after what the code does in each. The member stays int: PS2 cBonusGameManager::m_State is int.
enum eBonusGameState {
	tBonusStateIntro = 0,
	tBonusStatePressWhenReady = 1,
	tBonusStateActive = 2,
	tBonusStateEndPause = 3,
	tBonusStateOutro = 4,
	tBonusStateBonusAwardMenu = 5,
	tBonusStatePostAwardMenu = 6,
	tBonusStatePostRaceMenu = 7,
	tBonusStateQuit = 8
};

// Base of the bonus-game objects (vtable 0x534574, constructor 0x496700). The name is a guess.
// Derived classes: 0x495480 (cAdventurersBonusGame), 0x495680 (cArcticBonusGame), 0x4985e0 (cSandyBonusGame),
// 0x498420 and 0x4982c0. SIZE 0x15c.
// VTABLE: LEGORACERS2 0x534574
class cBonusGameManager : public cObject {
public:
	static cBonusGameManager* Build(int p_type); // 0x496760 (PS2 cBonusGameManager::Build)
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void Render() {}
	cBonusGameManager();          // 0x496700
	virtual ~cBonusGameManager(); // 0x496750 (body), 0x496730 (deleting)
	virtual void InitialiseObject();             // 0x496860
	virtual int UpdateObject(float p_time);    // VTable0x18: 0x496e70: state machine step
	virtual void ShutDownObject();             // 0x496e10
	// FUNCTION: LEGORACERS2 0x4954a0 FOLDED
	virtual int GetObjectSize() { return 0x15c; } // VTable0x50: (in the first derived unit)
	virtual void Begin(int p_flag);     // 0x496f00
	virtual void Restart();               // 0x497090
	virtual void QuitBonus(int p_a);        // 0x4971d0
	virtual void LoadTextures();               // 0x497f50
	virtual void FreeTextures();               // 0x498070
	virtual void ProcessPickup(void* p_pickup) = 0;
	virtual void DropAllPickups();               // 0x4975b0
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void StaticCollision(float) {}          // VTable0x70: 0x403930
	// FUNCTION: LEGORACERS2 0x4954b0
	virtual float BonusGameGravity() { return cMobilePhysics::AccelDueToGravity; }
	virtual void DropPickup();               // 0x4974f0
	virtual int StateActive(float p_time);    // 0x4973c0
	virtual void InitCarriedHUDItems();               // 0x497c80
	virtual void UpdateMapHUDItems();               // 0x497d80
	virtual void UpdateCarriedHUDItems();               // 0x497ee0
	virtual void LoadPickups();               // 0x498120

	void NotifyBonusHasBeenAwarded(); // PS2 name
	int StateIntro(float p_time);
	int StatePressWhenReady(float p_time);
	int CheckForNewRecordTime(); // PS2 name: store a new best bonus time; 1 if it was one
	void PrepareEndState(int p_a);
	int StateEndPause(float p_time);
	int StateOutro(float p_time);
	int StatePostAwardMenu(float p_time);
	void SetUpHUD(sBonusGameHUDItems& p_items);
	void InitMapHUDItems();
	void InitScoreHUDItems();
	void UpdateScoreHUDItems(); // PS2 name (its body is PS2 UpdateHUD)
	void UpdateHUD(); // PS2 name (caller cHUD::UpdateObject)
	void GetMapDotPosition(sPoint& p_out, const Vector& p_pos);

	// Members: PS2 DWARF names (ps2_types.md cBonusGameManager, size 0x15c; lint2).
	int m_TargetScore;            // 0x58 pickups needed
	int m_bSuccess;               // 0x5c won
	int m_bBonusAwarded;          // 0x60
	float m_GameTimer;            // 0x64 time left
	float m_StartTime;            // 0x68 time limit
	float m_DropTimer;            // 0x6c
	int m_maxCarriedItems;        // 0x70
	int m_Score;                  // 0x74 collected
	int m_numCarriedItems;        // 0x78 remaining
	int m_Difficulty;             // 0x7c
	int m_PickupIconOff;          // 0x80 texture
	int m_PickupIconOn;           // 0x84 texture
	Vector m_vTargetPos;          // 0x88 target position
	int m_bShowTarget;            // 0x94
	cGeneralMobile* m_Pickups[16]; // 0x98 PS2 m_Pickups (cBonusPickup / cSandyBonusGame's cBonusPerson)
	int m_numPickups;             // 0xd8
	const char* m_PickupModel;    // 0xdc pickup model file name
	cLegoNormalRacer* m_pRacer;   // 0xe0
	cSoundVoice* m_pScoreSound;   // 0xe4 PS2 cSoundEffect*
	cSoundVoice* m_pGuardSound;   // 0xe8 PS2 cSoundEffect*
	cSoundVoice* m_pTimerSound;   // 0xec PS2 cSoundEffect*
	int m_TimeGate;               // 0xf0
	cBonusSound* m_pScript;       // 0xf4 PS2 cEventList* (cBonusSound = cEventList)
	int m_State;                  // 0xf8
	float m_Timer;                // 0xfc
	cTextString* m_pEndString;    // 0x100
	cOverlay** m_ppCarriedOverlays; // 0x104
	cOverlay* m_pMapOverlay;      // 0x108
	cOverlay** m_ppPickupOverlays; // 0x10c
	cOverlay* m_pPlayerOverlay;   // 0x110
	cOverlay* m_pTargetOverlay;   // 0x114
	cOverlay* m_pScoreOverlay;    // 0x118
	cTextString* m_pScoreString;  // 0x11c
	float m_ScoreStringScale;     // 0x120
	int m_MapTexture;             // 0x124
	int m_bTexturesAreLoaded;     // 0x128
	sPoint m_MapOrigin;            // 0x12c PS2 sPoint
	sPoint m_MapSize;              // 0x134 PS2 sPoint
	float m_TerrainMinx;          // 0x13c
	float m_TerrainMinz;          // 0x140
	float m_invTerrainSizex;      // 0x144
	float m_invTerrainSizez;      // 0x148
	int m_PlayerTexture;          // 0x14c
	int m_PickupTexture;          // 0x150
	int m_TargetTexture;          // 0x154
	int m_Debounced;              // 0x158
	static int GetNumberOfRacers(int p_index); // 0x498270
	int GetPickupIndex(cGeneralMobile*); // PS2 (no PC body; return type assumed)
	void StatePostRaceMenu(float); // PS2, dead-stripped; STAND-IN body
};

// UNSURE-NAME: invented helper name.
inline cLegoFontManager* GetFontManager() { return gTheGameManager.pFontManager; }
struct sGameData; // Game Settings.h
extern float TimeGateValues[]; // warning times (Bonus Games Common.cpp)

#endif // BONUSGAME_H
