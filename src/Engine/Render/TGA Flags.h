#ifndef TGAFLAGS_H
#define TGAFLAGS_H

// The image flags shared by the TGA loader (TGA Reader.h) and the display's texture source (D3D Renderer Setup.h).
// Flags at +0x0e: bits 0-8 palette size, bit 9 / 10 / 11 from the AIF1 block (bit 11 is also set
// for 32-bit images).
struct sTgaImageFlags {
	unsigned short m_PaletteSize : 9; // UNSURE-NAME
	unsigned short m_Bit9 : 1;
	unsigned short m_Bit10 : 1;
	unsigned short m_Bit11 : 1;
};

#endif // TGAFLAGS_H
