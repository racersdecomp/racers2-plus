#ifndef SPECIALGLYPHS_H
#define SPECIALGLYPHS_H

#include "Engine/Render/Overlay.h"

#include <stddef.h>

// Unit 0x4c4e90 - 0x4c5190: the table of special glyphs that can be embedded in overlay text
// (button icons and the like) and of text macros that expand to other strings. The game fills
// it (0x4334c0: "Special Char Icons" / "Special Char Strings") and the overlay text code looks
// glyphs up while laying out a string. The instance pointer is the global at 0x679b74. The
// class name follows the main checkout's Overlay.h; the struct names are guesses.

// SIZE 0x3c
struct sSpecialCharIcon {
	wchar_t Code[16];      // 0x00 the text that selects this glyph
	cTextureRect Texture; // 0x20
	float AspectRatio;     // 0x34 width relative to the height
	float Scale;           // 0x38 height relative to the font height
};

// SIZE 0x40
struct sSpecialCharString {
	wchar_t Code[16];   // 0x00 the text that is replaced
	wchar_t String[16]; // 0x20 the replacement
};

struct sPlayerName;
// PS2 Special Chars.cpp: the platform-neutral table; Initialise / ShutDown are pure (the PS2 vtable has two
// empty slots). The game's instance is the derived cLegoSpecialCharManager.
// SIZE 0x9c
class cSpecialCharManager {
public:
	cSpecialCharManager() : NumSpecialCharIcons(0), NumSpecialCharStrings(0) {}

	virtual void Initialise() = 0;
	virtual void ShutDown() = 0;
	void AddSpecialCharIcon(sSpecialCharIcon* p_glyph);                         // add a glyph
	void SetNewSpecialCharIconTexture(int p_glyph, cTextureRect& p_texture);    // set its texture
	int GetSpecialCharIconTextureIndex(int p_glyph);                                     // its texture
	void AddSpecialCharString(sSpecialCharString* p_string);                       // add a string
	void SetNewSpecialCharString(int p_index, sSpecialCharString* p_string);          // replace a string
	int CompareCodeWithString(const wchar_t* p_name, const wchar_t* p_text, int* p_length); // PS2 name: p_text starts with p_name
	int IsCharASpecialCharIcon(wchar_t* p_text, int& p_length);            // any glyph at p_text
	void SetSpecialCharOverlayInfo(int p_glyph, cTextString* p_text, sOverlayProps& p_quad, float& p_width);
	float GetSpecialCharIconWidth(wchar_t* p_text, int& p_length, cFont* p_font); // width of the glyph at p_text
	float GetSpecialCharIconWidth(int p_glyph, cFont* p_font);                    // glyph width
	int GetSpecialCharIconIndex(wchar_t* p_text, int& p_length);            // glyph index or -1
	sSpecialCharIcon* GetSpecialCharIconCode(int p_glyph);
	int IsCharASpecialCharString(wchar_t* p_text, int& p_length, wchar_t*& p_out); // expand a string

	// UNSURE-NAME: invented helper name.
	float GetGlyphWidth(sSpecialCharIcon* p_glyph, cFont* p_font)
	{
		return ((p_font->MaxHeight * p_font->YScale) * p_glyph->Scale) * p_glyph->AspectRatio;
	}

	// 0x00 vtable pointer
	sSpecialCharIcon* pSpecialCharIcons[20];    // 0x04
	int NumSpecialCharIcons;                // 0x54
	sSpecialCharString* pSpecialCharStrings[16];  // 0x58
	int NumSpecialCharStrings;               // 0x98
	int IsCharASpecialCharIcon(unsigned short*, int&, cTextString*, sOverlayProps&, float&); // PS2 (no PC body; return type assumed)
};

// PS2 Lego Special Chars.cpp (DWARF size 0xa4): the game's glyph / macro set. Initialise allocates the two
// stores (PS2 names them like the base's pointer arrays, which they fill) from the tables in Lego Special Chars.cpp.
// The Game Manager news it; its inline ctor stores the four fields before the vptr (0x407250).
// VTABLE: LEGORACERS2 0x52f57c
// SIZE 0xa4
class cLegoSpecialCharManager : public cSpecialCharManager {
public:
	cLegoSpecialCharManager() : m_pSpecialCharIcons(0), m_pSpecialCharStrings(0) {}

	virtual void Initialise();                                    // fill from the tables at 0x53fcf0 / 0x53fe10
	virtual void ShutDown();                                      // reset and free
	void LoadTextures();                                          // load the glyph textures
	void UnloadTextures();                                        // release the glyph textures
	void SetPlayerName(const sPlayerName& p_name, int p_index);   // set string p_index's replacement

	sSpecialCharIcon* m_pSpecialCharIcons;     // 0x9c storage allocated by Initialise
	sSpecialCharString* m_pSpecialCharStrings; // 0xa0
};

class cLocalisationStringsManager;

#endif // SPECIALGLYPHS_H
