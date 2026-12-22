#ifndef MENUITEMS_H
#define MENUITEMS_H

#include "Game Code/Front End/Mouse Control.h"

struct cFont;
struct cOverlay;
class cTextString;
struct sEdgeControlData;

// Menu / HUD widgets (0x4196d0 - 0x41c000): a base class with a six slot vtable (0x530200) and six
// subclasses, each built from overlay sprites and texts and driven by the input record of a
// device. All class names are guesses from behaviour; the vtable addresses are the evidence.

// sEdgeControlData: Secondary Controls.h. sPoint, cTextureRect, the sprite table cOverlayTextureManager and
// cMouseControl: Mouse Control.h. The globals 0x554470 (cSecondaryManager, Secondaries.h), 0x554488 and
// 0x5544a8 (cMenuManager, Game View.h) are Game Manager members: Game Data.h.
// Colours of the front-end unit (Menu.cpp statics; cBGRA, Menu.h): 0x561714 selected, 0x561238.

// Constants of other units, loaded from memory.

// UNSURE-NAME: non-zero results of cMenuItem::Update (0 nothing happened).
enum eMenuItemResult { eMenuItemResultBack = 1, eMenuItemResultSelect = 2 };

// Base class: two selection bracket sprites and the common state.
// SIZE 0x48
// VTABLE: LEGORACERS2 0x530200
class cMenuItem {
public:
	cMenuItem(int p_id);
	~cMenuItem();

	void Begin();                                                                   // begin init
	void SetUpArrowOverlays(const sPoint& p_pos, float p_width, int p_layer, float p_scale);     // create the brackets
	void RemoveArrowOverlays();                                                                   // free the brackets
	int UpdateArrows(const sEdgeControlData& p_input, int p_axis);                             // -1 / 0 / 1 from input

	virtual void FindMenuItemBounds();                                              // 0x419a30: bounds
	// Initialise on the PS2, multidef there (an in-class definition); kept apart from the derived items'
	// out-of-line copies (0x416b80) because an inline COMDAT folds only with inline ones.
	// FUNCTION: LEGORACERS2 0x419720
	virtual void Initialise(cFont* p_font) { pFont = p_font; }
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void ShutDown() {}                                            // 0x4038d0
	virtual void End();                                              // 0x419760: shut down
	// FUNCTION: LEGORACERS2 0x4038f0 FOLDED
	virtual int Update(int& p_changed, const sEdgeControlData& p_input) { return 0; } // 0x4038f0
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);       // 0x419a00: clip

	cOverlay* Brackets[2]; // 0x04
	int Active;                  // 0x0c
	int Id;                      // 0x10
	int Wrap;                    // 0x14
	cFont* pFont;                 // 0x18
	int NeedsMenuBox;                 // 0x1c
	int NeedsTab;                 // 0x20
	int SeparateFromMenu;                 // 0x24
	sPoint BoundsMin;           // 0x28
	sPoint BoundsMax;           // 0x30
	sPoint MenuItemTabBoundMin;             // 0x38
	sPoint MenuItemTabBoundMax;             // 0x40
};

// Volume slider: a text, a bar and its markers.
// SIZE 0x70
// VTABLE: LEGORACERS2 0x530220
class cDial : public cMenuItem {
public:
	cDial();

	void Begin(int p_id, const sPoint& p_pos, float p_value, int p_flags, float p_step);
	void SetDotPosition();                                        // place the knob

	virtual void FindMenuItemBounds();                                   // 0x41a170
	virtual void Initialise(cFont* p_font); // out of line (Menu Items.cpp), folds into 0x416b80
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                   // 0x419fa0
	virtual int Update(int& p_changed, const sEdgeControlData& p_input); // 0x419ff0
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);     // 0x41a120

	float m_Value;               // 0x48
	float m_Step;                // 0x4c
	int m_Flags;                 // 0x50 bit 0: effects volume, bit 1: music volume
	cTextString* m_pText;        // 0x54
	sPoint m_Pos;                 // 0x58 PS2 sPoint
	cOverlay* m_Sprites[4]; // 0x60
};

// Slider with a thumb, a label per step and a text at each end.
// SIZE 0x88
// VTABLE: LEGORACERS2 0x530240
class cSlider : public cMenuItem {
public:
	cSlider();

	void Begin(int p_id, const sPoint* p_pos, float p_value, float p_step, const void* p_labels,
		int p_leftText, int p_rightText, float p_width);
	void SetSliderPosition();                      // place the thumb
	float FindMouseSliderVal();                     // mouse position on the track, 0 - 1
	int FindNearestNotchValue(float p_value, float& p_out); // nearest step
	void SetMessageText();                      // set the label

