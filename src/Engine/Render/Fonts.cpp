// UNIT-COUNT-PAD: 52 symbols; the file-context tie (G10) of Load 0x4c3540 (tools/header_pads.tsv).
extern int g_tempFontsPad0, g_tempFontsPad1, g_tempFontsPad2, g_tempFontsPad3, g_tempFontsPad4, g_tempFontsPad5, g_tempFontsPad6, g_tempFontsPad7, g_tempFontsPad8, g_tempFontsPad9, g_tempFontsPad10, g_tempFontsPad11, g_tempFontsPad12, g_tempFontsPad13, g_tempFontsPad14, g_tempFontsPad15, g_tempFontsPad16, g_tempFontsPad17, g_tempFontsPad18, g_tempFontsPad19, g_tempFontsPad20, g_tempFontsPad21, g_tempFontsPad22, g_tempFontsPad23, g_tempFontsPad24, g_tempFontsPad25, g_tempFontsPad26, g_tempFontsPad27, g_tempFontsPad28, g_tempFontsPad29, g_tempFontsPad30, g_tempFontsPad31, g_tempFontsPad32, g_tempFontsPad33, g_tempFontsPad34, g_tempFontsPad35, g_tempFontsPad36, g_tempFontsPad37, g_tempFontsPad38, g_tempFontsPad39, g_tempFontsPad40, g_tempFontsPad41, g_tempFontsPad42, g_tempFontsPad43, g_tempFontsPad44, g_tempFontsPad45, g_tempFontsPad46, g_tempFontsPad47, g_tempFontsPad48, g_tempFontsPad49, g_tempFontsPad50, g_tempFontsPad51;

#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Overlay.h"

#include "Engine/Render/Renderer.h"
#include "Engine/Render/Texture Slot.h"
#include "Engine/Render/TGA Reader.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Memory Operations.h"
#include "Engine/Render/Special Chars.h"

#include <math.h>

// Unit 0x4c3450 - 0x4c3f30: the bitmap font (cFont, Overlay.h). The unit starts with maths.h's
// TWOPI initialiser (0x4c3450, not annotated).
//
// The constructor loads a .tga strip of glyph cells (one fixed width, p_cellWidth, per glyph,
// separated by transparent / 0xff columns), trims every cell to its used columns and packs the
// glyphs into power-of-two textures of at most the device's maximum size. The character set (or the
// default order, which uses the table at 0x54a69c for the punctuation) gives each character its
// glyph index. With p_caseMode 1 the upper and lower case variants share a glyph.


// The image the font is loaded into is a cTGABitmap (destroyed at the end); the surface passed to the texture
// upload is a plain cBitmap (no destructor). Both in TGA Reader.h.


// Scans a bitmap of 8 bit (alpha = 0xff means empty) or 32 bit (alpha = 0 means empty) pixels,
// p_rows lines of p_cols pixels, starting at p_data and stepping by p_rowStep and p_colStep
// pixels. Returns the index of the first line that has a pixel, or -1.
// FUNCTION: LEGORACERS2 0x4c3460
int FindFirstPixelInCharacter(int p_bpp, unsigned char* p_data, int p_rowStep, int p_rows, int p_colStep, int p_cols)
{
	int line = 0;

	switch (p_bpp) {
	case 8:
			while (p_rows-- > 0) {
				unsigned char* p = p_data;
				int n = p_cols;
				while (n-- > 0) {
					if (*p != 0xff) {
						return line;
					}
					p += p_colStep;
				}
				p_data += p_rowStep;
				line++;
			}
		break;
	case 32: {
			int rowStep = p_rowStep * 4;
			while (p_rows-- > 0) {
				unsigned char* p = p_data;
				int n = p_cols;
				while (n-- > 0) {
					if (p[3] != 0) {
						return line;
					}
					p += p_colStep * 4;
				}
				p_data += rowStep;
				line++;
			}
		break;
	}
	}

	return -1;
}

