#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Menu Screens.h"
#include "Game Code/Front End/Menu.h"

#include "Engine/Core/maths.h"
#include "Game Code/Network/Network Helper.h"
#include "Game Code/Network/Network Control.h"
#include "Engine/Render/Models.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Effects/Sprite Description.h"
#include "Game Code/Overlay/Overlay Textures.h"

// Compilation unit 0x425820 - 0x426410. It starts with the maths.h 2 pi initialiser
// (0x425820 / 0x425830). The three dynamic initialisers 0x425850 / 0x425880 / 0x4258b0 set the
// sPoint globals below.

// GLOBAL: LEGORACERS2 0x561a10
const sPoint WorldIconOffset(0.18f, 0.1f);

// GLOBAL: LEGORACERS2 0x561a20
const sPoint TrackNameOffset(0.18f, 0.17f);

// GLOBAL: LEGORACERS2 0x561a08
const sPoint RaceTypeStringOffset(0.18f, 0.0f);

// Layout constants; names UNSURE-NAME (from their use in Begin / FindMenuItemBounds).

// GLOBAL: LEGORACERS2 0x53042c
static const float k_raceDetailsIndent = 0.05f;

// GLOBAL: LEGORACERS2 0x530430
static const float k_raceDetailsLineStep = 0.05f;

// GLOBAL: LEGORACERS2 0x530434
static const float k_trackNameScale = 0.5f;

// GLOBAL: LEGORACERS2 0x530438
static const float k_raceTypeScale = 0.5f;

// GLOBAL: LEGORACERS2 0x53043c
static const float k_chatLogLineStep = 0.05f;

// GLOBAL: LEGORACERS2 0x530440
static const float k_chatEntryScale = 0.75f;

// GLOBAL: LEGORACERS2 0x530444
static const float k_chatLogScale = 0.65f;

// GLOBAL: LEGORACERS2 0x530448
static const char k_chatCursorText[] = "-"; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53044c
static const float k_chatEntryWidth = 0.5f;

// GLOBAL: LEGORACERS2 0x530450
static const float k_chatLogWidth = 0.5f;