	virtual void FindMenuItemBounds();                                   // 0x41aab0
	virtual void Initialise(cFont* p_font); // out of line (Menu Items.cpp), folds into 0x416b80
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                   // 0x41a760
	virtual int Update(int& p_changed, const sEdgeControlData& p_input); // 0x41a810
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);     // 0x41aa50

	sPoint m_Pos;                  // 0x48
	float m_Width;                // 0x50
	float m_Value;                // 0x54
	float m_Step;                 // 0x58
	float m_Shown;                // 0x5c
	float m_Speed;                // 0x60
	int m_Dragging;               // 0x64
	char* m_pLabels;               // 0x68 0x18-byte names
	cTextString* m_Texts[3];     // 0x6c
	cOverlay* m_Sprites[4]; // 0x78
};

// Two state switch with a text.
// SIZE 0x50
// VTABLE: LEGORACERS2 0x530368
class cOnOff : public cMenuItem {
public:
	cOnOff() : cMenuItem(-1), m_pText(0) {} // inline in the front-end (0x41c890)
	void Begin(int p_id, const sPoint& p_pos, int p_state, int p_noCentre, int p_wrap);
	void FindMaxOnOffStringBounds(sPoint& p_min, sPoint& p_max); // bounds over both states

	virtual void FindMenuItemBounds();                                   // 0x41b000
	virtual void Initialise(cFont* p_font); // out of line (Menu Items.cpp), folds into 0x416b80
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                   // 0x41ae40
	virtual int Update(int& p_changed, const sEdgeControlData& p_input); // 0x41ae70
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);     // 0x41afd0

	int m_State;          // 0x48
	cTextString* m_pText; // 0x4c
};

// Choice between two options with the mouse (five texts).
// SIZE 0x6c
// VTABLE: LEGORACERS2 0x53025c
class cYesNo : public cMenuItem {
public:
	cYesNo();
	~cYesNo();

	void Begin(int p_id, const sPoint& p_pos, int p_selected, int p_a, int p_b, int p_textA,
		int p_textB, float p_width, int p_d, int p_wrap);
	void GetMouseActiveOption(int& p_out, const cMouseControl* p_cursor); // which option the pointer is over

	virtual void FindMenuItemBounds();                                   // 0x41b780
	virtual void Initialise(cFont* p_font); // out of line (Menu Items.cpp), folds into 0x416b80
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                   // 0x41b510
	virtual int Update(int& p_changed, const sEdgeControlData& p_input); // 0x41b550
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);     // 0x41b740

	int YesNoValue;               // 0x48
	cTextString* pYesNoStrings[5];     // 0x4c
	sPoint MousePosition;                // 0x60
	int MouseActiveOption;                  // 0x68
};

// Number spinner (0 - 99 / 0 - 999) with a text.
// SIZE 0x5c (vtable 0x530350; Ghidra split it at 0x530354)
// VTABLE: LEGORACERS2 0x530350
class cNumberSelect : public cMenuItem {
public:
	cNumberSelect() : cMenuItem(-1), m_pText(0) {} // inline in the front-end (0x41c890)
	void ConvertValueToText();                                  // PS2 name: format m_value into m_digits
	void Begin(int p_id, const sPoint& p_pos, int p_value, int p_min, int p_max, int p_wrap);

	virtual void FindMenuItemBounds();                                   // 0x41bae0
	virtual void Initialise(cFont* p_font); // out of line (Menu Items.cpp), folds into 0x416b80
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                   // 0x41ba00
	virtual int Update(int& p_changed, const sEdgeControlData& p_input); // 0x41ba30
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);     // 0x41bab0

	int m_Min;            // 0x48
	int m_Max;            // 0x4c
	int m_Value;          // 0x50
	char m_Digits[4];     // 0x54
	cTextString* m_pText; // 0x58
public: // PS2 method names
};

// Choice from a list of up to ten (label id, number) pairs.
// SIZE 0xac
// VTABLE: LEGORACERS2 0x52fafc
class cStringSelect : public cMenuItem {
public:
	cStringSelect() : cMenuItem(-1), m_Count(0), m_Selected(0), m_pText(0) {} // inline in the front-end (0x41c890)
	~cStringSelect() {}
	void SetText(int p_index);                      // show an entry
	void Begin(int p_id, const sPoint& p_pos, int* p_labels, int p_count, int p_selected,
		int* p_numbers, int p_noCentre, float p_scale, float p_width, int p_wrap);

	virtual void FindMenuItemBounds();                                   // 0x41bef0
	virtual void Initialise(cFont* p_font); // out of line (Menu Items.cpp), folds into 0x416b80
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                   // 0x41be00
	virtual int Update(int& p_changed, const sEdgeControlData& p_input); // 0x41be30
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);     // 0x41bec0

	enum { c_max = 52 }; // PLUS: 10
	int m_Labels[c_max];
	int m_Numbers[c_max];
	int m_Count;          // 0x98
	int m_Selected;       // 0x9c
	cTextString* m_pText; // 0xa0
	float m_Scale;        // 0xa4
	float m_Width;        // 0xa8
};

#endif // MENUITEMS_H
