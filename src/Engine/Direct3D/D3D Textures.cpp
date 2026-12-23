#include "Engine/Render/BGRA.h"
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Game Code/Load World.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Direct3D/D3D Render States.h"
#include "Engine/Render/Textures.h"

#include "Engine/Core/File Support.h"
#include "Engine/Core/Text Case.h"
#include "Engine/Render/TGA Reader.h"
#include "Engine/Core/Memory.h"

// LIBRARY: LEGORACERS2 0x52ded6
// _strupr

// LIBRARY: LEGORACERS2 0x5252f6
// _D3DXLoadSurfaceFromSurface@32 (called by gfx::Device::LoadSurface now)

#include <stdlib.h>
#include <string.h>
#include "Engine/Core/Memory Operations.h"
#include "Engine/Core/Asm Memory.h"
#include "Engine/Core/Misc.h"

// Options of a bitmap read from its .BIF file by ReadBitmapOptions (private to this unit).
// SIZE 0x14
struct sMipOptions {
	int m_magic;     // 0x00 "AIF1"
	int m_maxLevel;  // 0x04 MIP_MAPS (100: no limit)
	int m_recommend; // 0x08 RECOMMEND_COMPRESSION
	int m_allow;     // 0x0c ALLOW_COMPRESSION
	int m_alpha;     // 0x10 ALPHA_CHANNEL

	int GetRecommend() const { return m_recommend; }
	int GetAllow() const { return m_allow; }
	int GetAlpha() const { return m_alpha; }
};

int ReadBitmapOptions(const char* p_name, sMipOptions* p_options);


// Zero fill with the destination in a block local (the sequence D3D Renderer Setup.cpp uses as well).
#ifdef __i386__
#define ZERO_MEMORY(p_dst, p_size, p_label)                                                       	{                                                                                              		void* zeroDst = (p_dst);                                                                   		__asm mov edx, p_size __asm mov eax, 0 __asm mov ecx, edx __asm mov edi, zeroDst          		__asm shr ecx, 2 __asm jecxz p_label##_bytes __asm rep stosd __asm p_label##_bytes:        		__asm mov ecx, edx __asm and ecx, 3 __asm je p_label##_done __asm rep stosb                		__asm p_label##_done:                                                                      	}
#else // PORT: x86_64
#define ZERO_MEMORY(p_dst, p_size, p_label) { memset((p_dst), 0, (p_size)); }
#endif

// Texture management of the display (0x4d87e0 - 0x4dc570): texture slots (cTexture), the table of
// texture entries at cDisplay+0x23960, size and format choices. The class is declared in D3D Renderer Setup.h.



int ReadNumberAfterKey(const char* p_haystack, const char* p_needle, int* p_out);
// GLOBAL: LEGORACERS2 0x54acdc
D3DCUBEMAP_FACES g_cubeMapFaces[6] = { // UNSURE-NAME
	D3DCUBEMAP_FACE_POSITIVE_X, D3DCUBEMAP_FACE_NEGATIVE_X, D3DCUBEMAP_FACE_POSITIVE_Y,
	D3DCUBEMAP_FACE_NEGATIVE_Y, D3DCUBEMAP_FACE_POSITIVE_Z, D3DCUBEMAP_FACE_NEGATIVE_Z
};

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x67bb6c
HRESULT g_createCubeTextureResult = 0;

// FUNCTION: LEGORACERS2 0x4d8800
void cDisplay::AddTextureFormat(int p_value)
{
	sTextureEntry* entry = &m_Entries[m_numEntries];
	if (m_numEntries < 0x40) {
		entry->m_Compressed = 0;
		entry->m_Format = p_value;
		entry->m_Sub.SetFormat(p_value);
		m_numEntries++;
	}
}

// FUNCTION: LEGORACERS2 0x4d8840
int cDisplay::EnumTextureFormats()
{
	int formats[13] = {
		D3DFMT_R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A1R5G5B5,
		D3DFMT_A4R4G4B4, D3DFMT_X4R4G4B4, D3DFMT_DXT1, D3DFMT_DXT2, D3DFMT_DXT3, D3DFMT_DXT4, D3DFMT_DXT5
	};
	int* format = formats;
	for (int n = 13; n != 0; n--, format++) {
		int type = *format;
		if (gfx::GetDevice()->CheckDeviceFormat(m_pCurAdapter->m_Adapter, m_Mode.Format, 0, D3DRTYPE_TEXTURE, (D3DFORMAT) type) == 0) {
			AddTextureFormat(type);
		}
	}
	for (int i = 0; i < 8; i++) {
		int index = ChooseTextureFormat(i, 1, 0);
		sTextureEntry* entry = &m_Entries[index];
		m_TextureFormats[8 + i] = entry;
		index = ChooseTextureFormat(i, 0, entry->m_Compressed);
		m_TextureFormats[i] = &m_Entries[index];
	}
	return 1;
}

// Size and pixels of one mip level of an image (the level is a short, as the original's shifts show).
inline short MipWidth(const cBitmap* p_image, short p_level)
{
	return p_image->GetWidth() >> p_level;
}

inline short MipHeight(const cBitmap* p_image, short p_level)
{
	return p_image->GetHeight() >> p_level;
}

// FUNCTION: LEGORACERS2 0x4d8950
void cDisplay::ResizeBitmap(const cBitmap* p_src, cBitmap* p_dst)
{
	// Point-sampled resize of every mip level of p_src into p_dst (8 or 32 bits per pixel).
	int levels;
	if (p_src->GetLevels() < p_dst->GetLevels()) {
		levels = p_src->GetLevels();
	}
	else {
		levels = p_dst->GetLevels();
	}

	int level;
	int stepX;
	int stepY;
	unsigned int y;
	if (p_src->GetBitsPerPixel() == 8) {
		for (level = 0; level < levels; level++) {
			unsigned char* dst = (unsigned char*) p_dst->GetMipMapData(level);
			unsigned char* src = (unsigned char*) p_src->GetMipMapData(level);
			stepX = (MipWidth(p_src, level) << 16) / MipWidth(p_dst, level);
			stepY = (MipHeight(p_src, level) << 16) / MipHeight(p_dst, level);
			y = 0;
			for (int rows = MipHeight(p_dst, level); rows > 0; rows--) {
				unsigned char* line = src + MipWidth(p_src, level) * (y >> 16);
				unsigned int x = 0;
				for (int n = MipWidth(p_dst, level); n > 0; n--) {
					*dst++ = line[x >> 16];
					x += stepX;
				}

				y += stepY;
			}
		}
	}
	else {
		for (level = 0; level < levels; level++) {
			unsigned int* dst = (unsigned int*) p_dst->GetMipMapData(level);
			unsigned int* src = (unsigned int*) p_src->GetMipMapData(level);
			stepX = (MipWidth(p_src, level) << 16) / MipWidth(p_dst, level);
			stepY = (MipHeight(p_src, level) << 16) / MipHeight(p_dst, level);
			y = 0;
			for (int rows = MipHeight(p_dst, level); rows > 0; rows--) {
				unsigned int* line = src + MipWidth(p_src, level) * (y >> 16);
				unsigned int x = 0;
				for (int n = MipWidth(p_dst, level); n > 0; n--) {
					*dst++ = line[x >> 16];
					x += stepX;
				}

				y += stepY;
			}
		}
	}
}

#ifndef __i386__ // PORT: x86_64, the pixel loops of CopyMipToSurface
// p_red / p_blue: where the source pixel holds them (RGBA or BGRA byte order).
static unsigned int PackPixel(const unsigned char* p_src, int p_red, int p_blue, const unsigned int* p_shift,
	const unsigned int* p_pos)
{
	return ((p_src[p_red] >> (p_shift[0] & 31)) << (p_pos[0] & 31)) | ((p_src[1] >> (p_shift[1] & 31)) << (p_pos[1] & 31)) |
		   ((p_src[p_blue] >> (p_shift[2] & 31)) << (p_pos[2] & 31)) | ((p_src[3] >> (p_shift[3] & 31)) << (p_pos[3] & 31));
}
#endif

// FUNCTION: LEGORACERS2 0x4d8c90
void cDisplay::CopyMipToSurface(int p_level, cBitmap* p_source, sTextureEntry* p_entry, D3DLOCKED_RECT* p_rect)
{
	// Converts one mip level of a 32-bit (RGBA or BGRA byte order) or 8-bit palettised source
	// image into the locked surface, in the 16- or 32-bit format described by p_entry.
	cTextureEntrySub* pixelFormat = &p_entry->m_Sub;
	unsigned int rShift = pixelFormat->m_RBits;
	unsigned int gShift = pixelFormat->m_GBits;
	unsigned int bShift = pixelFormat->m_bBits;
	unsigned int aShift = pixelFormat->m_ABits;
	unsigned int rPos = pixelFormat->m_RShift;
	unsigned int gPos = pixelFormat->m_GShift;
	unsigned int bPos = pixelFormat->m_bShift;
	unsigned int aPos = pixelFormat->m_AShift;
	int bytes = pixelFormat->m_Bytes;
	unsigned int rows = p_source->GetHeight() >> (short) p_level;
	unsigned int width = p_source->GetWidth() >> (short) p_level;
	int pixelBytes = p_source->GetBitsPerPixel() >> 3;
	unsigned char* src;
	if (p_source->GetLevels() > 1) {
		int offset = 0;
		for (int i = 0; i < p_level; i++) {
			offset += (p_source->GetWidth() >> (short) i) * (p_source->GetHeight() >> (short) i) * pixelBytes;
		}
		src = (unsigned char*) p_source->GetData() + offset;
	}
	else {
		src = (unsigned char*) p_source->GetData();
	}
	unsigned char* dst = (unsigned char*) p_rect->pBits;
	int skip = p_rect->Pitch - width * bytes;
	int n;
	switch (p_source->GetKind()) {
	case 0:
		// the pixel loops below are hand-written assembly in the original
		switch (bytes) {
		case 2:
#ifdef __i386__
			__asm {
				mov esi, src
				mov edi, dst
				mov edx, rows
			rgba2Row:
				push edx
				mov edx, width
			rgba2Pix:
				movzx eax, byte ptr [esi]
				mov ecx, rShift
				shr eax, cl
				mov ecx, rPos
				shl eax, cl
				movzx ebx, byte ptr [esi + 1]
				mov ecx, gShift
				shr ebx, cl
				mov ecx, gPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi + 2]
				mov ecx, bShift
				shr ebx, cl
				mov ecx, bPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi + 3]
				mov ecx, aShift
				shr ebx, cl
				mov ecx, aPos
				shl ebx, cl
				or eax, ebx
				add esi, 4
				mov word ptr [edi], ax
				add edi, 2
				dec edx
				jne rgba2Pix
				pop edx
				add edi, skip
				dec edx
				jne rgba2Row
			}
#else // PORT: x86_64, the same operations in the same order
			{
				const unsigned int shift[4] = {rShift, gShift, bShift, aShift};
				const unsigned int pos[4] = {rPos, gPos, bPos, aPos};
				const unsigned char* in = src;
				unsigned char* out = dst;
				unsigned int row = rows;
				do {
					unsigned int n = width;
					do {
						unsigned int pixel = PackPixel(in, 0, 2, shift, pos);
						in += 4;
						*(unsigned short*) out = (unsigned short) pixel;
						out += 2;
					} while (--n);
					out += skip;
				} while (--row);
			}
#endif
			break;
		case 4:
#ifdef __i386__
			__asm {
				mov esi, src
				mov edi, dst
				mov edx, rows
			rgba4Row:
				push edx
				mov edx, width
			rgba4Pix:
				movzx eax, byte ptr [esi]
				mov ecx, rShift
				shr eax, cl
				mov ecx, rPos
				shl eax, cl
				movzx ebx, byte ptr [esi + 1]
				mov ecx, gShift
				shr ebx, cl
				mov ecx, gPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi + 2]
				mov ecx, bShift
				shr ebx, cl
				mov ecx, bPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi + 3]
				mov ecx, aShift
				shr ebx, cl
				mov ecx, aPos
				shl ebx, cl
				or eax, ebx
				add esi, 4
				mov [edi], eax
				add edi, 4
				dec edx
				jne rgba4Pix
				pop edx
				add edi, skip
				dec edx
				jne rgba4Row
			}
