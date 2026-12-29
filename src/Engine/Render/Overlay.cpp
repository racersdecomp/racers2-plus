#include "Engine/Core/Net Play.h" // PLUS
#include "gfx/Vr.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Auto Save.h" // PLUS
#include "Game Code/Game Control/Plus Settings.h" // PLUS
#include "port/name_tags.h"
#include "port/tour_shop.h" // PLUS
#include "port/touch.h" // PLUS
#include "Engine/Render/Overlay.h"
#include "Engine/Render/Models.h" // cRenderer (gpRenderer)
#include "Engine/Core/Localisation Strings.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Render/Special Chars.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Screen Shape.h"

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS


// 0x4b2d10 (jmp thunk) / 0x4b2d20: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x655220), from maths.h. Not annotated.

// 0x4b2d30 - 0x4b2db0: compiler-generated dynamic initialiser of gOverlayManager (0x4b2d30
// calls 0x4b2d40, which builds the description and calls the constructor, and 0x4b2da0, which
// registers the destructor thunk 0x4b2db0 with atexit). Not annotated.


// (A macro only so that reccmp's GLOBAL parser sees the variable name last on the line.)
#define OVERLAY_MANAGER_DESC &sInitCObject(cObjectControl(1, 1, 0, 1, 0, 0, 0, 0, 0, 0), &String24("Global Overlay Manager"), &String24(""))

// GLOBAL: LEGORACERS2 0x655228
cOverlayManager gOverlayManager(OVERLAY_MANAGER_DESC);

// FUNCTION: LEGORACERS2 0x4b2de0
void cOverlay::ReInitialise(const sOverlayProps* p_desc)
{
	SubFrame::Fresh(this); // PLUS
	Desc = *p_desc;
	Flags = 3;
}

// FUNCTION: LEGORACERS2 0x4b2e00
void cOverlay::Free()
{
	Flags = 0;
	gOverlayManager.UpdateOverlayLists(this, Desc.Layer, -1);
}

// FUNCTION: LEGORACERS2 0x4b2e20
void cOverlay::SetVisibility(int p_visible)
{
	if (p_visible == 1) {
		Flags |= 2;
	}
	else {
		Flags &= ~2;
	}
}

// FUNCTION: LEGORACERS2 0x4b2e40
void cOverlay::SetPosition(const sPoint& p_pos)
{
	sPoint size = Desc.Positions[1];
	size -= Desc.Positions[0];
	Desc.Positions[0] = p_pos;
	Desc.Positions[1] = p_pos;

	if (Desc.OverlayFlags & tOverlayFlagCentred) {
		sPoint half = size;
		half *= 0.5f;
		Desc.Positions[0] -= half;
		Desc.Positions[1] += half;
	}
	else {
		Desc.Positions[1] += size;
	}
}

// FUNCTION: LEGORACERS2 0x4b2f00
void cOverlay::MovePosition(const sPoint& p_delta)
{
	Desc.Positions[0] += p_delta;
	Desc.Positions[1] += p_delta;
}

