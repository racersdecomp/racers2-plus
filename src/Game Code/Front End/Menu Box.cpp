#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Menu Box.h"

#include "Engine/Core/maths.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Menu Items.h"
#include "Game Code/Front End/League Tracks.h"
#include "Game Code/Front End/Message Box.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Front End/Menu.h"
#include "Game Code/Overlay/Overlay Textures.h"

// Frame style (m_style / m_NextMenuBoxType; int members on PS2). UNSURE-NAME: Standard / Pause / ViewPort follow the
// PS2 names of the size constants; StandardAlt is ours (standard sizes, a second sprite set).
enum eMenuBoxStyle {
	tMenuBoxStyleNone = -1,
	tMenuBoxStyleStandard = 0,
	tMenuBoxStyleStandardAlt = 1,
	tMenuBoxStylePause = 2,
	tMenuBoxStyleViewPort = 3
};

// The nine frame sprites, by where SetUpMenuBoxOverlays places them. UNSURE-NAME.
enum eMenuBoxPiece {
	tMenuBoxPieceTopLeft = 0,
	tMenuBoxPieceTopRight = 1,
	tMenuBoxPieceBottomRight = 2,
	tMenuBoxPieceBottomLeft = 3,
	tMenuBoxPieceTop = 4,
	tMenuBoxPieceRight = 5,
	tMenuBoxPieceBottom = 6,
	tMenuBoxPieceLeft = 7,
	tMenuBoxPieceCentre = 8
};

// 0x417a00 (jmp thunk) / 0x417a10: dynamic initialiser of this unit's TWOPI (0x5611c0, maths.h).
// Not annotated. The initialisers of the globals below (0x417a30 - 0x417cf0, each behind a jmp
// thunk) are not annotated either. The ten sPoint constants carry their PS2 Menu Box.cpp names.

// GLOBAL: LEGORACERS2 0x5301d4
const float c_tipHalf = 0.5f;


// Phase durations (seconds).
// GLOBAL: LEGORACERS2 0x561170
const float g_menuBoxTabDuration = c_tipHalf * 0.15f;

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x56118c
const float g_menuBoxOpenTime = c_tipHalf * 0.35f;

// GLOBAL: LEGORACERS2 0x5611d0
const float g_tipBoxOverallTime = c_tipHalf;

// GLOBAL: LEGORACERS2 0x561188
const float g_menuBoxMainStart = g_tipBoxOverallTime - g_menuBoxTabDuration;

// GLOBAL: LEGORACERS2 0x5611a0
const float g_menuBoxExpandTime = g_menuBoxMainStart - g_menuBoxOpenTime;

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x5611b0
const float MenuBoxGrowEndTime = g_menuBoxExpandTime - g_menuBoxOpenTime;

// Corner/border sizes of the frame styles (standard, pause, viewport, tab), tab offset and shadow scale
// (PS2 Menu Box.cpp .rodata 0x38c030-0x38c078).
// GLOBAL: LEGORACERS2 0x5611d8
const sPoint MenuBoxStandardCornerSize = sPoint(1.0f / 16.0f, 1.0f / 12.0f);

// GLOBAL: LEGORACERS2 0x561160
const sPoint MenuBoxStandardBorderSize = sPoint(0.04f, 0.04f);

// GLOBAL: LEGORACERS2 0x5611b8
const sPoint MenuBoxPauseCornerSize = sPoint(0.125f, 1.0f / 6.0f);

// GLOBAL: LEGORACERS2 0x561168
const sPoint MenuBoxPauseBorderSize = sPoint(0.1f, 0.1f);

// GLOBAL: LEGORACERS2 0x561198
const sPoint MenuBoxViewPortCornerSize = sPoint(1.0f / 32.0f, 1.0f / 24.0f);

// GLOBAL: LEGORACERS2 0x5611c8
const sPoint MenuBoxViewPortBorderSize = sPoint(0.01f, 0.01f);

// GLOBAL: LEGORACERS2 0x561178
const sPoint MenuBoxTabCornerSize = sPoint(1.0f / 16.0f, 1.0f / 12.0f);

// GLOBAL: LEGORACERS2 0x5611a8
const sPoint MenuBoxTabBorderSize = sPoint(0.02f, 0.02f);

// GLOBAL: LEGORACERS2 0x561180
const sPoint MenuBoxTabOffset = sPoint(-0.01f, 0.0f);

// GLOBAL: LEGORACERS2 0x561190
const sPoint MenuBoxShadowOffsetMult = sPoint(0.015f, 0.015f);

