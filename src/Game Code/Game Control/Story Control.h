#ifndef GAMEPROGRESS_H
#define GAMEPROGRESS_H

#include "Game Code/Bricks/Brick Creation.h" // sBrickCreationWrapper, Vector
#include "Game Code/Game Objects/Character Info.h"
#include "Game Code/Game Control/Game Data.h" // sPlayerName, cTrackLockData, cCarLockData, sGameData (0x53e3bc)

// Saved game progress (0x4108b0 - 0x4120c0): the object behind the pointer at 0x554484 holds the
// per-player records, the unlock bit sets and the career state, with a backup copy of the whole
// 0x1e34 byte block that is restored by StartLoadedAdventure.

// Bit sets of the career (0x1df4). SIZE 0x08
struct cGoldenBrickAwards {
	cGoldenBrickAwards() { Reset(); }
	void Reset();               // clear
	void AwardAllRace();           // set every bit of set A
	void AwardAllHidden();         // set every bit of set B
	int GetNumGoldenBricks() const;       // count of bits in set B plus set A
	int GetNumGoldenBricksRace() const;   // count of bits set in set A (5 x 4 bits)
	int GetNumGoldenBricksHidden() const; // count of bits set in set B (5 x 3 bits)
	void AwardGoldenBrickRace(int p_a, int p_b); // set bit (p_a * 4 + p_b - 1) of set A
	int HasGoldenBrickRace(int p_a, int p_b) const;  // test it
	void AwardGoldenBrickHidden(int p_a, int p_b); // set bit (p_a * 3 + p_b) of set B
	int HasGoldenBrickHidden(int p_a, int p_b) const;  // test it

	int m_Sets[2]; // 0x00 set A, 0x04 set B
};

// PS2 names the type; UNSURE-NAME: the enumerators are ours, from the car members SetupRacers fills from each.
enum eCarUpgradeType { tCarUpgradeWheels = 0, tCarUpgradeShield = 1, tCarUpgradeEngine = 2 };

// Three 5-bit fields (a count 0-10 in the low four bits, a flag in bit 4) at 0x1dfc. SIZE 0x04
struct cCarUpgradeAwards {
	void Reset(); // m_bits = 0 (FOLDED 0x40b340 with cCarLockData::LockAll)
	cCarUpgradeAwards() { Reset(); }
	int GetCarUpgradeFromWorld(int p_id) const; // PS2 name: maps 1, 2, 3 to field 0, 2, 1; anything else gives -1
	void AwardAll();          // set every flag and bump every count ten times
	void AwardCarUpgrade(int p_i);   // set flag i
	int HasCarUpgrade(eCarUpgradeType p_i) const;    // test flag i
	void AwardCarUpgradeForWorld(int p_world); // PS2 name: set the flag of GetCarUpgradeFromWorld(p_world)
	int HasCarUpgradeForWorld(int p_world) const; // PS2 name: test the flag of GetCarUpgradeFromWorld(p_world), 0 for an unknown world
	int GetNumCarUpgrades();           // number of flags set
	void AwardCarBonus(eCarUpgradeType p_type); // PS2 name: count = min(count + 1, 10)
	int GetNumCarBonuses(eCarUpgradeType p_i) const;    // count i
	float GetUpgradeValue(eCarUpgradeType p_i) const;  // count * 0.08 plus 0.2 when the flag is set

	int m_Bits; // 0x00
};


// Player name, wide characters (filled with '-'): Game Data.h sPlayerName.
typedef sPlayerName sSaveName;

// One race record of the live block: the car saved for that race. It is the car record itself (PS2
// sBrickCreationWrapper: same layout, BrickData = sBrickCreationInfo[36]). Its empty constructor is out of
// line at the live block's ten records (the shared 0x409190) and expanded for the backup block, whose brick
// arrays run the vector constructor iterator.
typedef sBrickCreationWrapper sSaveRecord;

// The block copied to and from the backup. SIZE 0x1e34
template <class R>
struct sSaveDataT {
	int m_Valid;              // 0x0000
	int m_numPlayers;         // 0x0004
	sSaveName m_Names[2];   // 0x0008
	sCharacterInfo m_Colours[2]; // 0x0030 PS2 StoredCharacters
	int m_Values[2];          // 0x0050
	R m_Records[10];          // 0x0058
	int m_WorldID;              // 0x1de0 world to resume in (UNSURE-NAME)
	int m_StoryScript;          // 0x1de4 eStoryScript reached (UNSURE-NAME)
	int m_FinishAction;         // 0x1de8 eStoryFinishAction (UNSURE-NAME)
	int m_TargetJumpPoint;      // 0x1dec foyer target after SetTargetJumpPoint (UNSURE-NAME)
	int m_FoyerStartSlot;       // 0x1df0 foyer start position to return to (UNSURE-NAME)
	cGoldenBrickAwards m_Unlocks;       // 0x1df4
	cCarUpgradeAwards m_Medals;         // 0x1dfc
	int m_XalaxBossBeaten;      // 0x1e00 (UNSURE-NAME)
	cTrackLockData m_RaceBits; // 0x1e04
	cCarLockData m_WonCars;     // 0x1e24 cars won from bosses (UNSURE-NAME)
	float m_DifficultyOffset;   // 0x1e28 adjusted from lap times (UNSURE-NAME)
	int m_Magic;              // 0x1e2c 0xb00bface
	int m_CheckSum;             // 0x1e30 of the first 0x1e30 bytes, for the save file (UNSURE-NAME)
};
typedef sSaveDataT<sSaveRecord> sSaveData;

