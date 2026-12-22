#ifndef GAMEVIEW_H
#define GAMEVIEW_H


#include "Engine/Render/Overlay.h"
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Engine/Core/Vec2.h"

// Provisional views of the engine and game objects that the game-mode units (0x4069c0 -
// 0x40b8c0) use. Every class here is a typed window on an object that is decompiled elsewhere
// (or not at all yet); when the real declaration is integrated, replace the include and drop the
// view. The global at 0x554450 selects the current game mode; 0x554470 - 0x5544c4 are pointers
// to the objects of the individual modes (names are guesses).

// ---------------------------------------------------------------------------
// 2D overlay (the real declarations are Overlay.h's in the integrated tree)
// ---------------------------------------------------------------------------

// sPoint: HUD Widget.h.

// 4-byte colour.
struct sHudColor {
	sHudColor(unsigned char p_r, unsigned char p_g, unsigned char p_b, unsigned char p_a)
	{
		m_R = p_r;
		m_G = p_g;
		m_B = p_b;
		m_A = p_a;
	}

	unsigned char m_R; // 0x00
	unsigned char m_G; // 0x01
	unsigned char m_B; // 0x02
	unsigned char m_A; // 0x03
};

typedef cFont sHudFont;

// The sprite and text handles and the overlay manager are Overlay.h's cOverlay, cTextString
// and gOverlayManager (0x655228); sOverlayProps / sTextStringProps are views of sOverlayProps /
// sTextStringProps with the constructor shapes these units need (cast when passing them).

// ---------------------------------------------------------------------------
// Game objects
// ---------------------------------------------------------------------------

// The font holder at 0x5544c4 is cLegoFontManager (Font.h).

// The game data at 0x53e3c0 (players at 0x28, the eight sInitRacerData at 0x4c): Game Data.h sRaceData.
// One entry of the idle demo table at 0x53e390 (five entries).
struct sIdleDemo {
	int m_WorldID; // 0x00 goes to sGameData::WorldID UNSURE-NAME
	int m_TrackID; // 0x04 goes to sGameData::TrackID UNSURE-NAME
};


// The game objects at 0x554470 and 0x5544a8 (only the members used here).
// The object at 0x554470 (state, timer, options): cSecondaryManager (Secondaries.h).

// The Menu Manager at 0x5544a8 is Menu.h cMenuManager (Game Data.h).

// The mode-4 object at 0x554474: cRaceManager (Race Start.h).

// The players (sRaceData::m_pRacer, PS2 sRaceData::pRacer) are Lego Racer.h cLegoRacer.

// The mode objects at 0x55447c, 0x5544a0, 0x5544b0, 0x5544b4 and 0x5544bc (only the members used
// here); 0x554478 is Battle Control.h cBattleManager.

// cFoyerManager (0x55447c, state at 0x58): Hotspots.h.

// 0x5544a0 is cSecondaryEffectsManager (Secondary Effects Manager.h).

// The object at 0x5544b4 is cBonusGameManager (Bonus Games Common.h).

// The object at 0x5544b0 is cNetworkControl (Network Control.h).

// The object at 0x5544bc is cReverbAreaManager (cReverbArea.h).


#endif // GAMEVIEW_H