// FUNCTION: LEGORACERS2 0x417d10
cMenuBox::cMenuBox()
{
	m_OverlayLayer = 6;
	for (int i = 0; i < 9; i++) {
		m_pOverlays[i] = 0;
		m_pShadowOverlays[i] = 0;
		m_pTabOverlays[i] = 0;
		m_pTabShadowOverlays[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x417d40
void cMenuBox::Initialise()
{
	m_Mode = tMenuBoxModeOff;
	m_pBoxedThing = 0;
	m_FadeMode = tMenuBoxFadeModeOff;
	m_FadeRate = sPoint(0.0f, 0.0f);
	m_Timer = 0.0f;
	m_CurrMenuType = tMenuTypeInvalid;
	m_CurrMenuBoxType = tMenuBoxStyleNone;
	m_NextMenuBoxType = tMenuBoxStyleNone;
	m_CurrMenuBoxPos = sPoint(0.0f, 0.0f);
	m_NextMenuBoxPos = sPoint(0.0f, 0.0f);
	m_CurrMenuBoxSize = sPoint(0.0f, 0.0f);
	m_NextMenuBoxSize = sPoint(0.0f, 0.0f);
	m_CurrMenuTrans = 0;
	m_NextMenuTrans = 0;
	m_CurrTabActive = 0;
	m_NextTabActive = 0;
	m_CurrTabPos = sPoint(0.0f, 0.0f);
	m_NextTabPos = sPoint(0.0f, 0.0f);
	m_CurrTabSize = sPoint(0.0f, 0.0f);
	m_NextTabSize = sPoint(0.0f, 0.0f);
}

// FUNCTION: LEGORACERS2 0x417e30
void cMenuBox::ShutDown()
{
	ReturnOverlays();
}

// FUNCTION: LEGORACERS2 0x417e40
void cMenuBox::Begin(eMenuBoxMode p_kind, void* p_source)
{
	m_Mode = p_kind;
	int main = 0;
	int extra = 0;
	m_pBoxedThing = p_source;
	switch (p_kind) {
	case tMenuBoxModeMenuItem: {
		cMenuItem* item = (cMenuItem*) p_source;
		int flag = item->SeparateFromMenu;
		cMenuManager* mgr = gTheGameManager.pMenuManager;
		if (flag == 0) {
			m_NextMenuBoxType = tMenuBoxStyleViewPort;
		}
		else if ((~mgr->ActivePlayers & 1) == 0) {
			m_NextMenuBoxType = tMenuBoxStyleStandard;
		}
		else {
			m_NextMenuBoxType = tMenuBoxStyleStandardAlt;
		}
		m_NextTabActive = item->NeedsTab;
		int type = 6;
		if (flag == 0) {
			type = 7;
		}
		m_OverlayLayer = type;
		GetMenuBoxPosAndSize(m_NextMenuBoxType, m_NextMenuBoxPos, m_NextMenuBoxSize, m_NextTabPos, m_NextTabSize, m_NextMenuTrans);
		m_Timer = g_menuBoxExpandTime;
		m_FadeMode = tMenuBoxFadeModeGrowBox;
		SetUpShrinkGrow(tMenuBoxFadeModeGrowBox);
		main = 1;
		extra = m_NextTabActive;
		break;
	}
	case tMenuBoxModeYesNoSubMenu:
		m_NextMenuBoxType = tMenuBoxStyleStandard;
		m_NextTabActive = 0;
		m_OverlayLayer = 10;
		GetMenuBoxPosAndSize(tMenuBoxStyleStandard, m_NextMenuBoxPos, m_NextMenuBoxSize, m_NextTabPos, m_NextTabSize, m_NextMenuTrans);
		m_Timer = g_menuBoxExpandTime;
		m_FadeMode = tMenuBoxFadeModeGrowBox;
		SetUpShrinkGrow(tMenuBoxFadeModeGrowBox);
		main = 1;
		extra = 0;
		break;
	case tMenuBoxModeMessageBox:
		m_NextMenuBoxType = tMenuBoxStyleStandard;
		m_NextTabActive = 0;
		GetMenuBoxPosAndSize(tMenuBoxStyleStandard, m_NextMenuBoxPos, m_NextMenuBoxSize, m_NextTabPos, m_NextTabSize, m_NextMenuTrans);
		m_Timer = g_menuBoxExpandTime;
		m_FadeMode = tMenuBoxFadeModeGrowBox;
		SetUpShrinkGrow(tMenuBoxFadeModeGrowBox);
		main = 1;
		extra = 0;
		break;
	}
	GrabOverlays(main, extra);
	SetClipWindow();
}

// FUNCTION: LEGORACERS2 0x417fd0
void cMenuBox::GrabOverlays(int p_main, int p_extra)
{
	if (p_main || p_extra) {
		sOverlayProps desc;
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.Colour = cBGRA(0xff, 0xff, 0xff, 0xc8);
		if (p_main) {
			for (int i = 0; i < 9; i++) {
				if (!m_pOverlays[i]) {
					m_pOverlays[i] = gOverlayManager.GetOverlay(desc);
					m_pOverlays[i]->SetVisibility(0);
					m_pOverlays[i]->SetLayer(m_OverlayLayer);
				}
				if (!m_pShadowOverlays[i]) {
					m_pShadowOverlays[i] = gOverlayManager.GetOverlay(desc);
					m_pShadowOverlays[i]->SetVisibility(0);
					m_pShadowOverlays[i]->SetLayer(5);
					m_pShadowOverlays[i]->SetColour(cBGRA(0, 0, 0, 0x80));
				}
			}
		}
		if (p_extra) {
			for (int i = 0; i < 9; i++) {
				if (!m_pTabOverlays[i]) {
					m_pTabOverlays[i] = gOverlayManager.GetOverlay(desc);
					m_pTabOverlays[i]->SetVisibility(0);
					m_pTabOverlays[i]->SetLayer(7);
				}
				if (!m_pTabShadowOverlays[i]) {
					m_pTabShadowOverlays[i] = gOverlayManager.GetOverlay(desc);
					m_pTabShadowOverlays[i]->SetVisibility(0);
					m_pTabShadowOverlays[i]->SetLayer(5);
					m_pTabShadowOverlays[i]->SetColour(cBGRA(0, 0, 0, 0x80));
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4181c0
void cMenuBox::ReturnOverlays()
{
	cOverlay** p = &m_pTabOverlays[8];
	int i = 9;
	do {
		if (p[9]) {
			p[9]->Free();
			p[9] = 0;
		}
		if (*p) {
			(*p)->Free();
			*p = 0;
		}
		p--;
		i--;
	} while (i);
	p = &m_pOverlays[8];
	i = 9;
	do {
		if (p[9]) {
			p[9]->Free();
			p[9] = 0;
		}
		if (*p) {
			(*p)->Free();
			*p = 0;
		}
		p--;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x418230
void cMenuBox::Fade()
{
	if (m_Mode != tMenuBoxModeOff) {
		m_FadeMode = tMenuBoxFadeModeShrinkTab;
		if (m_Mode != tMenuBoxModeMenu) {
			m_FadeMode = tMenuBoxFadeModeShrinkTab;
			m_Timer = g_tipBoxOverallTime;
			SetUpShrinkGrow(tMenuBoxFadeModeShrinkTab);
		}
	}
}

// FUNCTION: LEGORACERS2 0x418260
void cMenuBox::End()
{
	m_Mode = tMenuBoxModeOff;
	m_FadeMode = tMenuBoxFadeModeOff;
	ClearMenuBox();
}

// FUNCTION: LEGORACERS2 0x418280
void cMenuBox::Update(float p_time)
{
	eMenuBoxMode kind = m_Mode;
	eMenuBoxFadeMode phase;
	float dt;
	float step;
	int page;
	int follow = 0; // PLUS: a menu page that changes its size while it is up
	sPoint pos;
	sPoint size;
	sPoint curPos;
	sPoint curSize;
	if (kind == tMenuBoxModeOff) {
		return;
	}
	if (kind == tMenuBoxModeMenu) {
		page = GetNextMenuType(m_NextMenuBoxType, m_NextTabActive);
		if (page != m_CurrMenuType && gTheGameManager.pMenuManager->MenuHasStarted != 0) {
			m_CurrMenuType = (eMenuType) page;
			m_FadeMode = tMenuBoxFadeModeShrinkTab;
			m_Timer = g_tipBoxOverallTime;
			SetUpShrinkGrow(tMenuBoxFadeModeShrinkTab);
		}
		follow = (page == tMenuPlusLobby || page == tMenuPlusSwitches || page == tMenuPlusUnlock || page == tMenuTourCard) && page == m_CurrMenuType &&
			(m_FadeMode == tMenuBoxFadeModeOff || m_FadeMode == tMenuBoxFadeModeGrowBox) &&
			((cMenuManager*) m_pBoxedThing)->GetMenuBounds(pos, size);
	}
	if (follow || ((kind == tMenuBoxModeMessageBox || kind == tMenuBoxModeYesNoSubMenu) && ((cMessageBox*) m_pBoxedThing)->m_Texts[0] != 0)) {
		GetMenuBoxPosAndSize(m_NextMenuBoxType, pos, size, m_NextTabPos, m_NextTabSize, m_NextMenuTrans);
		if (m_FadeMode == tMenuBoxFadeModeOff) {
			curPos = m_CurrMenuBoxPos;
			curSize = m_CurrMenuBoxSize;
		}
		else {
			curPos = m_NextMenuBoxPos;
			curSize = m_NextMenuBoxSize;
		}
		if (AbsBits(curPos.m_X - pos.m_X) <= 0.0001f && AbsBits(curPos.m_Y - pos.m_Y) <= 0.0001f
			&& AbsBits(curSize.m_X - size.m_X) <= 0.0001f
			&& AbsBits(curSize.m_Y - size.m_Y) <= 0.0001f) {
		}
		else {
			m_NextMenuBoxPos = pos;
			m_NextMenuBoxSize = size;
			m_Timer = g_menuBoxExpandTime;
			m_FadeMode = tMenuBoxFadeModeGrowBox;
			SetUpShrinkGrow(tMenuBoxFadeModeGrowBox);
		}
	}
	dt = m_Timer - p_time;
	phase = m_FadeMode;
	m_Timer = dt;
	if (phase == tMenuBoxFadeModeShrinkTab) {
		step = p_time;
		if (dt < g_menuBoxMainStart) {
			step = (dt - g_menuBoxMainStart) + p_time;
		}
		if (m_CurrTabActive) {
			sPoint v = m_FadeRate;
			v *= step;
			m_CurrTabSize += v;
			if (m_CurrTabSize.m_X < 0.0f) {
				m_CurrTabSize.m_X = 0.0f;
			}
			if (m_CurrTabSize.m_Y < 0.0f) {
				m_CurrTabSize.m_Y = 0.0f;
			}
			SetUpMenuBoxOverlays(m_CurrMenuBoxType, m_CurrTabPos, m_CurrTabSize, 1);
		}
		p_time = p_time - step;
		if (m_Timer <= g_menuBoxMainStart) {
			m_FadeMode = tMenuBoxFadeModeShrinkBox;
			SetUpShrinkGrow(tMenuBoxFadeModeShrinkBox);
		}
	}
	if (m_FadeMode == tMenuBoxFadeModeShrinkBox) {
		step = p_time;
		if (m_Timer < g_menuBoxExpandTime) {
			step = (m_Timer - g_menuBoxExpandTime) + p_time;
		}
		if (m_CurrMenuBoxType != tMenuBoxStyleNone) {
			sPoint v = m_FadeRate;
			v *= step;
			m_CurrMenuBoxSize += v;
			if (m_CurrMenuBoxSize.m_X < 0.0f) {
				m_CurrMenuBoxSize.m_X = 0.0f;
			}
			if (m_CurrMenuBoxSize.m_Y < 0.0f) {
				m_CurrMenuBoxSize.m_Y = 0.0f;
			}
			SetUpMenuBoxOverlays(m_CurrMenuBoxType, m_CurrMenuBoxPos, m_CurrMenuBoxSize, 0);
		}
		p_time = p_time - step;
		if (m_Timer <= g_menuBoxExpandTime) {
			if (m_Mode == tMenuBoxModeMenu) {
				if (GetMenuBoxPosAndSize(m_NextMenuBoxType, m_NextMenuBoxPos, m_NextMenuBoxSize, m_NextTabPos, m_NextTabSize, m_NextMenuTrans)) {
					m_FadeMode = tMenuBoxFadeModeGrowBox;
					SetUpShrinkGrow(tMenuBoxFadeModeGrowBox);
					ReturnOverlays();
					GrabOverlays(m_NextMenuBoxType != tMenuBoxStyleNone, m_NextTabActive);
				}
			}
			else {
				End();
			}
		}
	}
	if (m_FadeMode == tMenuBoxFadeModeGrowBox) {
		step = p_time;
		if (m_Timer < MenuBoxGrowEndTime) {
			step = (m_Timer - MenuBoxGrowEndTime) + p_time;
		}
		if (m_CurrMenuBoxType != tMenuBoxStyleNone) {
			sPoint v = m_FadeRate;
			v *= step;
			m_CurrMenuBoxSize += v;
			SetUpMenuBoxOverlays(m_CurrMenuBoxType, m_CurrMenuBoxPos, m_CurrMenuBoxSize, 0);
		}
		p_time = p_time - step;
		if (m_Timer <= MenuBoxGrowEndTime) {
			m_FadeMode = tMenuBoxFadeModeGrowTab;
			SetUpShrinkGrow(tMenuBoxFadeModeGrowTab);
		}
	}
	if (m_FadeMode == tMenuBoxFadeModeGrowTab) {
		step = p_time;
		if (m_Timer < 0.0f) {
			step = p_time + m_Timer;
		}
		if (m_CurrTabActive) {
			sPoint v = m_FadeRate;
			v *= step;
			m_CurrTabSize += v;
			SetUpMenuBoxOverlays(m_CurrMenuBoxType, m_CurrTabPos, m_CurrTabSize, 1);
		}
		if (m_Timer <= 0.0f) {
			m_FadeMode = tMenuBoxFadeModeOff;
		}
	}
	if (phase != tMenuBoxFadeModeOff) {
		SetClipWindow();
	}
}

// FUNCTION: LEGORACERS2 0x4187f0
void cMenuBox::SetClipWindow()
{
	sPoint min = m_CurrMenuBoxSize;
	min *= -0.5f;
	min += m_CurrMenuBoxPos;
	sPoint max = min;
	max += m_CurrMenuBoxSize;
	sPoint corner;
	switch (m_CurrMenuBoxType) {
	case tMenuBoxStylePause:
		corner = MenuBoxPauseBorderSize;
		break;
	case tMenuBoxStyleViewPort:
		corner = MenuBoxViewPortBorderSize;
		break;
	default:
		corner = MenuBoxStandardBorderSize;
		break;
	}
	min += corner;
	max -= corner;
	switch (m_Mode) {
	case tMenuBoxModeMenu: {
		cMenuManager* mgr = (cMenuManager*) m_pBoxedThing;
		mgr->SetMenuClipWindow(min, max);
		if (m_CurrTabActive) {
			sPoint extraMin = m_CurrTabPos;
			sPoint extraMax = extraMin;
			extraMax += m_CurrTabSize;
			mgr->SetTabClipWindow(extraMin, extraMax);
		}
		break;
	}
	case tMenuBoxModeMenuItem:
	case tMenuBoxModeYesNoSubMenu:
		((cMenuItem*) m_pBoxedThing)->SetClipWindow(min, max);
		break;
	case tMenuBoxModeMessageBox:
		((cMessageBox*) m_pBoxedThing)->SetClipWindow(min, max);
		break;
	}
}

// FUNCTION: LEGORACERS2 0x4189a0
void cMenuBox::ClearMenuBox()
{
	ReturnOverlays();
	m_CurrMenuType = tMenuTypeInvalid;
	m_CurrMenuBoxType = tMenuBoxStyleNone;
	m_CurrMenuBoxSize = sPoint(0.0f, 0.0f);
	m_CurrTabActive = 0;
	m_CurrTabSize = sPoint(0.0f, 0.0f);
}

// FUNCTION: LEGORACERS2 0x418a10
void cMenuBox::SetUpShrinkGrow(eMenuBoxFadeMode p_phase)
{
	sPoint target;
	sPoint cur;
	float inv;
	switch (p_phase) {
	case tMenuBoxFadeModeShrinkTab:
		target = sPoint(0.0f, m_CurrTabSize.m_Y);
		cur = m_CurrTabSize;
		inv = 1.0f / g_menuBoxTabDuration;
		break;
	case tMenuBoxFadeModeShrinkBox:
		target = sPoint(m_CurrMenuBoxSize.m_X, 0.0f);
		cur = m_CurrMenuBoxSize;
		inv = 1.0f / g_menuBoxOpenTime;
		break;
	case tMenuBoxFadeModeGrowBox:
		if (m_CurrMenuBoxSize.m_Y < 0.01f) {
			m_CurrMenuBoxSize.m_X = m_NextMenuBoxSize.m_X;
		}
		target = m_NextMenuBoxSize;
		cur = m_CurrMenuBoxSize;
		inv = 1.0f / g_menuBoxOpenTime;
		m_CurrMenuBoxType = m_NextMenuBoxType;
		m_CurrMenuBoxPos = m_NextMenuBoxPos;
		m_CurrMenuTrans = m_NextMenuTrans;
		m_CurrTabActive = m_NextTabActive;
		m_CurrTabPos = m_NextTabPos;
		break;
	case tMenuBoxFadeModeGrowTab:
		if (m_CurrTabSize.m_X < 0.01f) {
			m_CurrTabSize.m_Y = m_NextTabSize.m_Y;
		}
		target = m_NextTabSize;
		cur = m_CurrTabSize;
		inv = 1.0f / g_menuBoxTabDuration;
		break;
	default:
		return;
	}
	m_FadeRate = target;
	m_FadeRate -= cur;
	m_FadeRate *= inv;
}

// FUNCTION: LEGORACERS2 0x418ba0
void cMenuBox::SetUpMenuBoxOverlays(int p_style, const sPoint& p_pos, const sPoint& p_size, int p_second)
{
	sPoint corner;
	sPoint origin;
	cOverlay** mainp;
	cOverlay** shadowp;
	int base;
	int i;
	cTextureRect* entry;
	if (p_second != 0) {
		corner = MenuBoxTabCornerSize;
		mainp = &m_pTabOverlays[0];
		shadowp = &m_pTabShadowOverlays[0];
		origin = p_pos;
		base = p_style == tMenuBoxStyleStandardAlt ? 0xe0 : 0xd7;
	}
	else {
		switch (p_style) {
		case tMenuBoxStylePause:
			corner = MenuBoxPauseCornerSize;
			break;
		case tMenuBoxStyleViewPort:
			corner = MenuBoxViewPortCornerSize;
			break;
		default:
			corner = MenuBoxStandardCornerSize;
			break;
		}
		mainp = &m_pOverlays[0];
		shadowp = &m_pShadowOverlays[0];
		origin = p_size;
		origin *= -0.5f;
		origin += p_pos;
		switch (p_style) {
		case tMenuBoxStyleStandardAlt:
			base = 0xbc;
			break;
		case tMenuBoxStylePause:
			base = 0xc5;
			break;
		case tMenuBoxStyleViewPort:
			base = 0xce;
			break;
		default:
			base = 0xb3;
			break;
		}
	}
	if (corner.m_X > p_size.m_X * 0.5f) {
		corner.m_X = p_size.m_X * 0.5f;
	}
	if (corner.m_Y > p_size.m_Y * 0.5f) {
		corner.m_Y = p_size.m_Y * 0.5f;
	}
	sPoint inner(p_size.m_X - (corner.m_X + corner.m_X), p_size.m_Y - (corner.m_Y + corner.m_Y));
	sPoint pos(0.0f, 0.0f);
	sPoint size(0.0f, 0.0f);
	sPoint shadow = p_size;
	shadow.m_X = MenuBoxShadowOffsetMult.m_X * shadow.m_X;
	shadow.m_Y = MenuBoxShadowOffsetMult.m_Y * shadow.m_Y;
	cOverlayTextureManager* mgr = gTheGameManager.pOverlayTextureManager;
	for (i = 0; i < 9; i++, mainp++, shadowp++) {
		switch (i) {
		case tMenuBoxPieceTopRight:
			pos.m_X = (p_size.m_X - corner.m_X) + pos.m_X;
			break;
		case tMenuBoxPieceBottomRight:
			pos.m_Y = (p_size.m_Y - corner.m_Y) + pos.m_Y;
			break;
		case tMenuBoxPieceBottomLeft:
			pos.m_X = pos.m_X - (p_size.m_X - corner.m_X);
			break;
		case tMenuBoxPieceTop:
			pos = origin;
			pos.m_X = origin.m_X + corner.m_X;
			size.m_X = inner.m_X;
			size.m_Y = corner.m_Y;
			break;
		case tMenuBoxPieceRight:
			pos = origin;
			pos.m_X = (p_size.m_X - corner.m_X) + origin.m_X;
			size.m_X = corner.m_X;
			size.m_Y = inner.m_Y;
			pos.m_Y += corner.m_Y;
			break;
		case tMenuBoxPieceBottom:
			pos = origin;
			pos.m_X = origin.m_X + corner.m_X;
			pos.m_Y = (p_size.m_Y - corner.m_Y) + pos.m_Y;
			size.m_X = inner.m_X;
			size.m_Y = corner.m_Y;
			break;
		case tMenuBoxPieceLeft:
			pos = origin;
			pos.m_Y = origin.m_Y + corner.m_Y;
			size.m_X = corner.m_X;
			size.m_Y = inner.m_Y;
			break;
		case tMenuBoxPieceCentre:
			pos = origin;
			pos.m_X = origin.m_X + corner.m_X;
			size = inner;
			pos.m_Y += corner.m_Y;
			break;
		default: // tMenuBoxPieceTopLeft
			pos = origin;
			size = corner;
			break;
		}
		(*mainp)->SetPosition(pos);
		(*mainp)->SetSize(size);
		entry = mgr->GetTextureRect(base + i);
		(*mainp)->SetTextureRect(*entry);
		(*mainp)->SetVisibility(1);
		if (m_CurrMenuTrans != 0) {
			(*mainp)->SetAlpha(200);
		}
		else {
			(*mainp)->SetAlpha(0xff);
		}
		sPoint shadowPos = pos;
		shadowPos += shadow;
		(*shadowp)->SetPosition(shadowPos);
		(*shadowp)->SetSize(size);
		(*shadowp)->SetTextureRect(*entry);
		(*shadowp)->SetVisibility(1);
	}
}

// FUNCTION: LEGORACERS2 0x418fd0
int cMenuBox::GetNextMenuType(int& p_style, int& p_extra)
{
	cMenuManager* menu = (cMenuManager*) m_pBoxedThing;
	int page = menu->NextMenuType;
	int cheats = page >= tMenuPlusCheats && page <= tMenuPlusUnlock && !gPauseMode.m_Paused; // PLUS
	if (cheats || (page >= FirstSecondariesMenu && page <= LastSecondariesMenu) || page == tMenuPlusLobby || page == tMenuButtonSymbols || page == tMenuPlusGraphics || page == tMenuPlusSlots || page == tMenuPlusSlotTo || page == tMenuPlusTour) { // PLUS
		// char local + if/else (as 0x410d70): the if/else folds to `and 1` after the char's movsx is fixed
		char c = ~menu->ActivePlayers;
		if (c & 1) {
			p_style = tMenuBoxStyleStandardAlt;
		}
		else {
			p_style = tMenuBoxStyleStandard;
		}
		p_extra = menu->MenuHasTab;
		return page;
	}
	if ((page >= FirstPauseMenu && page <= LastPauseMenu) || (page >= tMenuPlusCheats && page <= tMenuPlusUnlock) || page == tMenuPlusPauseSound || page == tMenuPostRace || page == tMenuTourCard) { // PLUS
		p_style = tMenuBoxStylePause;
		p_extra = menu->MenuHasTab;
		return page;
	}
	if (page == tMenuBootLoadGame || page == tMenuSparkyFoyer || page == tMenuSparkySaveGame || page == tMenuJumpPoint
		|| page == tMenuBonusAward) {
		p_style = tMenuBoxStyleStandard;
		p_extra = menu->MenuHasTab;
		return page;
	}
	p_style = page != tMenuLoadSaveYesNo ? tMenuBoxStyleNone : tMenuBoxStyleStandard;
	p_extra = menu->MenuHasTab;
	return page;
}

// FUNCTION: LEGORACERS2 0x419090
int cMenuBox::GetMenuBoxPosAndSize(int p_style, sPoint& p_pos, sPoint& p_size, sPoint& p_extraPos,
	sPoint& p_extraSize, int& p_dim)
{
	sPoint corner;
	sPoint min;
	sPoint max;
	sPoint extraMin;
	sPoint extraMax;
	int hasExtra;
	if (p_style != tMenuBoxStyleNone) {
		switch (p_style) {
		case tMenuBoxStylePause:
			corner = MenuBoxPauseBorderSize;
			break;
		case tMenuBoxStyleViewPort:
			corner = MenuBoxViewPortBorderSize;
			break;
		default:
			corner = MenuBoxStandardBorderSize;
			break;
		}
		min.m_X = 1.0f;
		min.m_Y = 1.0f;
		max.m_X = 0.0f;
		max.m_Y = 0.0f;
		extraMin.m_X = 1.0f;
		extraMin.m_Y = 1.0f;
		extraMax.m_X = 0.0f;
		extraMax.m_Y = 0.0f;
		hasExtra = 0;
		switch (m_Mode) {
		case tMenuBoxModeMenu: {
			cMenuManager* menu = (cMenuManager*) m_pBoxedThing;
			if (!menu->GetMenuBounds(min, max)) {
				return 0;
			}
			if (menu->MenuHasTab != 0) {
				hasExtra = 1;
				menu->GetMenuTabBounds(extraMin, extraMax);
			}
			p_dim = menu->MenuTransparent;
			break;
		}
		case tMenuBoxModeMenuItem:
		case tMenuBoxModeYesNoSubMenu: {
			cMenuItem* item = (cMenuItem*) m_pBoxedThing;
			min = item->BoundsMin;
			max = item->BoundsMax;
			if (item->NeedsTab != 0) {
				hasExtra = 1;
				extraMin = item->MenuItemTabBoundMin;
				extraMax = item->MenuItemTabBoundMax;
			}
			p_dim = (p_style == tMenuBoxStyleViewPort);
			break;
		}
		case tMenuBoxModeMessageBox:
			((cMessageBox*) m_pBoxedThing)->GetBounds(min, max);
			p_dim = 0;
			break;
		}
		min.m_X = min.m_X - corner.m_X;
		min.m_Y = min.m_Y - corner.m_Y;
		p_pos = min;
		float mx = max.m_X;
		max.m_X = mx + corner.m_X;
		float my = max.m_Y;
		max.m_Y = my + corner.m_Y;
		p_pos.m_X = (max.m_X + p_pos.m_X) * 0.5f;
		p_pos.m_Y = (max.m_Y + p_pos.m_Y) * 0.5f;
		p_size = max;
		p_size.m_X = p_size.m_X - min.m_X;
		p_size.m_Y = p_size.m_Y - min.m_Y;
		if (hasExtra) {
			p_extraPos = extraMin;
			p_extraSize = extraMax;
			p_extraSize.m_X = p_extraSize.m_X - p_extraPos.m_X;
			p_extraSize.m_Y = p_extraSize.m_Y - p_extraPos.m_Y;
			p_extraPos.m_X = MenuBoxTabOffset.m_X + p_extraPos.m_X;
			p_extraPos.m_Y = MenuBoxTabOffset.m_Y + p_extraPos.m_Y;
			p_extraSize.m_X = p_extraSize.m_X - MenuBoxTabOffset.m_X;
			p_extraPos.m_Y = p_extraPos.m_Y - MenuBoxTabBorderSize.m_Y;
			p_extraSize.m_X = MenuBoxTabBorderSize.m_X + p_extraSize.m_X;
			p_extraSize.m_Y = MenuBoxTabBorderSize.m_Y + p_extraSize.m_Y;
			p_extraSize.m_Y = p_extraSize.m_Y + MenuBoxTabBorderSize.m_Y;
			return 1;
		}
		p_extraPos = sPoint(0.0f, 0.0f);
		p_extraSize = sPoint(0.0f, 0.0f);
		return 1;
	}
	else {
		p_pos = sPoint(0.0f, 0.0f);
		p_size = sPoint(0.0f, 0.0f);
		p_extraPos = sPoint(0.0f, 0.0f);
		p_extraSize = sPoint(0.0f, 0.0f);
		p_dim = 0;
		return 1;
	}
}

// PS2 cMenuBoxManager::cMenuBoxManager() (Menu Box.cpp, out of line). Its code is identical to String24's clearing
// constructor, so the linker folded the two (Secondaries.cpp's `new cMenuBoxManager` calls 0x4a2170).
// FUNCTION: LEGORACERS2 0x4a2170 FOLDED
cMenuBoxManager::cMenuBoxManager()
{
	memset(pMenuBoxes, 0, sizeof(pMenuBoxes));
}

// PS2 out-of-line dtor; empty on PC, ICF-folded into the shared ret 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cMenuBoxManager::~cMenuBoxManager()
{
}

// FUNCTION: LEGORACERS2 0x419410
void cMenuBoxManager::Initialise()
{
	m_CurrMenuType = tMenuTypeInvalid;
	m_NextMenuType = tMenuTypeInvalid;
	m_Mode = tMBMModeOff;
	cMenuBox** box = pMenuBoxes;
	for (int i = 6; i; i--) {
		if (*box == 0) {
			cMenuBox* tip = new cMenuBox;
			*box = tip;
			tip->Initialise();
		}
		box++;
	}
	pMenuBoxes[1]->m_OverlayLayer = 10;
}

// FUNCTION: LEGORACERS2 0x419470
void cMenuBoxManager::ShutDown()
{
	if (m_Mode) {
		gTheGameManager.pOverlayTextureManager->RemoveMenuBoxTextures(m_Mode);
	}
	cMenuBox** box = &pMenuBoxes[5];
	for (int i = 6; i; i--) {
		if (*box) {
			(*box)->ShutDown();
			if (*box) {
				delete *box;
			}
			*box = 0;
		}
		box--;
	}
}

// FUNCTION: LEGORACERS2 0x4194c0
void cMenuBoxManager::Begin(eMBMMode p_hud)
{
	if (m_Mode == tMBMModeOff && p_hud != tMBMModeOff) {
		m_Mode = p_hud;
		gTheGameManager.pOverlayTextureManager->LoadMenuBoxTextures(p_hud);
		SwitchOnOff(1);
	}
}

// FUNCTION: LEGORACERS2 0x4194f0
void cMenuBoxManager::End()
{
	if (m_Mode) {
		gTheGameManager.pOverlayTextureManager->RemoveMenuBoxTextures(m_Mode);
		SwitchOnOff(0);
		m_Mode = tMBMModeOff;
	}
}

// FUNCTION: LEGORACERS2 0x419520
void cMenuBoxManager::Update(float p_time)
{
	if (m_Active && m_Mode) {
		cMenuManager* menu = gTheGameManager.pMenuManager;
		if (menu->CurrMenuType != m_CurrMenuType) {
			m_CurrMenuType = menu->CurrMenuType;
			int count = 3;
			cMenuBox** box = &pMenuBoxes[3];
			cMenuItem** item = menu->pMenuItems;
			for (int i = cMenuManager::c_items; i; i--) {
				cMenuItem* it = *item;
				if (it && it->Active && it->NeedsMenuBox) {
					count++;
					(*box++)->Begin(tMenuBoxModeMenuItem, it);
				}
				item++;
			}
			for (; count <= 5; count++) {
				pMenuBoxes[count]->End();
			}
		}
		if (menu->NextMenuType != m_NextMenuType) {
			m_NextMenuType = menu->NextMenuType;
			cMenuBox** box = &pMenuBoxes[3];
			for (int n = 3; n; n--) {
				(*box)->Fade();
				box++;
			}
		}
		cMenuBox* box2 = pMenuBoxes[2];
		if (menu->m_YesNoSubMenuActive != 0) {
			if (box2->m_Mode == tMenuBoxModeOff) {
				box2->Begin(tMenuBoxModeYesNoSubMenu, menu->m_pYesNoSubItem);
			}
		}
		else if (box2->m_Mode != tMenuBoxModeOff) {
			box2->End();
		}
		cMessageBox* pair = gTheGameManager.pSecondaryManager->pMessageBox;
		cMenuBox* box1 = pMenuBoxes[1];
		eMenuBoxMode kind = box1->m_Mode;
		if (pair->m_Texts[0] != 0) {
			if (kind == tMenuBoxModeOff) {
				box1->Begin(tMenuBoxModeMessageBox, pair);
			}
		}
		else {
			eMenuBoxFadeMode phase = box1->m_FadeMode;
			if (kind != tMenuBoxModeOff && phase != tMenuBoxFadeModeShrinkTab && phase != tMenuBoxFadeModeShrinkBox) {
				box1->Fade();
			}
		}
		cMenuBox** box = pMenuBoxes;
		for (int n = 6; n; n--) {
			(*box)->Update(p_time);
			box++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x419680
void cMenuBoxManager::SwitchOnOff(int p_enable)
{
	// 0x4196a8 is the tail of this function (the hide loop), not a function of its own.
	if (m_Mode != tMBMModeOff || p_enable != 0) {
		m_Active = p_enable;
		if (p_enable != 0) {
			pMenuBoxes[0]->Begin(tMenuBoxModeMenu, gTheGameManager.pMenuManager);
			return;
		}
		cMenuBox** box = pMenuBoxes;
		for (int i = 6; i; i--) {
			(*box)->End();
			box++;
		}
	}
}
