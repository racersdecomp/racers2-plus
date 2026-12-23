#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Auto Save.h" // PLUS
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Game Objects/Lego Racer.h"

#include "Engine/Core/maths.h"
#include "Game Code/Overlay/HUD Widget.h"
#include "Game Code/Foyer/Hotspots.h"
#include "Game Code/Overlay/hud.h"
#include "Game Code/NPC/NPC Text.h"

// ci-ui merge: views of other units forward inline to the real classes.
#include "Game Code/Foyer/Golden Brick.h"
#include "Game Code/Foyer/Bonus Vortex.h"
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Foyer/foyer.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Front End/Menu Types.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Front End/Lego Cheats.h"

// 0x4108b0 (jmp thunk) / 0x4108c0: dynamic initialiser of this unit's copy of TWOPI, from
// maths.h. Not annotated. The other jmp thunk + initialiser pairs below (0x4108d0/0x4108e0,
// 0x410900/0x410910, 0x410930/0x410940, 0x410950/0x410960, 0x410980/0x410990 and the one at
// 0x4109c0) are the compiler generated initialisers of the globals of this unit, in order.

// Names of the career scripts / cutscenes, indexed by the mode id.
// GLOBAL: LEGORACERS2 0x53eb08
const char* g_progressMovies[5] = {
	"Game Data\\Movies\\test2.mpg", "Game Data\\Movies\\ARCTIC.mpg", "Game Data\\Movies\\DINO.mpg",
	"Game Data\\Movies\\MARS.mpg", "Game Data\\Movies\\XALAX.mpg"
};

// GLOBAL: LEGORACERS2 0x55e568
String24 SandyStoryScriptNames[7] = {
	"intro", "intro2", "intro3", "workmanchallenge", "postmanchallenge", "firemanchallenge", "policemanchallenge"
};

// Medal / unlock requirements per career stage: unlock set A count, total count, medal count.
// GLOBAL: LEGORACERS2 0x52f9d0
const int WorldAccess[5][3] = {
	{ 0, 0, 0 }, { 4, 9, 0 }, { 4, 4, 0 }, { 4, 8, 0 }, { 4, 16, 3 }
};

// FUNCTION: LEGORACERS2 0x410a30
void cStoryManager::SetDefaultValues()
{
	m_Valid = 1;
	m_Magic = 0xb00bface;
	m_numPlayers = gpRaceData->GameType == tGameTypeSplitScreen ? 2 : 1;
	int i;
	for (i = 0; i < m_numPlayers; i++) {
		SetPlayerName(gpGameData->m_PlayerName[i], i);
	}
	for (i = 0; i < m_numPlayers; i++) {
		m_Colours[i] = sCharacterInfo(0, 0, 0, 0);
	}
	for (i = 0; i < m_numPlayers; i++) {
		m_Values[i] = 1;
	}
	for (i = 0; i < m_numPlayers * 5; i++) {
		m_Records[i].ActiveBricks = 0;
	}
	for (i = 5; i < 10 && m_numPlayers == 1 && PlusSpecial::Kinds(); i++) { // PLUS: DrivenCar
		m_Records[i].ActiveBricks = 0;
	}
	m_WorldID = 0;
	m_StoryScript = -1;
	m_FinishAction = tStoryFinishNewWorld;
	m_TargetJumpPoint = 10;
	m_FoyerStartSlot = 8;
	m_Unlocks.Reset();
	m_Medals.Reset();
	m_XalaxBossBeaten = 0;
	m_RaceBits.LockAll();
	m_WonCars.LockAll();
	m_DifficultyOffset = 0;
}

// FUNCTION: LEGORACERS2 0x410b60
void cStoryManager::SetPlayerName(const sSaveName& p_name, int p_index)
{
	m_Names[p_index] = p_name;
}

// FUNCTION: LEGORACERS2 0x410b80
void cStoryManager::SetCharacter(const sCharacterInfo* p_colour, int p_value, int p_index)
{
	m_Colours[p_index] = *p_colour;
	m_Values[p_index] = p_value;
}

// FUNCTION: LEGORACERS2 0x410bc0
void cStoryManager::SetCarCreationData(const sSaveRecord* p_record, int p_player, int p_world)
{
	m_Records[p_player * 5 + p_world] = *p_record;
}

// FUNCTION: LEGORACERS2 0x410bf0
sSaveRecord* cStoryManager::GetCarCreationData(int p_player, int p_world)
{
	return &m_Records[p_player * 5 + p_world];
}

