#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/League Tracks.h"
#include "Game Code/Front End/Menu.h"

#include "Engine/Core/maths.h"
#include "Engine/Render/Overlay.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Terrain/Terrain.h"

// 0x416b00 (jmp thunk) / 0x416b10: dynamic initialiser of this unit's TWOPI (0x56... from
// maths.h). Not annotated.

// The width template (" 99") measured to size the value column.
// GLOBAL: LEGORACERS2 0x53ec84
char g_menuWidthText[] = " 99";

// Distance between two rows.
// GLOBAL: LEGORACERS2 0x52fb2c
const float g_menuRowStep = 0.025f;

// Scale of the row texts.
// GLOBAL: LEGORACERS2 0x52fb30
const float g_menuTextScale = 0.4f;

// Placeholder label for a league row with no race (read-only data, so it sits with the constants above).
// GLOBAL: LEGORACERS2 0x52fb34
const char EmptyTrackName[16] = "-------";

// FUNCTION: LEGORACERS2 0x416b20
cLeagueTracks::cLeagueTracks()
	: cMenuBase(-1), m_Active(0), m_Selected(-1), m_pTitle(0), m_Mouse(-1.0f, -1.0f), m_Hover(-1)
{
	for (int i = 0; i < 10; i++) {
		m_Labels[i] = 0;
		m_Values[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cLeagueTracks::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLeagueTracks::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x416b90
void cLeagueTracks::Begin(int p_a, const sPoint& p_pos, int p_b)
{
	cMenuItem::Begin();
	Id = p_a;
	Wrap = p_b;
	m_Selected = -1;
	m_Pos = p_pos;
	int i;
	sTextStringProps desc;
	desc.m_font = pFont;
	m_pTitle = gOverlayManager.GetTextString(desc, -1);
	m_ValueWidth = 0;
	m_TitleWidth = 0;
	if (m_pTitle) {
		m_ValueWidth = gTheGameManager.pMenuManager->GetMaxTrackNameWidth(-1, m_pTitle);
		m_ValueWidth = m_ValueWidth * g_menuTextScale;
		m_pTitle->SetText((unsigned char*) g_menuWidthText, 4, 0);
		m_TitleWidth = m_pTitle->StringWidth;
		m_TitleWidth = m_TitleWidth * g_menuTextScale;
		m_pTitle->Free();
	}
	desc.Layer = 9;
	for (i = 0; i < 10; i++) {
		m_Labels[i] = gOverlayManager.GetTextString(desc, -1);
		m_Values[i] = gOverlayManager.GetTextString(desc, -1);
	}
	float halfName = m_TitleWidth * 0.5f;
	sPoint left = p_pos;
	left.m_X = left.m_X - halfName;
	sPoint right = left;
	right.m_X = m_ValueWidth * 0.5f + right.m_X;
	for (i = 0; i < 10; i++) {
		m_Labels[i]->SetPosition(left, -1);
		m_Values[i]->SetPosition(right, -1);
		left.m_Y = g_menuRowStep + left.m_Y;
		right.m_Y = left.m_Y;
	}
	SetTrackStrings();
	cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
	if (cursor && cursor->m_Active) {
		cursor->GetCursorPosition(m_Mouse);
		GetMouseActiveOption(m_Hover, cursor);
	}
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x416da0
void cLeagueTracks::End()
{
	for (int i = 9; i >= 0; i--) {
		if (m_Values[i]) {
			m_Values[i]->Free();
			m_Values[i] = 0;
		}
		if (m_Labels[i]) {
			m_Labels[i]->Free();
			m_Labels[i] = 0;
		}
	}
	cMenuBase::End();
}

// FUNCTION: LEGORACERS2 0x416df0
int cLeagueTracks::Update(int& p_out, const sMenuInput& p_input)
{
	p_out = -1;
	int active = m_Active;
	int pressed;
	int result;
	result = 0;
	if (m_ControlsActive != 0) {
		if (p_input.EdgeButtons == 0) {
			m_ControlsActive = 0;
		}
		else {
			active = 0;
		}
	}
	int sel = m_Selected;
	if (active != 0) {
		int rows = gpRaceData->NumLeagueRaces;
		if (p_input.EdgeAxesBits & 4) {
			sel = sel - 1;
		}
		else if (p_input.EdgeAxesBits & 8) {
			sel = sel + 1;
		}
		pressed = 0;
		cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
		if (cursor && cursor->m_Active) {
			if (cursor->EdgeButtons & 1) {
				pressed = 1;
			}
			GetMouseActiveOption(m_Hover, cursor);
			if (m_Hover != -1) {
				cursor->SetCursorActive(1);
			}
			sPoint pos;
			cursor->GetCursorPosition(pos);
			if (AbsBits(m_Mouse.m_X - pos.m_X) > 0.0001f || AbsBits(m_Mouse.m_Y - pos.m_Y) > 0.0001f) {
				if (m_Hover != -1) {
					sel = m_Hover;
				}
				m_Mouse.m_X = pos.m_X;
				m_Mouse.m_Y = pos.m_Y;
			}
			if (pressed && m_Hover != -1) {
				sel = m_Hover;
			}
		}
		if (sel < 0) {
			if (Wrap == 0) {
				sel = 0;
			}
			else {
				sel = rows - 1;
			}
		}
		else if (sel >= rows) {
			if (Wrap != 0) {
				sel = 0;
			}
			else {
				sel = rows - 1;
			}
		}
		if ((p_input.EdgeButtons & 1) != 0 || (pressed && m_Hover == sel)) {
			SetControlsActive(0);
			result = 2;
			p_out = 0;
		}
		else if ((p_input.EdgeButtons & 0x202) != 0) {
			SetControlsActive(0);
			sel = -1;
			p_out = 1;
		}
	}
	if (sel != m_Selected) {
		m_Selected = sel;
		if (sel != -1) {
			p_out = 3;
		}
		SetTrackStrings();
		return result;
	}
	if (m_Active != 0) {
		return result;
	}
	SetTrackStrings();
	return result;
}

// FUNCTION: LEGORACERS2 0x416fe0
void cLeagueTracks::SetControlsActive(int p_active)
{
	m_Active = p_active;
	if (p_active) {
		m_Selected = 0;
		SetTrackStrings();
		m_ControlsActive = 1;
	}
}

// Writes a space and two digits.
inline char* FormatTwoDigits(char* p_text, int p_number)
{
	p_text[0] = ' ';
	p_text[3] = 0;
	p_text[1] = (char) ((p_number / 10) % 10) + '0';
	p_text[2] = (char) (p_number % 10) + '0';
	return p_text;
}

// FUNCTION: LEGORACERS2 0x417010
void cLeagueTracks::SetTrackStrings()
{
	int rows = gpRaceData->NumLeagueRaces;
	float halfName = m_TitleWidth * 0.5f;
	sPoint left = m_Pos;
	left.m_X = left.m_X - halfName;
	sPoint right = left;
	int selected = m_Selected;
	right.m_X = m_ValueWidth * 0.5f + right.m_X;
	if (m_Active == 0) {
		selected = -1;
	}
	for (int i = 0; i < 10; i++) {
		cTextString* label = m_Labels[i];
		cTextString* value = m_Values[i];
		if (i >= rows) {
			label->SetText((unsigned char*) EmptyTrackName, 1, 0);
			value->SetText(-1, 0, 0);
		}
		else {
			int id = gpRaceData->LeagueTrackIDs[i] - 1;
			switch (gpRaceData->LeagueWorldIDs[i]) {
			case tWorldSandyBay:
				id += 0x92;
				break;
			case tWorldArctic:
				id += 0x8d;
				break;
			case tWorldDino:
				id += 0x97;
				break;
			case tWorldMars:
				id += 0x9c;
				break;
			case tWorldXalax:
				id += 0xa1;
				break;
			default:
				id = -1;
			}
			label->SetText(id, 1, 0);
			char text[4];
			int number = gpRaceData->LeagueNumLaps[i];
			value->SetText((unsigned char*) FormatTwoDigits(text, number), 4, 0);
		}
		label->SetScale(g_menuTextScale);
		value->SetScale(g_menuTextScale);
		label->SetPosition(left, -1);
		left.m_Y = g_menuRowStep + left.m_Y;
		value->SetPosition(right, -1);
		right.m_Y = left.m_Y;
		HighlightString(i, i == selected);
	}
}

// FUNCTION: LEGORACERS2 0x417230
void cLeagueTracks::HighlightString(int p_row, int p_selected)
{
	cTextString* label = m_Labels[p_row];
	cTextString* value = m_Values[p_row];
	cBGRA color;
	int pulse = 0;
	if (p_selected) {
		color = NiceRedColour;
		pulse = 1;
	}
	else if (p_row >= gpRaceData->NumLeagueRaces) {
		cBGRA grey;
		grey.Blue = 0xff;
		grey.Alpha = 0xc8;
		grey.Red = grey.Green = grey.Blue;
		color = grey;
	}
	else {
		color = cBGRA(0xffffffff);
	}
	label->SetColour(color);
	value->SetColour(color);
	if (pulse) {
		label->Desc.TextFlags |= 0x40;
		value->Desc.TextFlags |= 0x40;
	}
	else {
		label->Desc.TextFlags &= ~0x40;
		value->Desc.TextFlags &= ~0x40;
	}
}

// FUNCTION: LEGORACERS2 0x417300
void cLeagueTracks::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuBase::SetClipWindow(p_min, p_max);
	for (int i = 0; i < 10; i++) {
		if (m_Labels[i]) {
			m_Labels[i]->SetClipWindow(p_min, p_max);
		}
		if (m_Values[i]) {
			m_Values[i]->SetClipWindow(p_min, p_max);
		}
	}
}

// FUNCTION: LEGORACERS2 0x417350
void cLeagueTracks::FindMenuItemBounds()
{
	BoundsMin = sPoint(1.0f, 1.0f);
	BoundsMax = sPoint(0.0f, 0.0f);
	for (int i = 0; i < 10; i++) {
		if (m_Labels[i]->Text[0] != 0) {
			sPoint min;
			sPoint max;
			m_Labels[i]->GetStringBounds(min, max);
			if (min.m_Y < BoundsMin.m_Y) {
				BoundsMin.m_Y = min.m_Y;
			}
			if (max.m_Y > BoundsMax.m_Y) {
				BoundsMax.m_Y = max.m_Y;
			}
		}
	}
	float half = (m_TitleWidth + m_ValueWidth) * 0.5f;
	BoundsMin.m_X = m_Pos.m_X - half;
	BoundsMax.m_X = m_Pos.m_X + half;
}

// FUNCTION: LEGORACERS2 0x417410
void cLeagueTracks::GetMouseActiveOption(int& p_row, const cMouseControl* p_cursor)
{
	p_row = -1;
	for (int i = 0; i < 10; i++) {
		if (p_cursor->IsCursorWithinStringBounds(m_Labels[i])) {
			p_row = i;
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x417450
void cLeagueTracks::SetNewPosition(const sPoint& p_pos)
{
	if (AbsBits(m_Pos.m_X - p_pos.m_X) <= 0.0001f && AbsBits(m_Pos.m_Y - p_pos.m_Y) <= 0.0001f) {
		return;
	}
	float halfValue = m_TitleWidth * 0.5f;
	m_Pos = p_pos;
	sPoint left = p_pos;
	sPoint right = p_pos;
	left.m_X = left.m_X - halfValue;
	right.m_X = m_ValueWidth * 0.5f + right.m_X;
	for (int i = 0; i < 10; i++) {
		m_Labels[i]->SetPosition(left, -1);
		m_Values[i]->SetPosition(right, -1);
		left.m_Y = g_menuRowStep + left.m_Y;
		right.m_Y = left.m_Y;
	}
	SetTrackStrings();
	FindMenuItemBounds();
}
