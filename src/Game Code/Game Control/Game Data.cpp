#include "port/input.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Core/maths.h"

#include "Game Code/Game Control/Game Data.h"
#include "Engine/Render/Special Chars.h"
#include "Game Code/Bricks/Brick Builder.h"

#include "Game Code/Game Control/Game View.h"
#include "Engine/Core/Timing.h"
#include "Game Code/Load World.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Engine/Sound/PC Sound Engine.h"

// The unit starts with maths.h's TWOPI initialiser (0x40a870 jmp -> 0x40a880, not annotated),
// followed by compiler-generated initialisers of derived constants and of a static String24
// ("noname", 0x40a900), not reproduced.

void ForceGameObjectLinking(); // for the stand-ins

// FUNCTION: LEGORACERS2 0x40a970
void cGameManager::InitialiseGameData()
{
	GameData.m_Version = cApplication::GetApp()->GetVersionNumber();
	GameData.m_MagicNumber = 0xf00cf00c;

	GameData.SetPlayerName(sPlayerName("1UP"), 0);
	GameData.SetPlayerName(sPlayerName("2UP"), 1);

	for (int i = 0; i < 25; i++) {
		GameData.m_NumberOfLapsPerTrack[i] = DefaultNumberOfLapsPerTrack[i];
	}

	GameData.m_NumberOfRacers = 1;
	GameData.m_ViewportSetup = tViewportHorizontal;
	GameData.m_MusicVolume = 0.8f;
	GameData.m_SFXVolume = 0.8f;
	GameData.m_SoundQuality = 1;
	GameData.m_CatchUp = 1;
	GameData.m_RumbleOn[0] = 0;
	GameData.m_RumbleOn[1] = 0;
	GameData.m_Language = tLanguageEnglish;
	if (cApplication::GetApp()->IsNTSCBuild()) {
		GameData.m_Language = tLanguageAmerican;
	}

	GameData.m_RumbleOn[0] = 1;
	GameData.m_RumbleOn[1] = 1;
	int mode;
	if (LanguageSetting(0, &mode)) {
		GameData.m_Language = (eLanguageType) mode;
	}

	GameData.m_ImageQuality = 8;
	GameData.m_GraphicsCompression = 3;

	int speed = gpTimer()->GetCPURating();
	if (cRenderer::Instance()->UsingHardwareTransformation() == 1) {
		speed += 10;
	}

	if (speed < 10) {
		speed = 10;
	}
	else if (speed > 0x2e) {
		speed = 0x2e;
	}

	GameData.m_vRAMSchemeGame = tVRAMHighQuality;
	GameData.m_vRAMSchemeSecondaries = tVRAMHighQuality;
	GameData.m_DetailLevel = ((speed - 10) / 4) + 1;

	for (int j = 0; j < 2; j++) {
		GameData.m_LastSelectedCharacter[j] = 0;
		GameData.m_LastSelectedCar[j] = 0;
	}

	GameData.m_LastSelectedWorld = 0;
	for (int flag = 0; flag < sGameData::c_flagCount0x80d0; flag++) {
		GameData.m_LastSelectedTrack[flag] = 1;
	}

	for (int player = 0; player < 2; player++) {
		SetDefaultControllerMappings(&GameData.m_ControllerMappings[player], tKeyboard, player);
	}

	GameData.m_TrackLockData.UnlockWorld(0);
	GameData.m_TrackLockData.UnlockAllTracksForUnlockedWorlds(1, 0);

	for (int slot = 0; slot < 0x28; slot++) {
		GameData.m_GarageCars[slot].ActiveBricks = 0;
	}

	for (int n = 0; n < 2; n++) {
		GameData.m_StoredCharacters[n].LegsID = -1;
		GameData.m_StoredCharacters[n].TorsoID = -1;
		GameData.m_StoredCharacters[n].FaceID = -1;
		GameData.m_StoredCharacters[n].HeadID = -1;
	}

	PlayMusic(tMusicMenu, -1);
	pSecondaryManager->SetSoundSettings();
	pSecondaryManager->SetSoundQuality();
	cSoundInterface::GetSoundSystem(1)->MasterSetReverb(0, 0);
}