// The four image scans of cFont::Load: first used pixel row of the whole strip (p_dir * width from the top or bottom
// row) and first used pixel column of a glyph cell (from its left or right edge). Names not attested (UNSURE-NAME).
// Taking (p_data, p_bpp, ...) puts p_bpp right of p_data so VC6 evaluates p_bpp first (right-to-left inline arg
// pre-eval); passing image.GetHeight() - 1 into FindLeftColumn and p_height into FindRightColumn reproduces all four
// scan call sequences. Load has no width local: the original re-reads the image width after the first scan.
static inline int FindFirstRow(unsigned char* p_data, int p_bpp, int p_dir, int p_rows, int p_width)
{
	return FindFirstPixelInCharacter(p_bpp, p_data, p_dir * p_width, p_rows, 1, p_width);
}
static inline int FindLeftColumn(unsigned char* p_data, int p_bpp, int p_cellWidth, int p_width, int p_rows)
{
	return FindFirstPixelInCharacter(p_bpp, p_data, 1, p_cellWidth - 1, p_width, p_rows);
}
static inline int FindRightColumn(unsigned char* p_data, int p_bpp, int p_cellWidth, int p_width, int p_height)
{
	return FindFirstPixelInCharacter(p_bpp, p_data, -1, p_cellWidth - 1, p_width, p_height - 1);
}

