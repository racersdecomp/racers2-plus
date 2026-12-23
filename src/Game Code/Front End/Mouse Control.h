#ifndef MOUSECURSOR_H
#define MOUSECURSOR_H

#include "Engine/Render/Overlay.h"

class cControlData;

// The sprite / texture table at 0x554488 (the Game Manager's 0x90, PS2 pOverlayTextureManager) is
// Overlay Textures.h cOverlayTextureManager; its records are cTextureRect.

// The mouse pointer sprite, 0x10 bytes (the pointer is at +0x7c of the global at 0x554470).
// The name is a guess from the behaviour (a sprite moved by relative x / y bytes and clamped to
// the screen).
class cMouseControl {
public:
	cMouseControl() : m_Active(0), m_pCursorOverlay(0), Buttons(0), EdgeButtons(0) {}
	void Initialise(); // PS2 name (no PC body; return type not attested)
	void ShutDown(); // PS2 name (no PC body; return type not attested)
	void Begin();                       // create the sprite
	void End();                       // free it
	static void InRace(int p_on);     // PLUS: the same for a menu page over a race, where the front end's things are not loaded
	void Update(const cControlData& p_input);
	void SetCursorPosition(const sPoint& p_pos);
	void GetCursorPosition(sPoint& p_pos) const;           // position of the hot spot
	void SetCursorActive(int p_pressed);          // select the texture
	int IsCursorWithinStringBounds(const cTextString* p_text) const;    // is the pointer over the text
	int IsCursorWithinOverlayBounds(const cOverlay* p_sprite) const;

	int m_Active;               // 0x00
	cOverlay* m_pCursorOverlay;    // 0x04
	unsigned int Buttons;      // 0x08
	unsigned int EdgeButtons;      // 0x0c newly pressed buttons
};

#endif // MOUSECURSOR_H