// The golden bricks of a world (cGoldenBrick, Golden Brick.h) register in the three slots at 0x3c68 of the
// save game; the bonus vortex (cBonusVortex, Bonus Vortex.h) asks for its colour scheme and reports activation.
class cGoldenBrick;
class cBonusVortex;

// The other objects this unit uses are Game Manager members (Game Data.h): 0x554470 cSecondaryManager,
// 0x554474 cRaceManager (Race Start.h; +0x70 -> cLegoRacer), 0x55447c cFoyerManager
// (Hotspots.h), 0x554480 cHUDManager (hud.h), 0x554490 cNPCTextManager (NPC Text.h). The game state
// (0x53e3c0) is Game Data.h sRaceData: its player slots at 0x4c hold the record at +0x20, the colour
// at +0x324 and the value at +0x334. The settings (0x53e3bc) are Game Data.h sGameData.
class cLegoRacer;

// PS2 names the type; the enumerators are ours.
// The values index SandyStoryScriptNames, which names them.
enum eStoryScript {
	tStoryScriptNone = -1,
	tStoryScriptIntro = 0,
	tStoryScriptIntro2 = 1,
	tStoryScriptIntro3 = 2,
	tStoryScriptWorkmanChallenge = 3,
	tStoryScriptPostmanChallenge = 4,
	tStoryScriptFiremanChallenge = 5,
	tStoryScriptPolicemanChallenge = 6
};

// m_finishAction: what NotifySecondariesHaveFinished does next. UNSURE-NAME: ours, from behaviour.
enum eStoryFinishAction {
	tStoryFinishNone = -1,
	tStoryFinishLoadedGame = 0,    // StartLoadedAdventure
	tStoryFinishNewWorld = 1,      // first teleport to a world (and a new game)
	tStoryFinishVisitedWorld = 2,  // teleport to a visited world
	tStoryFinishJumpPointSave = 3, // the save prompt at a jump point
	tStoryFinishJumpPointHint = 4  // the hint after it
};

// Held by the Game Manager (gTheGameManager.m_pStoryManager).
// The saved game. The block at 0x1e34 is the backup of the one at 0. SIZE 0x3c74
class cStoryManager : public sSaveData {
public:
	void Initialise(); // PS2 name (no PC body; return type not attested)
	void ShutDown(); // PS2 name (no PC body; return type not attested)
	cStoryManager();                                  // 0x410fc0
	~cStoryManager();                                 // empty (FOLDED 0x479030)
	void SetDefaultValues();                          // reset to a new game
	void SetPlayerName(const sSaveName& p_name, int p_i);
	void SetCharacter(const sCharacterInfo* p_colour, int p_value, int p_i); // PS2 sStoryData::SetCharacter
	void SetCarCreationData(const sSaveRecord* p_record, int p_player, int p_world); // PS2 sStoryData::SetCarCreationData; record p_player * 5 + p_world
	sSaveRecord* GetCarCreationData(int p_player, int p_world);
	sSaveRecord* DrivenCar(int p_player, int p_world); // PLUS: that one, or the one from the PLUS category chosen over it
	void KeepCar(int p_player);                        // PLUS: what was chosen for this world, as one or the other
	void ChangeCar();                                  // PLUS: to the car builder and back to this world
	void GoToCars();                                   // PLUS: its second step, the world has faded
	void KeepOldCar();                                 // PLUS: back without another
	int ChangingCar();                                 // PLUS
	sCharacterInfo* GetCharacter(int p_i, int& p_value);
	void StartAdventure();
	void SetStoryRaceDifficulty();
	int RegisterGoldenBrick(cGoldenBrick* p_obj);
	void UnregisterGoldenBrick(cGoldenBrick* p_obj);
	void GoldenBrickCollected(cGoldenBrick* p_obj);
	int IsBonusVortexActive(const cBonusVortex* p_obj); // PS2 name: -2 outside adventure mode, else the vortex unlock state
	void BonusVortexActivated(const cBonusVortex* p_obj);
	int NotifyBonusGameWon();
	void AwardCarBonus(int p_i);
	void SetNewUnlockedTracks();
	void ResetStoryData();
	void StartLoadedAdventure();                          // restore the backup
	int SetLoadedStoryData(sSaveData* p_data);             // load a block (PS2 sStoryData = sSaveData)
	void SaveStoryData();                                 // back up
	int ShouldFireworksBeOn() const;
	int DoINeedToPlayTheCredits() const;
	void NotifySecondariesHaveFinished();
	int PlayStoryContinuationScript(eStoryScript p_script);
	int GetJumpPointScript(int p_i);
	void InformRaceResult(cLegoRacer* p_obj);
	int HasBossBeenDefeated(int p_i);
	int GetStartOfFoyerScript(int p_i);
	void GetFoyerTarget(eStoryScript& p_a, int& p_b);
	void TeleportToWorld(int p_i);
	void AtJumpPointNotTeleporting();
	void SetTargetJumpPoint(int p_i);
	int ActivateCheat(int p_i);

	sSaveDataT<sBrickCreationWrapper> m_Backup; // 0x1e34
	cGoldenBrick* m_Tracked[3];       // 0x3c68
};

// 0x53eb08: the five movies of the career.
extern const char* g_progressMovies[5];
// 0x55e568: the object names of the foyer (Story Control.cpp; used by foyer.cpp).
extern String24 SandyStoryScriptNames[7];

#endif // GAMEPROGRESS_H
