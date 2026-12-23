#include "port/input.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Overlay/Text Box.h"
#include "Game Code/Overlay/Font.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Game Objects/Lego Racer.h"

#include "Engine/Core/Random.h"
#include "Engine/Render/Special Chars.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Game Control/Game Data.h"

#include <stdio.h>
#include <string.h>
#include "Game Code/Front End/Menu.h"
#include "Game Code/Front End/Plus Cheats.h" // PLUS

// Static initialisers: 0x4377b0 / 0x4377c0 (2 pi, from maths.h), then the globals below in order
// (0x4377d0 - 0x437950, one jmp thunk and one initialiser each).

// Layout constants, screen fractions.
// GLOBAL: LEGORACERS2 0x56c028
const sPoint TextBoxCornerSize(0.0225f, 0.0299f);  // frame piece size
// GLOBAL: LEGORACERS2 0x56c2d8
const sPoint TextBoxHeadSize(0.1104f, 0.1224f);  // icon size
// GLOBAL: LEGORACERS2 0x56c020
const sPoint TextBoxHeadOffset(0.0146f, 0.0182f);  // icon offset
// GLOBAL: LEGORACERS2 0x56c2d0
const sPoint TextBoxTextOffset(0.01f, 0.02f);      // text offset
// GLOBAL: LEGORACERS2 0x56bfd0
const sPoint TextBoxArrowSize(0.0186f, 0.0221f);  // "more text" cursor size
// GLOBAL: LEGORACERS2 0x56bfc8
const sPoint TextBoxArrowOffset(0.0f, 0.01f);       // cursor offset

// GLOBAL: LEGORACERS2 0x530a00
const float g_textBoxLineSpacing = 0.0f; // extra space between text lines. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530a04
const float g_textBoxDefaultSpeed = 0.1f; // default text reveal speed. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530a08
const float g_textBoxSkipDelay = 0.6f; // UNSURE-NAME

// The three control codes that CheckForButtonString replaces (strings at 0x541b28).
// GLOBAL: LEGORACERS2 0x541b1c
static const char* SpecialStrings[3] = {"~~ACC", "~~BRK", "~~REV"};

