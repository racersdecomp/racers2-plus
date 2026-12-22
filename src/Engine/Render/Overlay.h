#ifndef OVERLAY_H
#define OVERLAY_H

#include "Engine/Objects/Object Control.h"

#include <stddef.h>
#include <string.h>

struct cTextureBlends;

// 2D overlay: sprites and text drawn over the 3D view (0x4b2d10 - 0x4b4670). One global manager
// object, named "Global Overlay Manager", owns fixed pools of 300 sprites and 200 texts, each kept
// in 16 layers. All names except cOverlayManager's object name are guesses.

class cLocalisationStringsManager;

#include "Engine/Render/Overlay Props.h"

// SIZE 0x58
struct cOverlay {
	cOverlay() : Flags(0) {}

	void ReInitialise(const sOverlayProps* p_desc);                  // init
	void Free();                                                  // free
	void SetVisibility(int p_visible);
	void SetPosition(const sPoint& p_pos);
	const sPoint& GetPosition() const { return Desc.Positions[0]; } // PS2 Positions[0] (pure inline: not in the PS2 symbols)
	void MovePosition(const sPoint& p_delta);
	void SetSize(const sPoint& p_size);                               // negative components are kept
	void GetSize(sPoint& p_size);
	void GetOverlayBounds(sPoint& p_min, sPoint& p_max) const;
	void SetTexture(const cTextureUV& p_uv0, const cTextureUV& p_uv1, int p_texture); // texture -1: keep
	void SetTexturePage(int p_texture);
	void SetTextureRect(const cTextureRect& p_rect) { Desc.Texture = p_rect; } // inline; 0x419cb0 and 0x433c50 count it
	void SetColour(const cBGRA& p_color);
	void SetAlpha(unsigned char p_alpha);
	void SetAngle(float p_angle);
	float GetAngle() const { return Desc.Angle; } // (Snow.cpp). UNSURE-NAME
	void SetLayer(int p_layer);
	void SetClipWindow(const sPoint& p_min, const sPoint& p_max);           // clip rectangle

	unsigned int Flags;      // 0x00 bit 0: in use, bit 1: visible
	sOverlayProps Desc; // 0x04
	void GetClipWindow(sPoint& p_min, sPoint& p_max); // PS2, dead-stripped; STAND-IN body
};

// Description of a text (PS2 sTextStringProps, size 0x34; no out-of-line constructor in the PS2 build).
// SIZE 0x34
struct sTextStringProps {
	void SetPosition(float p_x, float p_y) { Position = sPoint(p_x, p_y); } // was a file-local copy in screenprint.cpp. UNSURE-NAME
	sTextStringProps() : m_font(0), Colour(0xffffffffu)
	{
		TextFlags = 0;
		Layer = 0;
		Scale = 1.0f;
		WorkTime = 0;
		OverlayCamera = tOverlayCameraFull;
		ClipWindow[0] = sPoint(0.0f, 0.0f);
		ClipWindow[1] = sPoint(1.0f, 1.0f);
	}

	struct cFont* m_font;  // 0x00
	cBGRA Colour;         // 0x04 PS2 Colour
	sPoint Position;           // 0x08 PS2 Position
	sPoint ClipWindow[2];       // 0x10 PS2 ClipWindow
	unsigned int TextFlags;  // 0x20 bits 0-1: alignment (1 centre, 2 right), 2: fixed width digits,
	                       //      3: scaled, 4: typewriter, 5: wave, 6: pulse
	int Layer;           // 0x24
	float Scale;         // 0x28
	float WorkTime;         // 0x2c
	eOverlayCamera OverlayCamera; // 0x30
};

// One glyph of a font: its place in a font texture. The u / v / du / dv values are texture
// coordinates after the constructor has finished; w / h are pixel sizes.
// SIZE 0x1c
struct sFontGlyph {
	int m_Texture; // 0x00
	float m_U;     // 0x04
	float m_V;     // 0x08
	float m_W;     // 0x0c
	float m_H;     // 0x10
	float m_Du;    // 0x14
	float m_Dv;    // 0x18
};

