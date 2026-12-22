#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Menu Items.h"
#include "Game Code/Front End/Menu.h"

#include "Game Code/Game Control/Game View.h"
#include "Game Code/Overlay/HUD Widget.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Misc.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Front End/Secondaries.h"

#include <math.h>

#include <stdio.h>

// The slider delta keeps one x87 temporary in the original: the macro's
// outer layer is that temp. A fully parenthesised ((a) - (b)) adds a second entry.
#define DIFF(a, b) (a - b)

// Compilation unit 0x4196d0 - 0x41c000: menu widgets. It starts with the maths.h 2 pi initialiser
// (0x4196d0 / 0x4196e0) and holds four more compiler-generated initialisers for the vector tables
// below (0x419b70 / 0x419b80, 0x419be0 / 0x419bf0, 0x419c50 / 0x419c60, 0x41a2c0 / 0x41a2d0).
// Not annotated.

// FUNCTION: LEGORACERS2 0x4196f0
cMenuItem::cMenuItem(int p_id)
	: Active(0), Id(p_id), Wrap(0), NeedsMenuBox(0), NeedsTab(0), SeparateFromMenu(0)
{
	Brackets[0] = 0;
	Brackets[1] = 0;
}

// 0x419720 cMenuItem::VTable0x04 is in-class (Menu Items.h).

// FUNCTION: LEGORACERS2 0x419730
cMenuItem::~cMenuItem()
{
}

// FUNCTION: LEGORACERS2 0x419740
void cMenuItem::Begin()
{
	Active = 1;
	NeedsMenuBox = 0;
	NeedsTab = 0;
	SeparateFromMenu = 0;
}

// FUNCTION: LEGORACERS2 0x419760
void cMenuItem::End()
{
	Id = -1;
	Active = 0;
	NeedsMenuBox = 0;
	NeedsTab = 0;
	SeparateFromMenu = 0;
}

// FUNCTION: LEGORACERS2 0x419780
void cMenuItem::SetUpArrowOverlays(const sPoint& p_pos, float p_width, int p_layer, float p_scale)
{
	if (p_layer == -1) {
		p_layer = 9;
	}
	p_width = p_width + 0.03f;
	cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;

	sOverlayProps desc;
	float scaleX = p_scale;
	float scaleY = p_scale;
	sPoint size;
	size.m_X = scaleX * (15.0f / 512.0f);
	size.m_Y = scaleY * (19.0f / 384.0f);
	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	desc.OverlayFlags = tOverlayFlagCentred;
	desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] = sPoint(0.0f, 0.0f);

	int i = 0;
	do {
		cOverlay* sprite = gOverlayManager.GetOverlay(desc);
		Brackets[i] = sprite;
		sPoint pos = p_pos;
		if (!i) {
			pos.m_X = pos.m_X - p_width;
		}
		else {
			pos.m_X = pos.m_X + p_width;
		}
		sprite->SetPosition(pos);
		sprite->SetSize(size);
		sprite->SetTextureRect(*table->FUN_inline_Entry(0xa8 + i));
		sprite->SetLayer(p_layer);
		sprite->SetVisibility(1);
		i++;
	} while (i < 2);
}

