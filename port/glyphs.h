// PLUS: pictures of the buttons and keys, for the hints (port/glyphs.cpp, INPUT.md). They are drawn here, by code, into one
// texture. In a text they are special characters like the game's own ten (Special Chars.h), numbered after those.
#ifndef PLUS_GLYPHS_H
#define PLUS_GLYPHS_H

struct sSpecialCharIcon;

namespace Glyphs
{
enum {
	eInput_Axis = 32,                                       // a pad's: its buttons, then two for each axis (minus, plus)
	eInput_UpDown = 42, eInput_LeftRight, eInput_AllWays,   // the d-pad
	eInput_StickUpDown, eInput_StickLeftRight, eInput_StickAllWays,
	eInput_Count,
	eGlyph_Action = 0xf0, // before: eInput_Count for each Platform::ePadKind. Here: what the action has on the device in use
	eGlyph_Touch = 0x110,                                   // what the action has on the screen (Input::eAction)
	eGlyph_Key = 0x200,
	eGlyph_Count = 0x300,
	c_first = 10 // the game's own
};

void Load();   // with the game's own
void Unload();

int Pad(int p_kind, int p_input);           // glyph
void Code(int p_glyph, wchar_t* p_out);     // the text that shows it, at most 8 characters
int Find(const wchar_t* p_text, int& p_length); // the special character p_text starts with, -1: none of ours
sSpecialCharIcon* Shown(int p_icon);        // what to show for a special character now; 0: the game's own
} // namespace Glyphs

#endif // PLUS_GLYPHS_H