// FUNCTION: LEGORACERS2 0x4258d0
cLobbyDetailsDisplay::cLobbyDetailsDisplay() : cMenuItem(-1)
{
	for (int i = 0; i < 12; i++) {
		m_Texts[i] = 0;
	}
	m_pSprite = 0;
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cLobbyDetailsDisplay::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLobbyDetailsDisplay::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x425900
void cLobbyDetailsDisplay::Begin(int p_id, const sPoint& p_pos, eLobbyDetailsMode p_state)
{
	cMenuItem::Begin();
	Id = p_id;
	m_State = p_state;
	m_Pos.m_X = p_pos.m_X;
	m_Pos.m_Y = p_pos.m_Y;

	sTextStringProps textDesc;
	textDesc.Colour = 0xffffffff;
	textDesc.TextFlags = 0;
	textDesc.WorkTime = 0;
	textDesc.OverlayCamera = tOverlayCameraFull;
	textDesc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	textDesc.Scale = 1.0f;
	textDesc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	textDesc.m_font = pFont;
	textDesc.Layer = 9;
	cTextString** slot = m_Texts;
	int i = 12;
	do {
		*slot = gOverlayManager.GetTextString(textDesc, -1);
		slot++;
		i--;
	} while (i);

	sOverlayProps spriteDesc;
	spriteDesc.OverlayFlags = tOverlayFlagCentred;
	m_pSprite = gOverlayManager.GetOverlay(spriteDesc);
	m_pSprite->SetVisibility(0);
	m_pSprite->SetLayer(8);

	switch (m_State) {
	case eLobbyDetailsRace: {
		sPoint pos = p_pos;
		pos.m_X = k_raceDetailsIndent + pos.m_X;
		slot = m_Texts;
		i = 8;
		do {
			(*slot++)->SetPosition(pos, -1);
			float stepY = k_raceDetailsLineStep;
			pos.m_Y = stepY + pos.m_Y;
			i--;
		} while (i);

		// The three positions are declared then assigned and moved with sPoint inline members: those inline sites
		// are what push the sOverlayProps cTextureRect constructor out of line, as in the original.
		sPoint spritePos;
		spritePos = p_pos;
		spritePos += WorldIconOffset;
		spritePos.Set(spritePos.m_X + MenuTabOffset.m_X, spritePos.m_Y + MenuTabOffset.m_Y);
		m_pSprite->SetPosition(spritePos);
		sPoint spriteSize(0.125f, 0.16666667f);
		m_pSprite->SetSize(spriteSize);

		sPoint textPos;
		textPos = p_pos;
		textPos += TrackNameOffset;
		textPos += MenuTabOffset;
		cTextString** text = &m_Texts[8];
		(*text)->SetPosition(textPos, -1);
		(*text)->SetScale(k_trackNameScale);

		sPoint labelPos;
		labelPos = p_pos;
		labelPos += RaceTypeStringOffset;
		labelPos += MenuTabOffset;
		m_Texts[9]->SetPosition(labelPos, -1);
		m_Texts[9]->SetScale(k_raceTypeScale);

		FindMenuItemBounds();

		float x = (MenuItemTabBoundMax.m_X - MenuItemTabBoundMin.m_X) * 0.5f + BoundsMax.m_X + MenuTabOffset.m_X;
		sPoint centre = m_pSprite->GetPosition();
		centre.m_X = x;
		centre.m_Y = spriteSize.m_Y * 0.5f + centre.m_Y;
		m_pSprite->SetPosition(centre);

		for (int j = 8; j < 10; j++) {
			centre = m_Texts[j]->Desc.Position;
			centre.m_X = x;
			m_Texts[j]->SetPosition(centre, -1);
		}
		break;
	}
	case eLobbyDetailsChatEntry:
		m_Texts[0]->SetPosition(p_pos, -1);
		m_Texts[0]->SetColour(NiceRedColour);
		m_Texts[0]->SetScale(k_chatEntryScale);
		m_Texts[1]->SetPosition(p_pos, -1);
		m_Texts[1]->SetColour(NiceRedColour);
		m_Texts[1]->SetScale(k_chatEntryScale);
		break;
	case eLobbyDetailsChatLog: {
		sPoint pos = p_pos;
		slot = m_Texts;
		i = 10;
		do {
			(*slot)->SetScale(k_chatLogScale);
			(*slot)->SetPosition(pos, -1);
			pos.m_Y = k_chatLogLineStep + pos.m_Y;
			slot++;
			i--;
		} while (i);

	}
	}

	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x425d70
void cLobbyDetailsDisplay::End()
{
	if (m_pSprite) {
		m_pSprite->Free();
		m_pSprite = 0;
	}
	cTextString** text = &m_Texts[11];
	int i = 12;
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

// FUNCTION: LEGORACERS2 0x425dc0
int cLobbyDetailsDisplay::Update(int& p_changed, const sEdgeControlData& p_input)
{
	p_changed = -1;
	cNetworkControl* session = FUN_inline_Session();
	int i = 0;
	switch (m_State) {
	case eLobbyDetailsRace: {
		for (int k = 0; k < 8; k++) {
			sPlayerName* name = session->GetPlayerName(k);
			if (name) {
				m_Texts[i++]->SetText((wchar_t*) name, 1, 0);
			}
			else {
				m_Texts[i++]->SetText((unsigned char*) "---", 1, 0);
			}
		}

		int type = session->m_WorldID;
		int rank = session->m_TrackID;
		if (type >= 0 && type < 5 && rank >= 1 && rank <= 5) {
			m_pSprite->SetTextureRect(*gTheGameManager.pOverlayTextureManager->FUN_inline_Entry(262 + type));
			m_pSprite->SetVisibility(1);
			int base;
			switch (type) {
			case tWorldArctic:
				base = 0x8d;
				break;
			case tWorldDino:
				base = 0x97;
				break;
			case tWorldMars:
				base = 0x9c;
				break;
			case tWorldXalax:
				base = 0xa1;
				break;
			default:
				base = 0x92;
			}

			m_Texts[i++]->SetText(base + rank - 1, 9, 0);
			int text;
			switch (session->m_RaceType) {
			case tRaceTypeArcade:
				text = 0x68;
				break;
			case tRaceTypeLeague:
				text = 0x78;
				break;
			case tRaceTypeBattle:
				text = 0x79;
				break;
			default:
				text = -1;
				break;
			}

			m_Texts[i++]->SetText(text, 9, 0);
		}
		else {
			m_pSprite->SetVisibility(0);
			m_Texts[i++]->SetText(-1, 0, 0);
			m_Texts[i++]->SetText(-1, 0, 0);
		}
		break;
	}
	case eLobbyDetailsChatEntry: {
		int n;
		wchar_t* chat = (wchar_t*) session->m_Chat.GetEditLine(n)->m_Text; // PORT: explicit cast to wchar_t
		m_Texts[i++]->SetText(chat, 8, 0);
		n = (n != 0 && (FUN_inline_Session()->m_ServerState == eNetServerStateLobby || FUN_inline_Session()->m_ClientState == eNetClientStateLobby) &&
			FUN_inline_Session()->m_IsChatEntryOpen != 0);
		if (n) {
			cTextString* line = m_Texts[1];
			sPoint cur = line->Desc.Position;
			sPoint pos = m_Texts[0]->Desc.Position;
			float width = m_Texts[0]->StringWidth;
			pos.m_X = width + pos.m_X;
			if (line->Text[0] != (wchar_t) (unsigned char) k_chatCursorText[0] || AbsBits(cur.m_X - pos.m_X) > 0.0001f ||
				AbsBits(cur.m_Y - pos.m_Y) > 0.0001f) {
				m_Texts[i]->SetPosition(pos, -1);
				m_Texts[i]->SetText((unsigned char*) k_chatCursorText, 0x48, 0);
			}
		}
		else {
			m_Texts[i++]->SetText(-1, 0, 0);
		}
		break;
	}
	case eLobbyDetailsChatLog: {
		for (int k = 0; k < 10; k++) {
			wchar_t* line = (wchar_t*) session->m_Chat.GetChatLine(k)->m_Text; // PORT: explicit cast to wchar_t
			m_Texts[i++]->SetText(line, 8, 0);
		}
		break;
	}
	default:
		return 0;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x426130
void cLobbyDetailsDisplay::FindRaceDetailsTabBounds(sPoint& p_min, sPoint& p_max)
{
	static const int GameModeTextIDs[3] = {104, 120, 121};

	p_min = sPoint(1.0f, 1.0f);
	p_max = sPoint(0.0f, 0.0f);
	m_pSprite->GetOverlayBounds(p_min, p_max);

	cTextString* text = m_Texts[8];
	sPoint tmin;
	sPoint tmax;
	for (int i = 0; i < 3; i++) {
		text->SetText(GameModeTextIDs[i], 9, 0);
		text->GetStringBounds(tmin, tmax);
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
	text->SetText(-1, 0, 0);

	text = m_Texts[9];
	text->SetText(0x92, 9, 0);
	text->GetStringBounds(tmin, tmax);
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

	float width = gTheGameManager.pMenuManager->GetMaxTrackNameWidth(-1, text) * k_trackNameScale;
	tmin = text->Desc.Position;
	tmin.m_X -= width * 0.5f;
	tmax = tmin;
	tmax.m_X += width;
	if (tmin.m_X < p_min.m_X) {
		p_min.m_X = tmin.m_X;
	}
	if (tmax.m_X > p_max.m_X) {
		p_max.m_X = tmax.m_X;
	}
	text->SetText(-1, 0, 0);
}

// FUNCTION: LEGORACERS2 0x426330
void cLobbyDetailsDisplay::FindMenuItemBounds()
{
	sPoint p;
	switch (m_State) {
	case eLobbyDetailsChatLog:
		p = m_Pos;
		BoundsMin = p;
		BoundsMax = p;
		BoundsMax.m_X = k_chatLogWidth + BoundsMax.m_X;
		BoundsMax.m_Y = 9.0f * k_chatLogLineStep + BoundsMax.m_Y;
		BoundsMax.m_Y = m_Texts[11]->GetStringHeight() + BoundsMax.m_Y;
		break;
	case eLobbyDetailsChatEntry:
		p = m_Pos;
		BoundsMin = p;
		BoundsMax = p;
		BoundsMax.m_X = k_chatEntryWidth + BoundsMax.m_X;
		BoundsMax.m_Y = m_Texts[0]->GetStringHeight() + BoundsMax.m_Y;
		break;
	case eLobbyDetailsRace:
		p = m_Pos;
		BoundsMin = p;
		BoundsMax = p;
		BoundsMax.m_X = (k_raceDetailsIndent + k_raceDetailsIndent) + BoundsMax.m_X;
		BoundsMax.m_Y = 8.0f * k_raceDetailsLineStep + BoundsMax.m_Y;
		FindRaceDetailsTabBounds(MenuItemTabBoundMin, MenuItemTabBoundMax);
		break;
	}
}
