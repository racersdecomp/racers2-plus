#ifndef TEXTURESLOT_H
#define TEXTURESLOT_H

#include <d3d8.h>

#include "gfx/Device.h"

#include "Engine/Render/Renderer.h" // cBaseTexture

struct cBitmap;     // TGA Reader.h
struct cTGABitmap;

// The texture class, apart from the display: the font, texture and brick units use it without D3D Renderer Setup.h.

// Direct3D flags of a texture. These must stay bit-fields (the original's access code is bit-field code).
struct sTextureD3DFlags {
	unsigned int m_Bit0 : 1;    // bit 0
	unsigned int m_Bit1 : 1;    // bit 1
	unsigned int m_Bit2 : 1;    // bit 2
	unsigned int m_Cube : 1;    // bit 3: cube texture
	unsigned int m_Bit4 : 1;    // bit 4: system copy format differs (CreateSystemTexture)
	unsigned int m_Bit5 : 1;    // bit 5
	unsigned int m_Format : 16; // bits 6-21: index into cDisplay::m_textureFormats (bpp code); bits 22-31 unused
};

// Texture (PS2 cTexture, Textures.cpp): the renderer's 800 texture slots; cDisplay holds them at 0x38d8
// (constructor 0x4abe50). The base cBaseTexture (Models.h) has the id at +4, the flags at +6 (bit 0 in use,
// bit 1 load pending, bits 6-13 name hash) and the name at +8. The load / release / lookup methods are in
// Textures.cpp (0x4bf920 - 0x4c0050), the Direct3D side (slots 0x1c - 0x24, mip and upload code) in
// D3D Textures.cpp.
// VTABLE: LEGORACERS2 0x5358e4
// SIZE 0xa0
class cTexture : public cBaseTexture {
public:
	cTexture(); // 0x4abe50

	// Slots 0, 2, 4, 5 are the shared folded bodies 0x49a640 (`return 1`, ret 4), 0x4038d0, 0x403910, 0x403930.
	// FUNCTION: LEGORACERS2 0x49a640 FOLDED
	virtual int Initialise(const char*) { return 1; }
	virtual int Load();        // 0x4bfd70 load
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Update() {} // VTable0x08
	virtual void Remove();       // 0x4c0050 release
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int IsAnimated() { return 0; } // VTable0x10
	// FUNCTION: LEGORACERS2 0x4abe80
	virtual int UsesDefaultSkyBox() { return DefaultSkybox; }
	virtual int Lock(void** p_bits, int p_unused, int* p_pitch); // 0x1c
	virtual void Unlock(int p_unused);                             // 0x20
	virtual void UploadBitmap(cBitmap& p_bitmap);                               // 0x24

	int LoadNormalMapMIPFile(char* p_name, cTGABitmap* p_image); // load "<name>_NM.MIP", making it if needed // PS2? cTexture::Load
	int LoadMIPFile(const char* p_name, cTGABitmap& p_image); // load "<name>.MIP", making it if needed (PS2 signature)
	void Initialise(const char* p_name, eMapType p_type, int p_flag);
	int IsTextureTheSame(const char* p_name, unsigned int p_hash, eMapType p_type); // PS2 IsTextureTheSame

	void ReleaseSystemCopy()
	{
		gfx::Texture* d3dTexture = D3dTextures[1];
		if (d3dTexture) {
			gfx::GetDevice()->ReleaseTexture(d3dTexture);
			D3dTextures[1] = 0;
		}
	}
	void DropTopMipLevel(); // drop the largest mip level
	void UpdateVideoTexture();
	void SetFormatIndex(const cBitmap* p_source, int p_totalPhys);
	void ReleaseD3DTexture(int p_index);

	short Width;                        // 0x88
	short Height;                       // 0x8a
	short MapType;                      // 0x8c type (3: normal map, 9: sky box)
	short AlphaMapType;                      // 0x8e
	unsigned short Shared : 1;          // 0x90 bit 0
	unsigned short DefaultSkybox : 1;   // 0x90 bit 1
	unsigned short BitsPerPixel : 7;    // 0x90 bits 2-8
	unsigned short MipMapLevels : 7;    // 0x90 bits 9-15
	// PC only (Direct3D); PS2 cTexture ends at 0x94:
	gfx::Texture* D3dTextures[2]; // 0x94 (0x98 is the one tested by 0x4da020)
	union {
		unsigned int D3dFlags;          // 0x9c
		sTextureD3DFlags D3d;           // 0x9c
	};
	void LoadNormalMapFile(const char*, cTGABitmap&); // PS2 (no PC body; return type assumed)
};

#endif // TEXTURESLOT_H