// Font used by cTextString and the on-screen fonts (unit 0x4c3450, Fonts.cpp). Built from a .tga
// strip of glyph cells that is repacked into one or more power-of-two textures.
// SIZE 0x1d54
struct cFont {
	// The glyph size from a scale in 640 x 480 screen units (was Font.cpp's file-local copy). UNSURE-NAME
	void SetSize(float p_x, float p_y)
	{
		XScale = p_x * 0.0015625f;
		YScale = p_y * 0.0020833334f;
	}
	// The original's constructors are inline and call out-of-line initialisers: 0x4c3540 returns
	// 1 / 0 (ignored by every caller) and 0x4c3ed0 returns nothing, so neither is a real
	// constructor (a constructor would return this in eax; the callers keep the new result in ebx).
	cFont(int p_id, char* p_file, unsigned char* p_charset, int p_cellWidth, int p_caseMode)
	{
		Load(p_id, p_file, p_charset, p_cellWidth, p_caseMode);
	}
	cFont(int p_id, cFont* p_parent) { DuplicateFont(p_id, p_parent); }
	// PS2 line table: `delete font` in the font manager carries the texture-unload loop on its own line, so the
	// destructor is inline (defined in Font.cpp, its only user).
	inline ~cFont();

	int Load(int p_id, char* p_file, unsigned char* p_charset, int p_cellWidth, int p_caseMode);
	void DuplicateFont(int p_id, cFont* p_parent); // PS2 name: copy of p_parent with its own id

	int GetCharacter(wchar_t p_char, sOverlayProps& p_quad, float& p_width);
	int GetCharacterWidth(wchar_t* p_text, int& p_length, float& p_width);

	// Scaled metrics: the same products are written at every text layout site (text string, text box,
	// HUD, special glyphs), i.e. one accessor each.
	float GetHeight() const { return (MaxHeight * YScale); } // UNSURE-PAREN
	float GetSpaceWidth() const { return (SpaceWidth * XScale); } // UNSURE-PAREN
	float GetNumberWidth() const { return (PixelsBetweenCharacters + MaxNumberWidth) * XScale; }

	int Handle;                       // 0x00
	int BitsPerPixel;                     // 0x04 bits per pixel of the glyph bitmaps
	int Characters;                // 0x08
	int Material;                  // 0x0c
	int TextureSize;                  // 0x10 width and height of each font texture
	float XScale;                // 0x14 character width scale
	float YScale;                // 0x18 character height scale
	float MaxWidth;                // 0x1c widest glyph - 2
	float MaxHeight;                // 0x20 glyph row height
	float MaxNumberWidth;                // 0x24 widest digit
	float SpaceWidth;                // 0x28 width of a space
	float PixelsBetweenCharacters;                // 0x2c 1.0 (gap added to every width)
	sFontGlyph CharacterInfo[0x100];     // 0x30
	unsigned char CharacterLookup[0x100]; // 0x1c30 character -> glyph index (0xff: none)
	int TexturePages[8];                   // 0x1d30 texture ids
	int NumTextures;                   // 0x1d50
};

// SIZE 0x254
// VTABLE: LEGORACERS2 0x535ca0
class cTextString {
public:
	cTextString() : Flags(0), StringWidth(0)
	{
		Text[0] = 0;
	}
	~cTextString() {}

	virtual float CalcStringWidth();                                 // 0x4b44e0: width
	virtual void Update(float p_dt);                        // 0x4b43d0: update
	virtual void Render(cTextureBlends& p_blends);     // 0x4b3fd0: draw (PS2 Render(cTextureBlends&))

	void ReInitialise(int p_id, const sTextStringProps& p_desc); // init
	void Free();                                         // free
	void SetVisibility(int p_visible);
	void SetText(wchar_t* p_text, int p_flags, float p_speed);
	void SetText(int p_id, int p_flags, float p_speed);
	void SetText(unsigned char* p_text, int p_flags, float p_speed);
	void CatText(wchar_t* p_text, int p_space);       // append
	void CatText(const int p_id, int p_space);
	void CatText(unsigned char* p_text, int p_space);
	void SetPosition(const sPoint& p_pos, int p_align);          // align -1: keep
	void MovePosition(const sPoint& p_delta);
	void SetColour(const cBGRA& p_color);
	void SetAlpha(unsigned char p_alpha);
	void SetLayer(int p_layer);
	void SetFont(cFont& p_font);
	void SetScale(float p_scale);
	float GetScale() const;                                        // scale
	float GetStringHeight() const;                                        // height
	void SetClipWindow(const sPoint& p_min, const sPoint& p_max);   // clip rectangle
	int GetNumChars() const;                                          // length
	void GetStringBounds(sPoint& p_min, sPoint& p_max) const;               // bounds

