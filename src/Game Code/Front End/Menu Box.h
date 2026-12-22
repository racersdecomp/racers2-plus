#ifndef TIPBOX_H
#define TIPBOX_H

#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Front End/Menu Types.h"

struct cOverlay;

// Compilation unit 0x417a00 - 0x4196d0: the pop-up "tip boxes" of the front end. Each box is a nine
// piece frame (sprites taken from the sprite table at 0x554488) with a drop shadow, optionally a
// second frame (the "extra"), that grows and shrinks around a rectangle taken from a source: the
// menu manager (kind 0), a menu item (kind 1 / 2) or a text pair (kind 3). cMenuBoxManager (the Game
// Flow's pMenuBoxManager, 0x28 bytes) owns six of them. All names are guesses from behaviour.

class cMenuManager;
class cMenuItem;
class cMessageBox;

// PS2 Menu Box.cpp enums (enumerators as the PS2 symbols give them; the PC values agree: Begin's sources
// 0 menu manager, 1 menu item, 2 yes / no page, 3 message box; the fade phases 1 / 2 shrink tab / box,
// 3 / 4 grow box / tab).
enum eMenuBoxMode {
	tMenuBoxModeOff = -1,
	tMenuBoxModeMenu = 0,
	tMenuBoxModeMenuItem = 1,
	tMenuBoxModeYesNoSubMenu = 2,
	tMenuBoxModeMessageBox = 3
};

enum eMenuBoxFadeMode {
	tMenuBoxFadeModeOff = 0,
	tMenuBoxFadeModeShrinkTab = 1,
	tMenuBoxFadeModeShrinkBox = 2,
	tMenuBoxFadeModeGrowBox = 3,
	tMenuBoxFadeModeGrowTab = 4
};

// cMenuBoxManager::m_Mode (also the LoadMenuBoxTextures / RemoveMenuBoxTextures argument).
enum eMBMMode {
	tMBMModeOff = 0,
	tMBMModeSecondaries = 1,
	tMBMModeRace = 2
};

// SIZE 0x108
class cMenuBox {
public:
	cMenuBox(); // 0x417d10

	void Initialise();                            // reset
	void ShutDown(); // calls ReturnOverlays
	void Begin(eMenuBoxMode p_kind, void* p_source); // show for a source
	void GrabOverlays(int p_main, int p_extra);       // create the sprites
	void ReturnOverlays();                              // free the sprites
	void Fade();                              // start closing
	void End();                              // hide at once
	void Update(float p_time);                  // update
	void SetClipWindow();                              // clip the source to the box
	void ClearMenuBox();                              // free and reset the geometry
	void SetUpShrinkGrow(eMenuBoxFadeMode p_phase);      // start a phase
	void SetUpMenuBoxOverlays(int p_style, const sPoint& p_pos, const sPoint& p_size, int p_second); // lay out the frame
	int GetNextMenuType(int& p_style, int& p_extra);     // style of the menu manager's current page
	int GetMenuBoxPosAndSize(int p_style, sPoint& p_pos, sPoint& p_size, sPoint& p_extraPos,
		sPoint& p_extraSize, int& p_dim);            // geometry of the source

	int m_OverlayLayer;                       // 0x00 layer of the frame sprites (6, 7 or 10)
	cOverlay* m_pOverlays[9];        // 0x04
	cOverlay* m_pShadowOverlays[9];      // 0x28
	eMenuBoxMode m_Mode;              // 0x4c PS2 m_Mode: what the box frames (m_source's kind)
	void* m_pBoxedThing;                   // 0x50
	eMenuBoxFadeMode m_FadeMode;         // 0x54 PS2 m_FadeMode (tab = the "extra" frame)
	sPoint m_FadeRate;               // 0x58
	float m_Timer;                    // 0x60
	eMenuType m_CurrMenuType;         // 0x64
	int m_CurrMenuBoxType;                      // 0x68 frame style (corner size / sprites)
	int m_NextMenuBoxType;                   // 0x6c
	sPoint m_CurrMenuBoxPos;                    // 0x70 centre
	sPoint m_NextMenuBoxPos;                 // 0x78
	sPoint m_CurrMenuBoxSize;                   // 0x80
	sPoint m_NextMenuBoxSize;                // 0x88
	int m_CurrMenuTrans;                        // 0x90
	int m_NextMenuTrans;                     // 0x94
	cOverlay* m_pTabOverlays[9];       // 0x98 (PS2 m_pTabOverlays)
	cOverlay* m_pTabShadowOverlays[9]; // 0xbc
	int m_CurrTabActive;                   // 0xe0
	int m_NextTabActive;                // 0xe4
	sPoint m_CurrTabPos;               // 0xe8
	sPoint m_NextTabPos;            // 0xf0
	sPoint m_CurrTabSize;              // 0xf8 (PS2 m_CurrTabSize)
	sPoint m_NextTabSize;           // 0x100
};

// The Game Flow's pMenuBoxManager.
// SIZE 0x28
class cMenuBoxManager {
public:
	cMenuBoxManager();                // clears the box pointers (PS2 Menu Box.cpp, out of line)
	~cMenuBoxManager(); // PS2 out of line; empty on PC (ICF-folded into 0x479030)
	void Initialise();               // create the boxes
	void ShutDown();               // free everything
	void Begin(eMBMMode p_hud);
	void End();
	void Update(float p_time);   // update
	void SwitchOnOff(int p_enable);

	cMenuBox* pMenuBoxes[6]; // 0x00
	int m_Active;         // 0x18
	eMBMMode m_Mode;        // 0x1c
	eMenuType m_CurrMenuType;  // 0x20
	eMenuType m_NextMenuType; // 0x24
};

#endif // TIPBOX_H
