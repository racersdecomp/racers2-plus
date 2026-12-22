#ifndef LOADING_SCREENS_H
#define LOADING_SCREENS_H

#include "Game Code/Front End/League Tracks.h" // AbsBits

struct cOverlay;
class cPauseMode;

// Unit 0x4337b0 - 0x4341a0: a five-bar animated overlay display (bars that drift to random
// targets, drawn with 18 overlay sprites). Its purpose and name are unknown; it is probably a
// loading / level-meter display. Called from code that is not decompiled yet.

// The SecondaryFX manager (gTheGameManager.m_pSecondaryEffectsManager, Game View.h view; its m_pScreenFades is Secondary Effects Manager.h's
// cEffectScreenFades), the sprite table gTheGameManager.m_pOverlayTextureManager (Overlay Textures.h cOverlayTextureManager) and the game state
// gpRaceData (Game Data.h sRaceData) are Game Manager members (Game Data.h).

// The Game Manager's 0xd4 (gTheGameManager.m_pLoadingScreensManager), a loading progress display.
// SIZE 0x98
class cLoadingScreensManager {
public:
	cLoadingScreensManager();          // 0x4338c0
	~cLoadingScreensManager();         // empty (FOLDED 0x479030)
	void Initialise(); // PS2 name (no PC body; return type not attested)
	void ShutDown(); // PS2 name (no PC body; return type not attested)
	void Begin(int p_a); // start
	void End();     // stop
	void Update(int p_paused); // update
	void UpdateBricks(float p_dt);   // move the bars
	void InitialiseOverlays();     // create the sprites
	float GetCurrentTimeInSeconds(); // PS2 name; does not use this
	void SetOverlayPositions();     // position the sprites
	void SetBrickPositionAndSize(int p_bar, float p_level);
	// 0x502a10 (store a value; the link folds it with cVizBatch::SetBuffer, Visualization Objects Internal.cpp).
	void SetLoadingProgress(float p_a); // PS2 name

	int m_Active;            // 0x00
	int m_WorldLoading;           // 0x04 -1 or an id
	float m_LoadProgress;         // 0x08
	float m_ScrollTimer;            // 0x0c
	float m_TimeOfLastRender;        // 0x10
	float m_BrickTargetSize[5];       // 0x14
	float m_BrickCurrSize[5];        // 0x28
	float m_BrickVel[5];         // 0x3c
	cOverlay* m_pOverlays[18]; // 0x50
};

#endif // LOADING_SCREENS_H