// FUNCTION: LEGORACERS2 0x40abc0
void cGameManager::InitialiseRaceData()
{
	RaceData.GameType = tGameTypeOnePlayer;
	RaceData.TrackID = 1;
	RaceData.NumberOfLaps = 1;
	RaceData.NumberOfRacers = 1;
	RaceData.RaceType = tRaceTypeArcade;
	RaceData.WorldID = tWorldSandyBay;
	RaceData.CurrentDifficulty = 1.0f;
	RaceData.CatchUp = 0;
	for (int i = 0; i < 8; i++) {
		RaceData.m_pRacer[i] = 0;
	}

	RaceData.m_pBaseTerrain = 0;
	RaceData.ViewportSetup = tViewportSingle;
	RaceData.NumLeagueRaces = 0;
	RaceData.CurrLeagueRace = 0;
}

// FUNCTION: LEGORACERS2 0x40ac30
void cGameManager::InitialiseInitRaceData()
{
	for (int i = 0; i < 8; i++) {
		sInitRacerData* slot = &gpRaceData->RacerData[i];
		slot->RacerID = i;
		slot->NetworkID = -1;
		slot->RacerType = tRacerTypeNormal;
		slot->ControlType = tRacerControlComputer;
		slot->Camera = -1;
		slot->StartGridPos = i + 1;
		slot->GhostMode = 0;
		slot->ForceFeedback = 0;
		if (i == 0) {
			slot->GhostMode = 9;
		}

		cBrickManager::LoadInCarCreationData(sFileName(DefaultCarNames[i]), &slot->Bricks);
		slot->SeatPos = Vector(0.0f, 0.1f, -0.4f);
		slot->pWheelData = WheelData;
		// Character: a cleared local copied in (the original's `lea eax,[esi+0x324]; mov ecx,eax` struct-copy
		// destination; PS2 store order).
		sCharacterInfo character;
		slot->Character = character;
		slot->bMale = 1;
		slot->WheelUpgrade = 0.0f;
		slot->ShieldUpgrade = 0.0f;
		slot->EngineUpgrade = 0.0f;
	}

	gpRaceData->RacerData[0].ControlType = tRacerControlHuman;
	gpRaceData->RacerData[0].Camera = 0;
}

// FUNCTION: LEGORACERS2 0x40ad30
void sGameData::SetPlayerName(const sPlayerName& p_name, int p_index)
{
	m_PlayerName[p_index] = p_name;
	if (gOverlayManager.pSpecialCharManager != 0) {
		static_cast<cLegoSpecialCharManager*>(gOverlayManager.pSpecialCharManager)->SetPlayerName(p_name, p_index);
	}
}

