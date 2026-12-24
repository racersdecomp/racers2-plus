#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Name Entry.h"

#include "Game Code/Front End/Controller Config.h"
#include "Game Code/Front End/Menu.h"
#include "Game Code/Game Control/Game View.h"
#include "Engine/Core/Localisation Strings.h"
#include "Engine/Core/maths.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Front End/Secondaries.h"

// Compilation unit 0x4242b0 - 0x425820. It starts with the maths.h 2 pi initialiser (0x4242a0 /
// 0x4242b0); the dynamic initialisers behind the thunks 0x4242c0 - 0x424380 set the globals below
// in this order. Not annotated.

// GLOBAL: LEGORACERS2 0x5619e8
const sPoint AlphabetGridGap(0.06f, 0.06f); // key spacing

// GLOBAL: LEGORACERS2 0x5303e0
static const float k_gridTopOffset = 0.08f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5303e4
static const float k_bottomRowGap = 0.1f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5303e8
static const float k_nameLetterSpacing = 0.07f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5303ec
static const float k_nameRowGap = 0.04f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5303f0
static const float k_nameLetterScale = 1.6f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5303f4
static const float k_cursorRowOffset = 0.04f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5303f8
static const float k_cursorScale = 1.8f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5619f0
float BottomRowOffset1X = AlphabetGridGap.m_X * 3.0f; // offsets of the second and third button
// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5619f4
float BottomRowOffset2X = AlphabetGridGap.m_X * 1.25f;

// GLOBAL: LEGORACERS2 0x5619e0
const sPoint BottomRowSpaceBarSize(0.25f, 1.0f / 24.0f); // size of the first button
// GLOBAL: LEGORACERS2 0x5619f8
const sPoint BottomRowButtonSize(1.0f / 16.0f, 1.0f / 12.0f); // size of the other two

// Menu text description with the menu code's default order (color, flags, scale, speed, viewport,
// clip rectangle) in an inline constructor: field stores inside an inline do not take user symbol
// ids, which keeps the later `pos` additions' operand order (0x424430; the field-by-field form
// flips them, sTextStringProps's order loses the zero register for the clip temporary).
struct sNameTextDesc : sTextStringProps {
	sNameTextDesc()
	{
		Colour = 0xffffffff;
		TextFlags = 0;
		Scale = 1.0f;
		WorkTime = 0;
		OverlayCamera = tOverlayCameraFull;
		ClipWindow[0] = sPoint(0.0f, 0.0f);
		ClipWindow[1] = sPoint(1.0f, 1.0f);
	}
};