	wchar_t Text[0x100];          // 0x004
	unsigned int Flags;           // 0x204 bit 0: in use, bit 1: visible
	sTextStringProps Desc;        // 0x208
	unsigned char Markers[8];     // 0x23c positions of the special glyphs in m_text
	int NumMarkers;               // 0x244
	float Time;                   // 0x248
	int Counter;                        // 0x24c PS2 Counter: typewriter position
	float StringWidth;              // 0x250 PS2 StringWidth
	void GetClipWindow(sPoint& p_min, sPoint& p_max); // PS2, dead-stripped; STAND-IN body
};

// SIZE 0x08
struct sOverlaySpriteNode {
	cOverlay* m_pItem;     // 0x00
	sOverlaySpriteNode* m_pNext; // 0x04
};

// SIZE 0x08
struct sOverlayTextNode {
	cTextString* m_pItem;     // 0x00
	sOverlayTextNode* m_pNext; // 0x04
};

class cSpecialCharManager; // special glyph table: Special Chars.h
struct sInitCObject;
// SIZE 0x24950
// VTABLE: LEGORACERS2 0x535cac
class cOverlayManager : public cObject {
public:
	cOverlayManager(sInitCObject* p_desc);

	int UpdateObject(float p_time); // VTable0x18: update the texts
	// FUNCTION: LEGORACERS2 0x4b3320
	virtual int GetObjectSize() { return sizeof(cOverlayManager); }

	cOverlay* GetOverlay(const sOverlayProps& p_desc);     // allocate
	void UpdateOverlayLists(const cOverlay* p_item, int p_from, int p_to);    // move between layers, -1 = free list
	cTextString* GetTextString(const sTextStringProps& p_desc, int p_id);
	void UpdateTextStringLists(const cTextString* p_item, int p_from, int p_to);
	void SetNumLayersOnTop(int p_count);
	void RenderOverlay(int p_front);                                     // draw
	void RegisterLocalisationManager(cLocalisationStringsManager* p_manager);
	void UnregisterLocalisationManager(cLocalisationStringsManager* p_manager);
	void RegisterSpecialCharManager(cSpecialCharManager* p_manager);

	cOverlay Overlays[300];          // 0x00058
	sOverlaySpriteNode OverlayListItems[300];  // 0x06778
	sOverlaySpriteNode* m_pOverlayListFree;       // 0x070d8
	sOverlaySpriteNode* m_pOverlayListLayer[16]; // 0x070dc
	cTextString TextStrings[200];              // 0x0711c
	sOverlayTextNode TextStringListItems[200];      // 0x242bc
	sOverlayTextNode* m_pTextStringListFree;           // 0x248fc
	sOverlayTextNode* m_pTextStringListLayer[16];     // 0x24900
	int m_NumLayersOnTop;                   // 0x24940 layers drawn by RenderOverlay(1)
	int m_bSplitScreenHorizontal;                       // 0x24944
	cLocalisationStringsManager* pLocalisationManager;// 0x24948
	cSpecialCharManager* pSpecialCharManager;   // 0x2494c
	void UnregisterSpecialCharManager(cSpecialCharManager* p_manager); // PS2, dead-stripped; STAND-IN body
	void CopyOverlay(cOverlay* p_overlay); // PS2, dead-stripped; STAND-IN body
public: // PS2-DECL block: PS2 method names; return types unknown (void placeholder), all UNSURE-SIG
};

extern cOverlayManager gOverlayManager;

// Shared overlay creation wrapper (was CbCreateSprite in Character Builder.cpp and ProfCreate in Timer bars.cpp). UNSURE-NAME
inline cOverlay* CreateOverlay(const sOverlayProps* p_desc)
{
	return gOverlayManager.GetOverlay(*p_desc);
}

#endif // OVERLAY_H