// FUNCTION: LEGORACERS2 0x40ad60
void sLegoControllerMappings::MapController(cController* p_controller)
{
	if (this == &gpGameData->m_ControllerMappings[0] || this == &gpGameData->m_ControllerMappings[1]) {
		Input::Attach(p_controller, this - gpGameData->m_ControllerMappings); // PLUS: both devices
		return;
	}
	cControllerMapper binding;
	p_controller->NumMappings = 0;
	binding.SetDevice(m_ChosenDevice, m_JoystickDeviceIndex);
	int i = 0;

	if (m_ChosenDevice == tJoystick) {
		binding.m_DestControlType = tDestControlAxis;
		binding.m_TargetIndex = 0;
		binding.m_SourceControlType = m_Analog ? tSourceControlAnalogAxis : tSourceControlDigitalAxis;
		binding.m_InputIndex = 0;
		p_controller->AddNewMapping(binding);
	}
	else {
		do {
			binding.m_DestControlType = (i & 1) ? tDestControlAxisPositive : tDestControlAxisNegative;
			binding.m_TargetIndex = ((unsigned int) i >> 1) & 1;
			switch (m_KeyboardAxisMappings[i].Kind) {
			case tMappingAxisPositive:
				binding.m_SourceControlType = m_Analog ? tSourceControlAnalogAxisPositive : tSourceControlDigitalAxisPositive;
				break;
			case tMappingAxisNegative:
				binding.m_SourceControlType = m_Analog ? tSourceControlAnalogAxisNegative : tSourceControlDigitalAxisNegative;
				break;
			default:
				binding.m_SourceControlType = tSourceControlDigitalButton;
				break;
			}

			binding.m_InputIndex = m_KeyboardAxisMappings[i].Value;
			p_controller->AddNewMapping(binding);
			i++;
		} while (i < 2);
		i = 0;
	}

	sMapping* pair = m_KeyboardButtonMappings;
	if (m_ChosenDevice != tKeyboard) {
		pair = m_JoystickButtonMappings;
	}

	binding.m_DestControlType = tDestControlDigitalButton;
	do {
		binding.m_TargetIndex = i;
		binding.m_InputIndex = pair->Value;
		switch (pair->Kind) {
		case tMappingAxisPositive:
			binding.m_SourceControlType = m_Analog ? tSourceControlAnalogAxisPositive : tSourceControlDigitalAxisPositive;
			break;
		case tMappingAxisNegative:
			binding.m_SourceControlType = m_Analog ? tSourceControlAnalogAxisNegative : tSourceControlDigitalAxisNegative;
			break;
		default:
			binding.m_SourceControlType = tSourceControlDigitalButton;
			break;
		}

		p_controller->AddNewMapping(binding);
		i++;
		pair++;
	} while (i < 9);

	unsigned char value;
	if (m_ChosenDevice == tKeyboard) {
		value = 1;
	}
	else if (m_ChosenDevice == tJoystick) {
		value = 8;
	}

	binding.m_TargetIndex = 9;
	binding.m_InputIndex = value;
	binding.m_DestControlType = tDestControlDigitalButton;
	binding.m_SourceControlType = tSourceControlDigitalButton;
	p_controller->AddNewMapping(binding);
}

inline void FillDwords(unsigned int* p_dst, unsigned int p_value)
{
	for (int i = 0; i < 4; i++)
		p_dst[i] = p_value;
}

// FUNCTION: LEGORACERS2 0x40aef0
sPlayerName::sPlayerName()
{
	FillDwords((unsigned int*) this, 0x2d002d);
	Chars[8] = 0;
	Chars[9] = 0; // PORT: was left uninitialised and written into saves
}

// FUNCTION: LEGORACERS2 0x40af10
sPlayerName::sPlayerName(const char* p_name)
{
	memset(Chars, 0, sizeof(Chars)); // PORT: what follows the terminator is written into saves
	wchar_t* dst = Chars;
	do {
		*dst = *p_name;
		dst++;
	} while (*p_name++ != 0);
}

// FUNCTION: LEGORACERS2 0x40af30
sPlayerName::sPlayerName(const wchar_t* p_name)
{
	int i = 0;
	memset(Chars, 0, sizeof(Chars)); // PORT: what follows the terminator is written into saves
	do {
		Chars[i] = p_name[i];
	} while (p_name[i++] != 0);
}

// PLUS: the best times of the cars that are not in the original (PlusSpecial::Apart) are kept where it writes none: laps in
// BestRaceTimes, bonus games after the ten of BestBonusTimes. p_apart of these: Apart(), or 0 in the menus.
int cBestTimes::Apart()
{
	if (gpRaceData->RaceType == tRaceTypeBonusGame && gpRaceData->WorldID == tWorldSandyBay) {
		return 0; // its own car, whichever is chosen
	}
	return PlusSpecial::Apart(gpRaceData->RacerData[0].Bricks);
}

// FUNCTION: LEGORACERS2 0x40af60
void cBestTimes::SetBestLapTime(int p_world, int p_track, const sBestTime& p_entry, int p_apart)
{
	(p_apart ? BestRaceTimes : BestLapTimes)[p_track + p_world * 5 - 1] = p_entry;
}