// FUNCTION: LEGORACERS2 0x419910
void cMenuItem::RemoveArrowOverlays()
{
	for (int i = 1; i >= 0; i--) {
		if (Brackets[i]) {
			Brackets[i]->Free();
			Brackets[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x419940
int cMenuItem::UpdateArrows(const sEdgeControlData& p_input, int p_axis)
{
	int i;

	for (i = 0; i < 2; i++) {
		if (!Brackets[i]) {
			return 0;
		}
	}

	int result = 0;
	unsigned int stick;
	if (p_axis) {
		stick = p_input.EdgeAxesBits;
	}
	else {
		stick = p_input.AxesBits;
	}

	if (stick & 3) {
		result = ((stick & 1) ? -2 : 0) + 1;
	}
	else {
		cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
		if (cursor && cursor->m_Active) {
			int hit = 0;
			int dir = -1;
			cOverlay** bracket = Brackets;
			do {
				if (cursor->IsCursorWithinOverlayBounds(*bracket)) {
					hit = dir;
				}
				dir += 2;
				bracket++;
			} while (dir < 3);

			if (hit) {
				cursor->SetCursorActive(1);
				unsigned int buttons;
				if (p_axis) {
					buttons = cursor->EdgeButtons;
				}
				else {
					buttons = cursor->Buttons;
				}

				if (buttons & 1) {
					result = hit;
				}
			}
		}

	}

	return result;
}

// FUNCTION: LEGORACERS2 0x419a00
void cMenuItem::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	for (int i = 0; i < 2; i++) {
		if (Brackets[i]) {
			Brackets[i]->SetClipWindow(p_min, p_max);
		}
	}
}

// FUNCTION: LEGORACERS2 0x419a30
void cMenuItem::FindMenuItemBounds()
{
	sPoint max;
	BoundsMin = sPoint(1.0f, 1.0f);
	BoundsMax = sPoint(0.0f, 0.0f);
	MenuItemTabBoundMin = sPoint(1.0f, 1.0f);
	MenuItemTabBoundMax = sPoint(0.0f, 0.0f);

	cOverlay** bracket = Brackets;
	for (int i = 0; i < 2; i++, bracket++) {
		cOverlay* sprite = *bracket;
		if (sprite) {
			sPoint pos;
			pos = sprite->GetPosition();
			sPoint size;
			sprite->GetSize(size);
			max = pos;
			max += size;
			if (pos.m_X < BoundsMin.m_X) {
				BoundsMin.m_X = pos.m_X;
			}
			if (pos.m_Y < BoundsMin.m_Y) {
				BoundsMin.m_Y = pos.m_Y;
			}
			if (max.m_X > BoundsMax.m_X) {
				BoundsMax.m_X = max.m_X;
			}
			if (max.m_Y > BoundsMax.m_Y) {
				BoundsMax.m_Y = max.m_Y;
			}
		}
	}
}

// GLOBAL: LEGORACERS2 0x5611e8
const sPoint DialOverlayPositions[4] = {
	sPoint(0.0f, 0.0f),
	sPoint(0.0f, -25.0f / 384.0f),
	sPoint(-0.08594f, -0.1149f),
	sPoint(0.08594f, -0.1149f),
};

// GLOBAL: LEGORACERS2 0x561218
const sPoint DialOverlaySizes[4] = {
	sPoint(1.0f / 4.0f, 1.0f / 3.0f),
	sPoint(1.0f / 32.0f, 1.0f / 24.0f),
	sPoint(1.0f / 16.0f, 1.0f / 12.0f),
	sPoint(1.0f / 16.0f, 1.0f / 12.0f),
};

// GLOBAL: LEGORACERS2 0x5611e0
const sPoint DialStringPosition(0.0f, 0.127f);

// FUNCTION: LEGORACERS2 0x419c80
cDial::cDial() : cMenuItem(-1)
{
	m_Value = 0;
	m_Step = 0;
	m_pText = 0;
	m_Sprites[0] = 0;
	m_Sprites[1] = 0;
	m_Sprites[2] = 0;
	m_Sprites[3] = 0;
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cDial::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cDial::ShutDown()
{
}

static inline float VolWidth(cTextString* p_text)
{
	return p_text->StringWidth;
}

// The sprite table (a cGameManager member, read through an inline accessor).
static inline cOverlayTextureManager* SpriteTable()
{
	return gTheGameManager.pOverlayTextureManager;
}

// Creates the volume slider: the label, the four sprites of the bar (bar, knob and the end markers)
// and the brackets.
// FUNCTION: LEGORACERS2 0x419cb0
void cDial::Begin(int p_id, const sPoint& p_pos, float p_value, int p_flags, float p_step)
{
	cMenuItem::Begin();
	if (p_step <= 0.0f) {
		const float DefaultStep = 1.0f / 31.0f;
		p_step = DefaultStep;
	}
	Id = p_id;
	m_Value = p_value;
	m_Step = p_step;
	m_Flags = p_flags;
	m_Pos = p_pos;
	float half = DialOverlaySizes[0].m_Y * 0.5f;
	m_Pos.m_Y = half + m_Pos.m_Y;

	sTextStringProps textDesc;
	textDesc.Colour = 0xffffffff;
	textDesc.TextFlags = 0;
	textDesc.Scale = 1.0f;
	textDesc.WorkTime = 0;
	textDesc.OverlayCamera = tOverlayCameraFull;
	textDesc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	textDesc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	textDesc.m_font = pFont;
	textDesc.Layer = 9;
	m_pText = gOverlayManager.GetTextString(textDesc, -1);
	m_pText->SetText(0x1a, 1, 0);
	sPoint textPos = m_Pos;
	textPos += DialStringPosition;
	m_pText->SetPosition(textPos, -1);

	sOverlayProps desc;
	desc.Layer = 9;
	desc.OverlayFlags = tOverlayFlagCentred;
	cOverlayTextureManager* table = SpriteTable();
	int i = 0;
	do {
		m_Sprites[i] = gOverlayManager.GetOverlay(desc);
		sPoint pos;
		pos = m_Pos;
		pos += DialOverlayPositions[i];
		m_Sprites[i]->SetPosition(pos);
		m_Sprites[i]->SetSize(DialOverlaySizes[i]);
		m_Sprites[i]->SetTextureRect(*table->FUN_inline_Entry(0xa4 + i));
		m_Sprites[i]->SetVisibility(1);
		i++;
	} while (i < 4);
	m_Sprites[1]->SetLayer(10);
	SetDotPosition();
	sPoint bracketPos;
	bracketPos = m_Pos;
	bracketPos.m_Y += 0.145f;
	SetUpArrowOverlays(bracketPos, VolWidth(m_pText) * 0.5f, -1, 1.0f);
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x419fa0
void cDial::End()
{
	RemoveArrowOverlays();
	if (m_pText) {
		m_pText->Free();
		m_pText = 0;
	}
	cOverlay** sprite = m_Sprites;
	int i = 4;
	do {
		if (*sprite) {
			(*sprite)->Free();
			*sprite = 0;
		}
		sprite++;
		i--;
	} while (i);
	cMenuItem::End();
}

// FUNCTION: LEGORACERS2 0x419ff0
int cDial::Update(int& p_changed, const sEdgeControlData& p_input)
{
	p_changed = -1;
	float old = m_Value;
	int dir = UpdateArrows(p_input, 0);
	if (dir) {
		m_Value = (float) dir * m_Step + m_Value;
	}
	if (m_Value < 0.0f) {
		m_Value = 0.0f;
	}
	else if (m_Value > 1.0f) {
		m_Value = 1.0f;
	}
	if (m_Value != old) {
		SetDotPosition();
		if (m_Flags & 1) {
			cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1); // PORT: by name, not by slot number
			sound->CdSetVol(m_Value, m_Value);
		}
		if (m_Flags & 2) {
			cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1); // PORT: by name, not by slot number
			sound->MasterSetVolume(m_Value, m_Value);
		}
		p_changed = 3;
	}
	return 0;
}

// GLOBAL: LEGORACERS2 0x5301e8
const float c_volumeAngleStart = 0.7854f;

// GLOBAL: LEGORACERS2 0x5301ec
const float c_volumeAngleEnd = -0.7854f;

// FUNCTION: LEGORACERS2 0x41a0c0
void cDial::SetDotPosition()
{
	sPoint pos;
	pos.m_X = sinf((c_volumeAngleEnd - c_volumeAngleStart) * m_Value + c_volumeAngleStart) * DialOverlayPositions[1].m_Y * 0.75f;
	pos.m_Y = cosf((c_volumeAngleEnd - c_volumeAngleStart) * m_Value + c_volumeAngleStart) * DialOverlayPositions[1].m_Y;
	pos += m_Pos;
	m_Sprites[1]->SetPosition(pos);
}

// FUNCTION: LEGORACERS2 0x41a120
void cDial::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	if (m_pText) {
		m_pText->SetClipWindow(p_min, p_max);
	}
	cOverlay** sprite = m_Sprites;
	int i = 4;
	do {
		if (*sprite) {
			(*sprite)->SetClipWindow(p_min, p_max);
		}
		sprite++;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x41a170
void cDial::FindMenuItemBounds()
{
	cMenuItem::FindMenuItemBounds();
	cTextString* text = m_pText;
	sPoint pos;
	pos = text->Desc.Position;
	sPoint max;
	max = pos;
	sPoint size;
	size.m_X = text->StringWidth;
	max.m_X += size.m_X;
	size.m_Y = text->GetStringHeight();
	max.m_Y += size.m_Y;
	if (pos.m_X < BoundsMin.m_X) {
		BoundsMin.m_X = pos.m_X;
	}
	if (pos.m_Y < BoundsMin.m_Y) {
		BoundsMin.m_Y = pos.m_Y;
	}
	if (max.m_X > BoundsMax.m_X) {
		BoundsMax.m_X = max.m_X;
	}
	if (max.m_Y > BoundsMax.m_Y) {
		BoundsMax.m_Y = max.m_Y;
	}

	cOverlay** sprite = m_Sprites;
	for (int i = 4; i != 0; i--, sprite++) {
		sPoint pos;
		pos = (*sprite)->GetPosition();
		sPoint size;
		(*sprite)->GetSize(size);
		sPoint max;
		max = pos;
		max += size;
		if (pos.m_X < BoundsMin.m_X) {
			BoundsMin.m_X = pos.m_X;
		}
		if (pos.m_Y < BoundsMin.m_Y) {
			BoundsMin.m_Y = pos.m_Y;
		}
		if (max.m_X > BoundsMax.m_X) {
			BoundsMax.m_X = max.m_X;
		}
		if (max.m_Y > BoundsMax.m_Y) {
			BoundsMax.m_Y = max.m_Y;
		}
	}
}

// GLOBAL: LEGORACERS2 0x561208
const sPoint SliderSize(1.0f / 32.0f, 1.0f / 24.0f);

// FUNCTION: LEGORACERS2 0x41a2f0
cSlider::cSlider() : cMenuItem(-1), m_Pos(0.0f, 0.0f), m_Width(0), m_Value(0), m_Step(0), m_Shown(0), m_Dragging(0), m_pLabels(0)
{
	for (int i = 0; i < 3; i++) {
		m_Texts[i] = 0;
	}
	for (int j = 0; j < 4; j++) {
		m_Sprites[j] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cSlider::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cSlider::ShutDown()
{
}

// GLOBAL: LEGORACERS2 0x5301f0
const float c_sliderEndWidth = 0.009765625f; // width of a track end piece

// GLOBAL: LEGORACERS2 0x5301f4
const float c_sliderLabelScale = 0.35f;

// GLOBAL: LEGORACERS2 0x5301f8
const float c_sliderLabelOffset = 0.0f;

// GLOBAL: LEGORACERS2 0x5301fc
const float c_sliderSpeedDiv = 2.0f;

/// Creates the slider: the track in three pieces and the thumb (four sprites), the two end texts and
// the label text.
// FUNCTION: LEGORACERS2 0x41a340
void cSlider::Begin(int p_id, const sPoint* p_pos, float p_value, float p_step, const void* p_labels,
	int p_leftText, int p_rightText, float p_width)
{
	cMenuItem::Begin();
	Id = p_id;
	m_Value = p_value;
	m_Step = p_step;
	m_Width = p_width;
	m_Pos = *p_pos;
	m_Pos.m_X += p_width * 0.5f;
	m_Pos.m_Y += SliderSize.m_Y * 0.5f;
	m_Shown = p_value;
	m_Speed = (1.0f / c_sliderSpeedDiv) * p_step;
	m_Dragging = 0;
	m_pLabels = (char*) p_labels;

	cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
	sOverlayProps desc;
	desc.OverlayFlags = tOverlayFlagCentred;
	int i;
	for (i = 0; i < 4; i++) {
		m_Sprites[i] = gOverlayManager.GetOverlay(desc);
		// the original copies from table + 0xd60 = entry 0xab.
		m_Sprites[i]->SetTextureRect(*table->FUN_inline_Entry(0xab + i));
		m_Sprites[i]->SetLayer((i == 3) + 9);
		m_Sprites[i]->SetVisibility(1);
	}

	m_Sprites[1]->SetPosition(m_Pos);
	sPoint pos = m_Pos;
	pos.m_X = pos.m_X - (m_Width - c_sliderEndWidth) * 0.5f;
	m_Sprites[0]->SetPosition(pos);
	pos.m_X = (m_Width - c_sliderEndWidth) + pos.m_X;
	m_Sprites[2]->SetPosition(pos);
	m_Sprites[3]->SetPosition(pos);
	sPoint size(m_Width - (c_sliderEndWidth + c_sliderEndWidth), SliderSize.m_Y);
	m_Sprites[1]->SetSize(size);
	size.m_X = c_sliderEndWidth;
	m_Sprites[0]->SetSize(size);
	m_Sprites[2]->SetSize(size);
	m_Sprites[3]->SetSize(SliderSize);
	SetSliderPosition();

	sTextStringProps textDesc;
	textDesc.TextFlags = 0;
	textDesc.WorkTime = 0;
	textDesc.OverlayCamera = tOverlayCameraFull;
	textDesc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	textDesc.Colour = 0xffffffff;
	textDesc.Scale = 1.0f;
	textDesc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	textDesc.m_font = pFont;
	textDesc.Layer = 9;
	for (i = 0; i < 3; i++) {
		m_Texts[i] = gOverlayManager.GetTextString(textDesc, -1);
	}
	m_Texts[0]->SetText(p_leftText, 0, 0);
	m_Texts[0]->SetScale(c_sliderLabelScale);
	sPoint textPos = m_Pos;
	textPos.m_Y = textPos.m_Y + (SliderSize.m_Y * 0.5f + c_sliderLabelOffset);
	textPos.m_X = textPos.m_X - m_Width * 0.5f;
	m_Texts[0]->SetPosition(textPos, -1);
	m_Texts[1]->SetText(p_rightText, 2, 0);
	m_Texts[1]->SetScale(c_sliderLabelScale);
	textPos.m_X = textPos.m_X + m_Width;
	m_Texts[1]->SetPosition(textPos, -1);
	SetMessageText();
	sPoint center = m_Pos;
	SetUpArrowOverlays(center, FPROD(m_Width, 0.5f), -1, 1.0f);
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x41a760
void cSlider::End()
{
	RemoveArrowOverlays();
	cTextString** text = &m_Texts[2];
	int i = 3;
	do {
		if (*text) {
			(*text)->Free();
			*text = 0;
		}
		text--;
		i--;
	} while (i);
	cOverlay** sprite = &m_Sprites[3];
	i = 4;
	do {
		if (*sprite) {
			(*sprite)->Free();
			*sprite = 0;
		}
		sprite--;
		i--;
	} while (i);
	cMenuItem::End();
}

// FUNCTION: LEGORACERS2 0x41a7c0
void cSlider::SetSliderPosition()
{
	sPoint pos;
	pos = m_Pos;
	pos.m_X += (m_Shown - 0.5f) * (m_Width - SliderSize.m_X);
	m_Sprites[3]->SetPosition(pos);
}

// FUNCTION: LEGORACERS2 0x41a810
int cSlider::Update(int& p_changed, const sEdgeControlData& p_input)
{
	p_changed = -1;
	float value = m_Value;
	cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
	if (cursor && cursor->m_Active) {
		int any = 0;
		int hits[4];
		for (int i = 0; i < 4; i++) {
			if (cursor->IsCursorWithinOverlayBounds(m_Sprites[i])) {
				hits[i] = 1;
				any = 1;
			}
			else {
				hits[i] = 0;
			}
		}
		if (any) {
			cursor->SetCursorActive(1);
		}
		if (m_Dragging) {
			cursor->SetCursorActive(1);
			float pos = FindMouseSliderVal();
			if (cursor->Buttons & 1) {
				value = pos;
			}
			else {
				FindNearestNotchValue(pos, value);
				m_Dragging = 0;
			}
		}
		else if (any && (cursor->EdgeButtons & 1)) {
			float pos = FindMouseSliderVal();
			if (hits[3]) {
				m_Dragging = 1;
				value = pos;
			}
			else {
				FindNearestNotchValue(pos, value);
			}
		}
	}
	if (!m_Dragging) {
		int dir = UpdateArrows(p_input, 1);
		if (dir) {
			value = (float) dir * m_Step + value;
		}
	}
	if (value < 0.0f) {
		value = 0.0f;
	}
	else if (value > 1.0f) {
		value = 1.0f;
	}
	if (value != m_Value) {
		m_Value = value;
		if (!m_Dragging) {
			p_changed = 3;
		}
		SetMessageText();
	}
	if (m_Shown != m_Value) {
		if (m_Dragging) {
			m_Shown = m_Value;
			SetSliderPosition();
			return 0;
		}
		float diff = DIFF(m_Value, m_Shown);
		if (fabs(diff) <= m_Speed) {
			m_Shown = m_Value;
			SetSliderPosition();
			return 0;
		}
		if (diff >= 0.0f) {
			m_Shown += m_Speed;
		}
		else {
			m_Shown -= m_Speed;
		}
		SetSliderPosition();
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x41aa50
void cSlider::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	cTextString** text = m_Texts;
	int i = 3;
	do {
		if (*text) {
			(*text)->SetClipWindow(p_min, p_max);
		}
		text++;
		i--;
	} while (i);
	cOverlay** sprite = m_Sprites;
	i = 4;
	do {
		if (*sprite) {
			(*sprite)->SetClipWindow(p_min, p_max);
		}
		sprite++;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x41aab0
void cSlider::FindMenuItemBounds()
{
	cMenuItem::FindMenuItemBounds();
	int i = 0;
	cTextString** item = m_Texts;
	do {
		sPoint min;
		sPoint max;
		if (i < 3) {
			if ((*item)->Text[0] != 0) {
				(*item)->GetStringBounds(min, max);
				goto bounds;
			}
		}
		else {
			((cOverlay*) *item)->GetOverlayBounds(min, max);
bounds:
			if (min.m_X < BoundsMin.m_X) {
				BoundsMin.m_X = min.m_X;
			}
			if (min.m_Y < BoundsMin.m_Y) {
				BoundsMin.m_Y = min.m_Y;
			}
			if (max.m_X > BoundsMax.m_X) {
				BoundsMax.m_X = max.m_X;
			}
			if (max.m_Y > BoundsMax.m_Y) {
				BoundsMax.m_Y = max.m_Y;
			}
		}
		i++;
		item++;
	} while (i < 7);
}

// FUNCTION: LEGORACERS2 0x41ab60
float cSlider::FindMouseSliderVal()
{
	sPoint mouse;
	gTheGameManager.pSecondaryManager->pMouseControl->GetCursorPosition(mouse);
	float width = m_Width - SliderSize.m_X;
	float left = m_Pos.m_X - 0.5f * width;
	float right = left + width;
	if (mouse.m_X <= left) {
		return 0.0f;
	}
	if (mouse.m_X >= right) {
		return 1.0f;
	}
	return (mouse.m_X - left) / (right - left);
}

// 1.001f at 0x530258 is a linker-folded literal shared with Object Control.cpp: written as a literal.

// FUNCTION: LEGORACERS2 0x41abf0
int cSlider::FindNearestNotchValue(float p_value, float& p_out)
{
	float notch = 0.0f;
	int i = 0;
	int best = 0;
	p_out = 0.0f;
	float bestDist = 1000.0f;
	do {
		float dist = (float) fabs(notch - p_value);
		if (dist < bestDist) {
			p_out = notch;
			best = i;
			bestDist = dist;
		}
		notch += m_Step;
		i++;
	} while (notch <= 1.001f);
	return best;
}


// FUNCTION: LEGORACERS2 0x41ac50
void cSlider::SetMessageText()
{
	if (m_pLabels) {
		float unused;
		int index = FindNearestNotchValue(m_Value, unused);
		m_Texts[2]->SetText((unsigned char*) m_pLabels + index * 0x18, 1, 0);
		m_Texts[2]->SetScale(c_sliderLabelScale);
		sPoint pos;
		pos = m_Pos;
		pos.m_Y += SliderSize.m_Y * 0.5f + c_sliderLabelOffset;
		m_Texts[2]->SetPosition(pos, -1);
	}
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cOnOff::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cOnOff::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x41acd0
void cOnOff::Begin(int p_id, const sPoint& p_pos, int p_state, int p_noCentre, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;

	m_State = p_state;
	int label = p_state == 0;

	sTextStringProps desc;
	desc.Colour = 0xffffffff;
	desc.TextFlags = 0;
	desc.Scale = 1.0f;
	desc.WorkTime = 0;
	desc.OverlayCamera = tOverlayCameraFull;
	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	desc.m_font = pFont;
	desc.Layer = 9;
	m_pText = gOverlayManager.GetTextString(desc, -1);
	m_pText->SetPosition(p_pos, -1);
	m_pText->SetText(label, 1, 0);
	FindMenuItemBounds();

	float width = BoundsMax.m_X - BoundsMin.m_X;
	sPoint pos;
	pos = p_pos;
	if (!p_noCentre) {
		pos.m_X = width * 0.5f + pos.m_X;
		m_pText->SetPosition(pos, -1);
	}
	sPoint bracketPos;
	bracketPos = pos;
	bracketPos.m_Y = m_pText->GetStringHeight() * 0.5f + bracketPos.m_Y;
	SetUpArrowOverlays(bracketPos, width * 0.5f, -1, 1.0f);
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x41ae40
void cOnOff::End()
{
	RemoveArrowOverlays();
	if (m_pText) {
		m_pText->Free();
		m_pText = 0;
	}
	cMenuItem::End();
}

// FUNCTION: LEGORACERS2 0x41ae70
int cOnOff::Update(int& p_changed, const sEdgeControlData& p_input)
{
	p_changed = -1;
	int dir = UpdateArrows(p_input, 1);
	if (dir) {
		unsigned int old = m_State;
		if (Wrap != 0) {
			m_State = old != 1;
		}
		else {
			m_State = dir == -1;
		}
		if (m_State != old) {
			m_pText->SetText(m_State == 0, 1, 0);
			p_changed = 3;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x41aee0
void cOnOff::FindMaxOnOffStringBounds(sPoint& p_min, sPoint& p_max)
{
	sPoint min;
	sPoint max;
	p_min = sPoint(1.0f, 1.0f);
	p_max = sPoint(0.0f, 0.0f);
	int i = 0;
	do {
		m_pText->SetText(i == 0, 1, 0);
		m_pText->GetStringBounds(min, max);
		if (min.m_X < p_min.m_X) {
			p_min.m_X = min.m_X;
		}
		if (min.m_Y < p_min.m_Y) {
			p_min.m_Y = min.m_Y;
		}
		if (max.m_X > p_max.m_X) {
			p_max.m_X = max.m_X;
		}
		if (max.m_Y > p_max.m_Y) {
			p_max.m_Y = max.m_Y;
		}
		i++;
	} while (i < 2);
	m_pText->SetText(m_State == 0, 1, 0);
}

// FUNCTION: LEGORACERS2 0x41afd0
void cOnOff::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	if (m_pText) {
		m_pText->SetClipWindow(p_min, p_max);
	}
}

// FUNCTION: LEGORACERS2 0x41b000
void cOnOff::FindMenuItemBounds()
{
	cMenuItem::FindMenuItemBounds();
	sPoint min;
	sPoint max;
	FindMaxOnOffStringBounds(min, max);
	if (min.m_X < BoundsMin.m_X) {
		BoundsMin.m_X = min.m_X;
	}
	if (min.m_Y < BoundsMin.m_Y) {
		BoundsMin.m_Y = min.m_Y;
	}
	if (max.m_X > BoundsMax.m_X) {
		BoundsMax.m_X = max.m_X;
	}
	if (max.m_Y > BoundsMax.m_Y) {
		BoundsMax.m_Y = max.m_Y;
	}
}

// FUNCTION: LEGORACERS2 0x41b080
cYesNo::cYesNo() : cMenuItem(-1), MousePosition(-1.0f, -1.0f), MouseActiveOption(-1)
{
	for (int i = 0; i < 5; i++) {
		pYesNoStrings[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x41b0c0
cYesNo::~cYesNo()
{
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cYesNo::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cYesNo::ShutDown()
{
}

// Creates the two option chooser: five texts (the two option names, the label in the middle, the two
// brackets' captions) laid out in a row, the selected one pulsing, and the brackets.
// FUNCTION: LEGORACERS2 0x41b0d0
void cYesNo::Begin(int p_id, const sPoint& p_pos, int p_selected, int p_text2, int p_text0, int p_textA,
	int p_textB, float p_width, int p_front, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	YesNoValue = p_selected;

	sTextStringProps desc;
	desc.TextFlags = 0;
	desc.WorkTime = 0;
	desc.OverlayCamera = tOverlayCameraFull;
	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.Colour = 0xffffffff;
	desc.Scale = 1.0f;
	int layer = (p_front ? 2 : 0) + 9;
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	desc.m_font = pFont;
	desc.Layer = layer;
	int i;
	for (i = 0; i < 5; i++) {
		pYesNoStrings[i] = gOverlayManager.GetTextString(desc, -1);
	}

	// each bracket caption is shrunk to fit p_width (orig keeps the measured width on the FPU stack)
	pYesNoStrings[3]->SetScale(1.0f);
	pYesNoStrings[3]->SetText(p_textA, 8, 0);
	float widthA = pYesNoStrings[3]->StringWidth;
	if (widthA > p_width) {
		pYesNoStrings[3]->SetScale(p_width / widthA);
		pYesNoStrings[3]->SetText(p_textA, 8, 0);
	}
	pYesNoStrings[4]->SetScale(1.0f);
	pYesNoStrings[4]->SetText(p_textB, 8, 0);
	float widthB = pYesNoStrings[4]->StringWidth;
	if (widthB > p_width) {
		pYesNoStrings[4]->SetScale(p_width / widthB);
		pYesNoStrings[4]->SetText(p_textB, 8, 0);
	}
	// orig: both arms push their own id into one shared call (tail-merged)
	if (p_text0 == -1) {
		pYesNoStrings[0]->SetText(2, 0, 0);
	}
	else {
		pYesNoStrings[0]->SetText(p_text0, 0, 0);
	}
	pYesNoStrings[1]->SetText((unsigned char*) "/", 0, 0);
	if (p_text2 == -1) {
		pYesNoStrings[2]->SetText(3, 0, 0);
	}
	else {
		pYesNoStrings[2]->SetText(p_text2, 0, 0);
	}

	cBGRA color;
	if (!(~gTheGameManager.pMenuManager->ActivePlayers & 1)) {
		color = NiceRedColour;
	}
	else {
		color = NiceBlueColour;
	}
	if (p_selected != 0) {
		pYesNoStrings[0]->SetColour(color);
		cBGRA white(0xffffffffu);
		pYesNoStrings[2]->SetColour(white);
		pYesNoStrings[0]->Desc.TextFlags = 0x40;
		pYesNoStrings[2]->Desc.TextFlags = 0;
	}
	else {
		cBGRA white(0xffffffffu);
		pYesNoStrings[0]->SetColour(white);
		pYesNoStrings[2]->SetColour(color);
		pYesNoStrings[2]->Desc.TextFlags = 0x40;
		pYesNoStrings[0]->Desc.TextFlags = 0;
	}

	float widths[3];
	float total = 0.0f;
	for (i = 0; i < 3; i++) {
		widths[i] = pYesNoStrings[i]->StringWidth;
		total += widths[i];
	}

	sPoint pos = p_pos;
	if (p_textA != -1) {
		pYesNoStrings[3]->SetPosition(pos, 9);
		pos.m_Y = pos.m_Y + 0.05f;
	}
	if (p_textB != -1) {
		pYesNoStrings[4]->SetPosition(pos, 9);
		pos.m_Y = pos.m_Y + 0.05f;
	}
	pos.m_X = pos.m_X - total * 0.5f;
	for (i = 0; i < 3; i++) {
		pYesNoStrings[i]->SetPosition(pos, -1);
		pos.m_X = pos.m_X + widths[i];
	}

	sPoint min;
	sPoint max;
	pYesNoStrings[0]->GetStringBounds(min, max);
	float left = min.m_X;
	pYesNoStrings[2]->GetStringBounds(min, max);
	float right = max.m_X;
	// orig: the height call is evaluated first (constructor arguments right to left), x stored first
	sPoint center((right + left) * 0.5f, pYesNoStrings[0]->GetStringHeight() * 0.5f + min.m_Y);
	SetUpArrowOverlays(center, center.m_X - left, layer, 1.0f);

	cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
	if (cursor && cursor->m_Active) {
		cursor->GetCursorPosition(MousePosition);
		GetMouseActiveOption(MouseActiveOption, cursor);
	}
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x41b510
void cYesNo::End()
{
	RemoveArrowOverlays();
	cTextString** text = &pYesNoStrings[4];
	int i = 5;
	do {
		if (*text) {
			(*text)->Free();
			*text = 0;
		}
		text--;
		i--;
	} while (i);
	cMenuItem::End();
}


// FUNCTION: LEGORACERS2 0x41b550
int cYesNo::Update(int& p_changed, const sEdgeControlData& p_input)
{
	p_changed = -1;
	int old = YesNoValue;
	int result = 0;
	int dir = UpdateArrows(p_input, 1);
	if (dir == -1) {
		YesNoValue = 1;
	}
	else if (dir == 1) {
		YesNoValue = 0;
	}
	cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
	if (cursor && cursor->m_Active) {
		int* hover = &MouseActiveOption;
		GetMouseActiveOption(*hover, cursor);
		if (*hover != -1) {
			cursor->SetCursorActive(1);
		}
		sPoint mouse;
		cursor->GetCursorPosition(mouse);
		if (AbsBits(MousePosition.m_X - mouse.m_X) > 0.0001f || AbsBits(MousePosition.m_Y - mouse.m_Y) > 0.0001f) {
			if (*hover != -1) {
				YesNoValue = *hover;
			}
			MousePosition.m_X = mouse.m_X;
			MousePosition.m_Y = mouse.m_Y;
		}
		if (cursor->EdgeButtons & 1) {
			int hovered = *hover;
			if (hovered != -1) {
				YesNoValue = hovered;
				result = 2;
			}
		}
	}
	if (YesNoValue != old) {
		int index = YesNoValue ? 0 : 2;
		cBGRA color;
		if (!(~gTheGameManager.pMenuManager->ActivePlayers & 1)) {
			color = NiceRedColour;
		}
		else {
			color = NiceBlueColour;
		}
		pYesNoStrings[index]->SetColour(color);
		cTextString** other = &pYesNoStrings[2 - index];
		(*other)->SetColour(cBGRA(0xffffffff));
		pYesNoStrings[index]->Desc.TextFlags = 0x40;
		(*other)->Desc.TextFlags = 0;
		p_changed = 3;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x41b6f0
void cYesNo::GetMouseActiveOption(int& p_out, const cMouseControl* p_cursor)
{
	p_out = -1;
	if (p_cursor->IsCursorWithinStringBounds(pYesNoStrings[0])) {
		p_out = 1;
		return;
	}
	if (p_cursor->IsCursorWithinStringBounds(pYesNoStrings[2])) {
		p_out = 0;
	}
}

// FUNCTION: LEGORACERS2 0x41b740
void cYesNo::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	cTextString** text = pYesNoStrings;
	int i = 5;
	do {
		if (*text) {
			(*text)->SetClipWindow(p_min, p_max);
		}
		text++;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x41b780
void cYesNo::FindMenuItemBounds()
{
	cMenuItem::FindMenuItemBounds();
	cTextString** text = pYesNoStrings;
	int i = 5;
	do {
		cTextString* item = *text;
		if (item->Text[0] != 0) {
			sPoint min = item->Desc.Position;
			sPoint max = min;
			sPoint size;
			size.m_X = item->StringWidth;
			max.m_X += size.m_X;
			size.m_Y = item->GetStringHeight();
			max.m_Y += size.m_Y;
			if (min.m_X < BoundsMin.m_X) {
				BoundsMin.m_X = min.m_X;
			}
			if (min.m_Y < BoundsMin.m_Y) {
				BoundsMin.m_Y = min.m_Y;
			}
			if (max.m_X > BoundsMax.m_X) {
				BoundsMax.m_X = max.m_X;
			}
			if (max.m_Y > BoundsMax.m_Y) {
				BoundsMax.m_Y = max.m_Y;
			}
		}
		text++;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cNumberSelect::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cNumberSelect::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x41b840
void cNumberSelect::ConvertValueToText()
{
	int value = m_Value;
	int digit = value % 10;
	if (value < 10) {
		m_Digits[0] = digit + '0';
		m_Digits[1] = 0;
		return;
	}
	m_Digits[0] = (value / 10) % 10 + '0';
	m_Digits[1] = digit + '0';
	m_Digits[2] = 0;
}

// FUNCTION: LEGORACERS2 0x41b8a0
void cNumberSelect::Begin(int p_id, const sPoint& p_pos, int p_value, int p_min, int p_max, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	m_Value = p_value;
	m_Min = p_min;
	m_Max = p_max;

	sTextStringProps desc;
	desc.Colour = 0xffffffff;
	desc.TextFlags = 0;
	desc.Scale = 1.0f;
	desc.WorkTime = 0;
	desc.OverlayCamera = tOverlayCameraFull;
	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	desc.m_font = pFont;
	desc.Layer = 9;
	m_pText = gOverlayManager.GetTextString(desc, -1);
	ConvertValueToText();
	m_pText->SetPosition(p_pos, -1);
	m_pText->SetText((unsigned char*) m_Digits, 1, 0);
	if (m_Min < m_Max) {
		FindMenuItemBounds();
		sPoint pos;
		pos = BoundsMin;
		pos += BoundsMax;
		pos *= 0.5f;
		SetUpArrowOverlays(pos, pos.m_X - BoundsMin.m_X, -1, 1.0f);
	}
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x41ba00
void cNumberSelect::End()
{
	RemoveArrowOverlays();
	if (m_pText) {
		m_pText->Free();
		m_pText = 0;
	}
	cMenuItem::End();
}

// FUNCTION: LEGORACERS2 0x41ba30
int cNumberSelect::Update(int& p_changed, const sEdgeControlData& p_input)
{
	p_changed = -1;
	int dir = UpdateArrows(p_input, 1);
	if (dir) {
		int min = m_Min;
		int old = m_Value;
		int value = dir + old;
		m_Value = value;
		if (value < min) {
			if (Wrap) {
				m_Value = m_Max;
			}
			else {
				m_Value = min;
			}
		}
		else if (value > m_Max) {
			if (Wrap) {
				m_Value = min;
			}
			else {
				m_Value = m_Max;
			}
		}
		if (m_Value != old) {
			ConvertValueToText();
			cTextString* text = m_pText;
			text->SetText((unsigned char*) m_Digits, 1, 0);
			p_changed = 3;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x41bab0
void cNumberSelect::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	if (m_pText) {
		m_pText->SetClipWindow(p_min, p_max);
	}
}

// FUNCTION: LEGORACERS2 0x41bae0
void cNumberSelect::FindMenuItemBounds()
{
	cMenuItem::FindMenuItemBounds();
	int saved = m_Value;
	m_Value = m_Max;
	ConvertValueToText();
	m_pText->SetText((unsigned char*) m_Digits, 1, 0);
	cTextString* item = m_pText;
	sPoint min = item->Desc.Position;
	sPoint max = min;
	sPoint size;
	size.m_X = item->StringWidth;
	max.m_X += size.m_X;
	size.m_Y = item->GetStringHeight();
	max.m_Y += size.m_Y;
	if (min.m_X < BoundsMin.m_X) {
		BoundsMin.m_X = min.m_X;
	}
	if (min.m_Y < BoundsMin.m_Y) {
		BoundsMin.m_Y = min.m_Y;
	}
	if (max.m_X > BoundsMax.m_X) {
		BoundsMax.m_X = max.m_X;
	}
	if (max.m_Y > BoundsMax.m_Y) {
		BoundsMax.m_Y = max.m_Y;
	}
	m_Value = saved;
	ConvertValueToText();
	m_pText->SetText((unsigned char*) m_Digits, 1, 0);
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cStringSelect::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cStringSelect::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x41bbc0
void cStringSelect::SetText(int p_index)
{
	m_pText->SetText(m_Labels[p_index], 0xd, 0);
	int number = m_Numbers[p_index];
	if (number >= 0) {
		String24 buf;
		sprintf(buf.Name, "%d", number);
		m_pText->CatText((unsigned char*) buf.Name, 1);
	}
}

// FUNCTION: LEGORACERS2 0x41bc20
void cStringSelect::Begin(int p_id, const sPoint& p_pos, int* p_labels, int p_count, int p_selected,
	int* p_numbers, int p_noCentre, float p_scale, float p_width, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	m_Selected = p_selected;
	m_Count = p_count;
	for (int i = 0; i < m_Count; i++) {
		m_Labels[i] = p_labels[i];
		if (p_numbers) {
			m_Numbers[i] = p_numbers[i];
		}
		else {
			m_Numbers[i] = -1;
		}
	}
	m_Scale = p_scale;
	m_Width = p_width;

	sTextStringProps desc;
	desc.Colour = 0xffffffff;
	desc.TextFlags = 0;
	desc.Scale = 1.0f;
	desc.WorkTime = 0;
	desc.OverlayCamera = tOverlayCameraFull;
	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	desc.m_font = pFont;
	desc.Layer = 9;
	m_pText = gOverlayManager.GetTextString(desc, -1);
	m_pText->SetScale(m_Scale);
	SetText(m_Selected);
	m_pText->SetPosition(p_pos, -1);
	FindMenuItemBounds();

	float width = BoundsMax.m_X - BoundsMin.m_X;
	sPoint pos;
	pos = p_pos;
	if (!p_noCentre) {
		pos.m_X = width * 0.5f + pos.m_X;
		m_pText->SetPosition(pos, -1);
	}
	if (m_Count > 1) {
		sPoint bracketPos;
		bracketPos = pos;
		bracketPos.m_Y = m_pText->GetStringHeight() * 0.5f + bracketPos.m_Y;
		SetUpArrowOverlays(bracketPos, width * 0.5f, -1, m_Scale);
	}
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x41be00
void cStringSelect::End()
{
	RemoveArrowOverlays();
	if (m_pText) {
		m_pText->Free();
		m_pText = 0;
	}
	cMenuItem::End();
}

// FUNCTION: LEGORACERS2 0x41be30
int cStringSelect::Update(int& p_changed, const sEdgeControlData& p_input)
{
	p_changed = -1;
	int dir = UpdateArrows(p_input, 1);
	if (dir) {
		int old = m_Selected;
		int selected = dir + m_Selected;
		m_Selected = selected;
		if (selected < 0) {
			if (Wrap != 0) {
				m_Selected = m_Count - 1;
			}
			else {
				m_Selected = 0;
			}
		}
		else {
			int last = m_Count - 1;
			if (selected > last) {
				m_Selected = Wrap ? 0 : last;
			}
		}
		if (m_Selected != old) {
			SetText(m_Selected);
			p_changed = 3;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x41bec0
void cStringSelect::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	if (m_pText) {
		m_pText->SetClipWindow(p_min, p_max);
	}
}

// FUNCTION: LEGORACERS2 0x41bef0
void cStringSelect::FindMenuItemBounds()
{
	cMenuItem::FindMenuItemBounds();
	for (int i = 0; i < m_Count; i++) {
		SetText(i);
		sPoint pos;
		pos = m_pText->Desc.Position;
		float height = m_pText->GetStringHeight();
		float width = m_pText->StringWidth;
		if (width < m_Width) {
			float extra = m_Width - width;
			pos.m_X = pos.m_X - extra * 0.5f;
			width = extra + width;
		}
		sPoint max;
		max = pos;
		max.m_X += width;
		max.m_Y += height;
		if (pos.m_X < BoundsMin.m_X) {
			BoundsMin.m_X = pos.m_X;
		}
		if (pos.m_Y < BoundsMin.m_Y) {
			BoundsMin.m_Y = pos.m_Y;
		}
		if (max.m_X > BoundsMax.m_X) {
			BoundsMax.m_X = max.m_X;
		}
		if (max.m_Y > BoundsMax.m_Y) {
			BoundsMax.m_Y = max.m_Y;
		}
	}
	SetText(m_Selected);
}

// The items' Initialise (VTable0x04): out of line in the PS2 Menu Items.cpp (global there). Identical
// bodies, folded with cLeagueTracks::VTable0x04 into 0x416b80.