// FUNCTION: LEGORACERS2 0x4243b0
cNameEntry::cNameEntry()
    : cMenuItem(-1), m_Mouse(-1.0f, -1.0f), m_HoverRow(-1), m_HoverCol(-1), m_LastKey(-1), m_Max(8)
{
	int i;
	for (i = 0; i < 5; i++) {
		for (int j = 0; j < 10; j++) {
			m_Keys[i][j] = 0;
		}
	}
	for (i = 0; i < 3; i++) {
		m_Sprites[i] = 0;
	}
	for (i = 0; i < c_most; i++) {
		m_NameText[i] = 0;
		m_CursorText[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cNameEntry::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cNameEntry::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x424430
void cNameEntry::Begin(int p_id, const sPoint& p_pos, wchar_t* p_name, int p_wrap, int p_max)
{
	// pos at function scope (the description's clip temporaries then share the letter cursor's slot,
	// not pos's) and the row loop addressing through `index` (one induction variable for the keys and
	// the exit test, no down-counter) reproduce the original frame.
	sPoint pos;
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	m_Max = p_max; // PLUS
	const float spacing = p_max > 8 ? 0.058f : k_nameLetterSpacing;
	const float smaller = spacing / k_nameLetterSpacing;

	sNameTextDesc desc;
	desc.m_font = pFont;
	desc.Layer = 9;

	int i;
	int j;			// also the letters-per-row count below: the original shares one variable
	for (i = 0; i < m_Max; i++) {
		m_NameText[i] = gOverlayManager.GetTextString(desc, -1);
		m_CursorText[i] = gOverlayManager.GetTextString(desc, -1);
	}
	for (i = 0; i < 5; i++) {
		for (j = 0; j < 10; j++) {
			m_Keys[i][j] = gOverlayManager.GetTextString(desc, -1);
		}
	}

	wchar_t* letters;
	cLocalisationStringsManager* loc = gOverlayManager.pLocalisationManager;
	if (loc->GetString(0xb5, letters) != 0) {
		const wchar_t* end = letters;
		while (*end != 0) {
			end++;
		}
		int length = end - letters;
		int rows = (length + 9) / 10;
		m_Rows = rows;
		j = length / rows;
		i = j & 1;		// i reused as the odd-row flag
		int acc = 0;
		int row;
		int remainder = length - rows * j;
		float startX = p_pos.m_X - 4.5f * AlphabetGridGap.m_X;
		pos.m_Y = k_gridTopOffset + p_pos.m_Y;
		int skip = (10 - j) >> 1;
		const wchar_t* letter = letters;

		for (row = 0; row < 4; row++) {
			pos.m_X = startX;
			if (i) {
				pos.m_X = AlphabetGridGap.m_X * 0.5f + startX;
			}
			length = 0;		// length reused as this row's letter count
			if (row < m_Rows) {
				length = j;
				acc += remainder;
				if (acc >= m_Rows) {
					length = j + 1;
					acc -= m_Rows;
					pos.m_X = pos.m_X - AlphabetGridGap.m_X * 0.5f;
				}
			}
			for (int col = 0; col < 10; col++) {
				if (col >= skip && col < skip + length) {
					wchar_t text[2];
					text[0] = *letter;
					m_Grid[row][col] = text[0];
					letter++;
					text[1] = 0;
					m_Keys[row][col]->SetPosition(pos, -1);
					m_Keys[row][col]->SetText(text, 1, 0);
				}
				else {
					m_Grid[row][col] = 0;
					m_Keys[row][col]->SetText(-1, 0, 0);
				}
				pos.m_X = pos.m_X + AlphabetGridGap.m_X;
			}
			if (row < m_Rows - 1) {
				pos.m_Y = pos.m_Y + AlphabetGridGap.m_Y;
			}
		}

		pos.m_Y = pos.m_Y + AlphabetGridGap.m_Y;
		pos.m_X = startX;
		for (int digit = 0; digit < 10; digit++) {
			m_Grid[m_Rows][digit] = digit + 0x30;
			wchar_t text[2];
			text[0] = m_Grid[m_Rows][digit];
			text[1] = 0;
			m_Keys[m_Rows][digit]->SetPosition(pos, -1);
			m_Keys[m_Rows][digit]->SetText(text, 1, 0);
			pos.m_X = pos.m_X + AlphabetGridGap.m_X;
		}

		cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
		sOverlayProps spriteDesc;
		spriteDesc.OverlayFlags = tOverlayFlagCentred;
		spriteDesc.Transparency = tAdditiveAlphaOptimised;
		for (i = 0; i < 3; i++) {
			cOverlay* sprite = gOverlayManager.GetOverlay(spriteDesc);
			m_Sprites[i] = sprite;
			sprite->SetTextureRect(*table->GetTextureRect(0xaf + i));
			m_Sprites[i]->SetLayer(9);
			m_Sprites[i]->SetVisibility(1);
			if (i == tNameEntryButtonOk) {
				m_Sprites[tNameEntryButtonOk]->SetAlpha(0x7f);
			}
		}

		pos.m_X = p_pos.m_X;
		pos.m_Y = pos.m_Y + k_bottomRowGap;
		m_Sprites[tNameEntryButtonSpace]->SetPosition(pos);
		m_Sprites[tNameEntryButtonSpace]->SetSize(BottomRowSpaceBarSize);
		pos.m_X = pos.m_X + BottomRowOffset1X;
		m_Sprites[tNameEntryButtonBackspace]->SetPosition(pos);
		m_Sprites[tNameEntryButtonBackspace]->SetSize(BottomRowButtonSize);
		pos.m_X = pos.m_X + BottomRowOffset2X;
		m_Sprites[tNameEntryButtonOk]->SetPosition(pos);
		m_Sprites[tNameEntryButtonOk]->SetSize(BottomRowButtonSize);

		m_Len = 0;
		wchar_t* dest = m_Name;
		const wchar_t* src = p_name;
		do {
			*dest = *src;
			m_Len++;
			dest++;
		} while (*src++ != 0);
		m_Len--;

		float rowX = p_pos.m_X - spacing * (0.5f * (float) (m_Max - 1));
		pos.m_X = rowX;
		pos.m_Y = pos.m_Y + k_nameRowGap;
		wchar_t text[2];
		text[1] = 0;
		for (i = 0; i < m_Max; i++) {
			if (i < m_Len) {
				text[0] = m_Name[i];
			}
			else {
				text[0] = 0;
			}
			m_NameText[i]->SetText(text, 1, 0);
			m_NameText[i]->SetScale(k_nameLetterScale * smaller);
			m_NameText[i]->SetPosition(pos, -1);
			pos.m_X = pos.m_X + spacing;
		}

		pos.m_Y = pos.m_Y + k_cursorRowOffset;
		pos.m_X = rowX;
		for (i = 0; i < m_Max; i++) {
			m_CursorText[i]->SetText((unsigned char*) "-", 1, 0);
			m_CursorText[i]->SetScale(k_cursorScale * smaller);
			m_CursorText[i]->SetPosition(pos, -1);
			pos.m_X = pos.m_X + spacing;
		}

		m_Row = 5;
		m_Col = tNameEntryButtonOk;
		if (m_Max > 8 && m_Len == 0) { // PLUS: a new name: at its first letter
			m_Row = 0;
			for (m_Col = 0; m_Col < 9 && m_Grid[0][m_Col] == 0; m_Col++) {
			}
		}
		m_Done = 0;
		HighlightActiveChars(1);
		HighlightUnderString(1);
		cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
		if (cursor != 0 && cursor->m_Active != 0) {
			cursor->GetCursorPosition(m_Mouse);
			GetMouseActiveChar(m_HoverRow, m_HoverCol, cursor);
		}
		FindMenuItemBounds();
	}
}

// FUNCTION: LEGORACERS2 0x424b10
void cNameEntry::End()
{
	cOverlay** sprite = &m_Sprites[2];
	int i;
	for (i = 0; i < 3; i++, sprite--) {
		if (*sprite != 0) {
			(*sprite)->Free();
			*sprite = 0;
		}
	}

	cTextString** key = &m_Keys[4][9];
	for (i = 0; i < 5; i++) {
		for (int j = 0; j < 10; j++, key--) {
			if (*key != 0) {
				(*key)->Free();
				*key = 0;
			}
		}
	}

	for (i = c_most - 1; i >= 0; i--) {
		if (m_CursorText[i] != 0) {
			m_CursorText[i]->Free();
			m_CursorText[i] = 0;
		}
		if (m_NameText[i] != 0) {
			m_NameText[i]->Free();
			m_NameText[i] = 0;
		}
	}

	cMenuItem::End();
}

// FUNCTION: LEGORACERS2 0x424bb0
void cNameEntry::AddNameChar(int p_row, int p_col)
{
	AddNameChar(p_row == 5 ? (wchar_t) 0x20 : m_Grid[p_row][p_col]); // PLUS: the character's own function
}

void cNameEntry::AddNameChar(wchar_t ch)
{
	HighlightUnderString(0);
	m_Name[m_Len] = ch;
	m_Name[m_Len + 1] = 0;
	wchar_t text[2];
	text[0] = ch;
	text[1] = 0;
	m_NameText[m_Len]->SetText(text, 9, 0);
	m_Len++;
	HighlightUnderString(1);
}

// FUNCTION: LEGORACERS2 0x424c40
void cNameEntry::DeleteNameChar()
{
	HighlightUnderString(0);
	m_Len--;
	m_Name[m_Len] = 0;
	m_NameText[m_Len]->SetText(-1, 0, 0);
	HighlightUnderString(1);
}

// PLUS: like CheckForKeyboardTyping, but whatever the layout of the keyboard and however fast. Then OK is selected, so that ENTER ends it.
void cNameEntry::Typed(wchar_t p_char)
{
	if (!Active || m_Done || (p_char == '\b' ? m_Len == 0 : m_Len >= m_Max)) {
		return;
	}
	if (p_char == '\b') {
		DeleteNameChar();
	}
	else {
		AddNameChar(p_char);
	}
	HighlightActiveChars(0);
	m_Row = 5;
	m_Col = m_Len ? tNameEntryButtonOk : tNameEntryButtonBackspace;
	HighlightActiveChars(1);
}

// FUNCTION: LEGORACERS2 0x424c80
void cNameEntry::HighlightActiveChars(int p_on)
{
	cBGRA colour(0xffffffffu);
	if (p_on != 0) {
		if ((~gTheGameManager.pMenuManager->ActivePlayers & 1) == 0) {
			colour = NiceRedColour;
		}
		else {
			colour = NiceBlueColour;
		}
	}

	if (m_Row == 5) {
		cOverlay* sprite = m_Sprites[m_Col];
		if (m_Col == tNameEntryButtonOk) {
			sprite->SetAlpha((p_on != 0) ? 0xff : 0x7f);
			return;
		}
		sprite->SetColour(colour);
		return;
	}
	m_Keys[m_Row][m_Col]->SetColour(colour);
}

// FUNCTION: LEGORACERS2 0x424d10
void cNameEntry::HighlightUnderString(int p_on)
{
	cBGRA colour(0xffffffffu);
	if (p_on != 0) {
		if ((~gTheGameManager.pMenuManager->ActivePlayers & 1) == 0) {
			colour = NiceRedColour;
		}
		else {
			colour = NiceBlueColour;
		}
	}

	if (m_Len < m_Max) {
		m_CursorText[m_Len]->SetColour(colour);
	}
}

// FUNCTION: LEGORACERS2 0x424d70
int cNameEntry::Update(int& p_out, const sEdgeControlData& p_input)
{
	p_out = -1;
	int row = m_Row;
	int click = 0;
	int col = m_Col;
	cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
	int rightClick = 0;
	if (cursor != 0 && cursor->m_Active != 0) {
		if (cursor->EdgeButtons & 1) {
			click = 1;
		}
		if (cursor->EdgeButtons & 2) {
			rightClick = 1;
		}
		GetMouseActiveChar(m_HoverRow, m_HoverCol, cursor);
		if (m_HoverRow != -1 && m_HoverCol != -1) {
			cursor->SetCursorActive(1);
		}
		sPoint mouse;
		cursor->GetCursorPosition(mouse);
		if (AbsBits(m_Mouse.m_X - mouse.m_X) > 0.0001f || AbsBits(m_Mouse.m_Y - mouse.m_Y) > 0.0001f || click != 0) {
			if (m_HoverRow != -1 && m_HoverCol != -1) {
				row = m_HoverRow;
				col = m_HoverCol;
				if (row != m_Row || col != m_Col) {
					HighlightActiveChars(0);
					m_Row = row;
					m_Col = col;
					HighlightActiveChars(1);
					p_out = 3;
				}
			}
			m_Mouse.m_X = mouse.m_X;
			m_Mouse.m_Y = mouse.m_Y;
		}
	}

	unsigned int stick = p_input.EdgeAxesBits;
	if (stick & 0xc) {
		row += (stick & 4) ? -1 : 1;
		if (row < 0) {
			row = (Wrap != 0) ? 5 : 0;
		}
		else if (row > m_Rows) {
			if (m_Row == 5) {
				if (row < 5) {
					row = m_Rows;
				}
				else {
					row = (Wrap != 0) ? 0 : 5;
				}
			}
			else {
				row = 5;
			}
		}

		if (row != m_Row) {
			if (row == 5) {
				p_out = 3;
				col = tNameEntryButtonSpace;
			}
			else {
				if (m_Row == 5) {
					int columns[3];
					columns[0] = 4;
					columns[1] = 8;
					columns[2] = 9;
					col = columns[m_Col];
				}
				if (m_Grid[row][col] == 0) {
					int step = ((col > 5) ? -2 : 0) + 1;
					do {
						col += step;
					} while (m_Grid[row][col] == 0);
				}
				p_out = 3;
			}
		}
	}
	else if (stick & 3) {
		int step = ((stick & 1) ? -2 : 0) + 1;
		do {
			int count = 10;
			int wrap = Wrap;
			if (row == 5) {
				count = 3;
				if (m_Len == 0) {
					wrap = 0;
					count = 2;
				}
			}
			col += step;
			if (col < 0) {
				if (wrap != 0) {
					col = count - 1;
				}
				else {
					col = m_Col;
				}
			}
			else if (col > count - 1) {
				if (wrap != 0) {
					col = 0;
				}
				else {
					col = m_Col;
				}
			}
		} while (row != 5 && m_Grid[row][col] == 0);

		if (col != m_Col) {
			p_out = 3;
		}
	}
	else {
		unsigned int pressed = p_input.EdgeButtons;
		if ((pressed & 1) == 0 && (click == 0 || m_HoverRow != m_Row || m_HoverCol != m_Col)) {
			if ((pressed & 0x202) != 0 || rightClick != 0) {
				p_out = 1;
				return 1;
			}
			if (m_Max == 8) { // PLUS: else Typed()
				CheckForKeyboardTyping(p_out, row, col);
			}
		}
		else {
			int typed = 0;
			if (m_Row == 5) {
				switch (m_Col) {
				case tNameEntryButtonBackspace:
					if (m_Len != 0) {
						DeleteNameChar();
						p_out = 1;
					}
					else {
						p_out = 2;
					}
					break;
				case tNameEntryButtonOk:
					if (m_Len != 0) {
						m_Done = 1;
						p_out = 0;
					}
					else {
						p_out = 2;
					}
					break;
				default:
					typed = 1;
					break;
				}
			}
			else {
				typed = 1;
			}

			if (typed) {
				p_out = 0;
				AddNameChar(m_Row, m_Col);
				if (m_Len >= m_Max) {
					row = 5;
					col = tNameEntryButtonOk;
				}
			}
		}
	}

	if (p_out != -1) {
		if (m_Len < m_Max || (row == 5 && col != tNameEntryButtonSpace)) {
			HighlightActiveChars(0);
			m_Row = row;
			m_Col = col;
			HighlightActiveChars(1);
		}
		else {
			p_out = 2;
		}
	}

	return (m_Done != 0) ? 2 : 0;
}

// FUNCTION: LEGORACERS2 0x4251e0
void cNameEntry::CheckForKeyboardTyping(int& p_out, int& p_row, int& p_col)
{
	cInputDevice* pad = gpInputSystem->GetNextDevice(0, tKeyboard);
	if (pad == 0) {
		return;
	}

	int key = -1;
	for (int i = 0; i < 0x100; i++) {
		if (pad->IsButtonDown(i)) {
			key = i;
			break;
		}
	}

	if (key < 0) {
		m_LastKey = -1;
		return;
	}

	if (key == m_LastKey) {
		return;
	}

	m_LastKey = key;
	if (key == 0xe) {
		if (m_Len > 0) {
			p_out = 0;
			DeleteNameChar();
			if (m_Len == 0) {
				p_row = 5;
				p_col = tNameEntryButtonBackspace;
				return;
			}
			p_row = 5;
			p_col = tNameEntryButtonOk;
			return;
		}
		p_out = 2;
		return;
	}

	int digit = -1;
	switch (key) {
	case 0x39:
		digit = 10;
		break;
	case 0x47:
		digit = 7;
		break;
	case 0x48:
		digit = 8;
		break;
	case 0x49:
		digit = 9;
		break;
	case 0x4b:
		digit = 4;
		break;
	case 0x4c:
		digit = 5;
		break;
	case 0x4d:
		digit = 6;
		break;
	case 0x4f:
		digit = 1;
		break;
	case 0x50:
		digit = 2;
		break;
	case 0x51:
		digit = 3;
		break;
	case 0x52:
		digit = 0;
		break;
	}

	int row;
	// col starts as a copy of the digit: the copy sits in the switch's join block, so c2 does not
	// thread the case constants past the digit tests (the original's `mov eax,K; jmp join`).
	int col = digit;
	if (digit != -1) {
		if (digit == 10) {
			row = 5;
			col = tNameEntryButtonSpace;
		}
		else {
			row = m_Rows;
		}
	}
	else {
		sMapping pair;
		pair.Kind = 0;
		pair.Value = key;
		const wchar_t* text = cControllerConfig::GetUnicodeStringFromMapping(tKeyboard, pair);
		if (text == 0) {
			return;
		}
		wchar_t ch = text[0];
		if (ch == 0) {
			return;
		}
		if (text[1] != 0) {
			return;
		}

		int shift = 0;
		if (ch <= 0xff) {
			unsigned char b = (unsigned char) ch;
			if ((b >= 0x61 && b <= 0x7a) || (b >= 0xe0 && b <= 0xff)) {
				shift = -0x20;
			}
		}

		ch += shift;
		// A do-while behind its own entry test (not a for loop): the original's row loop ends
		// `cmp; jg exit; jmp top` (a for loop, a top-tested for (;;) or a while loop end in `jle top`).
		int found = 0;
		int r = 0;
		if (m_Rows >= 0) {
			do {
				for (col = 0; col < 10; col++) {
					if (m_Grid[r][col] == ch) {
						row = r;
						found = 1;
						break;
					}
				}
			} while (!found && ++r <= m_Rows);
		}
		if (!found) {
			return;
		}
	}

	if (row < 0 || col < 0) {
		return;
	}

	if (m_Len < m_Max) {
		p_out = 0;
		AddNameChar(row, col);
		p_row = 5;
		p_col = tNameEntryButtonOk;
		return;
	}
	p_out = 2;
}

// FUNCTION: LEGORACERS2 0x425460
wchar_t* cNameEntry::GetName()
{
	if (m_Done != 0) {
		return m_Name;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x425480
void cNameEntry::GetMouseActiveChar(int& p_row, int& p_col, const cMouseControl* p_cursor)
{
	p_row = -1;
	p_col = -1;
	if (m_Len < m_Max) {
		for (int row = 0; row < 5; row++) {
			for (int col = 0; col < 10; col++) {
				cTextString* text = m_Keys[row][col];
				if (text->Text[0] != 0 && p_cursor->IsCursorWithinStringBounds(text)) {
					p_row = row;
					p_col = col;
					break;
				}
			}
			if (p_row != -1) {
				break;
			}
		}
	}

	if (p_row != -1) {
		return;
	}

	for (int i = 0; i < 3; i++) {
		cOverlay* sprite = m_Sprites[i];
		if (sprite != 0) {
			if (i == tNameEntryButtonSpace) {
				if (m_Len >= m_Max) {
					continue;
				}
			}
			else if (i == tNameEntryButtonOk) {
				if (m_Len == 0) {
					continue;
				}
			}
			if (p_cursor->IsCursorWithinOverlayBounds(sprite)) {
				p_row = 5;
				p_col = i;
				return;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x425560
void cNameEntry::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	int i;
	for (i = 0; i < c_most; i++) {
		if (m_NameText[i] != 0) {
			m_NameText[i]->SetClipWindow(p_min, p_max);
		}
		if (m_CursorText[i] != 0) {
			m_CursorText[i]->SetClipWindow(p_min, p_max);
		}
	}
	for (i = 0; i < 5; i++) {
		for (int j = 0; j < 10; j++) {
			if (m_Keys[i][j] != 0) {
				m_Keys[i][j]->SetClipWindow(p_min, p_max);
			}
		}
	}
	for (i = 0; i < 3; i++) {
		if (m_Sprites[i] != 0) {
			m_Sprites[i]->SetClipWindow(p_min, p_max);
		}
	}
}

// FUNCTION: LEGORACERS2 0x425610
void cNameEntry::FindMenuItemBounds()
{
	BoundsMin = sPoint(1.0f, 1.0f);
	BoundsMax = sPoint(0.0f, 0.0f);
	MenuItemTabBoundMin = sPoint(1.0f, 1.0f);
	MenuItemTabBoundMax = sPoint(0.0f, 0.0f);

	sPoint lo;
	sPoint hi;
	for (int i = 0; i < m_Max * 2; i++) {
		cTextString* text;
		if (i < m_Max) {
			text = m_CursorText[i];
		}
		else {
			text = m_NameText[i - m_Max];
		}
		if (text->Text[0] != 0) {
			text->GetStringBounds(lo, hi);
			if (lo.m_X < BoundsMin.m_X) {
				BoundsMin.m_X = lo.m_X;
			}
			if (lo.m_Y < BoundsMin.m_Y) {
				BoundsMin.m_Y = lo.m_Y;
			}
			if (hi.m_X > BoundsMax.m_X) {
				BoundsMax.m_X = hi.m_X;
			}
			if (hi.m_Y > BoundsMax.m_Y) {
				BoundsMax.m_Y = hi.m_Y;
			}
		}
	}

	for (int row = 0; row < 5; row++) {
		for (int col = 0; col < 10; col++) {
			if (m_Keys[row][col]->Text[0] != 0) {
				m_Keys[row][col]->GetStringBounds(lo, hi);
				if (lo.m_X < BoundsMin.m_X) {
					BoundsMin.m_X = lo.m_X;
				}
				if (lo.m_Y < BoundsMin.m_Y) {
					BoundsMin.m_Y = lo.m_Y;
				}
				if (hi.m_X > BoundsMax.m_X) {
					BoundsMax.m_X = hi.m_X;
				}
				if (hi.m_Y > BoundsMax.m_Y) {
					BoundsMax.m_Y = hi.m_Y;
				}
			}
		}
	}

	for (int k = 0; k < 3; k++) {
		if (m_Sprites[k] != 0) {
			m_Sprites[k]->GetOverlayBounds(lo, hi);
			if (lo.m_X < BoundsMin.m_X) {
				BoundsMin.m_X = lo.m_X;
			}
			if (lo.m_Y < BoundsMin.m_Y) {
				BoundsMin.m_Y = lo.m_Y;
			}
			if (hi.m_X > BoundsMax.m_X) {
				BoundsMax.m_X = hi.m_X;
			}
			if (hi.m_Y > BoundsMax.m_Y) {
				BoundsMax.m_Y = hi.m_Y;
			}
		}
	}
}