// FUNCTION: LEGORACERS2 0x40af90
void cBestTimes::SetBestBonusTime(int p_world, int p_difficulty, const sBestTime& p_entry, int p_apart)
{
	BestBonusTimes[(p_apart ? 10 : 0) + p_difficulty + p_world * 2] = p_entry;
}

// FUNCTION: LEGORACERS2 0x40afc0
sBestTime* cBestTimes::GetBestLapTime(int p_world, int p_track, int p_apart)
{
	return &(p_apart ? BestRaceTimes : BestLapTimes)[p_track + p_world * 5 - 1];
}

// FUNCTION: LEGORACERS2 0x40afe0
sBestTime* cBestTimes::GetBestBonusTime(int p_world, int p_difficulty, int p_apart)
{
	return &BestBonusTimes[(p_apart ? 10 : 0) + p_difficulty + p_world * 2];
}

// FUNCTION: LEGORACERS2 0x40b000
void cTrackLockData::LockAll()
{
	TrackLockData = 0;
	BonusLockData = 0;
	for (int i = 0; i < 5; i++) {
		WorldUnlockOrder[i] = -1;
	}
	VisitedWorlds = 0;
}

// FUNCTION: LEGORACERS2 0x40b020
void cTrackLockData::UnlockAll()
{
	TrackLockData = 0xffffffff;
	BonusLockData = 0xffffffff;
	for (int i = 0; i < 5; i++) {
		WorldUnlockOrder[i] = i;
	}
}

