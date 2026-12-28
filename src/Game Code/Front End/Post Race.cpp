#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Menu Screens.h"

#include "Engine/Core/maths.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Engine/Terrain/Terrain.h"

#include <stdio.h>

// Compilation unit 0x426410 - 0x4267a0. It starts with the maths.h 2 pi initialiser
// (0x426410 / 0x426420).

// GLOBAL: LEGORACERS2 0x530488
static const float k_leagueRowSpacing = 0.05f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53048c
static const float k_leagueNameOffsetX = 0.15f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x530490
static const float k_leagueScoreOffsetX = 0.2f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x530494
static const float k_leagueTextScale = 1.0f; // UNSURE-NAME

// FUNCTION: LEGORACERS2 0x426430
cPostRaceInfo::cPostRaceInfo() : cMenuItem(-1)
{
	for (int i = 0; i < 6; i++) {
		m_Texts[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cPostRaceInfo::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cPostRaceInfo::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x426460
void cPostRaceInfo::Begin(int p_id, const sPoint& p_pos)
{
	static char NumText[8];

	cMenuItem::Begin();
	int i = 0;
	Id = p_id;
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
	switch (gpRaceData->RaceType) {
	case tRaceTypeLeague: {
		sPoint pos = p_pos;
		m_Texts[0] = gOverlayManager.GetTextString(desc, -1);
		m_Texts[0]->SetScale(k_leagueTextScale);
		int id;
		if (gpRaceData->CurrLeagueRace < gpRaceData->NumLeagueRaces) {
			id = 0x143;
		}
		else {
			id = 0x142;
		}
		m_Texts[0]->SetText(id, 1, 0);
		m_Texts[0]->SetPosition(pos, -1);
		cTextString** text = &m_Texts[1];
		do {
			pos.m_Y = k_leagueRowSpacing + pos.m_Y;
			pos.m_X = p_pos.m_X - k_leagueNameOffsetX;
			*text = gOverlayManager.GetTextString(desc, -1);
			(*text)->SetScale(k_leagueTextScale);
			(*text)->SetText(gpGameData->m_PlayerName[i].Chars, 1, 0);
			(*text)->SetPosition(pos, -1);
			pos.m_X = k_leagueScoreOffsetX + p_pos.m_X;
			text++;
			*text = gOverlayManager.GetTextString(desc, -1);
			(*text)->SetScale(k_leagueTextScale);
			int n;
			if (Tour::Active()) { // PLUS: a tour counts points, and player 2 is the second of them
				n = Tour::RacePoints(i);
			}
			else if (i == 0) {
				n = gpRaceData->NumLeagueWins;
			}
			else {
				n = gpRaceData->CurrLeagueRace - gpRaceData->NumLeagueWins;
			}
			sprintf(NumText, "%d", n);
			(*text)->SetText((unsigned char*) NumText, 4, 0);
			(*text)->SetPosition(pos, -1);
			text++;
			i++;
		} while (i < (Tour::Active() && !Tour::Couch() ? 1 : 2)); // PLUS: a tour for one has no second player
		break;
	}
	}
	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x426660
void cPostRaceInfo::End()
{
	cTextString** text = &m_Texts[5];
	int i = 6;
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

// FUNCTION: LEGORACERS2 0x426690
void cPostRaceInfo::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	cTextString** text = m_Texts;
	int i = 6;
	do {
		if (*text) {
			(*text)->SetClipWindow(p_min, p_max);
		}
		text++;
		i--;
	} while (i);
}

// FUNCTION: LEGORACERS2 0x4266d0
void cPostRaceInfo::FindMenuItemBounds()
{
	BoundsMin = sPoint(1.0f, 1.0f);
	BoundsMax = sPoint(0.0f, 0.0f);
	sPoint min;
	sPoint max;
	cTextString** text = m_Texts;
	int i = 6;
	do {
		if (*text && (*text)->Text[0] != 0) {
			(*text)->GetStringBounds(min, max);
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