#else // PORT: x86_64, the same operations in the same order
			{
				const unsigned int shift[4] = {rShift, gShift, bShift, aShift};
				const unsigned int pos[4] = {rPos, gPos, bPos, aPos};
				const unsigned char* in = src;
				unsigned char* out = dst;
				unsigned int row = rows;
				do {
					unsigned int n = width;
					do {
						unsigned int pixel = PackPixel(in, 0, 2, shift, pos);
						in += 4;
						*(unsigned int*) out = pixel;
						out += 4;
					} while (--n);
					out += skip;
				} while (--row);
			}
#endif
			break;
		}
		break;
	case 1:
		switch (bytes) {
		case 2:
#ifdef __i386__
			__asm {
				mov esi, src
				mov edi, dst
				mov edx, rows
			bgra2Row:
				push edx
				mov edx, width
			bgra2Pix:
				movzx eax, byte ptr [esi + 2]
				mov ecx, rShift
				shr eax, cl
				mov ecx, rPos
				shl eax, cl
				movzx ebx, byte ptr [esi + 1]
				mov ecx, gShift
				shr ebx, cl
				mov ecx, gPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi]
				mov ecx, bShift
				shr ebx, cl
				mov ecx, bPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi + 3]
				mov ecx, aShift
				shr ebx, cl
				mov ecx, aPos
				shl ebx, cl
				or eax, ebx
				add esi, 4
				mov word ptr [edi], ax
				add edi, 2
				dec edx
				jne bgra2Pix
				pop edx
				add edi, skip
				dec edx
				jne bgra2Row
			}
#else // PORT: x86_64, the same operations in the same order
			{
				const unsigned int shift[4] = {rShift, gShift, bShift, aShift};
				const unsigned int pos[4] = {rPos, gPos, bPos, aPos};
				const unsigned char* in = src;
				unsigned char* out = dst;
				unsigned int row = rows;
				do {
					unsigned int n = width;
					do {
						unsigned int pixel = PackPixel(in, 2, 0, shift, pos);
						in += 4;
						*(unsigned short*) out = (unsigned short) pixel;
						out += 2;
					} while (--n);
					out += skip;
				} while (--row);
			}
#endif
			break;
		case 4:
#ifdef __i386__
			__asm {
				mov esi, src
				mov edi, dst
				mov edx, rows
			bgra4Row:
				push edx
				mov edx, width
			bgra4Pix:
				movzx eax, byte ptr [esi + 2]
				mov ecx, rShift
				shr eax, cl
				mov ecx, rPos
				shl eax, cl
				movzx ebx, byte ptr [esi + 1]
				mov ecx, gShift
				shr ebx, cl
				mov ecx, gPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi]
				mov ecx, bShift
				shr ebx, cl
				mov ecx, bPos
				shl ebx, cl
				or eax, ebx
				movzx ebx, byte ptr [esi + 3]
				mov ecx, aShift
				shr ebx, cl
				mov ecx, aPos
				shl ebx, cl
				or eax, ebx
				add esi, 4
				mov [edi], eax
				add edi, 4
				dec edx
				jne bgra4Pix
				pop edx
				add edi, skip
				dec edx
				jne bgra4Row
			}
#else // PORT: x86_64, the same operations in the same order
			{
				const unsigned int shift[4] = {rShift, gShift, bShift, aShift};
				const unsigned int pos[4] = {rPos, gPos, bPos, aPos};
				const unsigned char* in = src;
				unsigned char* out = dst;
				unsigned int row = rows;
				do {
					unsigned int n = width;
					do {
						unsigned int pixel = PackPixel(in, 2, 0, shift, pos);
						in += 4;
						*(unsigned int*) out = pixel;
						out += 4;
					} while (--n);
					out += skip;
				} while (--row);
			}
#endif
			break;
		}
		break;
	case 2: {
		unsigned int palette[256];
		unsigned char* entry = (unsigned char*) p_source->GetPalette();
		// original hand-written asm
#ifdef __i386__
		__asm {
			mov esi, entry
			lea edi, palette
			mov edx, 0x100
		palLoop:
			movzx ebx, byte ptr [esi]
			mov ecx, bShift
			shr ebx, cl
			mov ecx, bPos
			movzx eax, byte ptr [esi + 1]
			shl ebx, cl
			mov ecx, gShift
			shr eax, cl
			mov ecx, gPos
			shl eax, cl
			or ebx, eax
			movzx eax, byte ptr [esi + 2]
			mov ecx, rShift
			shr eax, cl
			mov ecx, rPos
			shl eax, cl
			or ebx, eax
			movzx eax, byte ptr [esi + 3]
			mov ecx, aShift
			shr eax, cl
			mov ecx, aPos
			shl eax, cl
			or ebx, eax
			add esi, 4
			mov [edi], ebx
			add edi, 4
			dec edx
			jne palLoop
		}
#else // PORT: x86_64, the same operations in the same order
		{
			const unsigned int shift[4] = {rShift, gShift, bShift, aShift};
			const unsigned int pos[4] = {rPos, gPos, bPos, aPos};
			for (int c = 0; c < 0x100; c++) {
				palette[c] = PackPixel(entry + c * 4, 2, 0, shift, pos);
			}
		}
#endif
		switch (bytes) {
		case 2:
#ifdef __i386__
			__asm {
				lea ebx, palette
				mov esi, src
				mov edi, dst
				mov edx, rows
			pal2Row:
				push edx
				mov edx, width
			pal2Pix:
				movzx eax, byte ptr [esi]
				inc esi
				mov eax, [ebx + eax*4]
				mov word ptr [edi], ax
				add edi, 2
				dec edx
				jne pal2Pix
				pop edx
				add edi, skip
				dec edx
				jne pal2Row
			}
#else // PORT: x86_64, the same operations in the same order
			{
				const unsigned int shift[4] = {rShift, gShift, bShift, aShift};
				const unsigned int pos[4] = {rPos, gPos, bPos, aPos};
				const unsigned char* in = src;
				unsigned char* out = dst;
				unsigned int row = rows;
				do {
					unsigned int n = width;
					do {
						unsigned int pixel = palette[*in++];
						*(unsigned short*) out = (unsigned short) pixel;
						out += 2;
					} while (--n);
					out += skip;
				} while (--row);
			}
#endif
			break;
		case 4:
#ifdef __i386__
			__asm {
				lea ebx, palette
				mov esi, src
				mov edi, dst
				mov edx, rows
			pal4Row:
				push edx
				mov edx, width
			pal4Pix:
				movzx eax, byte ptr [esi]
				inc esi
				mov eax, [ebx + eax*4]
				mov [edi], eax
				add edi, 4
				dec edx
				jne pal4Pix
				pop edx
				add edi, skip
				dec edx
				jne pal4Row
			}
#else // PORT: x86_64, the same operations in the same order
			{
				const unsigned int shift[4] = {rShift, gShift, bShift, aShift};
				const unsigned int pos[4] = {rPos, gPos, bPos, aPos};
				const unsigned char* in = src;
				unsigned char* out = dst;
				unsigned int row = rows;
				do {
					unsigned int n = width;
					do {
						unsigned int pixel = palette[*in++];
						*(unsigned int*) out = pixel;
						out += 4;
					} while (--n);
					out += skip;
				} while (--row);
			}
#endif
			break;
		}
		break;
	}
	}
}

// FUNCTION: LEGORACERS2 0x4d9030
int cDisplay::GetMipLevelCount(unsigned int p_width, unsigned int p_height)
{
	if (p_width < p_height) {
		p_height = p_width;
	}
	int levels = 0;
	for (; (int) p_height >= 4; p_height = (int) p_height >> 1) {
		levels++;
	}
	return levels;
}