// FUNCTION: LEGORACERS2 0x4c3540
int cFont::Load(int p_id, char* p_file, unsigned char* p_charset, int p_cellWidth, int p_caseMode)
{
	static unsigned char LastCharacters[0x31] = {
		0x28, 0x29, 0x3f, 0x2e, 0x2c, 0x27, 0x3a, 0x21, 0x2d, 0xa1, 0xbf, 0xe1, 0xe0, 0xe4, 0xe9, 0xe8, 0xeb,
		0xea, 0xed, 0xec, 0xef, 0xf3, 0xf2, 0xf6, 0xf4, 0xf9, 0x40, 0x2f, 0x5c, 0x5f, 0x2b, 0x23, 0x25, 0xb0,
		0x2a, 0xc8, 0x7e, 0xdf, 0xfa, 0xfc, 0xe2, 0xee, 0xc1, 0xf1, 0xc4, 0xd6, 0xdc, 0x5e, 0x3c};

	int maxCell = 0;
	int numGlyphs = 0;
	int cursorX;
	int cursorY;
	int outId;
	int ok;
	int i;
	int n;
	unsigned char charmap[0x100];
	cBitmap surf;
	cTGABitmap image;

	for (i = 0; i < 0x100; i++) {
		charmap[i] = 0xff;
	}

	if (p_charset == 0) {
		unsigned char next = 0;
		for (i = 0x41; i <= 0x5a; i++, next++) {
			charmap[i] = next;
		}
		for (i = 0x61; i <= 0x7a; i++, next++) {
			charmap[i] = next;
		}
		for (i = 0x30; i <= 0x39; i++, next++) {
			charmap[i] = next;
		}
		for (unsigned int j = 0; j < 0x31; j++, next++) {
			charmap[LastCharacters[j]] = next;
		}
	}
	else {
		int length = strlen((char*) p_charset);
		unsigned char index = 0;
		for (i = 0; i < length; i++, index++) {
			charmap[(unsigned char) p_charset[i]] = index;
			char c = p_charset[i];
			if (p_caseMode == 1) {
				int delta = -1000000;
				if (c >= 'a' && c <= 'z') {
					delta = -0x20;
				}
				else if (c >= 'A' && c <= 'Z') {
					delta = 0x20;
				}
				else if (c >= (char) 0xe0 && c <= (char) 0xff) {
					delta = -0x20;
				}
				else if (c >= (char) 0xc0 && c <= (char) 0xdf) {
					delta = 0x20;
				}
				else if (c == (char) 0x8c) {
					delta = 0x10;
				}
				else if (c == (char) 0x9c) {
					delta = -0x10;
				}
				else if (c == (char) 0xb0) {
					delta = 10;
				}
				else if (c == (char) 0xba) {
					delta = -10;
				}
				if (delta != -1000000) {
					charmap[(unsigned char) (delta + c)] = index;
				}
			}
		}
	}

	NumTextures = 0;
	int tex = gpRenderer->LoadTexture("", tMapTypeBase, 0, 0, 1);
	cursorY = 0;
	cursorX = 0;
	TexturePages[NumTextures] = tex;
	NumTextures++;

	image.LoadFile(p_file, 1);

	float w = image.GetWidth();
	float root = sqrtf(w * image.GetHeight());
	TextureSize = FloatToInt(root);
	int pow2 = Power2(TextureSize);
	int half = pow2 >> 1;
	if (TextureSize < (pow2 >> 3) + half) {
		TextureSize = half;
	}
	else {
		TextureSize = pow2;
	}

	TextureSize = TextureSize < (int) gpRenderer->GetMaxTextureSize() ? TextureSize : (int) gpRenderer->GetMaxTextureSize();

	int bytes = (image.GetBitsPerPixel() & 0xff) >> 3;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	unsigned char* bitmap = (unsigned char*) mm->GetMemoryHigh(TextureSize * TextureSize * bytes, "Temp Font Bitmap");
	MemSet(bitmap, 0, TextureSize * TextureSize * bytes);

	surf.SetPalette(image.GetPalette());
	surf.SetKind(image.GetKind());
	surf.SetBitsPerPixel(image.GetBitsPerPixel());
	surf.SetPaletteSize(image.m_Flags.m_PaletteSize);
	surf.SetData(bitmap);
	int size = TextureSize;
	surf.SetWidth(size);
	surf.SetHeight(size);
	surf.SetLevels(1);
	Characters = image.GetWidth() / p_cellWidth;

	unsigned char* src = image.GetMipMapData(0);
	int top = FindFirstRow(src, surf.GetBitsPerPixel(), 1, image.GetHeight() - 1, image.GetWidth());
	int bottom = FindFirstRow(src + (image.GetHeight() - 1) * image.GetWidth() * bytes, surf.GetBitsPerPixel(), -1, image.GetHeight() - 1, image.GetWidth());
	int lastRow = image.GetHeight() - bottom - 1;
	int rowSpan = lastRow - top;
	int cellH = rowSpan + 3;
	sFontGlyph* glyph;

	for (n = 0, glyph = CharacterInfo; n < Characters; n++, glyph++) {
		// Indexed: the original's column offset is VC6's strength-reduced n * cell width * bytes (LS1).
		src = image.GetMipMapData(0) + n * p_cellWidth * bytes;
		int first = FindLeftColumn(src, surf.GetBitsPerPixel(), p_cellWidth, image.GetWidth(), image.GetHeight() - 1);
		if (first == -1) {
			break;
		}
		int last = FindRightColumn(src + (p_cellWidth - 1) * bytes, surf.GetBitsPerPixel(), p_cellWidth, image.GetWidth(), image.GetHeight());
		size = p_cellWidth - last - 1;
		if (first != -1) { // UNSURE-FORM: always true here (tested above)
			size -= first;
		}
		int cellW = size + 3;
		if (maxCell < cellW) {
			maxCell = cellW;
		}
		if (cellW + cursorX > TextureSize) {
			cursorY += cellH;
			cursorX = 0;
		}
		if (cellH + cursorY > TextureSize) {
			ok = gpRenderer->CreateTexture(surf.GetKind(), tex, surf.GetWidth(), surf.GetHeight(), 1, &outId, 0);
			if (!ok) {
				return 0;
			}
			gpRenderer->GetTexture(tex)->UploadBitmap(surf); // slot 0x24: upload the pixels
			MemSet(bitmap, 0, TextureSize * TextureSize * bytes);
			tex = gpRenderer->LoadTexture("", tMapTypeBase, 0, 0, 1);
			cursorY = 0;
			cursorX = 0;
			TexturePages[NumTextures] = tex;
			NumTextures++;
		}

		int h2 = cellH - 2;
		for (int k = 0; k < h2; k++) {
			unsigned char* from = src + (image.GetWidth() * (lastRow - k) + first) * bytes;
			unsigned char* to = bitmap + (((cursorY + 1 + k) * TextureSize + cursorX + 1) * bytes);
			MemCopy(to, from, (cellW - 2) * bytes);
		}

		glyph->m_Texture = tex;
		glyph->m_U = (float) (cursorX + 1);
		glyph->m_V = (float) (cursorY + 1);
		glyph->m_W = (float) (size + 1);
		glyph->m_H = (float) h2;
		cursorX += cellW;
		numGlyphs++;
	}

	if (cursorX > 0 || cursorY > 0) {
		int height = 1;
		if (cellH + cursorY > 1) {
			do {
				height <<= 1;
			} while (height < cellH + cursorY);
		}
		surf.SetHeight((short) height);
		ok = gpRenderer->CreateTexture(surf.GetKind(), tex, surf.GetWidth(), surf.GetHeight(), 1, &outId, 0);
		if (!ok) {
			return 0;
		}
		gpRenderer->GetTexture(tex)->UploadBitmap(surf); // slot 0x24: upload the pixels
	}

	cMemorySystem::GetMemorySys()->FreeMemory(bitmap);
	image.ReleaseBitmap();

	glyph = CharacterInfo;
	for (n = numGlyphs; n > 0; n--) {
		glyph->m_U = 0.49f / (float) TextureSize + (1.0f / (float) TextureSize) * glyph->m_U;
		glyph->m_Du = (glyph->m_W - 1.0f) * (1.0f / (float) TextureSize);
		if (glyph->m_Texture == tex) {
			float height = (float) surf.GetHeight();
			glyph->m_V = 0.49f / height + glyph->m_V / height;
			glyph->m_Dv = (1.0f / height) * (glyph->m_H - 1.0f);
			glyph++;
		}
		else {
			glyph->m_V = 0.49f / (float) TextureSize + (1.0f / (float) TextureSize) * glyph->m_V;
			glyph->m_Dv = (glyph->m_H - 1.0f) * (1.0f / (float) TextureSize);
			glyph++;
		}
	}

	Handle = p_id;
	BitsPerPixel = bytes * 8;
	Characters = numGlyphs;
	XScale = 0.0015625f;
	YScale = 0.0020833334f;
	PixelsBetweenCharacters = 1.0f;
	MaxWidth = (float) (maxCell - 2);
	MaxHeight = (float) rowSpan;
	Material = 0;
	MaxNumberWidth = 0.0f;
	SpaceWidth = (float) (maxCell - 2) * 0.25f;

	unsigned char* digit = &charmap[0x30];
	for (i = 10; i != 0; i--) {
		if (*digit != 0xff) {
			float w = CharacterInfo[*digit].m_W;
			if (w > MaxNumberWidth) {
				MaxNumberWidth = w;
			}
		}
		digit++;
	}

	MemCopy(CharacterLookup, charmap, 0x100);
	return 1;
}