// FUNCTION: LEGORACERS2 0x40b040
void cTrackLockData::UnlockAllBonuses()
{
	for (int i = 0; i < 5; i++) {
		for (int j = 0; j < 2; j++) {
			if (IsBonusUnlocked(i, j) == 0) {
				UnlockBonus(i, j, 0);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x40b070
int cTrackLockData::GetWorldUnlockOrder(int p_id) const
{
	int i;
	for (i = 0; i < 5; i++) {
		if (WorldUnlockOrder[i] == p_id) {
			break;
		}
	}

	if (i >= 5) {
		i = -1;
	}

	return i;
}

// FUNCTION: LEGORACERS2 0x40b0a0
void cTrackLockData::UnlockWorld(int p_id)
{
	TrackLockData |= 1 << p_id;
	int i = 0;
	for (; i < 5; i++) {
		if (WorldUnlockOrder[i] == -1) {
			break;
		}
	}
	WorldUnlockOrder[i] = p_id;
}

// FUNCTION: LEGORACERS2 0x42b200 FOLDED
int cTrackLockData::IsWorldUnlocked(int p_id) const
{
	return (TrackLockData & (1 << p_id)) != 0;
}

// FUNCTION: LEGORACERS2 0x40b0d0
void cTrackLockData::UnlockTrack(int p_world, int p_track)
{
	TrackLockData |= 1 << (p_world * 5 + 4 + p_track);
}

// FUNCTION: LEGORACERS2 0x40b0f0
int cTrackLockData::IsTrackUnlocked(int p_world, int p_track) const
{
	return (TrackLockData & (1 << (p_world * 5 + 4 + p_track))) != 0;
}

// FUNCTION: LEGORACERS2 0x40b120
void cTrackLockData::SetWorldVisited(unsigned int p_bit)
{
	VisitedWorlds |= 1 << p_bit;
}

// FUNCTION: LEGORACERS2 0x40b140
int cTrackLockData::HasWorldBeenVisited(int p_bit) const
{
	return (VisitedWorlds & (1 << p_bit)) != 0;
}

// FUNCTION: LEGORACERS2 0x40b160
void cTrackLockData::UnlockBonus(int p_world, int p_bonus, int p_c)
{
	BonusLockData |= 1 << (p_world * 3 + p_bonus);
	if (p_bonus == 0 && p_c == 1) {
		BonusLockData |= 1 << (p_world * 3 + 2);
	}
}

// FUNCTION: LEGORACERS2 0x40b1b0
int cTrackLockData::IsBonusUnlocked(int p_world, int p_bonus) const
{
	return (BonusLockData & (1 << (p_bonus + p_world * 3))) != 0;
}

// FUNCTION: LEGORACERS2 0x40b1e0
int cTrackLockData::GetBonusUnlockOrder(int p_world) const
{
	return ((int) BonusLockData >> (p_world * 3 + 2)) & 1;
}

// FUNCTION: LEGORACERS2 0x40b200
void cTrackLockData::SetBonusCompleted(int p_world, int p_index)
{
	BonusLockData |= 1 << (p_index + 0xf + p_world * 2);
}

// STAND-IN, size fitted: PS2 cBestTimes::SetBestRaceTime is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBestTimes::SetBestRaceTime(int p_world, int p_track, const sBestTime& p_entry)
{
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking();
}

// FUNCTION: LEGORACERS2 0x40b220
int cTrackLockData::IsBonusCompleted(int p_world, int p_index) const
{
	return (BonusLockData & (1 << (p_index + 0xf + p_world * 2))) != 0;
}

// FUNCTION: LEGORACERS2 0x40b250
void cTrackLockData::Merge(const cTrackLockData& p_other)
{
	TrackLockData |= p_other.TrackLockData;
	BonusLockData |= p_other.BonusLockData;

	int count = 0;
	for (; count < 5; count++) {
		if (WorldUnlockOrder[count] == -1) {
			break;
		}
	}

	int* dst = &WorldUnlockOrder[count];
	int i = 0;
	const int* src = &p_other.WorldUnlockOrder[0];
	for (; i < 5; i++, src++) {
		int id = *src;
		if (id == -1) {
			return;
		}

		int j = 0;
		for (; j < 5; j++) {
			if (WorldUnlockOrder[j] == id) {
				break;
			}
		}

		if (j >= 5) {
			*dst = id;
			dst++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x40b2c0
void cTrackLockData::UnlockAllTracksForUnlockedWorlds(int p_a, int p_b)
{
	for (int i = 0; i < 5; i++) {
		if (IsWorldUnlocked(i) != 0) {
			for (int j = 1; j <= 5; j++) {
				if (j != 5 || (p_a != 0 && i != 0)) {
					if (IsTrackUnlocked(i, j) == 0) {
						UnlockTrack(i, j);
					}
				}
			}

			if (p_b != 0) {
				for (int bonus = 0; bonus < 2; bonus++) {
					if (IsBonusUnlocked(i, bonus) == 0) {
						UnlockBonus(i, bonus, 0);
					}
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x40b340 FOLDED
void cCarLockData::LockAll()
{
	Flags = 0;
}

// FUNCTION: LEGORACERS2 0x40b350
void cCarLockData::UnlockAll()
{
	Flags = 0xffffffff;
}

// FUNCTION: LEGORACERS2 0x40b360
void cCarLockData::UnlockCar(int p_id)
{
	int bit;
	if (p_id != tCarBugatti) {
		if (p_id != tCarRocketRacer) {
			return;
		}
		bit = 0;
	}
	else {
		bit = 1;
	}

	Flags |= 1 << bit;
}

// STAND-IN, size fitted: PS2 cBestTimes::GetBestRaceTime is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cBestTimes::GetBestRaceTime(int, int)
{
}

// FUNCTION: LEGORACERS2 0x40b390
int cCarLockData::IsCarUnlocked(int p_id) const
{
	int bit = -1;
	switch (p_id) {
	case tCarRocketRacer:
		bit = 0;
		break;
	case tCarBugatti:
		bit = 1;
		break;
	}
	if (bit >= 0)
		return (Flags & (1 << bit)) != 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x40b3d0
void cCarLockData::Merge(const cCarLockData& p_other)
{
	Flags |= p_other.Flags;
}