// FUNCTION: LEGORACERS2 0x4d9050
int cDisplay::CreateSystemTexture(cTexture* p_texture, int p_flag)
{
	if (p_texture->D3d.m_Cube == 1 || p_texture->D3d.m_Bit2 == 1) {
		p_flag = 0;
	}
	if (p_texture->D3d.m_Bit2 == 1) {
		p_texture->D3d.m_Bit4 = 0;
	}
	else {
		sTextureEntry* entry = m_TextureFormats[p_texture->D3d.m_Format];
		sTextureEntry* other;
		if (p_flag == 1) {
			other = m_TextureFormats[8 + p_texture->D3d.m_Format];
		}
		else {
			other = entry;
		}
		p_texture->D3d.m_Bit4 = other != entry;
		if (p_texture->D3d.m_Cube == 1) {
			g_createCubeTextureResult = gfx::GetDevice()->CreateCubeTexture(p_texture->Width, p_texture->MipMapLevels, 0, (D3DFORMAT) entry->m_Format, D3DPOOL_SYSTEMMEM,
													  &p_texture->D3dTextures[0]);
		}
		else {
			g_createCubeTextureResult = gfx::GetDevice()->CreateTexture(p_texture->Width, p_texture->Height, p_texture->MipMapLevels, 0, (D3DFORMAT) entry->m_Format,
												  D3DPOOL_SYSTEMMEM, &p_texture->D3dTextures[0]);
		}
		if (g_createCubeTextureResult != 0) {
			return 0;
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4d9160
int cDisplay::CreateVideoTexture(cTexture* p_texture)
{
	if (p_texture->D3dTextures[0] && !p_texture->D3dTextures[1]) {
		if (p_texture->D3d.m_Bit2 == 1) {
			int result;
			if (p_texture->D3d.m_Cube == 1) {
				result = gfx::GetDevice()->CreateCubeTexture(p_texture->Width, p_texture->MipMapLevels, D3DUSAGE_RENDERTARGET, GetModeFormat(), D3DPOOL_DEFAULT,
												   &p_texture->D3dTextures[1]);
			}
			else {
				result = gfx::GetDevice()->CreateTexture(p_texture->Width, p_texture->Height, p_texture->MipMapLevels, D3DUSAGE_RENDERTARGET, GetModeFormat(),
											   D3DPOOL_DEFAULT, &p_texture->D3dTextures[1]);
			}
			if (result != 0) {
				return 0;
			}
		}
		else {
			sTextureEntry* entry;
			if (p_texture->D3d.m_Bit4 == 1) {
				entry = m_TextureFormats[8 + p_texture->D3d.m_Format];
			}
			else {
				entry = m_TextureFormats[p_texture->D3d.m_Format];
			}
			int result;
			if (p_texture->D3d.m_Cube == 1) {
				result = gfx::GetDevice()->CreateCubeTexture(p_texture->Width, p_texture->MipMapLevels, 0, (D3DFORMAT) entry->m_Format, D3DPOOL_DEFAULT,
												   &p_texture->D3dTextures[1]);
			}
			else {
				result = gfx::GetDevice()->CreateTexture(p_texture->Width, p_texture->Height, p_texture->MipMapLevels, 0, (D3DFORMAT) entry->m_Format,
											   D3DPOOL_DEFAULT, &p_texture->D3dTextures[1]);
			}
			if (result != 0) {
				return 0;
			}
		}
	}
	return 1;
}

// Mip levels of a full chain down to one pixel on the smaller side. Shared by the rescaled upload copy and
// CreateMipMaps. UNSURE-NAME
inline unsigned char CountMipLevels(const cBitmap& p_image)
{
	int size = p_image.GetWidth() < p_image.GetHeight() ? p_image.GetWidth() : p_image.GetHeight();
	int levels = 0;
	for (; size > 0; size >>= 1) {
		levels++;
	}
	return levels;
}

// The Direct3D cube face of face index p_face (0 to 5: +x, -x, +y, -y, +z, -z). Shared by the three cube upload paths.
inline D3DCUBEMAP_FACES GetCubeFace(int p_face)
{
	switch (p_face) {
	case 0:
		return D3DCUBEMAP_FACE_POSITIVE_X;
	case 1:
		return D3DCUBEMAP_FACE_NEGATIVE_X;
	case 2:
		return D3DCUBEMAP_FACE_POSITIVE_Y;
	case 3:
		return D3DCUBEMAP_FACE_NEGATIVE_Y;
	case 4:
		return D3DCUBEMAP_FACE_POSITIVE_Z;
	case 5:
		return D3DCUBEMAP_FACE_NEGATIVE_Z;
	}
	return D3DCUBEMAP_FACE_POSITIVE_X;
}

// FUNCTION: LEGORACERS2 0x4d92a0
int cDisplay::CopyBitmapToTexture(cTexture* p_texture, cBitmap* p_source, int p_mode)
{
	// Uploads the image into every mip level of the texture (or of cube face p_mode). When no
	// source mip level has the texture's size, the image is first rescaled into a temporary copy.
	cBitmap image = *p_source;
	int levels = p_source->GetLevels();
	int start = 0;
	int srcWidth = p_source->GetWidth();
	int srcHeight = p_source->GetHeight();
	if (p_texture->D3d.m_Bit5 == 1) {
		start = 1;
	}

	short width = p_texture->Width;
	if (width != srcWidth >> start || p_texture->Height != srcHeight >> start) {
		int i;
		for (i = 0; i < levels; i++) {
			if (width == srcWidth >> (start + i) && p_texture->Height == srcHeight >> (start + i)) {
				start += i;
				break;
			}
		}

		if (i == levels) {
			image.m_Width = width << start;
			image.m_Height = p_texture->Height << start;
			int n = CountMipLevels(image);
			if (levels > n) {
				levels = n;
			}

			image.m_Levels = levels;
			image.m_pData = (unsigned char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(image.GetRequiredMemory(0), "Temporary scaled bitmap");
			ResizeBitmap(p_source, &image);
		}
	}

	gfx::Surface* surface;
	D3DLOCKED_RECT rect;
	int level;
	if (p_texture->D3d.m_Cube == 1) {
		D3DCUBEMAP_FACES face = GetCubeFace(p_mode);
		for (level = 0; level < p_texture->MipMapLevels; level++) {
			gfx::GetDevice()->GetCubeMapSurface(p_texture->D3dTextures[0], face, level, &surface);
			if (LockSurface(0, surface, &rect) == 1) {
				CopyMipToSurface(level + start, &image, m_TextureFormats[p_texture->D3d.m_Format], &rect);
				UnlockSurface(surface);
			}
			gfx::GetDevice()->ReleaseSurface(surface);
		}
	}
	else {
		for (level = 0; level < p_texture->MipMapLevels; level++) {
			gfx::GetDevice()->GetSurfaceLevel(p_texture->D3dTextures[0], level, &surface);
			if (LockSurface(0, surface, &rect) == 1) {
				CopyMipToSurface(level + start, &image, m_TextureFormats[p_texture->D3d.m_Format], &rect);
				UnlockSurface(surface);
			}
			gfx::GetDevice()->ReleaseSurface(surface);
		}
	}
	if (image.GetData() != p_source->GetMipMapData(0)) {
		cMemorySystem::GetMemorySys()->FreeMemory(image.GetData());
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4d9610
void cTexture::DropTopMipLevel()
{
	// Drops the largest mip level: recreates the Direct3D texture at half size and copies mip
	// levels 1.. of the old texture into levels 0.. of the new one.
	// i = cube face / plain-texture level, j = cube level (one i shared by both branches: frame).
	if (D3d.m_Bit5 == 1) {
		return;
	}
	if (MipMapLevels < 2) {
		return;
	}
	Width >>= 1;
	Height >>= 1;
	int levels = MipMapLevels - 1;
	MipMapLevels = levels;
	D3d.m_Bit5 = 1;
	int i;
	int j;
	int y;
	if (D3d.m_Cube == 1) {
		gfx::Texture* oldCube = D3dTextures[0];
		GetDisplay()->CreateSystemTexture(this, D3d.m_Bit4);
		if (oldCube == 0) {
			return;
		}
		char* cubeDst;
		char* cubeSrc;
		for (i = 0; i < 6; i++) {
			D3DCUBEMAP_FACES d3dFace = GetCubeFace(i);
			for (j = 0; j < MipMapLevels; j++) {
				gfx::Surface* surface[2];
				D3DLOCKED_RECT rect[2];
				gfx::GetDevice()->GetCubeMapSurface(oldCube, d3dFace, j + 1, &surface[0]);
				gfx::GetDevice()->GetCubeMapSurface(D3dTextures[0], d3dFace, j, &surface[1]);
				if (GetDisplay()->LockSurface(0, surface[0], &rect[0]) == 1) {
					if (GetDisplay()->LockSurface(0, surface[1], &rect[1]) == 1) {
						for (y = (Height >> j) - 1; y >= 0; y--) {
							cubeSrc = (char*) rect[0].pBits + rect[0].Pitch * y;
							cubeDst = (char*) rect[1].pBits + rect[1].Pitch * y;
							COPY_VARS(cubeDst, cubeSrc, rect[0].Pitch, cubeCopy);
						}
						GetDisplay()->UnlockSurface(surface[1]);
					}
					GetDisplay()->UnlockSurface(surface[0]);
				}
				gfx::GetDevice()->ReleaseSurface(surface[1]);
				gfx::GetDevice()->ReleaseSurface(surface[0]);
			}
		}
		gfx::GetDevice()->ReleaseTexture(oldCube);
	}
	else {
		gfx::Texture* oldTexture = D3dTextures[0];
		char* texDst;
		char* texSrc;
		GetDisplay()->CreateSystemTexture(this, D3d.m_Bit4);
		if (oldTexture == 0) {
			return;
		}
		for (i = 0; i < MipMapLevels; i++) {
			gfx::Surface* surface[2];
			D3DLOCKED_RECT rect[2];
			gfx::GetDevice()->GetSurfaceLevel(oldTexture, i + 1, &surface[0]);
			gfx::GetDevice()->GetSurfaceLevel(D3dTextures[0], i, &surface[1]);
			if (GetDisplay()->LockSurface(0, surface[0], &rect[0]) == 1) {
				if (GetDisplay()->LockSurface(0, surface[1], &rect[1]) == 1) {
					for (y = (Height >> i) - 1; y >= 0; y--) {
						texSrc = (char*) rect[0].pBits + rect[0].Pitch * y;
						texDst = (char*) rect[1].pBits + rect[1].Pitch * y;
						COPY_VARS(texDst, texSrc, rect[0].Pitch, texCopy);
					}
					GetDisplay()->UnlockSurface(surface[1]);
				}
				GetDisplay()->UnlockSurface(surface[0]);
			}
			gfx::GetDevice()->ReleaseSurface(surface[1]);
			gfx::GetDevice()->ReleaseSurface(surface[0]);
		}
		gfx::GetDevice()->ReleaseTexture(oldTexture);
	}
}

// FUNCTION: LEGORACERS2 0x4d9970
int cDisplay::SetupTexture(cTexture* p_texture, unsigned int p_width, unsigned int p_height, unsigned int p_levels, unsigned int p_flag1,
						   unsigned int p_byte, unsigned int p_flag2)
{
	int halved = 0;
	if (p_width < 4 || p_height < 4) {
		return 0;
	}
	unsigned int levels;
	if (p_flag2 == 0) {
		if (!(m_pCurAdapter->m_Caps.TextureCaps & D3DPTEXTURECAPS_MIPMAP)) {
			levels = 1;
			goto chosen;
		}
	}
	else {
		if (!(m_pCurAdapter->m_Caps.TextureCaps & D3DPTEXTURECAPS_MIPCUBEMAP)) {
			levels = 1;
			goto chosen;
		}
	}
	levels = p_levels;
chosen:
	int width = p_width;
	int height = p_height;
	ClampTextureSize(&width, &height, p_flag2);
	if (levels == 0) {
		levels = 100;
	}
	if (levels >= (unsigned int) GetMipLevelCount(width, height)) {
		levels = GetMipLevelCount(width, height);
	}
	if ((GetVideoRAMScheme() >= tVRAMLowerMIPLevel || CompressionLevel >= 8) && levels > 4) {
		width >>= 1;
		height >>= 1;
		levels--;
		halved = 1;
	}
	p_texture->D3dTextures[1] = 0;
	p_texture->D3dTextures[0] = 0;
	p_texture->Width = (short) width;
	p_texture->Height = (short) height;
	p_texture->AlphaMapType = 0;
	p_texture->BitsPerPixel = p_byte;
	p_texture->MipMapLevels = levels;
	p_texture->D3d.m_Bit2 = p_flag1;
	p_texture->D3d.m_Cube = p_flag2;
	p_texture->D3d.m_Bit5 = halved;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4d9ae0
void cDisplay::ClampTextureSize(int* p_width, int* p_height, int p_unused)
{
	unsigned int limit = m_pCurAdapter->m_Caps.MaxTextureHeight;
	if (limit >= 0x400) {
		limit = 0x400;
	}
	int size = *p_width;
	if (size <= 4) {
		size = 4;
	}
	*p_width = size;
	size = *p_height;
	if (size <= 4) {
		size = 4;
	}
	*p_height = size;
	size = *p_width;
	if (size >= (int) limit) {
		size = limit;
	}
	size = Power2(size);
	*p_width = size;
	size = *p_height;
	if (size >= (int) limit) {
		size = limit;
	}
	size = Power2(size);
	*p_height = size;
	int side = size;
	if (m_pCurAdapter->m_Caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY) {
		if (*p_width > side) {
			side = *p_width;
		}
		*p_height = side;
		*p_width = side;
	}
}

// FUNCTION: LEGORACERS2 0x4d9b70
void cDisplay::ExpandBitmapTo32Bit(cBitmap* p_source)
{
	// Expands 16-bit (X1R5G5B5, bit 15 set = transparent) or 24-bit pixels to 32 bits in place,
	// all mip levels, working backwards from the end of the buffer. The two pixel loops are
	// hand-written assembly in the original.
	int bpp = p_source->GetBitsPerPixel();
	switch (bpp) {
	case 24: {
		int count = p_source->GetRequiredMemory(1);
		unsigned char* src;
		unsigned int* dst;
		src = (unsigned char*) p_source->GetMipMapData(0) + count * 3 - 3;
		dst = (unsigned int*) p_source->GetMipMapData(0) + count - 1;
		// original hand-written asm
#ifdef __i386__
		__asm {
			mov esi, src
			mov edi, dst
			mov edx, count
		expand24:
			mov eax, [esi]
			sub esi, 3
			or eax, 0xff000000
			mov [edi], eax
			sub edi, 4
			dec edx
			jne expand24
		}
#else // PORT: x86_64, the same operations in the same order
		{
			const unsigned char* in = src;
			unsigned int* out = dst;
			int n = count;
			do {
				unsigned int pixel;
				memcpy(&pixel, in, 4);
				in -= 3;
				*out-- = pixel | 0xff000000;
			} while (--n);
		}
#endif
		break;
	}
	case 16: {
		int count = p_source->GetRequiredMemory(1);
		short* src;
		unsigned int* dst;
		src = (short*) p_source->GetMipMapData(0) + count - 1;
		dst = (unsigned int*) p_source->GetMipMapData(0) + count - 1;
		// original hand-written asm
#ifdef __i386__
		__asm {
			mov esi, src
			mov edi, dst
		expand16:
			movsx eax, word ptr [esi]
			sub esi, 2
			mov ebx, eax
			mov edx, eax
			shl ebx, 9
			mov ecx, eax
			shl edx, 6
			and ebx, 0xf80000
			shl ecx, 3
			and edx, 0xf800
			and ecx, 0xf8
			or ebx, edx
			or ebx, ecx
			mov ecx, eax
			not ecx
			and ecx, 0xff000000
			or ebx, ecx
			mov [edi], ebx
			sub edi, 4
			dec count
			jne expand16
		}
#else // PORT: x86_64, the same operations in the same order
		{
			const short* in = src;
			unsigned int* out = dst;
			do {
				unsigned int v = (unsigned int) (int) *in--;
				*out-- = ((v << 9) & 0xf80000) | ((v << 6) & 0xf800) | ((v << 3) & 0xf8) | (~v & 0xff000000);
			} while (--count);
		}
#endif
		break;
	}
	}
	if (p_source->GetBitsPerPixel() != 8) {
		p_source->m_Bpp = 32;
	}
}

// FUNCTION: LEGORACERS2 0x4d9cb0
int cDisplay::UploadTexture(int p_id, cTGABitmap& p_source, int p_type, char* p_name)
{
	SetupTextureRedirection(p_id, p_id);
	cTexture* texture = &m_Textures[p_id];
	if (!SetupTexture(texture, p_source.GetWidth(), p_source.GetHeight(), p_source.GetLevels(), 0, p_source.GetBitsPerPixel(), 0)) {
		return 0;
	}
	texture->SetFormatIndex(&p_source, m_TotalPhys);
	unsigned int bits;
	if (GetVideoRAMScheme() < tVRAMCompressAll && CompressionLevel < 6) {
		bits = (p_source.m_FlagBits >> 9) & 1;
	}
	else {
		bits = (p_source.m_FlagBits >> 10) & 1;
	}
	if (CompressionLevel == 1) {
		if (GetVideoRAMScheme() <= tVRAMNormalQuality) {
			bits = 0;
		}
	}
	if (!CreateSystemTexture(texture, bits)) {
		texture->Remove();
		texture->m_inUse = 0;
		return 0;
	}
	if (m_CreateImmediately == 1) {
		CreateVideoTexture(texture);
	}
	ExpandBitmapTo32Bit(&p_source);
	if (!CopyBitmapToTexture(texture, &p_source, 0)) {
		return 0;
	}
	texture->UpdateVideoTexture();
	return 1;
}

// FUNCTION: LEGORACERS2 0x4d9dc0
int cDisplay::UploadCubeTexture(int p_id, cTGABitmap& p_source, char* p_name, int p_mode)
{
	SetupTextureRedirection(p_id, p_id);
	cTexture* texture;
	if (p_mode == 0) {
		texture = &m_Textures[p_id];
		if (!SetupTexture(texture, p_source.GetWidth(), p_source.GetHeight(), p_source.GetLevels(), 0, p_source.GetBitsPerPixel(), 1)) {
			return 0;
		}
		short width = texture->Width;
		if (width > texture->Height) {
			texture->Height = width;
		}
		if (width < texture->Height) {
			texture->Width = texture->Height;
		}
		texture->SetFormatIndex(&p_source, m_TotalPhys);
		unsigned int bits;
		if (GetVideoRAMScheme() < tVRAMCompressAll && CompressionLevel < 6) {
			bits = (p_source.m_FlagBits >> 9) & 1;
		}
		else {
			bits = (p_source.m_FlagBits >> 10) & 1;
		}
			if (CompressionLevel == 1) {
			if (GetVideoRAMScheme() <= tVRAMNormalQuality) {
				bits = 0;
			}
		}
		if (!CreateSystemTexture(texture, bits)) {
			texture->Remove();
			texture->m_inUse = 0;
			return 0;
		}
		if (m_CreateImmediately == 1) {
			CreateVideoTexture(texture);
		}
	}
	else {
		texture = &m_Textures[p_id];
	}
	ExpandBitmapTo32Bit(&p_source);
	if (!CopyBitmapToTexture(texture, &p_source, p_mode)) {
		return 0;
	}
	texture->UpdateVideoTexture();
	return 1;
}

// FUNCTION: LEGORACERS2 0x4d9f20
int cDisplay::CreateTexture(int p_mode, int p_id, unsigned int p_width, unsigned int p_height, unsigned int p_levels, int* p_out, unsigned int p_flag)
{
	SetupTextureRedirection(p_id, p_id);
	cTexture* texture = &m_Textures[p_id];
	if (!SetupTexture(texture, p_width, p_height, p_levels, p_flag, 0, 0)) {
		return 0;
	}
	*p_out = 0;
	switch (p_mode) {
	case 0:
		texture->D3d.m_Format = 7;
		break;
	case 1:
		texture->D3d.m_Format = 7;
		if (m_TextureFormats[texture->D3d.m_Format]->m_Format == 0x15) {
			*p_out = 1;
		}
		break;
	case 2:
		texture->D3d.m_Format = 3;
		break;
	}
	if (!CreateSystemTexture(texture, 0)) {
		texture->Remove();
		texture->m_inUse = 0;
		return 0;
	}
	if (m_CreateImmediately == 1) {
		CreateVideoTexture(texture);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4da020
void cTexture::UpdateVideoTexture()
{
	// Pushes the system-memory copy (m_d3dTextures[0]) to the video-memory texture
	// (m_d3dTextures[1]). With flag 0x10 the levels go through a temporary system texture in the
	// video texture's format (D3DXLoadSurfaceFromSurface converts them).
	if (D3dTextures[1] == 0 || D3d.m_Bit2) {
		return;
	}
	if (D3d.m_Cube == 1) {
		for (int i = 0; i < 6; i++) {
			gfx::GetDevice()->AddCubeDirtyRect(D3dTextures[0], g_cubeMapFaces[i]);
		}
	}
	else {
		gfx::GetDevice()->AddDirtyRect(D3dTextures[0]);
	}
	if (D3d.m_Bit4 == 1) {
		gfx::Surface* surface;
		D3DSURFACE_DESC desc;
		gfx::Texture* temp;
		gfx::GetDevice()->GetSurfaceLevel(D3dTextures[1], 0, &surface);
		gfx::GetDevice()->GetSurfaceDesc(surface, &desc);
		gfx::GetDevice()->ReleaseSurface(surface);
		HRESULT result;
		if (D3d.m_Cube == 1) {
			result = gfx::GetDevice()->CreateCubeTexture(Width, MipMapLevels, 0, desc.Format, D3DPOOL_SYSTEMMEM,
															   &temp);
		}
		else {
			result = gfx::GetDevice()->CreateTexture(Width, Height, MipMapLevels, 0, desc.Format, D3DPOOL_SYSTEMMEM, &temp);
		}
		if (result != 0) {
			return;
		}
		for (int level = 0; level < MipMapLevels; level++) {
			gfx::Surface* src;
			gfx::Surface* dst;
			gfx::GetDevice()->GetSurfaceLevel(D3dTextures[0], level, &src);
			gfx::GetDevice()->GetSurfaceLevel(temp, level, &dst);
			gfx::GetDevice()->LoadSurface(dst, src, D3DX_FILTER_NONE);
			gfx::GetDevice()->ReleaseSurface(dst);
			gfx::GetDevice()->ReleaseSurface(src);
		}
		gfx::GetDevice()->UpdateTexture(temp, D3dTextures[1]);
		gfx::GetDevice()->ReleaseTexture(temp);
	}
	else {
		gfx::GetDevice()->UpdateTexture(D3dTextures[0], D3dTextures[1]);
	}
}

// FUNCTION: LEGORACERS2 0x4da1e0
void cDisplay::RemoveTexture(int p_index)
{
	if (p_index != -1) {
		cTexture* texture = &m_Textures[p_index];
		gfx::Texture** slot = texture->D3dTextures;
		for (int i = 2; i != 0; i--) {
			gfx::Texture* object = *slot;
			if (object) {
				if (texture->D3d.m_Cube == 1) {
					gfx::GetDevice()->ReleaseTexture(object);
				}
				else {
					gfx::GetDevice()->ReleaseTexture(object);
				}
				*slot = 0;
			}
			slot++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4da240
int cDisplay::ChooseTextureFormat(int p_flags, int p_compressed, int p_exact)
{
	// Chooses the texture format (index into m_entries). p_flags bits 0-1: wanted depth (16, 16,
	// 24, 32), bit 2: needs alpha. p_compressed 1: prefer a DXTn format the device offers.
	int best = 0;
	int index = 0;
	unsigned int bestAlpha = 0;
	int i;
	int b;
	int bits = 0x20;
	switch (p_flags & 3) {
	case 0:
	case 1:
		bits = 0x10;
		break;
	case 2:
		bits = 0x18;
		break;
	case 3:
		bits = 0x20;
		break;
	}
	if (p_compressed == 0) {
		if (p_exact == 1) {
			bits = 0x20;
			goto search;
		}
	}
	else if (p_compressed == 1) {
		int opaque[5];
		int alpha[5];
		opaque[0] = MAKEFOURCC('D', 'X', 'T', '3');
		opaque[1] = MAKEFOURCC('D', 'X', 'T', '1');
		opaque[2] = MAKEFOURCC('D', 'X', 'T', '5');
		opaque[3] = MAKEFOURCC('D', 'X', 'T', '2');
		opaque[4] = MAKEFOURCC('D', 'X', 'T', '4');
		alpha[0] = MAKEFOURCC('D', 'X', 'T', '3');
		alpha[1] = MAKEFOURCC('D', 'X', 'T', '5');
		alpha[2] = MAKEFOURCC('D', 'X', 'T', '2');
		alpha[3] = MAKEFOURCC('D', 'X', 'T', '4');
		alpha[4] = MAKEFOURCC('D', 'X', 'T', '4');
		int* formats = (p_flags & 4) ? alpha : opaque;
		for (int f = 0; f < 5; f++, formats++) {
			sTextureEntry* entry = m_Entries;
			for (i = 0; i < m_numEntries; i++, entry++) {
				if (entry->m_Format == *formats) {
					entry->m_Compressed = 1;
					return i;
				}
			}
		}
	}
	if (p_exact == 0 && (GetVideoRAMScheme() >= 5 || CompressionLevel >= 6) && bits > 0x10) {
		bits = 0x10;
	}
search:
	if (p_flags & 4) {
		// With alpha: the most alpha bits that do not exceed the green bits.
		for (b = bits; b <= 0x20 && bestAlpha == 0; b += 8) {
			for (i = 0; i < m_numEntries; i++) {
				cTextureEntrySub* f = &m_Entries[i].m_Sub;
				if (f->GetAlphaMax() > 0 && f->GetAlphaMax() > bestAlpha && f->m_Bpp <= b
					&& f->GetAlphaMax() <= f->GetGreenMax()) {
					bestAlpha = f->GetAlphaMax();
					index = i;
				}
			}
		}
		if (bestAlpha != 0) {
			return index;
		}
	}
	for (b = bits; b <= 0x20 && best == 0; b += 8) {
		for (i = 0; i < m_numEntries; i++) {
			cTextureEntrySub* f = &m_Entries[i].m_Sub;
			if (f->m_Bpp <= b && f->GetGreenMax() > (unsigned int) best && f->m_AMask != 0
				&& ((unsigned int) MaskToBits(f->GetGreenMax()) >= 8 || f->GetAlphaMax() < 0x20)) {
				index = i;
				best = f->GetGreenMax();
			}
		}
	}
	return index;
}

// FUNCTION: LEGORACERS2 0x4da490
int cTexture::Lock(void** p_bits, int p_unused, int* p_pitch)
{
	gfx::Surface* surface;
	D3DLOCKED_RECT rect;

	gfx::GetDevice()->GetSurfaceLevel(D3dTextures[0], 0, &surface);
	if (!GetDisplay()->LockSurface(0, surface, &rect)) {
		gfx::GetDevice()->ReleaseSurface(surface);
		return 0;
	}
	*p_bits = rect.pBits;
	*p_pitch = rect.Pitch;
	gfx::GetDevice()->ReleaseSurface(surface);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4da500
void cTexture::Unlock(int p_unused)
{
	gfx::Surface* surface;

	gfx::GetDevice()->GetSurfaceLevel(D3dTextures[0], 0, &surface);
	GetDisplay()->UnlockSurface(surface);
	gfx::GetDevice()->ReleaseSurface(surface);
	UpdateVideoTexture();
}

// FUNCTION: LEGORACERS2 0x4da540
void cTexture::UploadBitmap(cBitmap& p_bitmap)
{
	gfx::Surface* surface;
	D3DLOCKED_RECT rect;
	int flag = 0;
	sTextureEntry* table = GetDisplay()->m_TextureFormats[D3d.m_Format];

	gfx::GetDevice()->GetSurfaceLevel(D3dTextures[0], 0, &surface);
	if (D3d.m_Bit5 == 1) {
		flag = 1;
	}
	if (GetDisplay()->LockSurface(0, surface, &rect) == 1) {
		GetDisplay()->CopyMipToSurface(flag, &p_bitmap, table, &rect);
		GetDisplay()->UnlockSurface(surface);
	}
	gfx::GetDevice()->ReleaseSurface(surface);
	UpdateVideoTexture();
}

// FUNCTION: LEGORACERS2 0x4da5e0
int cDisplay::CreateMipMaps(const char* p_name, const char* p_ext, cTGABitmap* p_image)
{
	// Builds the mip chain of an image and saves it as <name><p_ext> (e.g. .MIP), then the top
	// level alone as <name>.NOMIP. Options in the file name are parsed by ReadBitmapOptions.
	cTGABitmap image;
	char path[0x104];
	sMipOptions options;
	options.m_magic = 0x31464941; // "AIF1"
	options.m_maxLevel = 0;
	options.m_recommend = 0;
	options.m_allow = 1;
	options.m_alpha = 0;
	strcpy(path, p_name);
	int i;
	for (i = strlen(path); i >= 0; i--) {
		if (path[i] == '.') {
			strcpy(&path[i], p_ext);
			StrToUpper(path);
			break;
		}
	}
	options.m_allow = 1;
	options.m_recommend = 1;
	options.m_maxLevel = 100;
	ReadBitmapOptions(p_name, &options);
	image = *p_image;
	image.SetLevels(CountMipLevels(image));
	int maxLevel = options.m_maxLevel;
	if (strstr(p_name, "_PACKED") != 0) {
		if (maxLevel == 100) {
			maxLevel = 0;
		}
	}
	else if (maxLevel == 100) {
		goto flags;
	}
	if (image.GetLevels() > maxLevel + 1) {
		image.SetLevels(maxLevel + 1);
	}
flags:
	// The bits go in through cImage's setters fed by the options getters: dword loads and one
	// read-modify-write of the word per bit (BF1).
	image.SetFlag10(options.GetAllow());
	image.SetFlag9(options.GetRecommend());
	image.SetFlag11(options.GetAlpha());
	if (p_image->GetPalette() == 0) {
		image.SetPalette(0);
	}
	else {
		image.SetPalette((unsigned char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(0x400, "MipMap Palette"));
		MemCopy(image.GetPalette(), p_image->GetPalette(), 0x400);
	}
	int level;
	int levels1 = image.GetLevels();
	int bpp = image.GetBitsPerPixel() >> 3;
	int bytes = 0;
	for (level = 0; level < levels1; level++) {
		bytes += (image.GetWidth() >> level) * (image.GetHeight() >> level) * bpp;
	}
	image.SetData((unsigned char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(bytes, "MipMap Bitmap"));
	bytes = 0;
	int levels2 = image.GetLevels();
	bpp = image.GetBitsPerPixel() >> 3;
	for (level = 0; level < levels2; level++) {
		bytes += (image.GetWidth() >> level) * (image.GetHeight() >> level) * bpp;
	}
	ZERO_MEMORY(image.GetData(), bytes, mipZero);
	bytes = 0;
	int levels3 = p_image->GetLevels();
	bpp = p_image->GetBitsPerPixel() >> 3;
	for (level = 0; level < levels3; level++) {
		bytes += (p_image->GetWidth() >> level) * (p_image->GetHeight() >> level) * bpp;
	}
	MemCopy(image.GetMipMapData(0), p_image->GetBitmapData(0), bytes);
	if (image.m_Flags.m_Bit11 == 1 && image.GetBitsPerPixel() == 8) {
		// Palette alpha = the brightest channel.
		for (i = 0; i < 0x400; i += 4) {
			unsigned char a = image.GetPalette()[i + 2];
			if (a <= image.GetPalette()[i + 1]) {
				a = image.GetPalette()[i + 1];
			}
			if (a <= image.GetPalette()[i]) {
				a = image.GetPalette()[i];
			}
			image.GetPalette()[i + 3] = a;
		}
	}
	for (i = 1; i < image.GetLevels(); i++) {
		BuildMipLevel(i, &image);
	}
	image.LoadHeader(path);
	for (i = strlen(path); i > 0; i--) {
		if (path[i] == '.') {
			break;
		}
	}
	strcpy(&path[i], ".NOMIP");
	image.SetLevels(1);
	image.LoadHeader(path);
	return 1;
}


// UNSURE-NAME
// FUNCTION: LEGORACERS2 0x4da9f0
int ReadBitmapOptions(const char* p_name, sMipOptions* p_options)
{
	// Reads the bitmap options of an image from <name>.BIF, or from "ALL FILES.BIF" in its
	// directory: "MIP MAPS", "RECOMMEND COMPRESSION", "ALLOW COMPRESSION", "ALPHA CHANNEL".
	int result = 0;
	char path[0x104];
	strcpy(path, p_name);
	int i = strlen(path) + 1;
	do {
		i--;
		if (i < 0) {
			break;
		}
	} while (path[i] != '.');
	if (i > 0) {
		strcpy(&path[i], ".BIF");
		if (!cFile::FileExists(path)) {
			i = strlen(path) + 1;
			do {
				i--;
				if (i < 0) {
					break;
				}
			} while (path[i] != '\\');
			strcpy(&path[i + 1], "ALL FILES.BIF");
		}
		if (cFile::FileExists(path) == 1) {
			int ok;
			cFile file(path, tFileRead, &ok);
			if (ok == 1) {
				int size = file.Size();
				char* text = (char*) cMemorySystem::GetMemorySys()->GetMemoryHigh(size + 1, "Temporary bitmap info");
				file.Read(text, size, 0);
				text[size] = 0;
				StrToUpper(text);
				int value;
				if (ReadNumberAfterKey(text, "MIP MAPS", &value) == 1) {
					p_options->m_maxLevel = value;
				}
				if (ReadNumberAfterKey(text, "RECOMMEND COMPRESSION", &value) == 1) {
					p_options->m_recommend = value;
				}
				if (ReadNumberAfterKey(text, "ALLOW COMPRESSION", &value) == 1) {
					p_options->m_allow = value;
				}
				if (ReadNumberAfterKey(text, "ALPHA CHANNEL", &value) == 1) {
					p_options->m_alpha = value;
				}
				cMemorySystem::GetMemorySys()->FreeMemory(text);
				result = 1;
			}
		}
	}
	return result;
}

// Reads the decimal number that follows p_needle in p_haystack.
// UNSURE-NAME
// FUNCTION: LEGORACERS2 0x4dabe0
int ReadNumberAfterKey(const char* p_haystack, const char* p_needle, int* p_out)
{
	char buffer[260] = "";
	char* out = buffer;
	char* found = (char*) strstr(p_haystack, p_needle); // PORT: const
	if (found) {
		found += strlen(p_needle);
		char ch = *found;
		while (ch != 0) {
			while (ch >= '0' && ch <= '9') {
				*out = ch;
				out++;
				found++;
				ch = *found;
			}
			if (out > buffer) {
				*out = 0;
				*p_out = atoi(buffer);
				return 1;
			}
			found++;
			ch = *found;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4dac90
int cDisplay::BuildMipLevel(int p_level, cTGABitmap* p_image)
{
	// Builds mip level p_level of the image from level p_level - 1 with a 2x2 box filter
	// (8-bit images: average of the palette colours, mapped back to the nearest palette entry).
	int depth = p_image->GetBitsPerPixel();
	int width = p_image->GetWidth() >> p_level;
	int height = p_image->GetHeight() >> p_level;
	int srcWidth = p_image->GetWidth() >> (p_level - 1);
	int y;
	int x;
	switch (depth) {
	case 8:
		for (y = 0; y < height; y++) {
			unsigned char* src = p_image->GetBitmapData(p_level - 1);
			src += (y << 1) * srcWidth;
			unsigned char* lvl = p_image->GetBitmapData(p_level);
			unsigned char* dst = lvl + y * width;
			const cBGRA* palette = (const cBGRA*) p_image->GetPalette();
			for (x = width; x > 0; x--) {
				cBGRA c0 = palette[src[0]];
				cBGRA c1 = palette[src[1]];
				cBGRA c2 = palette[src[srcWidth]];
				cBGRA c3 = palette[src[srcWidth + 1]];
				cBGRA colour;
				colour.Red = (unsigned int) (c0.Red + c1.Red + c2.Red + c3.Red) >> 2;
				colour.Green = (unsigned int) (c0.Green + c1.Green + c2.Green + c3.Green) >> 2;
				colour.Blue = (unsigned int) (c0.Blue + c1.Blue + c2.Blue + c3.Blue) >> 2;
				colour.Alpha = (unsigned int) (c0.Alpha + c1.Alpha + c2.Alpha + c3.Alpha) >> 2;
				*dst++ = FindNearestPaletteEntry((const unsigned char*) palette, colour);
				src += 2;
			}
		}
		break;
	case 16:
		for (y = 0; y < height; y++) {
			unsigned short* src = (unsigned short*) (p_image->GetBitmapData(p_level - 1) + y * srcWidth * 4);
			unsigned short* dst = (unsigned short*) (p_image->GetBitmapData(p_level) + y * width * 2);
			for (x = width; x > 0; x--) {
				unsigned short c0 = src[0];
				unsigned short c1 = src[1];
				unsigned short c2 = src[srcWidth];
				unsigned short c3 = src[srcWidth + 1];
				unsigned int a = (unsigned int) ((c0 >> 15) + (c1 >> 15) + (c2 >> 15) + (c3 >> 15)) >> 2;
				unsigned int g = (unsigned int) (((c0 >> 5) & 0x1f) + ((c1 >> 5) & 0x1f) + ((c2 >> 5) & 0x1f) + ((c3 >> 5) & 0x1f)) >> 2;
				unsigned int b = (unsigned int) ((c0 & 0x1f) + (c1 & 0x1f) + (c2 & 0x1f) + (c3 & 0x1f)) >> 2;
				*dst++ = (unsigned short) ((((((unsigned int) (((c0 >> 10) & 0x1f) + ((c1 >> 10) & 0x1f) + ((c2 >> 10) & 0x1f) + ((c3 >> 10) & 0x1f)) >> 2) | a << 5) << 5 | g) << 5) | b);
				src += 2;
			}
		}
		break;
	case 24:
		for (y = 0; y < height; y++) {
			unsigned char* src = p_image->GetBitmapData(p_level - 1) + y * srcWidth * 6;
			unsigned char* dst = p_image->GetBitmapData(p_level) + y * width * 3;
			for (x = width; x > 0; x--) {
				unsigned int c0 = *(unsigned int*) src;
				unsigned int c1 = *(unsigned int*) (src + 3);
				unsigned int c2 = *(unsigned int*) (src + srcWidth * 3);
				unsigned int c3 = *(unsigned int*) (src + srcWidth * 3 + 3);
				src += 6;
				*dst++ = (unsigned char) (((c3 & 0xff) + (c2 & 0xff) + (c1 & 0xff) + (c0 & 0xff)) >> 2);
				*dst++ = (unsigned char) ((((c3 >> 8) & 0xff) + ((c2 >> 8) & 0xff) + ((c1 >> 8) & 0xff) + ((c0 >> 8) & 0xff)) >> 2);
				*dst++ = (unsigned char) ((((c3 >> 16) & 0xff) + ((c2 >> 16) & 0xff) + ((c1 >> 16) & 0xff) + ((c0 >> 16) & 0xff)) >> 2);
			}
		}
		break;
	case 32:
		for (y = 0; y < height; y++) {
			unsigned int* src = (unsigned int*) (p_image->GetBitmapData(p_level - 1) + y * srcWidth * 8);
			unsigned int* dst = (unsigned int*) (p_image->GetBitmapData(p_level) + y * width * 4);
			for (x = width; x > 0; x--) {
				unsigned int c0 = src[0];
				unsigned int c1 = src[1];
				unsigned int c2 = src[srcWidth];
				unsigned int c3 = src[srcWidth + 1];
				unsigned int b0 = ((c3 & 0xff) + (c2 & 0xff) + (c1 & 0xff) + (c0 & 0xff)) >> 2;
				unsigned int b1 = (((c0 >> 8) & 0xff) + ((c1 >> 8) & 0xff) + ((c2 >> 8) & 0xff) + ((c3 >> 8) & 0xff)) >> 2;
				unsigned int b2 = (((c0 >> 16) & 0xff) + ((c1 >> 16) & 0xff) + ((c2 >> 16) & 0xff) + ((c3 >> 16) & 0xff)) >> 2;
				unsigned int b3 = ((c0 >> 24) + (c1 >> 24) + (c2 >> 24) + (c3 >> 24)) >> 2;
				*dst++ = b3 << 24 | b2 << 16 | b1 << 8 | b0;
				src += 2;
			}
		}
		break;
	}
	return 1;
}

// Nearest palette entry (squared RGB distance) among those with the same alpha bit; the palette
// has 256 four-byte entries. The alpha byte of the colour and the best index are kept in the
// parameter slots (best lands in the dead p_palette home slot).
// FUNCTION: LEGORACERS2 0x4db5c0
unsigned char cDisplay::FindNearestPaletteEntry(const unsigned char* p_palette, cBGRA p_colour)
{
	unsigned int bestDistance = 0xffffffff;
	int best;
	p_colour.Alpha = (p_colour.Alpha & 0x80) ? 0xff : 0;
	for (unsigned int i = 0; i < 0x100; i++, p_palette += 4) {
		if (p_colour.Alpha == p_palette[3]) {
			unsigned int distance = (p_colour.Red - p_palette[2]) * (p_colour.Red - p_palette[2]) +
									(p_colour.Green - p_palette[1]) * (p_colour.Green - p_palette[1]) +
									(p_colour.Blue - p_palette[0]) * (p_colour.Blue - p_palette[0]);
			if (bestDistance > distance) {
				bestDistance = distance;
				best = i;
			}
		}
	}
	return (unsigned char) best;
}

// Height of a palettised pixel for the normal map: its brightness, 0..1.
static inline float PaletteHeight(const unsigned char* p_palette, unsigned int p_index)
{
	return (float) (p_palette[p_index * 4 + 2] + p_palette[p_index * 4 + 1] + p_palette[p_index * 4]) * 0.0013071897f;
}

// Height of a 32-bit pixel for the normal map: its alpha, 0..1.
static inline float AlphaHeight(const unsigned char* p_pixel)
{
	return (float) p_pixel[3] * 0.003921569f;
}

// FUNCTION: LEGORACERS2 0x4db650
int cDisplay::CreateNormalMap(const char* p_name, cTGABitmap* p_image)
{
	// Saves a 32-bit normal map (_NM) computed from the image's heights: the brightness of an
	// 8-bit image, or the alpha channel of a 32-bit one.
	cTGABitmap image;
	if (p_image->GetBitsPerPixel() != 8 && p_image->GetBitsPerPixel() != 32) {
		return 0;
	}

	int height = p_image->GetHeight();
	int width = p_image->GetWidth();
	int y = p_image->GetHeight() * width;
	image = *p_image;
	image.m_FlagBits &= 0xfe00;
	image.m_Bpp = 32;
	image.m_pPalette = 0;
	image.m_pData = (unsigned char*) cMemorySystem::GetMemorySys()->GetMemory(y * 4, "Temporary normal map");
	const unsigned char* palette = p_image->GetPalette();
	unsigned char* out = image.GetData();
	for (y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			float h;
			float right;
			float down;
			if (p_image->GetBitsPerPixel() == 8) {
				const unsigned char* pixels = p_image->GetMipMapData(0);
				unsigned int c = pixels[y * width + x];
				h = PaletteHeight(palette, c);
				c = pixels[y * width + x + 1];
				right = PaletteHeight(palette, c);
				c = (p_image->GetData() + ((y + 1) % height) * width)[x];
				down = PaletteHeight(palette, c);
			}
			else if (p_image->GetBitsPerPixel() == 32) {
				const unsigned char* pixels = p_image->GetMipMapData(0);
				h = AlphaHeight(&pixels[(y * width + x) * 4]);
				right = AlphaHeight(&pixels[((x + 1) % width + y * width) * 4]);
				down = AlphaHeight(&p_image->m_pData[(((y + 1) % height) * width + x) * 4]);
			}

			// The height gradient and the normal are small aggregates in the original: their frame
			// slots exist (0x50 frame) though only the gradient's y and the normal's y reach memory.
			float d[2];
			d[0] = (h - right) * 10.0f;
			d[1] = (h - down) * 10.0f;
			float n = 1.0f / (float) sqrt((d[1] * d[1] + d[0] * d[0]) + 1.0f);
			Vector normal;
			normal.Set(-(n * d[0]), n * d[1], n);
			out[2] = FloatToInt(normal.x * 127.0f + 128.0f);
			out[1] = FloatToInt(normal.y * 127.0f + 128.0f);
			out[0] = FloatToInt(normal.z * 127.0f + 128.0f);
			out[3] = 0xff;
			out += 4;
		}
	}

	image.LoadHeader(p_name);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4db900
void cDisplay::SetupTextureRedirection(int p_index, int p_value)
{
	m_TextureRedirection[p_index] = p_value;
}

// FUNCTION: LEGORACERS2 0x4db920
void cTexture::SetFormatIndex(const cBitmap* p_source, int p_totalPhys)
{
	int bpp = p_source->GetBitsPerPixel();
	switch (bpp) {
	case 8:
		D3d.m_Format = 0;
		break;
	case 16:
		D3d.m_Format = 1;
		break;
	case 24:
		D3d.m_Format = 2;
		break;
	default:
		D3d.m_Format = 3;
		break;
	}
	if (p_totalPhys < 0x6400000) {
		if (D3d.m_Format > 1) {
			D3d.m_Format = 1;
		}
	}
	if ((p_source->m_FlagBits >> 8) & 8) {
		D3d.m_Format |= 4;
	}
}

// FUNCTION: LEGORACERS2 0x4db9c0
void cDisplay::ReleaseDeviceResources()
{
	int i;
	for (i = 0; i < c_textures; i++) {
		if (m_Textures[i].m_inUse) {
			m_Textures[i].ReleaseSystemCopy();
		}
	}
	for (i = 0; i < c_pools; i++) { // PLUS: was 0x80
		if (m_VertexBuffers[i].m_FlagsRaw & 1) {
			m_VertexBuffers[i].ReleaseDeviceBuffer();
		}
	}
	for (i = 0; i < cDisplay::c_buffers; i++) {
		if (m_IndexBuffers[i].m_Flags.m_Used) {
			m_IndexBuffers[i].ReleaseDeviceBuffer();
			m_IndexBuffers[i].m_Flags.m_DirectAccess = 0;
		}
	}
	for (i = 0; i < cDisplay::c_buffers; i++) {
		m_VertexBufferObjects[i].m_FlagsRaw &= 0xfffffffd;
	}
	if (m_pTerrainVertexBuffer) {
		gfx::GetDevice()->ReleaseVertexBuffer(m_pTerrainVertexBuffer);
		m_pTerrainVertexBuffer = 0;
	}
	if (m_pTerrainProcessedBuffer) {
		gfx::GetDevice()->ReleaseVertexBuffer(m_pTerrainProcessedBuffer);
		m_pTerrainProcessedBuffer = 0;
	}
	if (m_pParticleVertexBuffer) {
		gfx::GetDevice()->ReleaseVertexBuffer(m_pParticleVertexBuffer);
		m_pParticleVertexBuffer = 0;
	}
}

// SetLoadingState modes, named from what each does (callers: Secondaries.cpp / Game Control.cpp). UNSURE-NAME
enum eLoadingMode {
	eLoadingRelease = 0, // frees the loading-time resources (ReleaseDeviceResources), marks them unloaded
	eLoadingEnd = 1,     // marks the resources loaded again
	eLoadingRebuild = 2  // recreates resources and vertex buffers, degrading the VRAM scheme until it fits
};

// FUNCTION: LEGORACERS2 0x4dbab0
int cDisplay::SetLoadingState(int p_mode)
{
	int result = 1;
	if (m_CreateImmediately == 0) {
		switch (p_mode) {
		case eLoadingRelease:
			ReleaseDeviceResources();
			m_ResourcesReleased = 1;
			m_ResourcesLoaded = 0;
			break;
		case eLoadingEnd:
			m_ResourcesReleased = 1;
			m_ResourcesLoaded = 1;
			break;
		case eLoadingRebuild:
			if (m_ResourcesLoaded == 1) {
				ReleaseDeviceResources();
			}
			RefreshSkyBoxTextures();
			CreateVertexBuffers();
			while (!RestoreDeviceResources()) {
				ReleaseDeviceResources();
				if (DegradeVideoRAMScheme() == 1) {
					if (gfx::GetDevice()->TestCooperativeLevel() == D3DERR_DEVICELOST) {
						return result;
					}
					gfx::GetDevice()->Reset(&m_PresentParams);
					gfx::GetDevice()->TestCooperativeLevel();
					UploadLights();
					ResetStates();
				}
				if (GetVideoRAMScheme() == 8) {
					return 0;
				}
				CreateVertexBuffers();
			}
			m_ResourcesLoaded = 1;
			m_ResourcesReleased = 0;
			break;
		}
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x4dbbe0
void cDisplay::RefreshSkyBoxTextures()
{
	// With a sky box: refreshes every texture whose VTable0x18 says it mirrors the sky (cube
	// textures from the six face textures DefaultSkyBoxTextures, others from m_defaultEnvironmentMap): same format as the
	// source, then each mip level copied surface to surface.
	if (DefaultSkyBox != 1) {
		return;
	}
	cTexture* texture = m_Textures;
	for (int n = c_textures; n != 0; n--, texture++) {
		if (texture->m_inUse == 0 || texture->UsesDefaultSkyBox() == 0) {
			continue;
		}
		int index;
		cTexture* source;
		unsigned int tflags = texture->D3dFlags;
		if ((tflags & 8) == 8) {
			index = DefaultSkyBoxTextures[0];
			source = &m_Textures[index];
		}
		else {
			index = DefaultEnvironmentMap;
			if (index == -1) {
				continue;
			}
			source = &m_Textures[index];
		}
		// Bits 6-21 of the flags are the format index; the original compares them as a masked xor.
		unsigned int sflags = source->D3dFlags;
		if (((sflags ^ tflags) & 0x3fffc0) != 0) {
			int hadVideo = texture->D3dTextures[1] != 0;
			for (int i = 0; i < 2; i++) {
				texture->ReleaseD3DTexture(i);
			}
			unsigned short format = (unsigned short) (source->D3dFlags >> 6);
			texture->D3dFlags = (texture->D3dFlags & 0xffc0003f) | (format << 6);
			CreateSystemTexture(texture, 1);
			if (hadVideo) {
				CreateVideoTexture(texture);
			}
		}
		int start = 0;
		int width = source->Width;
		int target = texture->Width;
		while (width != target) {
			width >>= 1;
			start++;
		}
		gfx::Surface* src;
		gfx::Surface* dst;
		D3DLOCKED_RECT srcLocked;
		D3DLOCKED_RECT dstLocked;
		D3DSURFACE_DESC dstDesc;
		D3DSURFACE_DESC srcDesc;
		int level;
		if (texture->D3d.m_Cube == 1) {
			for (int face = 0; face < 6; face++) {
				source = &m_Textures[DefaultSkyBoxTextures[face]];
				for (level = 0; level < texture->MipMapLevels; level++) {
					gfx::GetDevice()->GetSurfaceLevel(source->D3dTextures[0], start + level, &src);
					gfx::GetDevice()->GetCubeMapSurface(texture->D3dTextures[0], GetCubeFace(face), level, &dst);
					LockSurface(0, src, &srcLocked);
					LockSurface(0, dst, &dstLocked);
					GetSurfaceDesc(&srcDesc, src);
					GetSurfaceDesc(&dstDesc, dst);
					if (srcDesc.Size == dstDesc.Size) {
						COPY_VARS(dstLocked.pBits, srcLocked.pBits, srcDesc.Size, cubeCopy);
					}
					UnlockSurface(dst);
					UnlockSurface(src);
					gfx::GetDevice()->ReleaseSurface(dst);
					gfx::GetDevice()->ReleaseSurface(src);
				}
			}
		}
		else {
			source = &m_Textures[DefaultEnvironmentMap];
			for (level = 0; level < texture->MipMapLevels; level++) {
				gfx::GetDevice()->GetSurfaceLevel(source->D3dTextures[0], start + level, &src);
				gfx::GetDevice()->GetSurfaceLevel(texture->D3dTextures[0], level, &dst);
				LockSurface(0, src, &srcLocked);
				LockSurface(0, dst, &dstLocked);
				GetSurfaceDesc(&srcDesc, src);
				GetSurfaceDesc(&dstDesc, dst);
				if (srcDesc.Size == dstDesc.Size) {
					COPY_VARS(dstLocked.pBits, srcLocked.pBits, srcDesc.Size, texCopy);
				}
				UnlockSurface(dst);
				UnlockSurface(src);
				gfx::GetDevice()->ReleaseSurface(dst);
				gfx::GetDevice()->ReleaseSurface(src);
			}
		}
		if (texture->D3dTextures[1] != 0) {
			texture->UpdateVideoTexture();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4dbfb0
void cTexture::ReleaseD3DTexture(int p_index)
{
	gfx::Texture* object = D3dTextures[p_index];
	if (object) {
		if (D3d.m_Cube == 1) {
			gfx::GetDevice()->ReleaseTexture(object);
			D3dTextures[p_index] = 0;
			return;
		}
		gfx::GetDevice()->ReleaseTexture(object);
		D3dTextures[p_index] = 0;
	}
}

// Restores the device resources after a reset.
// FUNCTION: LEGORACERS2 0x4dc000
int cDisplay::RestoreDeviceResources()
{
	// Restored-buffer counters, never read. c2 keeps a never-read counter's increment in every loop but the LAST
	// one that bumps it (rule DEAD-IV-KEEP), so the original's kept `inc` in the first vertex / index buffer pass
	// means the second passes counted too.
	int restoredVertexBuffers = 0;
	int restoredIndexBuffers = 0;
	int i;
	for (i = 0; i < c_textures; i++) {
		if (m_Textures[i].m_inUse) {
			if (m_Textures[i].D3d.m_Bit2 == 1) {
				if (!CreateVideoTexture(&m_Textures[i])) {
					return 0;
				}
			}
			else if (m_Textures[i].D3d.m_Bit0 == 1) {
				if (!CreateVideoTexture(&m_Textures[i])) {
					return 0;
				}
				m_Textures[i].UpdateVideoTexture();
			}
		}
	}
	for (i = 0; i < c_pools; i++) { // PLUS: was 0x80
		if ((m_VertexBuffers[i].m_FlagsRaw & 1) && (m_VertexBuffers[i].m_FlagsRaw & 2) == 2) {
			if (!m_VertexBuffers[i].CreateDeviceBuffer()) {
				return 0;
			}
			m_VertexBuffers[i].Upload();
			restoredVertexBuffers++;
		}
	}
	for (i = 0; i < cDisplay::c_buffers; i++) {
		if ((m_IndexBuffers[i].m_FlagsRaw & 1) && (m_IndexBuffers[i].m_FlagsRaw & 0x10) == 0x10) {
			if (!m_IndexBuffers[i].CreateDeviceBuffer()) {
				return 0;
			}
			m_IndexBuffers[i].Upload();
			m_IndexBuffers[i].m_FlagsRaw = ((m_IndexBuffers[i].m_FlagsRaw & 2) << 1) | (m_IndexBuffers[i].m_FlagsRaw & 0xfffffffb);
			restoredIndexBuffers++;
		}
	}
	for (i = 0; i < c_textures; i++) {
		if (m_Textures[i].m_inUse && m_Textures[i].D3d.m_Bit2 == 0 && m_Textures[i].D3d.m_Bit0 == 0) {
			if (!CreateVideoTexture(&m_Textures[i])) {
				return 0;
			}
			m_Textures[i].UpdateVideoTexture();
		}
	}
	for (i = 0; i < c_pools; i++) { // PLUS: was 0x80
		if ((m_VertexBuffers[i].m_FlagsRaw & 1) && !(m_VertexBuffers[i].m_FlagsRaw & 2)) {
			if (!m_VertexBuffers[i].CreateDeviceBuffer()) {
				return 0;
			}
			m_VertexBuffers[i].Upload();
			restoredVertexBuffers++;
		}
	}
	for (i = 0; i < cDisplay::c_buffers; i++) {
		if ((m_IndexBuffers[i].m_FlagsRaw & 1) && !(m_IndexBuffers[i].m_FlagsRaw & 0x10)) {
			if (!m_IndexBuffers[i].CreateDeviceBuffer()) {
				return 0;
			}
			m_IndexBuffers[i].Upload();
			m_IndexBuffers[i].m_FlagsRaw = ((m_IndexBuffers[i].m_FlagsRaw & 2) << 1) | (m_IndexBuffers[i].m_FlagsRaw & 0xfffffffb);
			restoredIndexBuffers++;
		}
	}
	for (i = 0; i < c_materials; i++) {
		GetMaterial(i);
	}
	for (i = 0; i < cDisplay::c_buffers; i++) {
		m_VertexBufferObjects[i].m_FlagsRaw = ((m_VertexBufferObjects[i].m_FlagsRaw & 1) << 1) | (m_VertexBufferObjects[i].m_FlagsRaw & 0xfffffffd);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4dc210
int cDisplay::IsTextureFormatSupported(D3DFORMAT p_format)
{
	return gfx::GetDevice()->CheckDeviceFormat(m_pCurAdapter->m_Adapter, m_Mode.Format, 0, D3DRTYPE_TEXTURE, p_format) == 0;
}

// FUNCTION: LEGORACERS2 0x4dc250
int cDisplay::DegradeVideoRAMScheme()
{
	// Out of video memory: steps down one quality setting per call (state in m_videoRAMScheme) and
	// returns 1 when the device has to be reset with the new settings. 0..2 no multisampling,
	// 3 a single back buffer, 4 compressed / 16-bit texture formats, 6 a smaller display mode,
	// 7 halve all textures.
	switch (m_VideoRAMScheme) {
	case tVRAMHighQuality:
		m_VideoRAMScheme = tVRAMNormalQuality;
	case tVRAMNormalQuality:
		m_VideoRAMScheme = tVRAMNoAntiAliasing;
	case tVRAMNoAntiAliasing:
		if (m_PresentParams.MultiSampleType != D3DMULTISAMPLE_NONE) {
			m_PresentParams.MultiSampleType = D3DMULTISAMPLE_NONE;
			return 1;
		}
		m_VideoRAMScheme = tVRAMLowerSurfaces;
	case tVRAMLowerSurfaces:
		if (m_PresentParams.BackBufferCount > 1) {
			m_PresentParams.BackBufferCount = 1;
			return 1;
		}
		m_VideoRAMScheme = tVRAMCompressAppropriate;
	case tVRAMCompressAppropriate: {
		m_VideoRAMScheme = tVRAMCompressAll;
		for (int i = 0; i < 8; i++) {
			int index = ChooseTextureFormat(i, 1, 0);
			sTextureEntry* entry = &m_Entries[index];
			m_TextureFormats[i + 8] = entry;
			index = ChooseTextureFormat(i, 0, entry->m_Compressed);
			m_TextureFormats[i] = &m_Entries[index];
		}
		return 0;
	}
	case tVRAMCompressAll:
		m_VideoRAMScheme = tVRAMLowerScreenResolution;
	case tVRAMLowerScreenResolution:
		if (gpDisplayChars->m_Fullscreen == 1) {
			int bpp = m_Bpp;
			int refresh = m_Mode.RefreshRate;
			int width = m_Mode.Width - 1;
			int height = m_Mode.Height - 1;
			if (width > 640 && height > 480) {
				while (refresh != -1) {
					while (1) {
						if (FindMode(&width, &height, &bpp, &refresh) == 1) {
							m_PresentParams.BackBufferWidth = m_Mode.Width;
							m_PresentParams.BackBufferHeight = m_Mode.Height;
							m_PresentParams.BackBufferFormat = m_Mode.Format;
							ChooseDepthStencilFormat();
							gpDisplayChars->SetMode(m_Mode.Width, m_Mode.Height, m_Bpp, gpDisplayChars->m_Fullscreen);
							cRect rect(0, 0, m_Mode.Width, m_Mode.Height);
							SetViewport(m_FullScreenViewport, rect);
							return 1;
						}
						if (refresh == 0) {
							goto halve;
						}
						if (refresh <= 0) {
							break;
						}
						refresh = 0;
					}
				}
			}
		}
	halve: {
		m_VideoRAMScheme = tVRAMLowerMIPLevel;
		cTexture* texture = m_Textures;
		for (int n = c_textures; n != 0; n--, texture++) {
			if (texture->m_inUse) {
				texture->DropTopMipLevel();
			}
		}
		return 0;
	}
	case tVRAMLowerMIPLevel:
		m_VideoRAMScheme = tVRAMInsufficient;
	default:
		return 0;
	}
}

// FUNCTION: LEGORACERS2 0x4dc4c0
int cDisplay::UseHighResolutionTextures()
{
	if ((int) m_TotalPhys < 0x9600000) {
		return 0;
	}
	if (CompressionLevel >= 4) {
		return 0;
	}
	if (GetVideoRAMScheme() > 0) {
		return 0;
	}
	return (int) m_TextureMem >= 0x1000000;
}

// FUNCTION: LEGORACERS2 0x4dc510
void cDisplay::SetVideoRAMScheme(eVideoRAMScheme p_value)
{
	m_VideoRAMScheme = p_value;
	for (int i = 0; i < 8; i++) {
		int index = ChooseTextureFormat(i, 1, 0);
		sTextureEntry* entry = &m_Entries[index];
		m_TextureFormats[8 + i] = entry;
		index = ChooseTextureFormat(i, 0, entry->m_Compressed);
		m_TextureFormats[i] = &m_Entries[index];
	}
}
