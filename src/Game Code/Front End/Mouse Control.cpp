#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Mouse Control.h"

#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Front End/Secondaries.h"
#include "platform/Platform.h" // PORT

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
	m_pCursorOverlay->SetVisibility(0); // PORT: was m_Active, which only a touch screen sets, and a finger needs no picture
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


// FUNCTION: LEGORACERS2 0x423ff0
void cMouseControl::Update(const cControlData& p_input)
{
	if (m_Active) {
		sPoint pos;
		GetCursorPosition(pos);

		// PORT: where the finger is, not how far a mouse went
		int down = Platform::TouchPoint(&pos.m_X, &pos.m_Y);
		if (pos.m_X < 0.0f) {
			pos.m_X = 0.0f;
		}
		else if (pos.m_X > 1.0f) {
			pos.m_X = 1.0f;
		}
		if (pos.m_Y < 0.0f) {
			pos.m_Y = 0.0f;
		}
		else if (pos.m_Y > 1.0f) {
			pos.m_Y = 1.0f;
		}
		SetCursorPosition(pos);

		unsigned int prev = Buttons;
		Buttons = down > 0; // PORT: was the mouse's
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