// FUNCTION: LEGORACERS2 0x4b2f30
void cOverlay::SetSize(const sPoint& p_size)
{
	if (p_size.m_X >= 0.0f) {
		if (Desc.OverlayFlags & tOverlayFlagCentred) {
			float half = (p_size.m_X - (Desc.Positions[1].m_X - Desc.Positions[0].m_X)) * 0.5f;
			Desc.Positions[0].m_X -= half;
			Desc.Positions[1].m_X += half;
		}
		else {
			Desc.Positions[1].m_X = Desc.Positions[0].m_X + p_size.m_X;
		}
	}

	if (p_size.m_Y >= 0.0f) {
		if (Desc.OverlayFlags & tOverlayFlagCentred) {
			float half = (p_size.m_Y - (Desc.Positions[1].m_Y - Desc.Positions[0].m_Y)) * 0.5f;
			Desc.Positions[0].m_Y -= half;
			Desc.Positions[1].m_Y += half;
		}
		else {
			Desc.Positions[1].m_Y = Desc.Positions[0].m_Y + p_size.m_Y;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b2fb0
void cOverlay::GetSize(sPoint& p_size)
{
	p_size.m_X = Desc.Positions[1].m_X - Desc.Positions[0].m_X;
	p_size.m_Y = Desc.Positions[1].m_Y - Desc.Positions[0].m_Y;
}

// FUNCTION: LEGORACERS2 0x4b2fd0
void cOverlay::GetOverlayBounds(sPoint& p_min, sPoint& p_max) const
{
	p_min = Desc.Positions[0];
	p_max = Desc.Positions[1];
}

// FUNCTION: LEGORACERS2 0x4b3000
void cOverlay::SetTexture(const cTextureUV& p_uv0, const cTextureUV& p_uv1, int p_texture)
{
	if (p_texture != -1) {
		Desc.Texture.Page = p_texture;
	}

	Desc.Texture.Uv[0] = p_uv0;
	Desc.Texture.Uv[1] = p_uv1;
}

// FUNCTION: LEGORACERS2 0x4b3030
void cOverlay::SetTexturePage(int p_texture)
{
	Desc.Texture.Page = p_texture;
}

// FUNCTION: LEGORACERS2 0x4b3040
void cOverlay::SetColour(const cBGRA& p_color)
{
	Desc.Colour = p_color;
}

// STAND-IN, size fitted: PS2 cOverlay::GetClipWindow is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cOverlay::GetClipWindow(sPoint& p_min, sPoint& p_max)
{
	volatile int fill;

	fill++; fill++;
}

// FUNCTION: LEGORACERS2 0x4b3050
void cOverlay::SetAlpha(unsigned char p_alpha)
{
	Desc.Colour.Alpha = p_alpha;
}

// FUNCTION: LEGORACERS2 0x4b3060
void cOverlay::SetAngle(float p_angle)
{
	Desc.Angle = p_angle;
}

// FUNCTION: LEGORACERS2 0x4b3070
void cOverlay::SetLayer(int p_layer)
{
	gOverlayManager.UpdateOverlayLists(this, Desc.Layer, p_layer);
	Desc.Layer = p_layer;
}

// FUNCTION: LEGORACERS2 0x4b3090
void cOverlay::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	Desc.ClipWindow[0] = p_min;
	Desc.ClipWindow[1] = p_max;
}

// FUNCTION: LEGORACERS2 0x4b30c0
cOverlayManager::cOverlayManager(sInitCObject* p_desc)
	: cObject(tGeneral, p_desc, 0), m_NumLayersOnTop(0), m_bSplitScreenHorizontal(1), pLocalisationManager(0), pSpecialCharManager(0)
{
	int i;

	sOverlaySpriteNode* spriteNode = OverlayListItems;
	for (i = 0; i < 300; i++) {
		spriteNode->m_pItem = &Overlays[i];
		spriteNode->m_pNext = spriteNode + 1;
		spriteNode = spriteNode->m_pNext;
	}
	OverlayListItems[299].m_pNext = 0;
	m_pOverlayListFree = OverlayListItems;
	for (i = 0; i < 16; i++) {
		m_pOverlayListLayer[i] = 0;
	}

	sOverlayTextNode* textNode = TextStringListItems;
	for (i = 0; i < 200; i++) {
		textNode->m_pItem = &TextStrings[i];
		textNode->m_pNext = textNode + 1;
		textNode = textNode->m_pNext;
	}
	TextStringListItems[199].m_pNext = 0;
	m_pTextStringListFree = TextStringListItems;
	for (i = 0; i < 16; i++) {
		m_pTextStringListLayer[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x4b3330
// cOverlayManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4b3370
int cOverlayManager::UpdateObject(float p_time)
{
	cTextString* text = TextStrings;
	for (int i = 0; i < 200; i++, text++) {
		if (text->Flags & 1) {
			text->Update(p_time);
		}
	}

	return 0;
}

// STAND-IN, size fitted: PS2 cOverlayManager::CopyOverlay is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cOverlayManager::CopyOverlay(cOverlay* p_overlay)
{
	volatile int fill;

	rand(); rand(); rand(); rand();
	fill++;
}

// FUNCTION: LEGORACERS2 0x4b33b0
cOverlay* cOverlayManager::GetOverlay(const sOverlayProps& p_desc)
{
	sOverlaySpriteNode* node = m_pOverlayListFree;
	if (!node) {
		return 0;
	}

	UpdateOverlayLists(node->m_pItem, -1, p_desc.Layer);
	cOverlay* item = node->m_pItem;
	item->ReInitialise(&p_desc);
	return item;
}

// FUNCTION: LEGORACERS2 0x4b33f0
void cOverlayManager::UpdateOverlayLists(const cOverlay* p_item, int p_from, int p_to)
{
	sOverlaySpriteNode** head = p_from == -1 ? &m_pOverlayListFree : &m_pOverlayListLayer[p_from];

	sOverlaySpriteNode* node = *head;
	sOverlaySpriteNode* prev = 0;
	for (int i = 0; i < 300; i++) {
		if (!node || node->m_pItem == p_item) {
			break;
		}

		prev = node;
		node = node->m_pNext;
	}

	if (node) {
		if (prev) {
			prev->m_pNext = node->m_pNext;
		}
		else {
			*head = node->m_pNext;
		}

		sOverlaySpriteNode** dst = p_to == -1 ? &m_pOverlayListFree : &m_pOverlayListLayer[p_to];
		node->m_pNext = *dst;
		*dst = node;
	}
}

// FUNCTION: LEGORACERS2 0x4b3470
cTextString* cOverlayManager::GetTextString(const sTextStringProps& p_desc, int p_id)
{
	sOverlayTextNode* node = m_pTextStringListFree;
	if (!node) {
		return 0;
	}

	UpdateTextStringLists(node->m_pItem, -1, p_desc.Layer);
	cTextString* item = node->m_pItem;
	item->ReInitialise(p_id, p_desc);
	return item;
}

// FUNCTION: LEGORACERS2 0x4b34b0
void cOverlayManager::UpdateTextStringLists(const cTextString* p_item, int p_from, int p_to)
{
	sOverlayTextNode** head = p_from == -1 ? &m_pTextStringListFree : &m_pTextStringListLayer[p_from];

	sOverlayTextNode* node = *head;
	sOverlayTextNode* prev = 0;
	for (int i = 0; i < 200; i++) {
		if (!node || node->m_pItem == p_item) {
			break;
		}

		prev = node;
		node = node->m_pNext;
	}

	if (node) {
		if (prev) {
			prev->m_pNext = node->m_pNext;
		}
		else {
			*head = node->m_pNext;
		}

		sOverlayTextNode** dst = p_to == -1 ? &m_pTextStringListFree : &m_pTextStringListLayer[p_to];
		node->m_pNext = *dst;
		*dst = node;
	}
}

// FUNCTION: LEGORACERS2 0x4b3530
void cOverlayManager::SetNumLayersOnTop(int p_count)
{
	m_NumLayersOnTop = p_count;
}

int HudSide(const void* p_element, float p_x, float p_y, int& p_rise); // PLUS: hud.cpp

// FUNCTION: LEGORACERS2 0x4b3540
void cOverlayManager::RenderOverlay(int p_front)
{
	int first = 0;
	int last = 15 - m_NumLayersOnTop;
	if (p_front) {
		if (!m_NumLayersOnTop) {
			return;
		}

		first = 16 - m_NumLayersOnTop;
		last = 15;
	}

	int viewport = gpCurrentCamera->ViewOverlaysType;
	if (viewport == -1) {
		return;
	}

	cTextureBlends state;
	state.NumCoords = 1;
	state.NumEffects = 1;
	state.Blends[0].Effect = 0;
	state.Blends[0].TextureIndex = 0;
	state.Blends[0].CoordIndex = 0;
	state.Blends[0].TilingInfo = 0;
	state.Effects = 1;

	cRenderer::Instance()->SetRenderPipeline(tOverlayRendering);
	cRenderer::Instance()->SetZBuffer(0);
	if (!p_front) {
		NameTags::Draw(); // PLUS: under all else
		NameTags::DrawDrop();
		NameTags::DrawCards();
	Flyover::DrawTitle(); // PLUS
	}

	for (int layer = first; layer <= last; layer++) {
		sOverlaySpriteNode* spriteNode = m_pOverlayListLayer[layer];
		for (int i = 0; i < 300 && spriteNode; i++, spriteNode = spriteNode->m_pNext) {
			cOverlay* sprite = spriteNode->m_pItem;

			// viewport 3 = every viewport, when the camera enables it; the original branches here, no 0/1 value
			if (sprite->Desc.OverlayCamera == tOverlayCameraWorldView) {
				if (!gpCurrentCamera->bViewObjects) {
					continue;
				}
			}
			else if (sprite->Desc.OverlayCamera != viewport) {
				continue;
			}

			if ((sprite->Flags & 2) == 0) {
				continue;
			}

			// written out: through sOverlayProps::IsInClipWindow the inlined `this` (&m_desc) gets its own
			// register (lea edx,[ebp+4]); the original addresses the sprite directly
			if (sprite->Desc.Positions[1].m_X < sprite->Desc.ClipWindow[0].m_X ||
				sprite->Desc.Positions[1].m_Y < sprite->Desc.ClipWindow[0].m_Y ||
				!(sprite->Desc.Positions[0].m_X <= sprite->Desc.ClipWindow[1].m_X) ||
				!(sprite->Desc.Positions[0].m_Y <= sprite->Desc.ClipWindow[1].m_Y)) {
				continue;
			}

			state.Blends[0].TextureIndex = sprite->Desc.Texture.Page;
			if (ScreenShape::Get() || PlusSettings::UiOffset() || Touch::Shown()) {
				ScreenShape::Side() = HudSide(sprite, (sprite->Desc.Positions[0].m_X + sprite->Desc.Positions[1].m_X) * 0.5f,
					(sprite->Desc.Positions[0].m_Y + sprite->Desc.Positions[1].m_Y) * 0.5f, ScreenShape::Rise());
			}

			if (sprite->Desc.OverlayFlags != tOverlayFlagTiled) {
				cRenderer::Instance()->RenderOverlay(&sprite->Desc, state);
				continue;
			}

			sOverlayProps quad = sprite->Desc;
			float halfX = quad.TileSize.m_X * 0.5f;
			float halfY = quad.TileSize.m_Y * 0.5f;
			float endX = quad.Positions[1].m_X - halfX;
			float endY = quad.Positions[1].m_Y - halfY;

			sPoint pos;
			float startX = sprite->Desc.Positions[0].m_X;
			float startY = sprite->Desc.Positions[0].m_Y;
			if (ScreenShape::Get() && ScreenShape::Tiles(gpCurrentCamera->WindowCoords.Width)) {
				// PLUS: a tiled background over the whole width goes on into the sides (the same above and below)
				float left = 0.0f;
				float top = 0.0f;
				float width = (float) gpCurrentCamera->WindowCoords.Width;
				float height = (float) gpCurrentCamera->WindowCoords.Height;
				ScreenShape::Fit(left, top, width, height);
				if (startX <= 0.001f && sprite->Desc.Positions[1].m_X >= 0.999f) {
					float margin = left / width;
					for (quad.ClipWindow[0].m_X = -margin; startX > -margin; startX -= quad.TileSize.m_X) {
					}
					quad.ClipWindow[1].m_X = 1.0f + margin;
					endX += margin;
				}
				if (startY <= 0.001f && sprite->Desc.Positions[1].m_Y >= 0.999f) {
					float margin = top / height;
					for (quad.ClipWindow[0].m_Y = -margin; startY > -margin; startY -= quad.TileSize.m_Y) {
					}
					quad.ClipWindow[1].m_Y = 1.0f + margin;
					endY += margin;
				}
			}
			for (pos.m_X = startX; pos.m_X < endX; pos.m_X += quad.TileSize.m_X) {
				for (pos.m_Y = startY; pos.m_Y < endY; pos.m_Y += quad.TileSize.m_Y) {
					quad.Positions[0] = pos;
					quad.Positions[1] = sPoint(pos.m_X + quad.TileSize.m_X, pos.m_Y + quad.TileSize.m_Y);
					cRenderer::Instance()->RenderOverlay(&quad, state);
				}
			}
		}

		sOverlayTextNode* textNode = m_pTextStringListLayer[layer];
		for (int j = 0; j < 200 && textNode; j++, textNode = textNode->m_pNext) {
			cTextString* text = textNode->m_pItem;

			if (text->Desc.OverlayCamera == tOverlayCameraWorldView) {
				if (!gpCurrentCamera->bViewObjects) {
					continue;
				}
			}
			else if (text->Desc.OverlayCamera != viewport) {
				continue;
			}

			if ((text->Flags & 2) && text->Text[0]) {
				if (ScreenShape::Get() || PlusSettings::UiOffset() || Touch::Shown()) {
					ScreenShape::Side() = HudSide(text, text->Desc.Position.m_X, text->Desc.Position.m_Y, ScreenShape::Rise());
				}
				// PLUS: VR: one that has a place in the world, letter by letter
				Vr::sPlacing placing;
				const int placed = Vr::Wanted() && Vr::Placed(text, &placing);
				if (placed) {
					Vr::Under(&placing);
				}
				text->Render(state);
				if (placed) {
					Vr::Under(0);
				}
			}
		}
	}

	ScreenShape::Side() = 0;
	ScreenShape::Rise() = 0;
	if (!p_front && viewport == tOverlayCameraFull) {
		AutoSave::Draw(); // PLUS
		TourShop::DrawMenu(); // PLUS
		if (gpNetplay) {
			gpNetplay->Draw();
		}
	}
	cRenderer::Instance()->SetRenderPipeline(tUndoOverlayRendering);
	cRenderer::Instance()->SetZBuffer(1);
}

// FUNCTION: LEGORACERS2 0x4b3880
void cOverlayManager::RegisterLocalisationManager(cLocalisationStringsManager* p_manager)
{
	pLocalisationManager = p_manager;
}

// FUNCTION: LEGORACERS2 0x4b3890
void cOverlayManager::UnregisterLocalisationManager(cLocalisationStringsManager* p_manager)
{
	if (pLocalisationManager == p_manager) {
		pLocalisationManager = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4b38b0
void cOverlayManager::RegisterSpecialCharManager(cSpecialCharManager* p_manager)
{
	pSpecialCharManager = p_manager;
}

// FUNCTION: LEGORACERS2 0x4b38c0
void cTextString::ReInitialise(int p_id, const sTextStringProps& p_desc)
{
	SubFrame::Fresh(this); // PLUS
	Desc = p_desc;
	Flags = 3;
	SetText(p_id, Desc.TextFlags, Desc.WorkTime);
	SetPosition(Desc.Position, Desc.TextFlags);
}

// FUNCTION: LEGORACERS2 0x4b3920
void cTextString::Free()
{
	Flags = 0;
	Text[0] = 0;
	gOverlayManager.UpdateTextStringLists(this, Desc.Layer, -1);
}

// FUNCTION: LEGORACERS2 0x4b3950
void cTextString::SetVisibility(int p_visible)
{
	if (p_visible == 1) {
		Flags |= 2;
	}
	else {
		Flags &= ~2;
	}
}

// FUNCTION: LEGORACERS2 0x4b3980
void cTextString::SetText(wchar_t* p_text, int p_flags, float p_speed)
{
	wchar_t* src = p_text;
	int done = 0;
	unsigned int oldFlags = Desc.TextFlags;
	wchar_t* dst = Text;
	Desc.WorkTime = p_speed;
	Desc.TextFlags = p_flags;
	Time = 0;
	Counter = 0;
	NumMarkers = 0;
	Flags |= 2;

	if (p_flags & 0x10) {
		*dst = 0;
		dst++;
	}

	if ((Desc.TextFlags & 0x20) && p_speed != 0.0f) {
		Desc.WorkTime = g_pi * 2.0f / p_speed;
	}

	cSpecialCharManager* glyphs = gOverlayManager.pSpecialCharManager;
	do {
		int length = 1;

		if (glyphs) {
			if (glyphs->IsCharASpecialCharString(src, length, dst)) {
				goto next;
			}

			int glyph = glyphs->GetSpecialCharIconIndex(src, length);
			if (glyph > -1) {
				Markers[NumMarkers] = dst - Text;
				NumMarkers++;
				*dst = glyph + 0xd903;
				dst++;
				goto next;
			}
		}

		if (*src != '\n') {
			*dst = *src;
			dst++;
		}

	next:
		if (!*src) {
			done = 1;
		}

		src += length;
	} while (!done);

	sPoint pos = Desc.Position; // copied as two dwords
	if (oldFlags & 1) {
		pos.m_X += StringWidth * 0.5f;
	}
	else if (oldFlags & 2) {
		pos.m_X += StringWidth;
	}

	SetPosition(pos, p_flags);
}

// FUNCTION: LEGORACERS2 0x4b3b10
void cTextString::SetText(int p_id, int p_flags, float p_speed)
{
	// The parameter slot doubles as the empty string and the out string pointer (original has no extra local).
	// UNSURE-CAST: candidate real form = separate local `wchar_t* string` (PS2 GetString takes unsigned short*&); measured 100 -> 59.15 at 0x4b3b10 (extra stack slot, pushes reorder); no cast-free form found in 1 try
	if (p_id == -1) {
		p_id = 0;
		SetText((wchar_t*) &p_id, p_flags, p_speed);
		return;
	}

	cLocalisationStringsManager* localisation = gOverlayManager.pLocalisationManager;
	wchar_t* text; // PORT: the original writes the pointer into p_id's slot
	if (localisation->GetString(p_id, text)) {
		SetText(text, p_flags, p_speed);
	}
}

// FUNCTION: LEGORACERS2 0x4b3b70
void cTextString::SetText(unsigned char* p_text, int p_flags, float p_speed)
{
	static wchar_t CopiedText[0x100];

	wchar_t* dst = CopiedText;
	do {
		*dst = (unsigned char) *p_text;
		dst++;
	} while (*p_text++);

	SetText(CopiedText, p_flags, p_speed);
}

// FUNCTION: LEGORACERS2 0x4b3bb0
void cTextString::CatText(wchar_t* p_text, int p_space)
{
	static wchar_t TextBuffer[0x100];

	wchar_t* src = Text;
	wchar_t* dst = TextBuffer;
	const wchar_t* suffix = p_text;
	int marker = 0;
	int next = -1;
	int i = 0;

	if (NumMarkers) {
		next = Markers[0];
	}

	cSpecialCharManager* glyphs = gOverlayManager.pSpecialCharManager;
	while (*src) {
		if (i == next) {
			marker++;
			next = marker < NumMarkers ? Markers[marker] : -1;

			const wchar_t* name = glyphs->GetSpecialCharIconCode(*src - 0xd903)->Code;
			while (*name) {
				*dst = *name;
				name++;
				dst++;
			}
		}
		else {
			*dst = *src;
			dst++;
		}

		src++;
		i++;
	}

	if (p_space) {
		*dst = ' ';
		dst++;
	}

	do {
		*dst = *suffix;
		dst++;
	} while (*suffix++);

	SetText(TextBuffer, Desc.TextFlags, Desc.WorkTime);
}

// STAND-IN, size fitted: PS2 cOverlayManager::UnregisterSpecialCharManager is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (80 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cOverlayManager::UnregisterSpecialCharManager(cSpecialCharManager* p_manager)
{
	volatile int fill;

	rand();
	fill++; fill++; fill++; fill++;

	if (pSpecialCharManager == p_manager) {
		pSpecialCharManager = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4b3cc0
void cTextString::CatText(const int p_id, int p_space)
{
	cLocalisationStringsManager* localisation;
	wchar_t* string;
	if (p_id != -1 && (localisation = gOverlayManager.pLocalisationManager)->GetString(p_id, string)) {
		CatText(string, p_space);
	}
}

// FUNCTION: LEGORACERS2 0x4b3d00
void cTextString::CatText(unsigned char* p_text, int p_space)
{
	static wchar_t CopiedText[0x100];

	wchar_t* dst = CopiedText;
	do {
		*dst = (unsigned char) *p_text;
		dst++;
	} while (*p_text++);

	CatText(CopiedText, p_space);
}

// FUNCTION: LEGORACERS2 0x4b3d40
void cTextString::SetPosition(const sPoint& p_pos, int p_align)
{
	Desc.Position.m_X = p_pos.m_X;
	Desc.Position.m_Y = p_pos.m_Y;

	if (p_align != -1) {
		Desc.TextFlags = (Desc.TextFlags & ~3) | p_align;
	}

	float width = CalcStringWidth();
	StringWidth = width;
	if (Desc.TextFlags & 1) {
		Desc.Position.m_X -= width * 0.5f;
	}
	else if (Desc.TextFlags & 2) {
		Desc.Position.m_X -= width;
	}
}

// FUNCTION: LEGORACERS2 0x4b3dc0
void cTextString::MovePosition(const sPoint& p_delta)
{
	Desc.Position += p_delta;
}

// FUNCTION: LEGORACERS2 0x4b3df0
void cTextString::SetColour(const cBGRA& p_color)
{
	Desc.Colour = p_color;
}

// FUNCTION: LEGORACERS2 0x4b3e00
void cTextString::SetAlpha(unsigned char p_alpha)
{
	Desc.Colour.Alpha = p_alpha;
}

// FUNCTION: LEGORACERS2 0x4b3e10
void cTextString::SetLayer(int p_layer)
{
	gOverlayManager.UpdateTextStringLists(this, Desc.Layer, p_layer);
	Desc.Layer = p_layer;
}

// FUNCTION: LEGORACERS2 0x4b3e40
void cTextString::SetFont(cFont& p_font)
{
	Desc.m_font = &p_font;
}

// FUNCTION: LEGORACERS2 0x4b3e50
void cTextString::SetScale(float p_scale)
{
	Desc.Scale = p_scale;
	if (fabs(1.0f - p_scale) < 0.01f) {
		Desc.TextFlags &= ~8;
	}
	else {
		Desc.TextFlags |= 8;
	}

	StringWidth = CalcStringWidth();
}

// FUNCTION: LEGORACERS2 0x4b3ea0
float cTextString::GetScale() const
{
	if (Desc.TextFlags & 8) {
		return Desc.Scale;
	}

	return 1.0f;
}

// FUNCTION: LEGORACERS2 0x4b3ec0
float cTextString::GetStringHeight() const
{
	cFont* font = Desc.m_font;
	return GetScale() * (font->MaxHeight * font->YScale); // plain product (orig keeps the grouping after the call; the accessor would flatten it)
}

// STAND-IN, size fitted: PS2 cTextString::GetClipWindow is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cTextString::GetClipWindow(sPoint& p_min, sPoint& p_max)
{
	volatile int fill;

	rand();
	fill++;
}

// FUNCTION: LEGORACERS2 0x4b3ee0
void cTextString::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	Desc.ClipWindow[0] = p_min;
	Desc.ClipWindow[1] = p_max;
}

// FUNCTION: LEGORACERS2 0x4b3f10
int cTextString::GetNumChars() const
{
	int i;
	for (i = 0; i < 0x100; i++) {
		if (!Text[i]) {
			break;
		}
	}

	return i;
}

// FUNCTION: LEGORACERS2 0x4b3f30
void cTextString::GetStringBounds(sPoint& p_min, sPoint& p_max) const
{
	if (!Text[0]) {
		p_min = sPoint(1.0f, 1.0f);
		p_max = sPoint(0.0f, 0.0f);
		return;
	}

	p_min.m_X = Desc.Position.m_X;
	p_min.m_Y = Desc.Position.m_Y;
	p_max.m_X = Desc.Position.m_X;
	p_max.m_Y = Desc.Position.m_Y;
	p_max.m_X = StringWidth + p_max.m_X;
	p_max.m_Y += GetStringHeight();
}

// Draws the text glyph by glyph from the pen position (m_desc.m_x, m_desc.m_y): '\n' moves the pen
// down a line, '\r' back to the left edge, ' ' right by the space width; special glyphs (marker
// positions) come from gOverlayManager.m_pSpecialCharManager. Scaling, the wave (0x20) and pulse (0x40) effects and the
// fixed digit width (4) follow m_desc.m_flags.
// FUNCTION: LEGORACERS2 0x4b3fd0
void cTextString::Render(cTextureBlends& p_blends)
{
	sOverlayProps quad;
	cFont* font = Desc.m_font;
	float lineHeight = font->GetHeight();
	float spaceWidth = font->GetSpaceWidth();
	float digitWidth = font->GetNumberWidth();
	int next = -1;
	sPoint pen = Desc.Position;
	wchar_t* text = Text;
	int index = 0;
	int marker = 0;
	float xScale = 1.0f;
	float yScale = 1.0f;
	cBGRA color = Desc.Colour;
	cSpecialCharManager* glyphs = gOverlayManager.pSpecialCharManager;
	float width;

	int scaled = (Desc.TextFlags >> 3) & 1;
	if (scaled) {
		xScale = yScale = Desc.Scale;
	}

	if (Desc.OverlayCamera != tOverlayCameraFull) {
		if (gOverlayManager.m_bSplitScreenHorizontal != 0) {
			yScale += yScale;
		}
		else {
			xScale += xScale;
		}
		scaled = 1;
	}

	if (scaled) {
		lineHeight *= yScale;
		spaceWidth *= xScale;
		digitWidth *= xScale;
	}

	if (NumMarkers) {
		next = Markers[0];
	}

	quad.ClipWindow[0] = Desc.ClipWindow[0];
	quad.ClipWindow[1] = Desc.ClipWindow[1];
	if (Desc.TextFlags & 0x40) {
		float v = sinf(g_pi * Time * 3.0f) * 95.0f + 160.0f;
		color.Alpha = (unsigned char) FloatToInt(v);
	}

	quad.Transparency = tAdditiveAlphaOptimised;

	wchar_t*& textRef = text; // UNSURE-REF: reference local reproduces original order; author intent unverified (keeps quad.m_transparency = 7 above the first *text load)
	while (*textRef) {
		wchar_t c = *textRef;
		switch (c) {
		case ' ':
			pen.m_X += spaceWidth;
			break;
		case '\r':
			pen.m_X = Desc.Position.m_X;
			break;
		case '\n':
			pen.m_Y += lineHeight;
			break;
		default: {
			quad.Colour = color;
			quad.Positions[0] = pen;
			if (Desc.TextFlags & 0x20) {
				float wave = sinf(Time * Desc.WorkTime + (float) (index << 2)) * 0.01f;
				if (scaled) {
					wave *= yScale;
				}
				quad.Positions[0].m_Y += wave;
			}

			int drawn;
			int special = 0; // original: one font call site
			if (index == next) {
				marker++;
				next = marker < NumMarkers ? Markers[marker] : -1;

				if (glyphs) {
					special = 1;
				}
			}

			if (special) {
				glyphs->SetSpecialCharOverlayInfo(c - 0xd903, this, quad, width);
				drawn = 1;
			}
			else {
				drawn = Desc.m_font->GetCharacter(c, quad, width);
			}

			if (drawn == 1) {
				if (scaled) {
					width *= xScale;
					quad.Positions[1] -= quad.Positions[0];
					quad.Positions[1].m_X *= xScale; // direct field stores: rect[1].x stays resident on the x87 stack
					quad.Positions[1].m_Y *= yScale;
					quad.Positions[1] += quad.Positions[0];
				}

				if ((Desc.TextFlags & 4) && c >= '0' && c <= '9') {
					pen.m_X += digitWidth;
					float shift = (digitWidth - width) * 0.5f;
					quad.Positions[0].m_X += shift;
					quad.Positions[1].m_X += shift;
				}
				else {
					pen.m_X += width;
				}

				if (quad.IsInClipWindow()) {
					p_blends.Blends[0].TextureIndex = (short) quad.Texture.Page;
					cRenderer::Instance()->RenderOverlay(&quad, p_blends);
				}
			}
			break;
		}
		}

		text++;
		index++;
	}
}

// FUNCTION: LEGORACERS2 0x4b43d0
void cTextString::Update(float p_dt)
{
	if (!(Desc.TextFlags & 0x70) || !(Flags & 2)) {
		return;
	}

	Time += p_dt;
	if (!(Desc.TextFlags & 0x10) || !Text[Counter + 1]) {
		return;
	}

	while (Time > Desc.WorkTime && Text[Counter + 1]) {
		Time -= Desc.WorkTime;
		Text[Counter] = Text[Counter + 1];
		Counter++;

		for (int i = 0; i < NumMarkers; i++) {
			if (Markers[i] == Counter) {
				Markers[i]--;
			}
		}

		Text[Counter] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4b44e0
float cTextString::CalcStringWidth()
{
	wchar_t* text = Text;
	cSpecialCharManager* glyphs = gOverlayManager.pSpecialCharManager;
	int next = -1;
	int marker = 0;

	if (NumMarkers) {
		next = Markers[0];
	}

	int pos = 0;

	float width = 0;
	int scaled = 0;
	float scale = 1.0f;
	if (Desc.TextFlags & 8) {
		scaled = 1;
		scale = Desc.Scale;
	}

	if (Desc.OverlayCamera && !gOverlayManager.m_bSplitScreenHorizontal) {
		scale += scale;
		scaled = 1;
	}

	while (*text) {
		float charWidth;
		int length = 1;

		if (pos == next) {
			marker++;
			next = marker < NumMarkers ? Markers[marker] : -1;
			if (glyphs) {
				charWidth = glyphs->GetSpecialCharIconWidth(*text - 0xd903, Desc.m_font);
			}
		}
		else if (*text == ' ') {
			charWidth = Desc.m_font->GetSpaceWidth();
		}
		else if ((Desc.TextFlags & 4) && *text >= '0' && *text <= '9') {
			charWidth = Desc.m_font->GetNumberWidth();
		}
		else {
			Desc.m_font->GetCharacterWidth(text, length, charWidth);
		}

		if (scaled) {
			charWidth *= scale;
		}

		width = charWidth + width;
		pos++;
		text += length;
	}

	return width;
}

// cTextString::Render's pulse (alpha = sin(...) * 95 + 160) multiplies and adds float literals
// (fmul/fadd dword at 0x535d04 / 0x535d00): float COMDAT constants that the linker folds with Sea.cpp's 95.0f
// (0x4fe700 reads the same 0x535d04).
