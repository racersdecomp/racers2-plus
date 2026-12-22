#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Special Chars.h"
#include "port/glyphs.h"
#include "Game Code/Game Control/Game Data.h"

#include "Engine/Core/Localisation Strings.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"

// Unit 0x4334a0 - 0x433790: the initialiser of the special glyph table (cSpecialCharManager, whose
// lookup code is in the unit at 0x4c4e90). 0x4334a0 / 0x4334b0 are the compiler-generated
// initialiser of this unit's copy of TWOPI (from maths.h). Not annotated.

// A glyph to register: its text, the texture file and its sizes.
struct sGlyphDef {
	char m_name[16];
	const char* m_file;
	float m_aspect;
	float m_size;
};

// A text macro to register: its name and the localised string index that replaces it.
struct sStringDef {
	char m_name[16];
	int m_string;
};

// GLOBAL: LEGORACERS2 0x53fcf0
sGlyphDef InitSpecialCharIcons[10] = {
	{ "~~X", "Game Data\\Frontend\\Ch Builder Bits\\enter.tga", 1.0f, 1.4f },
	{ "~~T", "Game Data\\Frontend\\Ch Builder Bits\\escape.tga", 1.0f, 1.2f },
	{ "~~FRENCHT", "Game Data\\Frontend\\Ch Builder Bits\\echap.tga", 1.0f, 1.2f },
	{ "~~BACK", "Game Data\\Frontend\\Ch Builder Bits\\backspace.tga", 1.0f, 1.4f },
	{ "~~UPDOWN", "Game Data\\Frontend\\Ch Builder Bits\\up_down.tga", 1.0f, 1.4f },
	{ "~~LEFTRIGHT", "Game Data\\Frontend\\Ch Builder Bits\\left_right.tga", 1.0f, 1.4f },
	{ "~~UDLR", "Game Data\\Frontend\\Ch Builder Bits\\up_down_left_right.tga", 1.0f, 1.4f },
	{ "~~REG", "Game Data\\Frontend\\Frontend bits\\Misc\\registered.tga", 1.0f, 0.7f },
	{ "~~UPDIR", "Game Data\\Frontend\\Ch Builder Bits\\d pad up.tga", 1.0f, 1.0f },
	{ "~~DOWNDIR", "Game Data\\Frontend\\Ch Builder Bits\\d pad down.tga", 1.0f, 1.0f }
};

// GLOBAL: LEGORACERS2 0x53fe08
int NumInitSpecialCharIcons = 10;

// GLOBAL: LEGORACERS2 0x53fe10
sStringDef InitSpecialCharStrings[10] = {
	{ "~~1UP", 0 },
	{ "~~2UP", 0 },
	{ "~~O", 0 },
	{ "~~SQ", 0 },
	{ "~~L1", 520 },
	{ "~~R1", 521 },
	{ "~~L2", 522 },
	{ "~~R2", 523 },
	{ "~~START", 0 },
	{ "~~SELECT", 0 }
};

// GLOBAL: LEGORACERS2 0x53fed8
int NumInitSpecialCharStrings = 10;

// FUNCTION: LEGORACERS2 0x4334c0
void cLegoSpecialCharManager::Initialise()
{
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pSpecialCharIcons = (sSpecialCharIcon*) mm->GetMemory(NumInitSpecialCharIcons * sizeof(sSpecialCharIcon), "Special Char Icons");
	mm = cMemorySystem::GetMemorySys();
	m_pSpecialCharStrings = (sSpecialCharString*) mm->GetMemory(NumInitSpecialCharStrings * sizeof(sSpecialCharString), "Special Char Strings");

	int i;
	const unsigned char* src;
	wchar_t* dst;
	sSpecialCharIcon* glyph = m_pSpecialCharIcons;
	const sGlyphDef* gdef = InitSpecialCharIcons;
	for (i = 0; i < NumInitSpecialCharIcons; i++, gdef++, glyph++) {
		src = (const unsigned char*) gdef->m_name;
		dst = glyph->Code;
		do {
			*dst++ = *src;
		} while (*src++ != 0);
		glyph->Texture.Page = -1;
		glyph->AspectRatio = gdef->m_aspect * 0.75f;
		glyph->Scale = gdef->m_size;
		AddSpecialCharIcon(glyph);
	}

	sSpecialCharString* str = m_pSpecialCharStrings;
	const sStringDef* sdef = InitSpecialCharStrings;
	for (i = 0; i < NumInitSpecialCharStrings; i++, sdef++, str++) {
		src = (const unsigned char*) sdef->m_name;
		dst = str->Code;
		do {
			*dst++ = *src;
		} while (*src++ != 0);
		wchar_t* text;
		dst = str->String;
		cLocalisationStringsManager* loc = gTheGameManager.pLocalisationStringsManager;
		if (loc->GetString(sdef->m_string, text)) {
			do {
				*dst++ = *text;
			} while (*text++ != 0);
			AddSpecialCharString(str);
		}
	}

	for (i = 0; i < 2; i++) {
		SetPlayerName(gpGameData->m_PlayerName[i], i);
	}
	gOverlayManager.RegisterSpecialCharManager(this);
}

// FUNCTION: LEGORACERS2 0x433640
void cLegoSpecialCharManager::ShutDown()
{
	cMemorySystem* mm;

	NumSpecialCharStrings = 0;
	NumSpecialCharIcons = 0;
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_pSpecialCharStrings);
	mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_pSpecialCharIcons);
}

// FUNCTION: LEGORACERS2 0x433680
void cLegoSpecialCharManager::LoadTextures()
{
	int i;
	cTextureRect tex;

	tex.Page = 0;
	tex.Uv[0].U = 0.0f;
	tex.Uv[0].V = 1.0f;
	tex.Uv[1].U = 1.0f;
	tex.Uv[1].V = 0.0f;
	for (i = 0; i < NumInitSpecialCharIcons; i++) {
		tex.Page = gpRenderer->LoadTexture(InitSpecialCharIcons[i].m_file, tMapTypeBase, -1, 1, 1);
		SetNewSpecialCharIconTexture(i, tex);
	}
	Glyphs::Load(); // PLUS
}

// FUNCTION: LEGORACERS2 0x433700
void cLegoSpecialCharManager::UnloadTextures()
{
	int i;
	cTextureRect tex;

	Glyphs::Unload(); // PLUS
	tex.Page = -1;
	for (i = NumInitSpecialCharIcons - 1; i >= 0; i--) {
		gpRenderer->UnloadTexture(GetSpecialCharIconTextureIndex(i), 1);
		SetNewSpecialCharIconTexture(i, tex);
	}
}

// FUNCTION: LEGORACERS2 0x433750
void cLegoSpecialCharManager::SetPlayerName(const sPlayerName& p_name, int p_index)
{
	sSpecialCharString* str = m_pSpecialCharStrings + p_index;
	wchar_t* dst = str->String;
	const wchar_t* src = p_name.Chars;
	do {
		*dst++ = *src;
	} while (*src++ != 0);
	SetNewSpecialCharString(p_index, str);
}