// FUNCTION: LEGORACERS2 0x437970
cTextBox::cTextBox(sInitTextBox* p_desc)
	: cObject(tGeneral, p_desc, 0), Active(0), CurrNPCID(-1), TextFinished(0), m_PlayerIndex(0), TextSpeed(1.0f), pJibberSound(0),
	  CurrJibberIndex(-1), SoundTimer(0), pNameString(0)
{
	for (int line = 0; line < 4; line++) {
		pString[line] = 0;
	}
	for (int i = 0; i < 11; i++) {
		pOverlay[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x437a20
cTextBox::~cTextBox()
{
}

// SYNTHETIC: LEGORACERS2 0x437a00
// cTextBox::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x437a30
void cTextBox::InitialiseObject()
{
	cObject::InitialiseObject();
	TextBoxCharTime = g_textBoxDefaultSpeed;
}

// FUNCTION: LEGORACERS2 0x437a50
void cTextBox::ShutDownObject()
{
	cTextString** text = &pString[3];
	int i = 4;
	do {
		if (*text != 0) {
			(*text)->Free();
			*text = 0;
		}
		text--;
		i--;
	} while (i != 0);

	if (pNameString != 0) {
		pNameString->Free();
		pNameString = 0;
	}

	cOverlay** sprite = &pOverlay[10];
	i = 11;
	do {
		if (*sprite != 0) {
			(*sprite)->Free();
			*sprite = 0;
		}
		sprite--;
		i--;
	} while (i != 0);

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x437ac0
int cTextBox::UpdateObject(float p_dt)
{
	if (Active == 0) {
		return 0;
	}

	UpdateJibber(p_dt);
	if (TextFinished != 0) {
		return 0;
	}

	TextBoxTimer = p_dt * TextSpeed + TextBoxTimer;
	if (TextBoxTimer >= g_textBoxSkipDelay && CheckForDownPress() != 0) {
		TextBoxTimer = 0.0f;
		LineWaitTime = 0.0f;
	}

	if (NumLinesDisplayed >= NumLines && !(TextBoxTimer < LineWaitTime)) {
		TextFinished = 1;
		TextBoxCharTime = g_textBoxDefaultSpeed;
		return 1;
	}

	if (!(TextBoxTimer < LineWaitTime)) {
		int next = (PrevStringIndex + 1) % MaxLines;
		TextBoxTimer = TextBoxTimer - LineWaitTime;
		cFont* font = GetFontManager()->m_pFonts[FontHandleTextBox];
		float lineHeight = font->GetHeight() + g_textBoxLineSpacing;

		// Scroll the lines that are already shown.
		for (int i = 1; i < MaxLines; i++) {
			int line = NumLinesDisplayed - i;
			if (line < 0) {
				break;
			}
			int index = next - i;
			if (index < 0) {
				index += MaxLines;
			}
			pString[index]->SetText(Lines[line], 0, 0);
		}

		sPoint pos;
		if (NumLinesDisplayed >= MaxLines) {
			for (int i = 0; i < MaxLines; i++) {
				if (i != next) {
					pos = sPoint(0.0f, -lineHeight);
					pString[i]->MovePosition(pos);
				}
			}
		}

		int shown = NumLinesDisplayed;
		if (shown > MaxLines - 1) {
			shown = MaxLines - 1;
		}
		pos = TextBoxPos;
		pos.m_X += TextBoxHeadSize.m_X + TextBoxHeadOffset.m_X;
		pos += TextBoxTextOffset;
		pos.m_Y += (float) (shown + 1) * lineHeight;
		pString[next]->SetPosition(pos, -1);
		pString[next]->SetText(Lines[NumLinesDisplayed], 0, 0);
		int length = pString[next]->GetNumChars();
		LineWaitTime = (float) length * TextBoxCharTime;
		pString[next]->SetText(Lines[NumLinesDisplayed], 0x10, TextBoxCharTime / TextSpeed);
		PrevStringIndex = next;
		NumLinesDisplayed++;
		if (NumLinesDisplayed >= NumLines) {
			pOverlay[10]->SetVisibility(0);
		}
	}

	if (NumLinesDisplayed < NumLines) {
		if (((int) (TextBoxTimer * 100.0f) & 0x7f) < 0x40) {
			pOverlay[10]->SetVisibility(1);
		}
		else {
			pOverlay[10]->SetVisibility(0);
		}
	}
	return 1;
}

// The part of a frame side between its two corner pieces.
static inline float FrameSpan(float p_size, float p_piece)
{
	return p_size - p_piece;
}

// FUNCTION: LEGORACERS2 0x437dc0
void cTextBox::Begin(wchar_t* p_text, const sPoint& p_pos, const sPoint& p_size, int p_speaker,
							eTextBoxJibberFlags p_mode, int p_maxLines, int p_player)
{
	sPoint size = p_size;
	cOverlayTextureManager* res = gTheGameManager.pOverlayTextureManager;

	CurrNPCID = p_speaker;
	Active = 1;
	TextFinished = 0;
	m_JibberFlags = p_mode;
	m_PlayerIndex = p_player;
	TextBoxTimer = 0;
	LineWaitTime = 0;
	TextBoxPos = p_pos;
	MaxLines = p_maxLines;
	NumLinesDisplayed = 0;
	PrevStringIndex = -1;
	CurrJibberIndex = -1;

	// The nine frame pieces, the icon and the cursor are sprites made from the templates.
	sOverlayProps desc;
	desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] = TextBoxCornerSize;
	desc.Transparency = tAdditiveAlphaOptimised;

	cOverlay** sprite = &pOverlay[0];
	const cTextureRect* tpl = res->GetTextureRect(40);
	int i = 9;
	do {
		desc.Texture = *tpl;
		if (*sprite == 0) {
			*sprite = gOverlayManager.GetOverlay(desc);
		}
		(*sprite)->SetLayer(5);
		sprite++;
		tpl++;
		i--;
	} while (i != 0);

	if (pOverlay[9] == 0) {
		pOverlay[9] = gOverlayManager.GetOverlay(desc);
	}
	pOverlay[9]->SetLayer(6);

	desc.Texture = *res->GetTextureRect(49);
	if (pOverlay[10] == 0) {
		pOverlay[10] = gOverlayManager.GetOverlay(desc);
	}
	pOverlay[10]->SetLayer(6);

	// The texts: the speaker's name and four lines.
	sTextStringProps textDesc;
	textDesc.m_font = GetFontManager()->m_pFonts[FontHandleTextBox];
	textDesc.Layer = 6;
	if (pNameString == 0) {
		pNameString = gOverlayManager.GetTextString(textDesc, -1);
	}
	cTextString** line = &pString[0];
	int j = 4;
	do {
		if (*line == 0) {
			*line = gOverlayManager.GetTextString(textDesc, -1);
		}
		line++;
		j--;
	} while (j != 0);

	float height = (TextBoxArrowSize.m_Y + TextBoxArrowOffset.m_Y) + SplitUpText(p_text, size);
	if (height < (TextBoxHeadOffset.m_Y + TextBoxHeadOffset.m_Y) + TextBoxHeadSize.m_Y) {
		height = (TextBoxHeadOffset.m_Y + TextBoxHeadOffset.m_Y) + TextBoxHeadSize.m_Y;
	}
	if (size.m_Y <= 0.0f) {
		size.m_Y = height;
	}

	sPoint textPos = TextBoxPos;
	textPos.m_X = ((TextBoxHeadSize.m_X + TextBoxHeadOffset.m_X) + textPos.m_X) + TextBoxTextOffset.m_X;
	textPos.m_Y = textPos.m_Y + TextBoxTextOffset.m_Y;

	if (p_speaker == tNPCTypePlayer1 || p_speaker == tNPCTypePlayer2) {
		const char* name;
		if (p_speaker == tNPCTypePlayer1) {
			name = "~~1UP";
		} else {
			name = "~~2UP";
		}
		char buffer[8];
		strcpy(buffer, name);
		pNameString->SetText((unsigned char*) buffer, 0, 0);
	} else {
		pNameString->SetText(g_textBoxSpeakers[p_speaker].m_TextId, 0, 0);
	}
	pNameString->SetPosition(textPos, -1);
	pNameString->SetColour(NiceRedColour);

	// The speaker's icon.
	int icon;
	if (p_speaker == tNPCTypePlayer1 || p_speaker == tNPCTypePlayer2) {
		icon = res->GetPlayerFaceIndex(&gpRaceData->RacerData[p_speaker - tNPCTypePlayer1].Character);
		if (PlusCheats::Alien(p_speaker - tNPCTypePlayer1)) {
			icon = -1; // PLUS: the game has no picture of an alien's face
		}
	} else {
		icon = g_textBoxSpeakers[p_speaker].m_Icon;
	}
	if (icon == -1) {
		pOverlay[9]->SetVisibility(0);
	} else {
		sPoint iconSize = TextBoxHeadSize;
		sPoint iconPos = p_pos;
		iconPos += TextBoxHeadOffset;
		pOverlay[9]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(icon));
		pOverlay[9]->SetPosition(iconPos);
		pOverlay[9]->SetSize(iconSize);
	}

	// The frame: corners 0 - 3, top 4, right 5, bottom 6, left 7, centre 8.
	sPoint pos = p_pos;
	pOverlay[0]->SetPosition(pos);
	pos.m_X = FrameSpan(size.m_X, TextBoxCornerSize.m_X) + pos.m_X;
	pOverlay[1]->SetPosition(pos);
	pos.m_Y = FrameSpan(size.m_Y, TextBoxCornerSize.m_Y) + pos.m_Y;
	pOverlay[2]->SetPosition(pos);
	pos.m_X = p_pos.m_X;
	pOverlay[3]->SetPosition(pos);

	sPoint edge;
	edge.m_X = size.m_X - (TextBoxCornerSize.m_X + TextBoxCornerSize.m_X);
	edge.m_Y = TextBoxCornerSize.m_Y;
	pos = p_pos;
	pos.m_X = pos.m_X + TextBoxCornerSize.m_X;
	pOverlay[4]->SetPosition(pos);
	pOverlay[4]->SetSize(edge);
	pos.m_Y = FrameSpan(size.m_Y, TextBoxCornerSize.m_Y) + pos.m_Y;
	pOverlay[6]->SetPosition(pos);
	pOverlay[6]->SetSize(edge);

	edge.m_X = TextBoxCornerSize.m_X;
	edge.m_Y = size.m_Y - (TextBoxCornerSize.m_Y + TextBoxCornerSize.m_Y);
	pos = p_pos;
	pos.m_Y = pos.m_Y + TextBoxCornerSize.m_Y;
	pOverlay[7]->SetPosition(pos);
	pOverlay[7]->SetSize(edge);
	pos.m_X = FrameSpan(size.m_X, TextBoxCornerSize.m_X) + pos.m_X;
	pOverlay[5]->SetPosition(pos);
	pOverlay[5]->SetSize(edge);

	pos = p_pos;
	edge.m_X = size.m_X - (TextBoxCornerSize.m_X + TextBoxCornerSize.m_X);
	edge.m_Y = size.m_Y - (TextBoxCornerSize.m_Y + TextBoxCornerSize.m_Y);
	pos += TextBoxCornerSize;
	pOverlay[8]->SetPosition(pos);
	pOverlay[8]->SetSize(edge);

	// The cursor in the lower right corner.
	sPoint cursorPos = p_pos;
	sPoint cursorSize = TextBoxArrowSize;
	cursorPos.m_X = ((size.m_X - TextBoxArrowSize.m_X) * 0.5f + cursorPos.m_X) + TextBoxArrowOffset.m_X;
	cursorPos.m_Y = ((size.m_Y - TextBoxArrowSize.m_Y) - TextBoxArrowOffset.m_Y) + cursorPos.m_Y;
	pOverlay[10]->SetPosition(cursorPos);
	pOverlay[10]->SetSize(cursorSize);

	StartJibber();
}

// Hide the box: stop the voice and release the sprites and texts.
// FUNCTION: LEGORACERS2 0x438540
void cTextBox::End()
{
	Active = 0;
	EndJibber();

	int i;
	for (i = 3; i >= 0; i--) {
		if (pString[i] != 0) {
			pString[i]->Free();
			pString[i] = 0;
		}
	}

	if (pNameString != 0) {
		pNameString->Free();
		pNameString = 0;
	}

	for (i = 10; i >= 0; i--) {
		if (pOverlay[i] != 0) {
			pOverlay[i]->Free();
			pOverlay[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4385c0
float cTextBox::SplitUpText(wchar_t* p_text, const sPoint& p_width)
{
	if (p_text == 0) {
		return 0.0f;
	}

	static wchar_t CharBuffer[0x100];
	static wchar_t Word[32];

	float maxWidth = ((p_width.m_X - (TextBoxTextOffset.m_X + TextBoxTextOffset.m_X)) - TextBoxHeadOffset.m_X) - TextBoxHeadSize.m_X;
	cFont* font = GetFontManager()->m_pFonts[FontHandleTextBox];
	float lineHeight = font->GetHeight() + g_textBoxLineSpacing;
	float spaceWidth = font->GetSpaceWidth();

	int consumed;
	int copied;
	CopyOverText(p_text, CharBuffer, 0x100, consumed, copied);

	int numWords = 0;
	NumLines = 0;
	wchar_t* next = p_text + consumed;
	wchar_t* line = Lines[0];
	wchar_t* word = Word;
	wchar_t* src = CharBuffer;
	float lineWidth = 0;
	float wordWidth = 0;
	float charWidth = 0;
	wchar_t* saved = 0;
	int inMacro = 0;
	int newLine = 0;
	int finished = 0;

	while (!finished) {
		if (src[0] == 'X' && src[1] == 'X' && src[2] == 'X' && !inMacro) {
			// "XXX": the player's name.
			saved = src + 3;
			inMacro = 1;
			src = gpGameData->m_PlayerName[m_PlayerIndex].Chars;
			continue;
		}

		if (src[0] == '~' && !inMacro) {
			wchar_t* text = 0;
			int length = CheckForButtonString(src, text);
			if (length != 0) {
				inMacro = 1;
				saved = src + length;
				src = (wchar_t*) text;
				continue;
			}
		}

		if (src[0] == 0) {
			if (inMacro == 1) {
				inMacro = 0;
				src = saved;
				continue;
			}
			finished = 1;
			newLine = 1;
		} else if (src[0] == '\\' && src[1] == 'n') {
			newLine = 1;
			src += 2;
		} else if (src[0] == '\n') {
			src += 1;
		}

		if (src[0] == ' ' || newLine == 1) {
			// End of a word: append it to the current line.
			if (numWords > 0) {
				*line++ = ' ';
			}
			*word = 0;
			wchar_t* source = Word;
			while (1) {
				if (*source == 0) {
					break;
				}
				*line++ = *source;
				source++;
			}
			lineWidth = lineWidth + spaceWidth;
			word = Word;
			numWords++;
			wordWidth = 0;
		} else {
			if (src[0] == '_' || src[0] == '\n') {
				src[0] = ' ';
			}
			int length = 1;
			if (font->GetCharacterWidth(src, length, charWidth)) {
				wordWidth = charWidth + wordWidth;
				lineWidth = charWidth + lineWidth;
				if (lineWidth > maxWidth && !(wordWidth > maxWidth)) {
					newLine = 1;
				}
			}
			int n = length;
			if (n > 0) {
				do {
					*word++ = *src++;
					n--;
				} while (n != 0);
			}
			src--;
		}

		if (newLine == 1) {
			if (NumLines < 0x18) {
				*line = 0;
				NumLines++;
				lineWidth = wordWidth;
				numWords = 0;
				line = Lines[NumLines];
				newLine = 0;
			} else {
				finished = 1;
			}
		}

		src++;
		if (src - CharBuffer < copied) {
			continue;
		}
		if (finished) {
			break;
		}
		if (!inMacro) {
			CopyOverText(next, CharBuffer, 0x100, consumed, copied);
			src = CharBuffer;
			next = next + consumed;
		}
	}

	int count = NumLines;
	if (count > MaxLines) {
		count = MaxLines;
	}
	return (float) (count + 1) * lineHeight + TextBoxTextOffset.m_Y;
}

// FUNCTION: LEGORACERS2 0x438940
void cTextBox::CopyOverText(wchar_t* p_text, wchar_t* p_out, int p_max, int& p_consumed, int& p_copied)
{
	static wchar_t CharBuffer[0x40];

	wchar_t* src = p_text;
	wchar_t* out = p_out;
	int limit = p_max - (p_max >> 2);
	int hardLimit = limit + 0x10;
	if (!(hardLimit < p_max)) {
		hardLimit = p_max - 1;
	}

	wchar_t* saved;
	wchar_t* expanded;
	int remaining = 0;
	int length;
	p_consumed = 0;
	p_copied = 0;
	int inside = 0;
	cSpecialCharManager* glyphs = gOverlayManager.pSpecialCharManager;
	int full = 0;

	for (;;) {
		if (inside) {
			if (remaining > 0) {
				remaining--;
				if (remaining == 0) {
					inside = 0;
				}
			}
			else if (*src == 0) {
				src = saved;
				inside = 0;
			}
		}
		else if (*src == 0) {
			break;
		}
		if (!inside && glyphs != 0) {
			if (glyphs->IsCharASpecialCharIcon(src, length)) {
				remaining = length;
				inside = 1;
				if (!full) {
					p_consumed += length;
				}
			}
			else {
				expanded = CharBuffer;
				if (glyphs->IsCharASpecialCharString(src, length, expanded)) {
					*expanded = 0;
					inside = 1;
					saved = src + length;
					src = CharBuffer;
					if (!full) {
						p_consumed += length;
					}
				}
			}
		}
		*out++ = *src++;
		if (full) {
			if (!inside && out - p_out > hardLimit) {
				break;
			}
		}
		else {
			if (!inside) {
				(p_consumed)++;
			}
			(p_copied)++;
			if (!inside && p_copied > limit) {
				full = 1;
			}
		}
	}

	*out = 0;
}

// FUNCTION: LEGORACERS2 0x438ac0
int cTextBox::CheckForButtonString(const wchar_t* p_text, wchar_t*& p_out)
{
	// The count of the control codes, named: its uses fold, the constant itself stays in .rdata (0x530a0c, after
	// the unit's named floats). The name is not known (PS2 folds it; no dead data in Text Box.cpp).
	static const int NumSpecialStrings = 3;
	int index = 0;
	do {
		const char* special = SpecialStrings[index];
		int length = 0;
		const wchar_t* text = p_text;
		int match = 1;
		while (*special != 0) {
			length++;
			if (*special++ != *text++) {
				match = 0;
				break;
			}
		}
		if (match) {
			p_out = (wchar_t*) Input::ButtonText(m_PlayerIndex, Input::eAction_Accelerate + index); // PLUS
			return length;
		}
		index++;
	} while (index < NumSpecialStrings);
	return 0;
}

// FUNCTION: LEGORACERS2 0x438b50
void cTextBox::SetTextSpeed(float p_speed)
{
	TextSpeed = p_speed;
	if (pJibberSound != 0) {
		float pitch;
		if (p_speed == 0.0f) {
			pitch = 1.0f;
		} else {
			pitch = p_speed;
		}
		pJibberSound->SetPitch(pitch);
	}

	cTextString** text = &pString[0];
	int i = 4;
	do {
		if (*text != 0) {
			float speed;
			if (p_speed == 0.0f) {
				speed = 3.4028235e38f; // FLT_MAX: a literal (the original's sits between the two vtables)
			} else {
				speed = TextBoxCharTime / p_speed;
			}
			(*text)->Desc.WorkTime = speed;
		}
		text++;
		i--;
	} while (i != 0);
}

// FUNCTION: LEGORACERS2 0x438be0
int cTextBox::CheckForDownPress()
{
	if (gTheGameManager.GetGameState() != tGSSecondaries) {
		for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
			if (gpRaceData->RacerData[i].ControlType == tRacerControlHuman) {
				sEdgeControlData* info = gpRaceData->m_pRacer[i]->GetEdgeControlData(0);
				if ((info->AxesBits & 8) != 0) {
					return 1;
				}
			}
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x438c40
void cTextBox::StartJibber()
{
	EndJibber();
	if (m_JibberFlags != tTextBoxJibberFlagNoJibber && CurrNPCID > -1 && g_textBoxSpeakers[CurrNPCID].m_VoiceSet != -1) {
		pJibberSound = GetRandomJibber(CurrNPCID, CurrJibberIndex);
		pJibberSound->SetPitch(TextSpeed);
		pJibberSound->StartSound();
	}
}

// FUNCTION: LEGORACERS2 0x438c90
void cTextBox::EndJibber()
{
	if (pJibberSound != 0) {
		pJibberSound->StopSound();
		pJibberSound = 0;
	}
	SoundTimer = 0;
}

// FUNCTION: LEGORACERS2 0x438cb0
void cTextBox::UpdateJibber(float p_dt)
{
	if (m_JibberFlags == tTextBoxJibberFlagNoJibber || CurrNPCID <= -1 || g_textBoxSpeakers[CurrNPCID].m_VoiceSet == -1) {
		EndJibber();
		return;
	}

	if (pJibberSound != 0) {
		SoundTimer = p_dt + SoundTimer;
		if (SoundTimer < 0.05f) {
			return;
		}
		cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
		int id = pJibberSound->GetSoundIndex();
		if (sound->GetSoundStatus(id) != 0) {
			return;
		}
		EndJibber();
	}

	if (TextFinished == 0) {
		pJibberSound = GetRandomJibber(CurrNPCID, CurrJibberIndex);
		pJibberSound->SetPitch(TextSpeed);
		pJibberSound->StartSound();
	}
}

// FUNCTION: LEGORACERS2 0x438d60
cSoundVoice* cTextBox::GetRandomJibber(int p_speaker, int& p_last)
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	int set;
	if (m_JibberFlags == tTextBoxJibberFlagAngry) {
		set = 5;
	} else if (p_speaker == tNPCTypePlayer1 || p_speaker == tNPCTypePlayer2) {
		set = (gpRaceData->RacerData[p_speaker - tNPCTypePlayer1].bMale != 0) + 1;
	} else {
		set = g_textBoxSpeakers[p_speaker].m_VoiceSet;
	}

	int count = g_textBoxVoices[set].m_Count;
	if (p_last >= 0) {
		count--;
	}

	cRandomInt* random = &cRandom::GetRandomWrapper()->m_Int1;
	random->m_Seed = random->m_Add + random->m_Mul * random->m_Seed;
	int pick = (int) ((random->m_Seed >> 8) * count) >> 24;
	if (p_last >= 0 && pick >= p_last) {
		pick++;
	}
	p_last = pick;

	String24 name;
	sprintf(name.Name, "%s%d", g_textBoxVoices[set].m_pKey, p_last + 1);
	cObject* owner = gTheGameManager.pNPCTextManager;
	return sound->SfxGetSound(owner, &name);
}

// FUNCTION: LEGORACERS2 0x438e50
cTextBoxManager::cTextBoxManager(sInitTextBoxManager* p_desc) : cObject(tGeneral, p_desc, 0)
{
	Boxes[0] = 0;
}

// FUNCTION: LEGORACERS2 0x438eb0
cTextBoxManager::~cTextBoxManager()
{
}

// SYNTHETIC: LEGORACERS2 0x438e90
// cTextBoxManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x438ec0
void cTextBoxManager::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		sInitCObject tmp(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
		sInitTextBox desc = tmp;
		{
			char buffer[0x18];
			sprintf(buffer, "Text Box %d", 0);
			desc.ObjName = String24(buffer);
		}
		Boxes[0] = new cTextBox(&desc);
		Boxes[0]->InitialiseObject();
		cObjectControl* boxFlags = &Boxes[0]->GetControl();
		boxFlags->SetNoAutoDelete(1);
	}
	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x438fa0
void cTextBoxManager::ShutDownObject()
{
	cObject::ShutDownObject();
	if (Boxes[0] != 0) {
		Boxes[0]->ShutDownObject();
		delete Boxes[0];
		Boxes[0] = 0;
	}
}

// Show a text in the first free box; returns the box, or 0 when all are in use.
// FUNCTION: LEGORACERS2 0x438fd0
cTextBox* cTextBoxManager::StartTextBox(wchar_t* p_text, const sPoint& p_pos, const sPoint& p_size, eNPCType p_id, eTextBoxJibberFlags p_jibberFlags, int p_mode, int p_arg)
{
	for (int i = 0; i < 1; i++) {
		if (Boxes[i]->Active == 0) {
			Boxes[i]->Begin(p_text, p_pos, p_size, p_id, p_jibberFlags, p_mode, p_arg);
			return Boxes[i];
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x439030
void cTextBoxManager::EndAllTextBoxes()
{
	if (Boxes[0]->Active != 0) {
		Boxes[0]->End();
	}
}

// FUNCTION: LEGORACERS2 0x439040
void cTextBoxManager::SetTextSpeed(float p_speed)
{
	Boxes[0]->SetTextSpeed(p_speed);
}

// FUNCTION: LEGORACERS2 0x439050
void cTextBoxManager::OverrideTextBoxCharTime(float p_speed)
{
	Boxes[0]->TextBoxCharTime = p_speed;
}

// FUNCTION: LEGORACERS2 0x439060
float cTextBoxManager::ResetTextBoxCharTime()
{
	return g_textBoxDefaultSpeed;
}