// Sets the texture, the texture coordinates and the screen rectangle of the quad p_quad (its
// position must already be set) for character p_char and returns its width.
// FUNCTION: LEGORACERS2 0x4c3db0
int cFont::GetCharacter(wchar_t p_char, sOverlayProps& p_quad, float& p_width)
{
	sFontGlyph* glyph = &CharacterInfo[CharacterLookup[p_char]];

	p_quad.Texture.Page = glyph->m_Texture;
	p_quad.Texture.Uv[0].U = glyph->m_U;
	p_quad.Texture.Uv[0].V = glyph->m_V;
	p_quad.Texture.Uv[1].U = glyph->m_Du + glyph->m_U;
	p_quad.Texture.Uv[1].V = glyph->m_Dv + glyph->m_V;
	p_width = (PixelsBetweenCharacters + glyph->m_W) * XScale;
	p_quad.Positions[1].m_X = glyph->m_W * XScale + p_quad.Positions[0].m_X;
	p_quad.Positions[1].m_Y = glyph->m_H * YScale + p_quad.Positions[0].m_Y;
	return 1;
}

// Width of the character (or special glyph) at p_text; the length of a glyph name goes to p_length.
// FUNCTION: LEGORACERS2 0x4c3e30
int cFont::GetCharacterWidth(wchar_t* p_text, int& p_length, float& p_width)
{
	if (*p_text == ' ') {
		float w = GetSpaceWidth();
		p_width = w;
		return 1;
	}

	cSpecialCharManager* glyphs = gOverlayManager.pSpecialCharManager;
	if (glyphs) {
		if (glyphs->IsCharASpecialCharIcon(p_text, p_length)) {
			p_width = glyphs->GetSpecialCharIconWidth(p_text, p_length, this);
			return 1;
		}
	}

	p_width = (CharacterInfo[CharacterLookup[*p_text]].m_W + PixelsBetweenCharacters) * XScale;
	return 1;
}

// A font that shares the textures of p_parent (their use counts go up).
// FUNCTION: LEGORACERS2 0x4c3ed0
void cFont::DuplicateFont(int p_id, cFont* p_parent)
{
	*this = *p_parent;
	Handle = p_id;

	for (int i = 0; i < NumTextures; i++) {
		gpRenderer->LoadTexture(TexturePages[i]);
	}
}
