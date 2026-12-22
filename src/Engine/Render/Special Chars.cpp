#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Special Chars.h"

#include "Engine/Core/maths.h"

// 0x4c4e90 / 0x4c4ea0: maths.h initialiser thunk (not annotated).

// FUNCTION: LEGORACERS2 0x4c4eb0
void cSpecialCharManager::AddSpecialCharIcon(sSpecialCharIcon* p_glyph)
{
	pSpecialCharIcons[NumSpecialCharIcons] = p_glyph;
	NumSpecialCharIcons++;
}

// FUNCTION: LEGORACERS2 0x4c4ed0
void cSpecialCharManager::SetNewSpecialCharIconTexture(int p_glyph, cTextureRect& p_texture)
{
	pSpecialCharIcons[p_glyph]->Texture = p_texture;
}

// FUNCTION: LEGORACERS2 0x4c4ef0
int cSpecialCharManager::GetSpecialCharIconTextureIndex(int p_glyph)
{
	return pSpecialCharIcons[p_glyph]->Texture.Page;
}

// FUNCTION: LEGORACERS2 0x4c4f00
void cSpecialCharManager::AddSpecialCharString(sSpecialCharString* p_string)
{
	pSpecialCharStrings[NumSpecialCharStrings] = p_string;
	NumSpecialCharStrings++;
}

// FUNCTION: LEGORACERS2 0x4c4f20
void cSpecialCharManager::SetNewSpecialCharString(int p_index, sSpecialCharString* p_string)
{
	pSpecialCharStrings[p_index] = p_string;
}

// FUNCTION: LEGORACERS2 0x4c4f30
int cSpecialCharManager::CompareCodeWithString(const wchar_t* p_name, const wchar_t* p_text, int* p_length)
{
	int length = 0;
	while (1) {
		if (!*p_name) {
			*p_length = length;
			return 1;
		}

		if (*p_name++ != *p_text++) {
			return 0;
		}

		length++;
	}
}

// FUNCTION: LEGORACERS2 0x4c4f70
int cSpecialCharManager::IsCharASpecialCharIcon(wchar_t* p_text, int& p_length)
{
	for (int i = 0; i < NumSpecialCharIcons; i++) {
		if (CompareCodeWithString(pSpecialCharIcons[i]->Code, p_text, &p_length)) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4c4fc0
void cSpecialCharManager::SetSpecialCharOverlayInfo(int p_glyph, cTextString* p_text, sOverlayProps& p_quad, float& p_width)
{
	sSpecialCharIcon* glyph = pSpecialCharIcons[p_glyph];
	float scale = p_text->GetScale();
	cFont* font = p_text->Desc.m_font;
	float fontHeight = font->GetHeight();
	float height = fontHeight * glyph->Scale;
	p_width = height * glyph->AspectRatio;
	p_quad.Positions[0].m_Y += (fontHeight - height) * scale * 0.5f;
	p_quad.Positions[1].m_X = p_quad.Positions[0].m_X + p_width;
	p_quad.Positions[1].m_Y = p_quad.Positions[0].m_Y + height;
	p_quad.Texture = glyph->Texture;
}

// FUNCTION: LEGORACERS2 0x4c5030
float cSpecialCharManager::GetSpecialCharIconWidth(wchar_t* p_text, int& p_length, cFont* p_font)
{
	for (int i = 0; i < NumSpecialCharIcons; i++) {
		sSpecialCharIcon* glyph = pSpecialCharIcons[i];
		if (CompareCodeWithString(glyph->Code, p_text, &p_length)) {
			return GetGlyphWidth(glyph, p_font);
		}
	}

	return 0.0f;
}

// FUNCTION: LEGORACERS2 0x4c5090
float cSpecialCharManager::GetSpecialCharIconWidth(int p_glyph, cFont* p_font)
{
	return GetGlyphWidth(pSpecialCharIcons[p_glyph], p_font);
}

// FUNCTION: LEGORACERS2 0x4c50b0
int cSpecialCharManager::GetSpecialCharIconIndex(wchar_t* p_text, int& p_length)
{
	for (int i = 0; i < NumSpecialCharIcons; i++) {
		sSpecialCharIcon* glyph = pSpecialCharIcons[i];
		if (CompareCodeWithString(glyph->Code, p_text, &p_length)) {
			return i;
		}
	}

	return -1;
}

// FUNCTION: LEGORACERS2 0x4c5100
sSpecialCharIcon* cSpecialCharManager::GetSpecialCharIconCode(int p_glyph)
{
	return pSpecialCharIcons[p_glyph];
}

// FUNCTION: LEGORACERS2 0x4c5110
int cSpecialCharManager::IsCharASpecialCharString(wchar_t* p_text, int& p_length, wchar_t*& p_out)
{
	for (int i = 0; i < NumSpecialCharStrings; i++) {
		if (CompareCodeWithString(pSpecialCharStrings[i]->Code, p_text, &p_length)) {
			for (const wchar_t* s = pSpecialCharStrings[i]->String; *s; s++) {
				*p_out = *s;
				(p_out)++;
			}
			return 1;
		}
	}

	return 0;
}
