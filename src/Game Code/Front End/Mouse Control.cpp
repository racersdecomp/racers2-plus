#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Mouse Control.h"

#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Front End/Secondaries.h"

// 0x423e10 (jmp thunk) / 0x423e20: dynamic initialiser of this unit's TWOPI (0x5619d8), from
// maths.h. Not annotated. 0x423e30 / 0x423e60 / 0x423e90 are the thunks of the initialisers
// (0x423e40, 0x423e70, 0x423ea0) of the three sPoint globals below; not annotated either.

// Initial position of the pointer.
// GLOBAL: LEGORACERS2 0x5619c8
const sPoint CursorStartPos(0.9f, 0.1f);

// Size of the pointer sprite.
// GLOBAL: LEGORACERS2 0x5619c0
const sPoint CursorOverlaySize(25.0f / 512.0f, 1.0f / 12.0f);

// Offset of the hot spot from the sprite's top left corner.
// GLOBAL: LEGORACERS2 0x5619d0
const sPoint CursorActivePointOffset(3.0f / 512.0f, 1.0f / 192.0f);

// PS2 name (no PC body; return type not attested). Empty on PC, ICF-folded into the shared ret 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cMouseControl::Initialise()
{
}

// PS2 name (no PC body; return type not attested). Empty on PC, ICF-folded into the shared ret 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cMouseControl::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x423ec0
void cMouseControl::Begin()
{
	m_Active = gTheGameManager.pSecondaryManager->pControls->IsControllerActive(tSecControllerMouse) != 0;

	cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
	sOverlayProps desc;
	desc.Positions[1] = desc.Positions[0] = CursorStartPos;
	desc.Positions[1] += CursorOverlaySize;
	desc.Texture = *table->GetTextureRect(0x10d);
	desc.Layer = 0xf;
	m_pCursorOverlay = gOverlayManager.GetOverlay(desc);
	m_pCursorOverlay->SetVisibility(m_Active);
}

// FUNCTION: LEGORACERS2 0x423fd0
void cMouseControl::End()
{
	if (m_pCursorOverlay) {
		m_pCursorOverlay->Free();
		m_pCursorOverlay = 0;
	}
	m_Active = 0;
}

// Scale of the pointer movement: a byte of the raw input is a fraction of 127 of a quarter of the screen.
// GLOBAL: LEGORACERS2 0x5303cc
const float g_cursorSpeed = 0.25f;


// FUNCTION: LEGORACERS2 0x423ff0
void cMouseControl::Update(const cControlData& p_input)
{
	if (m_Active) {
		sPoint pos;
		GetCursorPosition(pos);

		pos.m_X += p_input.GetAxis(0) * g_cursorSpeed;
		if (pos.m_X < 0.0f) {
			pos.m_X = 0.0f;
		}
		else if (pos.m_X > 1.0f) {
			pos.m_X = 1.0f;
		}
		pos.m_Y += p_input.GetAxis(1) * g_cursorSpeed;
		if (pos.m_Y < 0.0f) {
			pos.m_Y = 0.0f;
		}
		else if (pos.m_Y > 1.0f) {
			pos.m_Y = 1.0f;
		}
		SetCursorPosition(pos);

		unsigned int prev = Buttons;
		Buttons = (p_input.m_Buttons[0] << 8) | p_input.m_Buttons[1];
		EdgeButtons = ~prev & Buttons;
	}
}

// FUNCTION: LEGORACERS2 0x4240e0
void cMouseControl::SetCursorPosition(const sPoint& p_pos)
{
	sPoint pos = p_pos;
	pos -= CursorActivePointOffset;
	m_pCursorOverlay->SetPosition(pos);
}

// FUNCTION: LEGORACERS2 0x424130
void cMouseControl::GetCursorPosition(sPoint& p_pos) const
{
	p_pos = m_pCursorOverlay->GetPosition();
	p_pos += CursorActivePointOffset;
}

// FUNCTION: LEGORACERS2 0x424160
void cMouseControl::SetCursorActive(int p_pressed)
{
	if (m_Active) {
		m_pCursorOverlay->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(p_pressed ? 0x10c : 0x10d));
	}
}

// FUNCTION: LEGORACERS2 0x4241a0
int cMouseControl::IsCursorWithinStringBounds(const cTextString* p_text) const
{
	sPoint min;
	sPoint max;
	sPoint pos;
	p_text->GetStringBounds(min, max);
	GetCursorPosition(pos);
	return min.m_X <= pos.m_X && max.m_X >= pos.m_X && min.m_Y <= pos.m_Y && max.m_Y >= pos.m_Y;
}

// FUNCTION: LEGORACERS2 0x424220
int cMouseControl::IsCursorWithinOverlayBounds(const cOverlay* p_sprite) const
{
	sPoint min;
	sPoint max;
	sPoint pos;
	p_sprite->GetOverlayBounds(min, max);
	GetCursorPosition(pos);
	return min.m_X <= pos.m_X && max.m_X >= pos.m_X && min.m_Y <= pos.m_Y && max.m_Y >= pos.m_Y;
}
