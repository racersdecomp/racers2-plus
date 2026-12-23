#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Engine/Core/Timing.h"

#include "Engine/Core/maths.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Windows/Window Setup.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Core/Net Play.h" // PLUS
#include "Game Code/Front End/Plus Cheats.h" // PLUS

// 0x417550 (jmp thunk) / 0x417560: dynamic initialiser of this unit's TWOPI (0x56115c), from
// maths.h. Not annotated. 0x417570 / 0x4175a0 are the thunks of the initialisers 0x417580 and
// 0x4175b0 of the two globals below; not annotated either.

// The 16 sequences (a table in the original's data, preceded in .rdata by the sequences themselves,
// each ended by a record with a negative key; they are laid out in address order).
// GLOBAL: LEGORACERS2 0x52fb78
const sComboStep LegoCheatAwardEverything[] = { { 0, 3, 1 }, { 2, 3, 1 }, { 1, 3, 1 }, { 3, 3, 1 }, { 0, 1, 1 }, { 2, 1, 1 }, { 1, 1, 1 }, { 3, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fbe8
const sComboStep LegoCheatUnlockAllTracks[] = { { 1, 1, 1 }, { 2, 2, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 3, 2, 1 }, { 0, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fc40
const sComboStep LegoCheatUnlockBonusGames[] = { { 2, 1, 1 }, { 1, 2, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { 0, 2, 1 }, { 3, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fc98
const sComboStep LegoCheatAwardCarUpgrades[] = { { 3, 1, 1 }, { 0, 1, 1 }, { 2, 3, 1 }, { 3, 1, 1 }, { 1, 1, 1 }, { 2, 3, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fcf0
const sComboStep LegoCheatFindAllHiddenGoldenBricks[] = { { 0, 1, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 2, 1, 1 }, { 0, 1, 1 }, { 3, 1, 1 }, { 1, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fd90
const sComboStep LegoCheatUnlockDino[] = { { 0, 2, 1 }, { 1, 2, 1 }, { 0, 2, 1 }, { 1, 2, 1 }, { 2, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fdf0
const sComboStep LegoCheatUnlockMars[] = { { 0, 2, 1 }, { 1, 2, 1 }, { 0, 2, 1 }, { 1, 2, 1 }, { 3, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fe50
const sComboStep LegoCheatUnlockArctic[] = { { 0, 2, 1 }, { 1, 2, 1 }, { 0, 2, 1 }, { 1, 2, 1 }, { 2, 1, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52feb0
const sComboStep LegoCheatUnlockXalax[] = { { 0, 2, 1 }, { 1, 2, 1 }, { 0, 2, 1 }, { 1, 2, 1 }, { 3, 1, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52ff10
const sComboStep LegoCheatBeMartian[] = { { 1, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 2, 2, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52ff80
const sComboStep LegoCheatTopDown[] = { { 0, 1, 1 }, { 2, 3, 1 }, { 1, 1, 1 }, { 2, 3, 1 }, { 0, 1, 1 }, { 2, 3, 1 }, { 1, 1, 1 }, { 2, 3, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x52fff0
const sComboStep LegoCheatMirrorMode[] = { { 0, 4, 1 }, { 1, 4, 1 }, { 2, 4, 1 }, { 3, 4, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x530030
const sComboStep LegoCheatWideAngleCam[] = { { 0, 3, 1 }, { 1, 3, 1 }, { 2, 3, 1 }, { 3, 3, 1 }, { 0, 3, 1 }, { 1, 3, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x530088
const sComboStep LegoCheatSuperSpeed[] = { { 0, 1, 1 }, { 1, 1, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { 1, 1, 1 }, { 0, 1, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { 0, 1, 1 }, { 1, 1, 1 }, { 2, 1, 1 }, { 3, 1, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x530188
const sComboStep LegoCheatEnableStreamReplay[] = { { 0, 10, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x5301a0
const sComboStep LegoCheatEnableStreamStore[] = { { 1, 10, 1 }, { -1, -1, 0 } };

// GLOBAL: LEGORACERS2 0x5301b8
const float cLegoCheatDetector::m_TotalTimeLimit = 10.0f;
// GLOBAL: LEGORACERS2 0x5301bc
const float cLegoCheatDetector::m_PressTimeLimit = 2.0f;
// GLOBAL: LEGORACERS2 0x5301c0
const float cLegoCheatDetector::m_QuickPressTimeLimit = 0.3f;

// GLOBAL: LEGORACERS2 0x53ec88
const sComboStep* cLegoCheatDetector::m_pLegoCheatInits[16] = {
	LegoCheatAwardEverything,
	LegoCheatUnlockAllTracks,
	LegoCheatUnlockBonusGames,
	LegoCheatAwardCarUpgrades,
	LegoCheatFindAllHiddenGoldenBricks,
	LegoCheatUnlockArctic,
	LegoCheatUnlockDino,
	LegoCheatUnlockMars,
	LegoCheatUnlockXalax,
	LegoCheatBeMartian,
	LegoCheatTopDown,
	LegoCheatMirrorMode,
	LegoCheatWideAngleCam,
	LegoCheatSuperSpeed,
	LegoCheatEnableStreamReplay,
	LegoCheatEnableStreamStore
};

// The command line switch tested by cLegoCheatDetector::ActivateCheat. It must directly follow the sequence
// table: Initialise uses its address as the table's end (defined here, after the table, so that our
// .data has the same adjacency).
// GLOBAL: LEGORACERS2 0x53ecc8
char g_cheatSwitch[] = "fol";

// FUNCTION: LEGORACERS2 0x4175d0
void cLegoCheatDetector::Initialise()
{
	// Both bounds strength-reduce to &cLegoCheatDetector::m_pLegoCheatInits[16], i.e. the address of g_cheatSwitch.
	for (int i = 0; i < 16; i++) {
		if (i >= (int) (sizeof(cLegoCheatDetector::m_pLegoCheatInits) / sizeof(cLegoCheatDetector::m_pLegoCheatInits[0]))) {
			m_LegoCheats[i].m_pBegin = 0;
			m_LegoCheats[i].m_pLast = 0;
		}
		else {
			const sComboStep* step = cLegoCheatDetector::m_pLegoCheatInits[i];
			m_LegoCheats[i].m_pBegin = step;
			while (step->m_Key >= 0) {
				step++;
			}
			m_LegoCheats[i].m_pLast = step;
		}
	}
	m_CheatsActivated = PlusCheats::Chosen(); // PLUS: 0
}

// FUNCTION: LEGORACERS2 0x417630
void cLegoCheatDetector::Clear()
{
	m_FirstButtonPressIndex = -1;
	m_LastButtonPressIndex = -1;
}

// FUNCTION: LEGORACERS2 0x417640
void cLegoCheatDetector::Update(cSecondaryControls* p_input)
{
	sEdgeControlData rec;
	rec.EdgeAxesBits = 0;
	rec.AxesBits = 0;
	rec.EdgeButtons = 0;
	rec.Buttons = 0;
	if (p_input) {
		for (int i = 0; i <= 2; i++) {
			if (p_input->IsControllerActive(i)) {
				rec.MergeControlData(*p_input->GetEdgeControlData(i));
			}
		}
		if (rec.EdgeAxesBits != 0) {
			for (int i = 0; i < 4; i++) {
				if (rec.EdgeAxesBits & (1 << i)) {
					StoreButtonPress(i, 1);
					return;
				}
			}
		}
		else if (rec.EdgeButtons != 0) {
			for (int i = 0; i < 16; i++) {
				if (rec.EdgeButtons & (1 << i)) {
					StoreButtonPress(i, 0);
					return;
				}
			}
		}
	}
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cLegoCheatDetector::ShutDown is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLegoCheatDetector::ShutDown()
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++;
}

// FUNCTION: LEGORACERS2 0x417700
void cLegoCheatDetector::StoreButtonPress(int p_key, int p_stick)
{
	if (m_FirstButtonPressIndex == -1) {
		m_FirstButtonPressIndex = 0;
		m_LastButtonPressIndex = 0;
	}
	else {
		m_LastButtonPressIndex++;
		if (m_LastButtonPressIndex >= 20) {
			m_LastButtonPressIndex = 0;
		}
		if (m_LastButtonPressIndex == m_FirstButtonPressIndex) {
			m_FirstButtonPressIndex++;
		}
		if (m_FirstButtonPressIndex >= 20) {
			m_FirstButtonPressIndex = 0;
		}
	}
	sInputHistoryEntry* entry = &m_ButtonPresses[m_LastButtonPressIndex];
	entry->m_Key = p_key;
	entry->m_IsStick = p_stick;
	entry->m_Time = GetCurrentTimeInSeconds();
	CheckForCheatsActivated();
}

// The linker folds it with cLoadingScreensManager's.
// FUNCTION: LEGORACERS2 0x434150 FOLDED
float cLegoCheatDetector::GetCurrentTimeInSeconds()
{
	unsigned int sec;
	unsigned int usec;
	gpTimer()->GetTimeInMicroSeconds(&sec, &usec);
	return (float) ((double) (int) (sec * 1000000 + usec) * (1.0f / 1000000.0f)); // PORT: rounded once, after the multiply (x87 loads the int exactly)
}

// FUNCTION: LEGORACERS2 0x417790
void cLegoCheatDetector::CheckForCheatsActivated()
{
	if (m_LastButtonPressIndex != -1) {
		float now = GetCurrentTimeInSeconds();
		const sComboStep** last = &m_LegoCheats[0].m_pLast;
		int i = 0;
		do {
			if (last[-1] != 0) {
				int index = m_LastButtonPressIndex;
				const sComboStep* step = *last - 1;
				int repeat = 0;
				int count = step->m_Count;
				float previous = now;
				float time;
				while (1) {
					if (m_ButtonPresses[index].m_Key == step->m_Key && m_ButtonPresses[index].m_IsStick == step->m_IsStick
						&& (time = m_ButtonPresses[index].m_Time, now - time <= m_TotalTimeLimit)) {
						float limit;
						if (repeat) {
							limit = m_QuickPressTimeLimit;
						}
						else {
							limit = m_PressTimeLimit;
						}
						if (previous - time > limit) {
							break;
						}
						previous = time;
						count--;
						if (count <= 0) {
							step--;
							if (step < last[-1]) {
								ActivateCheat((eLegoCheats) i);
								return;
							}
							count = step->m_Count;
							repeat = 0;
						}
						else {
							repeat = 1;
						}
						if (index == m_FirstButtonPressIndex) {
							break;
						}
						index--;
						if (index < 0) {
							index = 19;
						}
					}
					else {
						break;
					}
				}
			}
			i++;
			last += 2;
		} while (i < 16);
	}
}

// FUNCTION: LEGORACERS2 0x4178a0
void cLegoCheatDetector::ActivateCheat(eLegoCheats p_cheat)
{
	if (NetRacers()) {
		return; // PLUS: not in a race of netplay
	}
	if (gpRaceData->AdventureMode != 0 && gTheGameManager.pStoryManager->ActivateCheat(p_cheat) != 0) {
		goto notify;
	}
	switch (p_cheat) {
	case tLegoCheatAwardEverything:
	case tLegoCheatUnlockAllTracks:
		gpGameData->m_TrackLockData.UnlockAll();
		if (p_cheat == tLegoCheatAwardEverything) {
			gpGameData->m_CarLockData.UnlockAll();
		}
		m_CheatsActivated |= 1 << p_cheat;
		break;
	case tLegoCheatUnlockBonusGames:
		gpGameData->m_TrackLockData.UnlockAllBonuses();
		m_CheatsActivated |= 1 << tLegoCheatUnlockBonusGames;
		break;
	case tLegoCheatUnlockArctic:
	case tLegoCheatUnlockDino:
	case tLegoCheatUnlockMars:
	case tLegoCheatUnlockXalax: {
		cTrackLockData* manager = &gpGameData->m_TrackLockData;
		int device = p_cheat - 4;
		if (manager->IsWorldUnlocked(device)) {
			return;
		}
		manager->UnlockWorld(device);
		manager->UnlockAllTracksForUnlockedWorlds(1, 0);
		m_CheatsActivated |= 1 << p_cheat;
		break;
	}
	case tLegoCheatBeMartian:
	case tLegoCheatTopDown:
	case tLegoCheatMirrorMode:
	case tLegoCheatWideAngleCam:
	case tLegoCheatSuperSpeed: {
		if (p_cheat == tLegoCheatMirrorMode && HasCommandLineSwitch(g_cheatSwitch) == 0) {
			return;
		}
		unsigned int bit = 1 << p_cheat;
		unsigned int active = m_CheatsActivated;
		if (bit & active) {
			m_CheatsActivated = ~bit & active;
		}
		else {
			m_CheatsActivated = active | bit;
		}
		PlusCheats::Keep(m_CheatsActivated); // PLUS
		break;
	}
	default:
		return;
	}
notify:
	cSoundVoice* ui = gTheGameManager.pSecondaryManager->pSounds[4]; // 0x164: a sound voice of the game flow
	ui->StopSound();
	ui->StartSound();
}