// PLUS: a car from the PLUS category is kept in the second player's record, which a one-player adventure neither writes nor
// reads; the first player's stays the car of the original's kind, so a save goes on in the original with that.
sSaveRecord* cStoryManager::DrivenCar(int p_player, int p_world)
{
	sSaveRecord* special = GetCarCreationData(1, p_world);
	if (p_player == 0 && m_numPlayers == 1 && PlusSpecial::Kinds() && special->ActiveBricks > 0 && PlusSpecial::Chosen(*special) >= 0) {
		return special;
	}
	return GetCarCreationData(p_player, p_world);
}

static int s_changingCar; // PLUS

int cStoryManager::ChangingCar()
{
	return s_changingCar;
}

void cStoryManager::KeepCar(int p_player)
{
	int world = gpRaceData->WorldID;
	const sSaveRecord* chosen = &gpRaceData->RacerData[p_player].Bricks;
	sBrickCreationWrapper** cars = gTheGameManager.pSecondaryManager->pCarCreationData + FirstCarsPerWorld[world];
	int special = m_numPlayers == 1 && PlusSpecial::Kinds() && PlusSpecial::Chosen(*chosen) >= 0;
	for (int i = 0; special && i < NumCarsPerWorld[world]; i++) {
		special = memcmp((const void*) chosen, (const void*) cars[i], sizeof(*chosen)) != 0; // one of this world's garage
	}
	if (!special) {
		SetCarCreationData(chosen, p_player, world);
		if (m_numPlayers == 1 && PlusSpecial::Kinds()) {
			GetCarCreationData(1, world)->ActiveBricks = 0;
		}
		return;
	}
	SetCarCreationData(chosen, 1, world);
	if (GetCarCreationData(0, world)->ActiveBricks == 0) {
		SetCarCreationData(cars[0], 0, world);
	}
}

void cStoryManager::ChangeCar()
{
	s_changingCar = 1;
	gTheGameManager.pFoyerManager->QuitFoyer();
}

void cStoryManager::GoToCars()
{
	m_FinishAction = tStoryFinishNewWorld;
	gTheGameManager.m_NextWorld = -1;
	gTheGameManager.GameState = tGSDestroyWorld;
	gTheGameManager.Waiting = 0;
}

void cStoryManager::KeepOldCar()
{
	m_FinishAction = tStoryFinishVisitedWorld;
}

// FUNCTION: LEGORACERS2 0x410c10
sCharacterInfo* cStoryManager::GetCharacter(int p_index, int& p_value)
{
	p_value = m_Values[p_index];
	return &m_Colours[p_index];
}

