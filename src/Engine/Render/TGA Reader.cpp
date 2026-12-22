#include "Engine/Core/maths.h"
#include "Engine/Render/TGA Reader.h"
#include "Engine/Render/TGA RGBA.h"

#include "Game Code/Load World.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Debug Handling.h"

#include <string.h>

// The 256-entry rgba palette viewed as dwords (the last entry is tested as one value).
struct sPalette32 {
	unsigned int m_entry[0x100];
};

// Compilation unit 0x4f5480 - 0x4f5d40 (the .tga image loader). 0x4f5480 (jmp thunk) / 0x4f5490:
// compiler-generated dynamic initialiser of this unit's copy of TWOPI (0x6e4e7c), from maths.h.
// Not annotated.

#define TGA_MIP_MAGIC 0x31464941 // "AIF1"

#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif

// TGA image types (sTgaHeader::m_imageType), all uncompressed. UNSURE-NAME
enum eTgaImageType { tTgaPalettised = 1, tTgaTrueColour = 2, tTgaGreyscale = 3 };

// FUNCTION: LEGORACERS2 0x4f54a0
int cTGABitmap::LoadFile(const char* p_name, int p_unused)
{
	sTgaHeader header;
	int remaining;
	struct {
		int m_result;
		sTgaMipInfo m_defaults;
	} open;
	unsigned char* data;
	char id[0x100];

	open.m_result = 0;
	open.m_defaults.m_Magic = TGA_MIP_MAGIC;
	open.m_defaults.m_Levels = 0;
	open.m_defaults.m_Flag9 = 0;
	open.m_defaults.m_Flag10 = 1;
	open.m_defaults.m_Flag11 = 0;
	cFile file(p_name, tFileRead, &open.m_result);
	if (open.m_result == 0) {
		return 0;
	}

	remaining = file.Size() - 0x12;
	open.m_defaults.m_Flag9 = 0;
	open.m_defaults.m_Flag10 = 1;
	open.m_defaults.m_Levels = 1;
	open.m_defaults.m_Flag11 = 0;
	file.Read(&header, 0x12, 1);

	if (cApplication::GetApp()->IsEditor()) {
		if (header.m_ImageType != tTgaPalettised && header.m_ImageType != tTgaGreyscale && header.m_ImageType != tTgaTrueColour) {
			Fatal("'%s' is not an uncompressed palettised or true colour TGA", p_name);
		}
		if (header.m_Bpp != 8 && header.m_Bpp != 0x10 && header.m_Bpp != 0x18 && header.m_Bpp != 0x20) {
			Fatal("'%s' has %d bits per pixel (which is bad)", p_name, header.m_Bpp);
		}
	}

	m_Width = header.m_Width;
	m_Height = header.m_Height;
	m_Bpp = header.m_Bpp;
	unsigned char* mapLength = (unsigned char*) &header.m_MapLength;
	SetPaletteSize(mapLength[0] | mapLength[1] << 8);

	if (cApplication::GetApp()->IsEditor() && header.m_IdLength > sizeof(id)) {
		Fatal("ID field too large in TGA");
	}
	file.Read(id, header.m_IdLength, 1);
	remaining -= header.m_IdLength;

	sTgaMipInfo* info = &open.m_defaults;
	if (header.m_IdLength == sizeof(sTgaMipInfo)) {
		info = (sTgaMipInfo*) id;
		if (info->m_Magic != TGA_MIP_MAGIC) {
			info = &open.m_defaults;
		}
	}
	SetFlag9(info->m_Flag9);
	SetFlag10(info->m_Flag10);
	SetFlag11(info->m_Flag11);
	int levels = info->m_Levels;
	m_Levels = levels;

	if (header.m_Bpp == 8) {
		m_Kind = 2;
		SetPaletteSize(0x100);
		m_pPalette = (unsigned char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(0x400, "Palette Data TGA::LoadFile");
		m_pData = (unsigned char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(GetRequiredMemory(0), "BitMap Data TGA::LoadFile");
		file.Read(m_pPalette, m_Flags.m_PaletteSize * (header.m_MapEntrySize >> 3), 1);
		remaining -= m_Flags.m_PaletteSize * (header.m_MapEntrySize >> 3);
		switch (header.m_MapEntrySize) {
		case 0x18: {
			// Expand the 3-byte entries to 4 bytes in place, last first.
			int entry = header.m_MapEntrySize >> 3;
			unsigned char* src = m_pPalette + entry * 0xff;
			unsigned char* dst = m_pPalette + 0x3fc;
			int n = 0x100;
			do {
				dst[3] = 0;
				dst[2] = src[2];
				dst[1] = src[1];
				dst[0] = src[0];
				src -= entry;
				dst -= 4;
			} while (--n);
			for (int i = 0; i < 0x100; i++) {
				m_pPalette[i * 4 + 3] = 0xff;
			}
			if (((sPalette32*) m_pPalette)->m_entry[0xff] == 0xff000000) {
				m_pPalette[0x3ff] = 0;
			}
			break;
		}
		case 0x20:
			break;
		default:
			if (cApplication::GetApp()->IsEditor() && header.m_ImageType != tTgaGreyscale) {
				Fatal("'%s' has %d bits per colour map entry (which is bad)", p_name, header.m_MapEntrySize);
			}
			break;
		}
		file.Read(GetMipMapData(0), min(remaining, GetRequiredMemory(0)), 1);
	}
	else {
		m_Kind = 1;
		SetPaletteSize(0);
		m_pPalette = 0;
		data = (unsigned char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(GetRequiredMemory(4), "BitMap Data TGA::LoadFile");
		m_pData = data;
		if (header.m_Bpp == 0x20) {
			m_Flags.m_Bit11 = 1;
		}
		file.Read(GetMipMapData(0), min(remaining, GetRequiredMemory(0)), 1);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4f59c0
void cTGABitmap::ReleaseBitmap()
{
	// The pixel pointer goes through the mip-level accessor (orig: its dead `cmp al, 1`).

	unsigned char* data = GetMipMapData(0);
	if (data != 0) {
		cMemorySystem::GetMemorySys()->FreeMemory(data);
		m_pData = 0;
	}
	unsigned char* palette = m_pPalette;
	if (palette != 0) {
		cMemorySystem::GetMemorySys()->FreeMemory(palette);
		m_pPalette = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f5a00
cTGABitmap::~cTGABitmap()
{
	ReleaseBitmap();
}

// FUNCTION: LEGORACERS2 0x4f5a10
int cTGABitmap::LoadHeader(const char* p_name)
{
	sTgaHeader header;
	int result;
	sTgaMipInfo info;
	int mip;

	info.m_Magic = TGA_MIP_MAGIC;
	info.m_Levels = 0;
	info.m_Flag9 = 0;
	info.m_Flag10 = 1;
	info.m_Flag11 = 0;
	cFile file(p_name, tFileWrite, &result);
	mip = 0;
	int len = strlen(p_name);
	if (len > 4 && strcmp(p_name + len - 4, ".MIP") == 0) {
		mip = 1;
	}
	if (result == 1) {
		if (mip == 1) {
			header.m_MapEntrySize = 0x20;
			header.m_IdLength = 0x14;
		}
		else {
			header.m_MapEntrySize = 0x18;
			header.m_IdLength = 0;
		}
		header.m_MapLength = m_FlagBits & 0x1ff;
		header.m_Descriptor = 0;
		header.m_YOrigin = 0;
		header.m_XOrigin = 0;
		header.m_MapFirst = 0;
		header.m_Bpp = m_Bpp;
		header.m_Width = m_Width;
		header.m_Height = m_Height;
		if (header.m_Bpp == 8) {
			header.m_ColourMapType = 1;
			header.m_ImageType = 1;
		}
		else {
			header.m_ColourMapType = 0;
			header.m_ImageType = 2;
		}
		file.Write(&header, 0x12);
		if (mip == 1) {
			unsigned int flags = m_FlagBits;
			info.m_Flag9 = (flags >> 9) & 1;
			info.m_Flag10 = (flags >> 0xa) & 1;
			info.m_Flag11 = (flags >> 0xb) & 1;
			info.m_Levels = m_Levels;
			file.Write(&info, 0x14);
		}
		if (header.m_ColourMapType == 1) {
			for (int i = 0; i < (m_FlagBits & 0x1ff); i++) {
				file.Write(m_pPalette + i * 4, header.m_MapEntrySize >> 3);
			}
		}
		file.Write(GetMipMapData(0), GetRequiredMemory(0));
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4f5c40
unsigned int cTGABitmap::GetPixelColor(int p_x, int p_y)
{
	unsigned char* data = GetMipMapData(0);
	int bytes = m_Bpp >> 3;
	int row = m_Width * bytes;
	switch (bytes) {
	case 1:
		return data[row * p_y + p_x];
	case 3:
	{
		unsigned int c = *(unsigned int*) (data + row * p_y + p_x);
		((unsigned char*) &c)[3] = 0xff;
		return c;
	}
	case 4:
		return *(unsigned int*) (data + row * p_y + p_x);
	}
	Fatal("Type of bitmap Unknown.");
	return 0xffffffff;
}

// FUNCTION: LEGORACERS2 0x4f5cc0
sTgaRgba cTGABitmap::GetPixelRGBA(int p_x, int p_y)
{
	int bytes = m_Bpp >> 3;
	if (bytes != 1) {
		if (bytes > 2 && bytes <= 4) {
			return sTgaRgba(GetPixelColor(p_x, p_y));
		}
		Fatal("Type of bitmap Unknown.");
		return sTgaRgba(0xff, 0xff, 0xff, 0xff);
	}
	sTgaRgba colour = ((sTgaRgba*) m_pPalette)[GetPixelColor(p_x, p_y)];
	return colour;
}

// STAND-IN, size fitted: PS2 cTGABitmap::SaveFile is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (80 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cTGABitmap::SaveFile(const char* p_name)
{
	volatile int fill;

	rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++;
}
