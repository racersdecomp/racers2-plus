#ifndef MENULIST_H
#define MENULIST_H

#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Front End/Menu Items.h"
#include "Engine/Core/Vec2.h"

// The input handed to a menu's update is the device record (Secondary Controls.h).
typedef sEdgeControlData sMenuInput;

// The base of the front-end menus (vtable 0x530200, ctor 0x4196f0) is w/g21's cMenuItem.
typedef cMenuItem cMenuBase;

// A vertical list of ten rows (a label and a two digit value each) with a mouse / keyboard
// selection (the settings menus). The name and the readings of the fields are guesses.
// VTABLE: LEGORACERS2 0x52fb44
// SIZE 0xc4
class cLeagueTracks : public cMenuBase {
public:
	cLeagueTracks();

	virtual void FindMenuItemBounds();                                  // 0x417350: recompute the bounds
	virtual void Initialise(cFont* p_font);                     // 0x416b80
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                  // 0x416da0: free the texts
	virtual int Update(int& p_out, const sMenuInput& p_input);    // 0x416df0: update
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max); // 0x417300: clip

	void Begin(int p_a, const sPoint& p_pos, int p_b);          // create the texts
	void SetControlsActive(int p_active);
	void SetTrackStrings();                                        // refresh the rows
	void HighlightString(int p_row, int p_selected);               // row colour
	void GetMouseActiveOption(int& p_row, const cMouseControl* p_cursor);      // row under the pointer
	void SetNewPosition(const sPoint& p_pos);                      // move

	// 0x28 / 0x30: the bounds of the rows are cMenuItem::m_boundsMin / m_boundsMax.
	int m_Active;                // 0x48
	int m_Selected;              // 0x4c
	sPoint m_Pos;               // 0x50
	int m_ControlsActive;               // 0x58
	cTextString* m_Labels[10];  // 0x5c
	cTextString* m_Values[10];  // 0x84
	cTextString* m_pTitle;       // 0xac
	float m_ValueWidth;             // 0xb0 width of a value. UNSURE-NAME
	float m_TitleWidth;             // 0xb4. UNSURE-NAME
	sPoint m_Mouse;          // 0xb8 last pointer position
	int m_Hover;                 // 0xc0 row under the pointer
};

#endif // MENULIST_H
