#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Message Box.h"
#include "Game Code/Overlay/Font.h"

#include "Game Code/Game Control/Game View.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Localisation Strings.h"

// Compilation unit 0x4239d0 - 0x423e10. It starts with the maths.h 2 pi initialiser
// (0x4239d0 / 0x4239e0).

// GLOBAL: LEGORACERS2 0x5303b8
static const float k_messageTextScale = 0.6f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5303bc
static const float k_messageLineSpacing = 0.1f; // UNSURE-NAME

// FUNCTION: LEGORACERS2 0x4239f0
cMessageBox::cMessageBox()
{
	for (int i = 0; i < 2; i++) {
		m_Texts[i] = 0;
	}
}

// PS2 out-of-line dtor; empty on PC, ICF-folded into the shared ret 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cMessageBox::~cMessageBox()
{
}

// PS2 name (no PC body; return type not attested). Empty on PC, ICF-folded into the shared ret 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cMessageBox::Initialise()
{
}

// FUNCTION: LEGORACERS2 0x423a00 FOLDED
void cMessageBox::ShutDown()
{
	cTextString** text = &m_Texts[1];
	int i = 2;
	do {
		if (*text) {
			(*text)->Free();
			*text = 0;
		}
		text--;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x423a30
void cMessageBox::Begin(int p_id, const sPoint& p_pos, float p_maxWidth)
{
	cTextString** text = m_Texts;
	int i = 2;
	sPoint pos;
	do {
		if (*text == 0) {
			sTextStringProps desc;
			desc.m_font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle];
			desc.Layer = 0xb;
			*text = gOverlayManager.GetTextString(desc, -1);
		}
		(*text)->SetText(-1, 0, 0);
		text++;
		i--;
	} while (i);

	wchar_t* str = 0;
	gTheGameManager.pLocalisationStringsManager->GetString(p_id, str);
	if (str) {
		pos = p_pos;
		float scale = k_messageTextScale;
		m_Texts[0]->SetScale(scale);
		m_Texts[0]->SetPosition(pos, -1);
		m_Texts[0]->SetText(str, 9, 0);
		if (m_Texts[0]->StringWidth > p_maxWidth) {
			static wchar_t TextBuffer[300]; // the text split over the two lines

			int len = 0;
			wchar_t* p = str;
			while (*p++ != 0) {
				len++;
			}
			// Break the line at the space nearest the middle (at the middle itself when there is none).
			int split = len >> 1;
			wchar_t* mid = &str[len >> 1];
			for (int j = 0; j <= (len >> 1); j++) {
				if (mid[j] == L' ') {
					split = (len >> 1) + j;
					break;
				}
				if (mid[-j] == L' ') {
					split = (len >> 1) - j;
					break;
				}
			}
			wchar_t* src = str;
			wchar_t* dst = TextBuffer;
			int i;
			for (i = 0; i <= split; i++) {
				*dst++ = *src++;
			}
			*dst = 0;
			dst++;
			m_Texts[0]->SetScale(scale);
			m_Texts[0]->SetText(TextBuffer, 9, 0);
			float w0 = m_Texts[0]->StringWidth;
			if (w0 > p_maxWidth) {
				scale = (p_maxWidth / w0) * scale;
			}
			wchar_t* second = dst;
			for (i = split + 1; i < len; i++) {
				*dst++ = *src++;
			}
			*dst = 0;
			m_Texts[1]->SetScale(scale);
			m_Texts[1]->SetText(second, 9, 0);
			float w1 = m_Texts[1]->StringWidth;
			if (w1 > p_maxWidth) {
				scale = (p_maxWidth / w1) * scale;
			}
			m_Texts[0]->SetScale(scale);
			m_Texts[0]->SetPosition(pos, -1);
			m_Texts[0]->SetText(TextBuffer, 9, 0);
			pos.m_Y = k_messageLineSpacing * scale + pos.m_Y;
			m_Texts[1]->SetScale(scale);
			m_Texts[1]->SetPosition(pos, -1);
			m_Texts[1]->SetText(second, 9, 0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x423a00 FOLDED
void cMessageBox::End()
{
	cTextString** text = &m_Texts[1];
	int i = 2;
	do {
		if (*text) {
			(*text)->Free();
			*text = 0;
		}
		text--;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x423d00
void cMessageBox::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cTextString** text = m_Texts;
	int i = 2;
	do {
		if (*text) {
			(*text)->SetClipWindow(p_min, p_max);
		}
		text++;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x423d30
void cMessageBox::GetBounds(sPoint& p_min, sPoint& p_max)
{
	if (m_Texts[0] == 0) {
		p_min = sPoint(1.0f, 1.0f);
		p_max = sPoint(0.0f, 0.0f);
		return;
	}

	cTextString** text = m_Texts;
	int i = 2;
	do {
		if (*text && (*text)->Text[0]) {
			sPoint tmin;
			sPoint tmax;
			(*text)->GetStringBounds(tmin, tmax);
			if (tmin.m_X < p_min.m_X) {
				p_min.m_X = tmin.m_X;
			}
			if (tmin.m_Y < p_min.m_Y) {
				p_min.m_Y = tmin.m_Y;
			}
			if (tmax.m_X > p_max.m_X) {
				p_max.m_X = tmax.m_X;
			}
			if (tmax.m_Y > p_max.m_Y) {
				p_max.m_Y = tmax.m_Y;
			}
		}
		text++;
		i--;
	} while (i);
}
