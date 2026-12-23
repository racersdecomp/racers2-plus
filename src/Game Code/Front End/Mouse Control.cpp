#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Game Control/Plus Settings.h"

#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Render/Screen Shape.h"
#include "platform/Platform.h"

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
	m_pCursorOverlay->SetVisibility(0); // PLUS: was m_Active; it comes when the mouse moves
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

// PLUS: the results and the tour's cards. (The original has no pointer there.)
void cMouseControl::InRace(int p_on)
{
	static int s_on; // no member: the gate compares the object
	cMouseControl* mouse = gTheGameManager.pSecondaryManager ? gTheGameManager.pSecondaryManager->pMouseControl : 0;
	if (!mouse || s_on == p_on || (p_on && (PlusSettings::Original() || mouse->m_pCursorOverlay))) {
		return;
	}
	s_on = p_on;
	if (p_on) {
		gTheGameManager.pOverlayTextureManager->LoadMouseCursorTextures();
		mouse->Begin();
	}
	else {
		mouse->End();
		gTheGameManager.pOverlayTextureManager->RemoveMouseCursorTextures();
	}
}

// FUNCTION: LEGORACERS2 0x423ff0
void cMouseControl::Update(const cControlData& p_input)
{
	if (m_Active) {
		sPoint pos;
		GetCursorPosition(pos);

		// PLUS: in a window the system's pointer is the pointer. In fullscreen there is none, and the original's sprite moves
		// a pixel for each count (its own speed crossed the screen in a hand's width).
		float x, y;
		if (Platform::PointerPosition(&x, &y)) {
			if (ScreenShape::Get()) {
				float left = 0.0f, top = 0.0f, width = 1.0f, height = 1.0f;
				ScreenShape::Fit(left, top, width, height);
				x = (x - left) / width;
				y = (y - top) / height;
			}
			pos.m_X = x;
			pos.m_Y = y;
			m_pCursorOverlay->SetVisibility(0);
		}
		else if (x != 0.0f || y != 0.0f) {
			pos.m_X += x * 0.75f / (float) gpDisplayChars->m_Height;
			pos.m_Y += y / (float) gpDisplayChars->m_Height;
			m_pCursorOverlay->SetVisibility(1);
		}
		else {
			cSecondaryControls* controls = gTheGameManager.pSecondaryManager->pControls;
			for (int i = 0; i < tSecControllerMouse; i++) {
				if (controls->IsControllerActive(i) && (controls->GetEdgeControlData(i)->EdgeAxesBits || controls->GetEdgeControlData(i)->EdgeButtons)) {
					m_pCursorOverlay->SetVisibility(0);
				}
			}
		}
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