// FUNCTION: LEGORACERS2 0x410c30
void cGoldenBrickAwards::Reset()
{
	for (int i = 0; i < 2; i++) {
		m_Sets[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x410c40
void cGoldenBrickAwards::AwardAllRace()
{
	for (int i = 0; i < 5; i++) {
		for (int race = 0; race < 4; race++) {
			if (!HasGoldenBrickRace(i, race + 1)) {
				AwardGoldenBrickRace(i, race + 1);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x410c80
void cGoldenBrickAwards::AwardAllHidden()
{
	for (int i = 0; i < 5; i++) {
		for (int j = 0; j < 3; j++) {
			if (!HasGoldenBrickHidden(i, j)) {
				AwardGoldenBrickHidden(i, j);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x410cb0
int cGoldenBrickAwards::GetNumGoldenBricks() const
{
	int hidden = GetNumGoldenBricksHidden();
	return GetNumGoldenBricksRace() + hidden;
}

// FUNCTION: LEGORACERS2 0x410cd0
int cGoldenBrickAwards::GetNumGoldenBricksRace() const
{
	int n = 0;
	for (int i = 0; i < 5; i++) {
		for (int race = 0; race < 4; race++) {
			if (HasGoldenBrickRace(i, race + 1)) {
				n++;
			}
		}
	}
	return n;
}

// FUNCTION: LEGORACERS2 0x410d10
int cGoldenBrickAwards::GetNumGoldenBricksHidden() const
{
	int n = 0;
	for (int i = 0; i < 5; i++) {
		for (int j = 0; j < 3; j++) {
			if (HasGoldenBrickHidden(i, j)) {
				n++;
			}
		}
	}
	return n;
}

// FUNCTION: LEGORACERS2 0x410d40
void cGoldenBrickAwards::AwardGoldenBrickRace(int p_world, int p_race)
{
	m_Sets[0] |= 1 << (p_world * 4 + p_race - 1);
	gTheGameManager.pStoryManager->SetNewUnlockedTracks();
}

// FUNCTION: LEGORACERS2 0x410d70
int cGoldenBrickAwards::HasGoldenBrickRace(int p_world, int p_race) const
{
	char bits = m_Sets[0] >> (p_world * 4 + p_race - 1);
	if (bits & 1) {
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x410d90
void cGoldenBrickAwards::AwardGoldenBrickHidden(int p_world, int p_brick)
{
	m_Sets[1] |= 1 << (p_world * 3 + p_brick);
	gTheGameManager.pStoryManager->SetNewUnlockedTracks();
}

// FUNCTION: LEGORACERS2 0x410dc0
int cGoldenBrickAwards::HasGoldenBrickHidden(int p_world, int p_brick) const
{
	char bits = m_Sets[1] >> (p_world * 3 + p_brick);
	if (bits & 1) {
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x410de0
int cCarUpgradeAwards::GetCarUpgradeFromWorld(int p_id) const
{
	int result = -1;
	switch (p_id) {
	case tWorldArctic:
		result = tCarUpgradeWheels;
		break;
	case tWorldDino:
		result = tCarUpgradeEngine;
		break;
	case tWorldMars:
		result = tCarUpgradeShield;
		break;
	}
	return result;
}

// PS2 cCarUpgradeAwards::Reset; the same body as cCarLockData::LockAll, so the link shares it.
// FUNCTION: LEGORACERS2 0x40b340 FOLDED
void cCarUpgradeAwards::Reset()
{
	m_Bits = 0;
}

// FUNCTION: LEGORACERS2 0x410e10
void cCarUpgradeAwards::AwardAll()
{
	for (int i = 0; i < 3; i++) {
		AwardCarUpgrade(i);
		for (int j = 0; j < 10; j++) {
			AwardCarBonus((eCarUpgradeType) i);
		}
	}
}

// FUNCTION: LEGORACERS2 0x410e40
void cCarUpgradeAwards::AwardCarUpgrade(int p_world)
{
	m_Bits |= 1 << (p_world * 5 + 4);
	gTheGameManager.pStoryManager->SetNewUnlockedTracks();
}

// FUNCTION: LEGORACERS2 0x410e70
int cCarUpgradeAwards::HasCarUpgrade(eCarUpgradeType p_world) const
{
	char bits = m_Bits >> (p_world * 5 + 4);
	if (bits & 1) {
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x410e90
void cCarUpgradeAwards::AwardCarUpgradeForWorld(int p_world)
{
	AwardCarUpgrade(GetCarUpgradeFromWorld(p_world));
}

// FUNCTION: LEGORACERS2 0x410eb0
int cCarUpgradeAwards::HasCarUpgradeForWorld(int p_world) const
{
	int i = GetCarUpgradeFromWorld(p_world);
	if (i == -1) {
		return 0;
	}
	return HasCarUpgrade((eCarUpgradeType) i);
}

// FUNCTION: LEGORACERS2 0x410ee0
int cCarUpgradeAwards::GetNumCarUpgrades()
{
	int n = 0;
	for (int i = 0; i < 3; i++) {
		if (HasCarUpgrade((eCarUpgradeType) i)) {
			n++;
		}
	}
	return n;
}

// FUNCTION: LEGORACERS2 0x410f10
void cCarUpgradeAwards::AwardCarBonus(eCarUpgradeType p_type)
{
	int count = GetNumCarBonuses(p_type);
	if (count < 10) {
		int shift = p_type * 5;
		m_Bits = (m_Bits & ~(0xf << shift)) | (((count + 1) & 0xf) << shift);
	}
}

// FUNCTION: LEGORACERS2 0x410f50
int cCarUpgradeAwards::GetNumCarBonuses(eCarUpgradeType p_world) const
{
	return (m_Bits >> (p_world * 5)) & 0xf;
}

// GLOBAL: LEGORACERS2 0x52fa0c
const float c_medalCountScale = 0.08f;
// FUNCTION: LEGORACERS2 0x410f70
float cCarUpgradeAwards::GetUpgradeValue(eCarUpgradeType p_world) const
{
	float bonus = 0.0f;
	if (HasCarUpgrade((eCarUpgradeType) p_world)) {
		bonus = 0.2f;
	}
	int count = GetNumCarBonuses((eCarUpgradeType) p_world);
	return count * c_medalCountScale + bonus;
}

// Both blocks' constructors are the implicit inline ones: the records' and bit sets' constructors are expanded
// except sSaveRecord's (called, the shared 0x409190).
// FUNCTION: LEGORACERS2 0x410fc0
cStoryManager::cStoryManager()
{
	for (int i = 0; i < 3; i++) {
		m_Tracked[i] = 0;
	}
	m_Valid = 0;
	m_Backup.m_Valid = 0;
	// PORT: a save holds all of m_Backup, which outside an adventure is never filled, so it held what was on the
	// heap before; the members with no constructor of their own are zeroed here, in both blocks.
	sSaveData* blocks[2] = {this, &m_Backup};
	for (int j = 0; j < 2; j++) {
		sSaveData* data = blocks[j];
		data->m_numPlayers = 0;
		memset(data->m_Values, 0, sizeof(data->m_Values));
		memset(data->m_Records, 0, sizeof(data->m_Records));
		data->m_WorldID = 0;
		data->m_StoryScript = 0;
		data->m_FinishAction = 0;
		data->m_TargetJumpPoint = 0;
		data->m_FoyerStartSlot = 0;
		data->m_Unlocks.Reset();
		data->m_XalaxBossBeaten = 0;
		data->m_DifficultyOffset = 0;
		data->m_Magic = 0;
		data->m_CheckSum = 0;
	}
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cStoryManager::~cStoryManager()
{
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cStoryManager::Initialise()
{
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cStoryManager::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x4110e0
void cStoryManager::StartAdventure()
{
	AutoSave::NewBaseline(1); // PLUS
	SetDefaultValues();
	m_RaceBits.UnlockWorld(0);
	m_RaceBits.UnlockTrack(0, 1);
}

// FUNCTION: LEGORACERS2 0x411110
void cStoryManager::SetStoryRaceDifficulty()
{
	int n = m_RaceBits.GetWorldUnlockOrder(gpRaceData->WorldID);
	float difficulty = n * 0.14f + 0.3f;
	if (n == 0 && gpRaceData->TrackID == 1) {
		difficulty = 0.15f;
	}
	difficulty += m_DifficultyOffset;
	if (gpRaceData->WorldID == tWorldDino && gpRaceData->TrackID == 5) {
		difficulty -= 0.2f;
	}
	if (difficulty > 1.0f) {
		gpRaceData->CurrentDifficulty = 1.0f;
	} else if (difficulty < 0.03f) {
		gpRaceData->CurrentDifficulty = 0.03f;
	} else {
		gpRaceData->CurrentDifficulty = difficulty;
	}
}

// FUNCTION: LEGORACERS2 0x4111b0
int cStoryManager::RegisterGoldenBrick(cGoldenBrick* p_obj)
{
	if (!gpRaceData->AdventureMode) {
		return 0;
	}
	const char* end = p_obj->Name.Name;
	if (*end) {
		do {
			end++;
		} while (*end);
	}
	char last = end[-1];
	int i = -1;
	if (last >= '1' && last < '4') {
		i = last - '1';
	}
	if (i < 0) {
		return 0;
	}
	int unlocked = m_Unlocks.HasGoldenBrickHidden(gpRaceData->WorldID, i);
	if (!unlocked) {
		m_Tracked[i] = p_obj;
	}
	return unlocked == 0;
}

// FUNCTION: LEGORACERS2 0x411230
void cStoryManager::UnregisterGoldenBrick(cGoldenBrick* p_obj)
{
	for (int i = 0; i < 3; i++) {
		if (m_Tracked[i] == p_obj) {
			m_Tracked[i] = 0;
			break;
		}
	}
}

// FUNCTION: LEGORACERS2 0x411260
void cStoryManager::GoldenBrickCollected(cGoldenBrick* p_obj)
{
	int i;
	for (i = 0; i < 3; i++) {
		if (m_Tracked[i] == p_obj) {
			break;
		}
	}
	if (i < 3) {
		m_Unlocks.AwardGoldenBrickHidden(gpRaceData->WorldID, i);
		p_obj->GoldenBrickCollected();
	}
}

// FUNCTION: LEGORACERS2 0x4112b0
int cStoryManager::IsBonusVortexActive(const cBonusVortex* p_obj)
{
	if (!gpRaceData->AdventureMode) {
		return -2;
	}
	int obj = p_obj->m_VortexIndex;
	cTrackLockData bits = m_RaceBits;
	int bonus = -1;
	int bonus0 = bits.IsBonusUnlocked(gpRaceData->WorldID, 0);
	int bonus1 = bits.IsBonusUnlocked(gpRaceData->WorldID, 1);
	if (bonus0 || bonus1) {
		bonus = bits.GetBonusUnlockOrder(gpRaceData->WorldID);
	}
	int found = 0;
	int unlocked = 0;
	if (gpRaceData->RaceType == tRaceTypeAdventureRace) {
		found = 1;
	} else if (gpRaceData->RaceType == tRaceTypeFoyer) {
		int world = gpRaceData->WorldID;
		if (!world) {
			found = 1;
		}
		int flag;
		if (gTheGameManager.pFoyerManager->m_State == tFoyerStateNone) {
			flag = gTheGameManager.pFoyerManager->m_ExploreRequested;
		} else {
			flag = gTheGameManager.pFoyerManager->m_ExploreMode;
		}
		if (flag) {
			found = 1;
		} else if (!found) {
			if (m_RaceBits.IsBonusUnlocked(world, obj)) {
				found = 1;
				unlocked = 1;
			}
		}
	}
	int result = -2;
	if (found) {
		if (bonus == -1) {
			result = bonus;
		} else if (unlocked) {
			result = obj;
		} else {
			result = bonus != obj;
		}
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x4113e0
void cStoryManager::BonusVortexActivated(const cBonusVortex* p_obj)
{
	int flag = p_obj->m_BonusGame == 1;
	if (!m_RaceBits.IsBonusUnlocked(gpRaceData->WorldID, flag)) {
		m_RaceBits.UnlockBonus(gpRaceData->WorldID, flag, p_obj->m_VortexIndex);
		gpGameData->m_TrackLockData.Merge(m_RaceBits);
		gpGameData->m_TrackLockData.UnlockAllTracksForUnlockedWorlds(1, 0);
	}
	eRaceType mode = gpRaceData->RaceType;
	if (mode == tRaceTypeFoyer) {
		if (gTheGameManager.pFoyerManager->m_State == 1) {
			gTheGameManager.pFoyerManager->GoToBonus(flag, p_obj->m_VortexIndex);
		}
	} else if (mode == tRaceTypeAdventureRace) {
		gTheGameManager.pRaceManager->QuitRaceToBonus(flag);
	}
}

// FUNCTION: LEGORACERS2 0x4114a0
int cStoryManager::NotifyBonusGameWon()
{
	sRaceData* state = gpRaceData;
	if (!state->AdventureMode) {
		return 0;
	}
	int bit = state->TrackID - 1;
	if (m_RaceBits.IsBonusCompleted(state->WorldID, bit)) {
		return 0;
	}
	m_RaceBits.SetBonusCompleted(gpRaceData->WorldID, bit);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4114f0
void cStoryManager::AwardCarBonus(int p_world)
{
	cCarUpgradeAwards* medals = &m_Medals;
	if (medals->GetNumCarBonuses((eCarUpgradeType) p_world) < 10) {
		medals->AwardCarBonus((eCarUpgradeType) p_world);
	}
}

// FUNCTION: LEGORACERS2 0x411520
void cStoryManager::SetNewUnlockedTracks()
{
	if (!gpRaceData->AdventureMode) {
		return;
	}
	cGoldenBrickAwards* awards = &m_Unlocks;
	int raceBricks = awards->GetNumGoldenBricksRace();
	int hiddenBricks = awards->GetNumGoldenBricks();
	int upgrades = m_Medals.GetNumCarUpgrades();
	for (int i = 0; i < 5; i++) {
		if (!m_RaceBits.IsWorldUnlocked(i) && raceBricks >= WorldAccess[i][0] && hiddenBricks >= WorldAccess[i][1]
			&& upgrades >= WorldAccess[i][2]) {
			m_RaceBits.UnlockWorld(i);
		}
		for (int j = 1; j <= 5; j++) {
			if (i == 0 && j == 5) {
				continue;
			}
			if (m_RaceBits.IsTrackUnlocked(i, j)) {
				continue;
			}
			if (!m_RaceBits.IsWorldUnlocked(i)) {
				continue;
			}
			if (i == 0) {
				if (j != 1 && !awards->HasGoldenBrickRace(i, j - 1)) {
					continue;
				}
			} else if (j >= 5) {
				int ok = 1;
				for (int race = 1; race < 5; race++) {
					if (!awards->HasGoldenBrickRace(i, race)) {
						ok = 0;
					}
				}
				if (!ok) {
					continue;
				}
			}
			m_RaceBits.UnlockTrack(i, j);
		}
	}
	gpGameData->m_TrackLockData.Merge(m_RaceBits);
	gpGameData->m_TrackLockData.UnlockAllTracksForUnlockedWorlds(1, 0);
}

// FUNCTION: LEGORACERS2 0x411670
void cStoryManager::ResetStoryData()
{
	StartAdventure();
	gpRaceData->WorldID = tWorldSandyBay;
}

// FUNCTION: LEGORACERS2 0x411690
void cStoryManager::StartLoadedAdventure()
{
	AutoSave::NewBaseline(0); // PLUS
	sSaveData* save = this;
	*save = m_Backup;
	for (int i = 0; i < m_numPlayers; i++) {
		gpGameData->SetPlayerName(m_Names[i], i);
	}
	gpRaceData->WorldID = m_WorldID;
	gpRaceData->RaceType = tRaceTypeFoyer;
	m_FinishAction = tStoryFinishLoadedGame;
}

// FUNCTION: LEGORACERS2 0x411700
int cStoryManager::SetLoadedStoryData(sSaveData* p_data)
{
	if (p_data->m_Valid == 0) {
		return 1;
	}
	if (p_data->m_Magic != 0xb00bface) {
		return 0;
	}
	m_Backup = *p_data;
	return 1;
}

// FUNCTION: LEGORACERS2 0x411740
void cStoryManager::SaveStoryData()
{
	sSaveData* save = this;
	m_Backup = *save;
}

// FUNCTION: LEGORACERS2 0x411760
int cStoryManager::ShouldFireworksBeOn() const
{
	if (!gpRaceData->AdventureMode) {
		return 0;
	}
	if (gpRaceData->WorldID) {
		return 0;
	}
	if (!m_XalaxBossBeaten) {
		return 0;
	}
	return m_Unlocks.GetNumGoldenBricks() >= 0x23;
}

// FUNCTION: LEGORACERS2 0x4117a0
int cStoryManager::DoINeedToPlayTheCredits() const
{
	if (!gpRaceData->AdventureMode) {
		return 0;
	}
	if (gpRaceData->WorldID != tWorldXalax) {
		return 0;
	}
	if (gpRaceData->TrackID != 5) {
		return 0;
	}
	if (gTheGameManager.GetGameState() != tGSRace) {
		return 0;
	}
	cLegoRacer* progress = gTheGameManager.pRaceManager->m_pWinner;
	if (!progress) {
		return 0;
	}
	return progress->m_ControlType == 1;
}

// FUNCTION: LEGORACERS2 0x4117f0
void cStoryManager::NotifySecondariesHaveFinished()
{
	int changing = s_changingCar; // PLUS
	s_changingCar = 0;
	switch (m_FinishAction) {
	case tStoryFinishLoadedGame:
		m_FinishAction = tStoryFinishNone;
		gpRaceData->RaceType = tRaceTypeFoyer;
		gTheGameManager.GameState = tGSLoadWorld;
		gTheGameManager.Waiting = 0;
		break;
	case tStoryFinishNewWorld: {
		for (int i = 0; i < m_numPlayers; i++) {
			if (gpRaceData->WorldID == tWorldSandyBay && !changing) { // PLUS: changing
				SetPlayerName(gpGameData->m_PlayerName[i], i);
				SetCharacter(&gpRaceData->RacerData[i].Character, gpRaceData->RacerData[i].bMale, i);
			}
			KeepCar(i); // PLUS: was SetCarCreationData
		}
		m_FinishAction = tStoryFinishNone;
		gpRaceData->RaceType = tRaceTypeFoyer;
		gTheGameManager.GameState = tGSLoadWorld;
		gTheGameManager.Waiting = 0;
		break;
	}
	case tStoryFinishVisitedWorld:
		m_FinishAction = tStoryFinishNone;
		gpRaceData->RaceType = tRaceTypeFoyer;
		gTheGameManager.GameState = tGSLoadWorld;
		gTheGameManager.Waiting = 0;
		break;
	case tStoryFinishJumpPointSave:
		if (m_StoryScript > 6 && gpRaceData->WorldID == tWorldSandyBay) {
			m_FinishAction = tStoryFinishJumpPointHint;
			gTheGameManager.pSecondaryManager->StartMenu(tMenuJumpPoint);
			gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, 0x14f, -1.0f, 0);
			return;
		}
		gTheGameManager.pNPCTextManager->RemoveNPCText(tNPCTypeSparky);
		gTheGameManager.pFoyerManager->FreezePlayers(0);
		m_FinishAction = tStoryFinishNone;
		break;
	case tStoryFinishJumpPointHint:
		gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, 0x150, 8.0f, 0);
		gTheGameManager.pFoyerManager->FreezePlayers(0);
		m_FinishAction = tStoryFinishNone;
		break;
	}
}

// FUNCTION: LEGORACERS2 0x4119b0
int cStoryManager::PlayStoryContinuationScript(eStoryScript p_stage)
{
	if (!gpRaceData->AdventureMode) {
		return 0;
	}
	int result = 0;
	switch (p_stage) {
	case tStoryScriptIntro2:
	case tStoryScriptIntro3:
		if (p_stage != m_StoryScript) {
			break;
		}
		m_StoryScript = p_stage + 1;
		result = 1;
		gTheGameManager.pFoyerManager->NotifyScriptHasStarted(p_stage);
		break;
	case tStoryScriptWorkmanChallenge:
	case tStoryScriptPostmanChallenge:
	case tStoryScriptFiremanChallenge:
	case tStoryScriptPolicemanChallenge:
		if (p_stage > m_StoryScript) {
			break;
		}
		result = 1;
		gTheGameManager.pFoyerManager->NotifyScriptHasStarted(p_stage);
		break;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x411a30
int cStoryManager::GetJumpPointScript(int p_world)
{
	if (!gpRaceData->AdventureMode) {
		return -1;
	}
	if (gTheGameManager.pFoyerManager->m_ExploreMode) {
		return -1;
	}
	int result = -1;
	if (HasBossBeenDefeated(p_world)) {
		if (p_world != tWorldXalax) {
			if (!m_XalaxBossBeaten) {
				result = 0xd;
			}
		} else if (m_Unlocks.GetNumGoldenBricks() < 0x23) {
			result = 0xd;
		}
	} else if (!m_RaceBits.HasWorldBeenVisited(p_world)) {
		if (p_world == tWorldSandyBay) {
			result = tStoryScriptIntro;
			m_StoryScript = tStoryScriptIntro2;
		} else {
			result = 0xc;
		}
	}
	m_RaceBits.SetWorldVisited(p_world);
	return result;
}

// FUNCTION: LEGORACERS2 0x411b10
void cStoryManager::InformRaceResult(cLegoRacer* p_obj)
{
	if (p_obj->m_ControlType == 1) {
		if (gpRaceData->TrackID == 5) {
			if (gpRaceData->WorldID == tWorldXalax) {
				m_XalaxBossBeaten = 1;
			} else {
				if (!m_Medals.HasCarUpgradeForWorld(gpRaceData->WorldID)) {
					m_Medals.AwardCarUpgradeForWorld(gpRaceData->WorldID);
					int best = 999999;
					int bestIdx = -1;
					for (int j = 1; j < 5; j++) {
						if (!HasBossBeenDefeated(j) && WorldAccess[j][1] < best) {
							best = WorldAccess[j][1];
							bestIdx = j;
						}
					}
					if (bestIdx != -1) {
						m_TargetJumpPoint = bestIdx + 8;
					}
				}
				int v;
				if (gpRaceData->WorldID == tWorldDino) {
					v = 0xf;
				} else if (gpRaceData->WorldID == tWorldXalax) {
					v = 0x25;
				} else {
					goto done;
				}
				m_WonCars.UnlockCar(v);
				gpGameData->m_CarLockData.Merge(m_WonCars);
			}
		} else {
			if (!m_Unlocks.HasGoldenBrickRace(gpRaceData->WorldID, gpRaceData->TrackID)) {
				m_Unlocks.AwardGoldenBrickRace(gpRaceData->WorldID, gpRaceData->TrackID);
			}
		}
	done:
		if (gpRaceData->WorldID == tWorldSandyBay) {
			int stage = m_StoryScript;
			if (stage >= tStoryScriptWorkmanChallenge && stage <= tStoryScriptPolicemanChallenge && gpRaceData->TrackID == stage - 2) {
				m_StoryScript = stage + 1;
				if (gpRaceData->TrackID == 4) {
					m_TargetJumpPoint = 10;
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x411c80
int cStoryManager::HasBossBeenDefeated(int p_world)
{
	if (p_world == tWorldSandyBay) {
		return p_world;
	}
	if (p_world == tWorldXalax) {
		return m_XalaxBossBeaten;
	}
	return m_Medals.HasCarUpgradeForWorld(p_world);
}

// FUNCTION: LEGORACERS2 0x411cb0
int cStoryManager::GetStartOfFoyerScript(int p_world)
{
	cGoldenBrickAwards* unlocks = &m_Unlocks;
	if (unlocks->GetNumGoldenBricksRace() < WorldAccess[p_world][0]) {
		return 9;
	}
	if (unlocks->GetNumGoldenBricks() < WorldAccess[p_world][1]) {
		return 10;
	}
	if (m_Medals.GetNumCarUpgrades() < WorldAccess[p_world][2]) {
		return 11;
	}
	return m_RaceBits.HasWorldBeenVisited(p_world) ? 7 : 8;
}

// FUNCTION: LEGORACERS2 0x411d40
void cStoryManager::GetFoyerTarget(eStoryScript& p_stage, int& p_b)
{
	if (gpRaceData->WorldID == tWorldSandyBay) {
		int stage = m_StoryScript;
		if (stage >= tStoryScriptIntro2 && stage <= tStoryScriptPolicemanChallenge) {
			p_stage = (eStoryScript) stage;
		} else {
			p_stage = tStoryScriptNone;
		}
		p_b = m_TargetJumpPoint;
	} else {
		p_stage = tStoryScriptNone;
		p_b = -1;
	}
}

// FUNCTION: LEGORACERS2 0x411db0
void cStoryManager::TeleportToWorld(int p_world)
{
	gpRaceData->WorldID = p_world;
	m_WorldID = p_world;
	if (p_world != 0) {
		const char* movie = g_progressMovies[p_world];
		gTheGameManager.GameState = tGSDestroyWorld;
		gTheGameManager.Waiting = 0;
		gTheGameManager.pSecondaryManager->SetVideoToPlay(movie);
		if (m_RaceBits.HasWorldBeenVisited(p_world)) {
			m_FinishAction = tStoryFinishVisitedWorld;
		} else {
			m_FinishAction = tStoryFinishNewWorld;
		}
	} else {
		m_FinishAction = tStoryFinishNone;
		gpRaceData->RaceType = tRaceTypeFoyer;
		gTheGameManager.GameState = tGSDestroyWorld;
		gTheGameManager.Waiting = 0;
		gTheGameManager.m_NextWorld = 0;
	}
}

// FUNCTION: LEGORACERS2 0x411e50
void cStoryManager::AtJumpPointNotTeleporting()
{
	gTheGameManager.pFoyerManager->FreezePlayers(1);
	m_FinishAction = tStoryFinishJumpPointSave;
	gTheGameManager.pSecondaryManager->StartMenu(tMenuSparkySaveGame);
	gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, 0x35, -1.0f, 0);
}

// FUNCTION: LEGORACERS2 0x411e90
void cStoryManager::SetTargetJumpPoint(int p_trigger)
{
	if (p_trigger >= 9 && p_trigger <= 12) {
		m_TargetJumpPoint = p_trigger;
	}
}

// Cheat / unlock command: 0 everything, 1 the basics, 2 race bits, 3 medals, 4 set B, 5-8 stage 1-4.
// FUNCTION: LEGORACERS2 0x411eb0
int cStoryManager::ActivateCheat(int p_i)
{
	int i;
	int bRace = 0;
	int bSetA = 0;
	int bFlags = 0;
	int bSetB = 0;
	int bMedals = 0;
	int bOne = 0;
	int bTwo = 0;
	int stage = -1;
	int bBasics = 0;
	int result = 1;

	switch (p_i) {
	case tLegoCheatAwardEverything:
		bSetA = 1;
		bRace = 1;
		bFlags = 1;
		bSetB = 1;
		bMedals = 1;
		bOne = 1;
		bTwo = 1;
		bBasics = 1;
		break;
	case tLegoCheatUnlockAllTracks:
		bSetA = 1;
		bMedals = 1;
		bTwo = 1;
		bBasics = 1;
		break;
	case tLegoCheatUnlockBonusGames:
		bRace = 1;
		break;
	case tLegoCheatAwardCarUpgrades:
		bMedals = 1;
		break;
	case tLegoCheatFindAllHiddenGoldenBricks:
		bSetB = 1;
		break;
	case tLegoCheatUnlockArctic:
	case tLegoCheatUnlockDino:
	case tLegoCheatUnlockMars:
	case tLegoCheatUnlockXalax:
		stage = p_i - 4;
		if (stage == tWorldXalax) {
			bMedals = 1;
		}
		bTwo = 1;
		break;
	default:
		result = 0;
		break;
	}

	if (bBasics) {
		for (i = 0; i < 5; i++) {
			if (m_RaceBits.IsWorldUnlocked(i) == 0) {
				m_RaceBits.UnlockWorld(i);
			}
		}
	}
	if (bRace) {
		m_RaceBits.UnlockAllBonuses();
		gpGameData->m_TrackLockData.Merge(m_RaceBits);
	}
	if (bFlags) {
		m_WonCars.UnlockAll();
	}
	if (bSetA) {
		m_Unlocks.AwardAllRace();
	}
	if (bSetB) {
		m_Unlocks.AwardAllHidden();
		for (i = 0; i < 3; i++) {
			if (m_Tracked[i] && m_Tracked[i]->m_State) {
				m_Tracked[i]->GoldenBrickCollected();
			}
		}
	}
	if (bMedals) {
		m_Medals.AwardAll();
		if (gTheGameManager.pHUDManager) {
			gTheGameManager.pHUDManager->NotifyBonusHasBeenAwarded();
		}
	}
	if (bOne) {
		m_XalaxBossBeaten = 1;
	}
	if (bTwo) {
		for (i = 1; i < 5; i++) {
			m_Unlocks.AwardGoldenBrickRace(0, i);
		}
		m_StoryScript = 7;
	}
	if (stage != -1) {
		for (int a = 1; a < 4; a++) {
			for (int b = 1; b < 5; b++) {
				if (m_Unlocks.GetNumGoldenBricks() < WorldAccess[stage][1]) {
					m_Unlocks.AwardGoldenBrickRace(a, b);
				}
			}
		}
	}
	return result;
}
