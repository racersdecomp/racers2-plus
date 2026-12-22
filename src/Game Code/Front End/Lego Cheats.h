#ifndef CHEATINPUT_H
#define CHEATINPUT_H

#include "Engine/Objects/Pause.h"


class cSecondaryControls;
class cPauseMode;

// One step of a button sequence: the table at 0x53ec88 points at 16 sequences, each a run of
// these records ended by one with a negative key. The names are guesses.
// SIZE 0x0c
struct sComboStep {
	int m_Key;   // 0x00 button (0 - 3 stick directions, otherwise the 16 buttons)
	int m_Count; // 0x04 how often it must be pressed
	int m_IsStick; // 0x08 matched against the history's second field UNSURE-NAME
};

// SIZE 0x0c
struct sInputHistoryEntry {
	int m_Key;     // 0x00
	int m_IsStick; // 0x04 1 = stick, 0 = button. UNSURE-NAME
	float m_Time;  // 0x08
};

// SIZE 0x08
struct sComboPattern {
	const sComboStep* m_pBegin; // 0x00
	const sComboStep* m_pLast;  // 0x04 the terminating record
};

// PS2 names the type; UNSURE-NAME: the enumerators are ours, after the sequence arrays m_pLegoCheatInits lists in
// this order (those array names are PS2's).
enum eLegoCheats {
	tLegoCheatAwardEverything = 0,
	tLegoCheatUnlockAllTracks = 1,
	tLegoCheatUnlockBonusGames = 2,
	tLegoCheatAwardCarUpgrades = 3,
	tLegoCheatFindAllHiddenGoldenBricks = 4,
	tLegoCheatUnlockArctic = 5,
	tLegoCheatUnlockDino = 6,
	tLegoCheatUnlockMars = 7,
	tLegoCheatUnlockXalax = 8,
	tLegoCheatBeMartian = 9,
	tLegoCheatTopDown = 10,
	tLegoCheatMirrorMode = 11,
	tLegoCheatWideAngleCam = 12,
	tLegoCheatSuperSpeed = 13,
	tLegoCheatEnableStreamReplay = 14,
	tLegoCheatEnableStreamStore = 15
};

// Keeps a ring of the last 20 button presses and compares it with the 16 cheat sequences. The
// name and the whole interpretation are guesses (no strings).
// SIZE 0x17c
class cLegoCheatDetector {
public:
	// PS2 names: how long a whole code may take, and the longest gap between two presses (the second for a held
	// repeat), in seconds.
	static const float m_TotalTimeLimit;
	static const float m_PressTimeLimit;
	static const float m_QuickPressTimeLimit;
	static const sComboStep* m_pLegoCheatInits[16]; // PS2 cLegoCheatDetector::m_pLegoCheatInits (0x53ec88)
	cLegoCheatDetector() { Clear(); }
	float GetCurrentTimeInSeconds(); // folded with cLoadingScreensManager's (0x434150)
	void Initialise();                    // set up the patterns
	void Clear();                    // clear the history
	void Update(cSecondaryControls* p_input);
	void StoreButtonPress(int p_key, int p_stick); // add a press
	void CheckForCheatsActivated();                    // look for a sequence
	void ActivateCheat(eLegoCheats p_cheat);         // apply a cheat

	sInputHistoryEntry m_ButtonPresses[20]; // 0x00
	int m_FirstButtonPressIndex;                       // 0xf0
	int m_LastButtonPressIndex;                       // 0xf4
	sComboPattern m_LegoCheats[16];     // 0xf8
	unsigned int m_CheatsActivated;            // 0x178 bit mask of active cheats
	// Whether a cheat is switched on. UNSURE-NAME: PS2 shows an inline with two returns at every test in UpdateCPArrow.
	int IsCheatActive(eLegoCheats p_cheat) const
	{
		if (m_CheatsActivated & (1 << p_cheat)) {
			return 1;
		}
		return 0;
	}
	void ShutDown(); // PS2, dead-stripped; STAND-IN body
};

extern char g_cheatSwitch[];

#endif // CHEATINPUT_H
