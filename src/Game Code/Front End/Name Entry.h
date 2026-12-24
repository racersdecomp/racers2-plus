#ifndef NAMEENTRY_H
#define NAMEENTRY_H

#include "Game Code/Front End/Menu Items.h"

// UNSURE-NAME: columns of the button row (space, backspace, ok); no PS2 enum, named from behaviour.
enum eNameEntryButton {
	tNameEntryButtonSpace = 0,
	tNameEntryButtonBackspace = 1,
	tNameEntryButtonOk = 2
};

// The on-screen keyboard of the front end (unit 0x4242b0 - 0x425820): a menu item (vtable
// 0x530400, 0x1fc bytes, built at 0x4243b0) that edits a name of up to eight characters. It
// shows the characters of the localised string 0xb5 as a grid of up to four rows of ten keys, a
// row of the digits 0 - 9 below it and a row of three buttons (space, backspace, ok), moves the
// selection with the stick / keyboard / mouse and appends the chosen character to the name.
// The names are guesses from the behaviour; the front end (Menu.h) calls it "sPageFlag".
// SIZE 0x1fc
// VTABLE: LEGORACERS2 0x530400
class cNameEntry : public cMenuItem {
public:
	cNameEntry(); // 0x4243b0

	void Begin(int p_id, const sPoint& p_pos, wchar_t* p_name, int p_wrap, int p_max = 8); // build; PLUS: p_max: c_most for the name online
	void Typed(wchar_t p_char); // PLUS: a character from the keyboard, or a touch; '\b' takes one back
	void AddNameChar(int p_row, int p_col);                                            // type a key
	void AddNameChar(wchar_t p_char); // PLUS
	void DeleteNameChar();                                                                // backspace
	void HighlightActiveChars(int p_on);                                                        // highlight the selected key
	void HighlightUnderString(int p_on);                                                        // highlight the cursor
	void CheckForKeyboardTyping(int& p_out, int& p_row, int& p_col); // 0x4251e0: keyboard keys (PS2 name and signature; the PS2 body is a bare return, its Update calls it where the PC calls 0x4251e0)
	wchar_t* GetName();                                                            // the name once done
	void GetMouseActiveChar(int& p_row, int& p_col, const cMouseControl* p_cursor);                  // key under the pointer

	virtual void FindMenuItemBounds();                                              // 0x425610: bounds
	virtual void Initialise(cFont* p_font); // slot 1: out of line (PS2)
	virtual void ShutDown(); // slot 2: out of line empty (PS2)
	virtual void End();                                              // 0x424b10: shut down
	virtual int Update(int& p_changed, const sEdgeControlData& p_input);   // 0x424d70
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);       // 0x425560: clip

	enum { c_most = 14 }; // PLUS: letters; the arrays were for 8
	wchar_t m_Name[c_most + 2];            // 0x48
	cTextString* m_NameText[c_most];   // 0x5c
	cTextString* m_CursorText[c_most]; // 0x7c
	int m_Len;                     // 0x9c characters in m_name
	wchar_t m_Grid[5][10];         // 0xa0 row 5 of the display (the buttons) is not in the grid
	cTextString* m_Keys[5][10];   // 0x104
	cOverlay* m_Sprites[3];  // 0x1cc space, backspace, ok
	int m_Rows;                    // 0x1d8 rows of letters (the digits are in the row after them)
	int m_Row;                     // 0x1dc selected row, 5: the buttons
	int m_Col;                     // 0x1e0 selected column
	int m_Done;                    // 0x1e4 ok was pressed
	sPoint m_Mouse;                 // 0x1e8 last pointer position
	int m_HoverRow;                // 0x1f0 key under the pointer
	int m_HoverCol;                // 0x1f4
	int m_LastKey;                 // 0x1f8 keyboard key held at the last poll
	int m_Max;                     // PLUS: letters a name has at most
};

#endif // NAMEENTRY_H
