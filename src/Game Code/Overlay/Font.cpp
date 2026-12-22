#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Overlay/Font.h"

#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Core/Timer bars.h"

// 0x42ce40 (jmp thunk) / 0x42ce50: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (from maths.h). Not annotated.

// Description of one font: either loaded from a file with a character set (m_parent == -1) or
// derived from another font of the set.
struct sFontDef {
	char* m_file;       // 0x00
	int m_parent;       // 0x04
	int m_kind;         // 0x08 character set index
	int m_a;            // 0x0c
	int m_b;            // 0x10
	float m_PixelsBetweenCharacters;    // 0x14 UNSURE-NAME
	float m_scale;      // 0x18
};

// GLOBAL: LEGORACERS2 0x53fa18
char* FontCharOrder[2] = {
	"ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890!\"?,.+=()[]#*\\'`;-/:\xc0\xc1\xc2\xc4\xc5\xc6\xdf\xc7\xc8\xc9\xca\xcb\xcc\xcd\xce\xcf\xd1\xd2\xd3\xd4\xd6\xd8\x8c\xd9\xda\xdb\xdc\xa1\xbf\xba\xbd\xb4\xa8^<$&\xb2_@\xa7",
	"ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890!\"?,.+=()[]#*\\'`;-/:\xc0\xc1\xc2\xc4\xc5\xc6\xdf\xc7\xc8\xc9\xca\xcb\xcc\xcd\xce\xcf\xd1\xd2\xd3\xd4\xd6\xd8\x8c\xd9\xda\xdb\xdc\xa1\xbf\xba"
};
// GLOBAL: LEGORACERS2 0x53fa20
sFontDef LegoFontInitData[4] = {
	{ "game data\\fonts\\small_font.tga", -1, 0, 30, 1, 1.0f, 0.7f },
	{ "game data\\fonts\\normal_font.tga", -1, 1, 60, 1, 1.0f, 0.7f },
	{ "", 0, -1, 30, 1, 1.0f, 1.0f },
	{ "", 1, -1, 60, 1, -1.0f, 0.3f }
};

// FUNCTION: LEGORACERS2 0x42ce60
cLegoFontManager::cLegoFontManager()
{
	for (int i = 0; i < 4; i++) {
		m_pFonts[i] = 0;
	}
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cLegoFontManager::~cLegoFontManager()
{
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLegoFontManager::Initialise()
{
}

inline cFont::~cFont()
{
	for (int i = NumTextures - 1; i >= 0; i--) {
		gpRenderer->UnloadTexture(TexturePages[i], 1);
	}
}

// FUNCTION: LEGORACERS2 0x42ce80
void cLegoFontManager::ShutDown()
{
	for (int i = 3; i >= 0; i--) {
		cFont* font = m_pFonts[i];
		if (font != 0) {
			delete font;
			m_pFonts[i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x42cef0
void cLegoFontManager::LoadFonts(eLegoFontMode FontMode)
{
	int FirstFont;
	int LastFont;
	switch (FontMode) {
	case tLegoFontModeSecondaries:
	default:
		FirstFont = 0;
		LastFont = 2;
		break;
	case tLegoFontModeRace:
		FirstFont = 0;
		LastFont = 3;
		break;
	case tLegoFontModeBootCDCheck:
		FirstFont = 1;
		LastFont = 1;
		break;
	}
	for (int i = FirstFont; i <= LastFont; i++) {
		if (m_pFonts[i] == 0) {
			const sFontDef* def = &LegoFontInitData[i];
			if (def->m_parent == -1) {
				m_pFonts[i] = new cFont(i, def->m_file, (unsigned char*) FontCharOrder[def->m_kind], def->m_a, def->m_b);
				m_FontCharOrderIndex[i] = def->m_kind;
			}
			else {
				m_pFonts[i] = new cFont(2, m_pFonts[def->m_parent]);
				m_FontCharOrderIndex[i] = LegoFontInitData[def->m_parent].m_kind;
			}
			cFont* font = m_pFonts[i];
			font->SetSize(def->m_scale, def->m_scale);
			float spacing = def->m_PixelsBetweenCharacters;
			m_pFonts[i]->PixelsBetweenCharacters = spacing;
		}
	}
}

// FUNCTION: LEGORACERS2 0x42d020
void cLegoFontManager::DestroyFonts(eLegoFontMode FontMode)
{
	int FirstFont;
	int LastFont;
	switch (FontMode) {
	case tLegoFontModeSecondaries:
	default:
		FirstFont = 0;
		LastFont = 2;
		break;
	case tLegoFontModeRace:
		FirstFont = 0;
		LastFont = 3;
		break;
	case tLegoFontModeBootCDCheck:
		FirstFont = 1;
		LastFont = 1;
		break;
	}
	for (int i = LastFont; i >= FirstFont; i--) {
		cFont* font = m_pFonts[i];
		if (font != 0) {
			delete font;
			m_pFonts[i] = 0;
		}
	}
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cLegoFontManager::IsCharInFont is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLegoFontManager::IsCharInFont(eLegoFontHandle, unsigned short) const
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++;
}

// STAND-IN, size fitted: PS2 cLegoFontManager::GetFontCharOrder is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cLegoFontManager::GetFontCharOrder(eLegoFontHandle) const
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++;
}
