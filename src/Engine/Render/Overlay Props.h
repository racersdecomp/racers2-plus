#ifndef OVERLAYPROPS_H
#define OVERLAYPROPS_H

#include "Engine/Render/Renderer.h" // eTransparencyType
#include <string.h>

#include "Engine/Core/Vec2.h" // sPoint
#include "Engine/Render/Texture UV.h" // cTextureUV (Coords)
#include "Engine/Render/BGRA.h" // cBGRA (sOverlayProps Colour)

// A texture page and the two corners of the area used (PS2 cTextureRect, size 0x14; Coords is cTextureUV[2]).
// The constructor is inline; where the inliner declines it, callers call its COMDAT copy 0x40b840
// (PS2 sOverlayProps::sOverlayProps runs it for Texture after Colour's). One type for every texture handle +
// rectangle record: the HUD sprite table (PS2 cOverlayTextureManager::TextureInfo), particle nodes, geysers, fireworks.
// SIZE 0x14
struct cTextureRect {
	// FUNCTION: LEGORACERS2 0x40b840
	cTextureRect() : Page(0) {}
	cTextureRect(int p_page, const cTextureUV& p_uv0, const cTextureUV& p_uv1) : Page(p_page)
	{
		Uv[0] = p_uv0;
		Uv[1] = p_uv1;
	}

	void SetWholeTexture(); // uv (0, 1) - (1, 0). UNSURE-NAME

	int Page;     // 0x00 PS2 Index
	cTextureUV Uv[2]; // 0x04 PS2 Coords
};

// PS2 eOverlayCamera (sOverlayProps / sTextStringProps::OverlayCamera).
enum eOverlayCamera {
	tOverlayCameraFull = 0,
	tOverlayCameraSplitscreen1 = 1,
	tOverlayCameraSplitscreen2 = 2,
	tOverlayCameraWorldView = 3
};

// sOverlayProps::m_mode values (PS2 OverlayFlags, an int: no PS2 enum). Behaviour names, UNSURE-NAME:
// Centred = the position is the centre of the rectangle (cOverlay::SetPosition / SetSize), Tiled = the overlay
// manager draws the rectangle as tiles of m_tile (compared as the whole value). 0 = neither.
enum eOverlayFlags {
	tOverlayFlagCentred = 1,
	tOverlayFlagTiled = 2,
	tOverlayFlagWholeScreen = 4 // PLUS: placed across the whole of a wide screen, not in its 4:3 part
};

// Description of a sprite; also the quad passed to the renderer (PS2 sOverlayProps, size 0x54). PS2 has the
// constructor out of line in Overlay.cpp (192 bytes): member constructors (Positions / ClipWindow sPoint loops,
// Colour white, Texture), then Angle .. Layer zeroed, Positions[0] = Positions[1] = (0, 0), ClipWindow (0, 0) -
// (1, 1). On PC it is inline.
// SIZE 0x54
struct sOverlayProps {
	sOverlayProps() : Colour(0xffffffffu)
	{
		Angle = 0;
		Transparency = tNotTransparent;
		OverlayFlags = 0;
		OverlayCamera = tOverlayCameraFull;
		Layer = 0;
		Positions[0] = Positions[1] = sPoint(0.0f, 0.0f);
		ClipWindow[0] = sPoint(0.0f, 0.0f);
		ClipWindow[1] = sPoint(1.0f, 1.0f);
	}

	// PS2 has a sOverlayProps::operator= (Overlay.cpp, 200 bytes, out of line). On PC it is an inline site: the
	// renderer's clip copy (0x4df260) needs it for its cTextureRect ctor cut; the copy is the original's one
	// rep movsd of 0x15 dwords (body form memcpy = hypothesis, memberwise would not give rep movsd).
	sOverlayProps& operator=(const sOverlayProps& p_o)
	{
		memcpy(this, &p_o, sizeof(sOverlayProps));
		return *this;
	}

	// Not fully inside the clip window: the renderer clips a copy first.
	int IsClipped() const
	{
		return Positions[0].m_X < ClipWindow[0].m_X || Positions[0].m_Y < ClipWindow[0].m_Y || Positions[1].m_X > ClipWindow[1].m_X
			|| Positions[1].m_Y > ClipWindow[1].m_Y;
	}

	// Overlaps the clip window at all (otherwise nothing is drawn): the overlay manager and the text
	// string both test this before handing the quad to the renderer.
	int IsInClipWindow() const
	{
		return Positions[1].m_X >= ClipWindow[0].m_X && Positions[1].m_Y >= ClipWindow[0].m_Y && Positions[0].m_X <= ClipWindow[1].m_X
			&& Positions[0].m_Y <= ClipWindow[1].m_Y;
	}

	sPoint Positions[2];        // 0x00 PS2 Positions: top left, bottom right (screen fractions)
	sPoint ClipWindow[2];        // 0x10 PS2 ClipWindow: drawn only when m_rect overlaps this
	sPoint TileSize;           // 0x20 PS2 TileSize: tile size for m_mode 2
	cBGRA Colour;          // 0x28 PS2 Colour: white from the packed word (PS2 ctor: one store of -1)
	cTextureRect Texture; // 0x2c PS2 Texture
	float Angle;          // 0x40 PS2 Angle
	eTransparencyType Transparency; // 0x44 PS2 Transparency
	int OverlayFlags;             // 0x48 PS2 OverlayFlags: bit 0 position is the centre; 2: tiled
	eOverlayCamera OverlayCamera; // 0x4c PS2 OverlayCamera: 3 = all viewports
	int Layer;            // 0x50 PS2 Layer: 0 - 15
};

#endif // OVERLAYPROPS_H
