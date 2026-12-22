#ifndef PAUSESCREEN_H
#define PAUSESCREEN_H

#include "Game Code/Game Control/Game View.h"
#include "Engine/Objects/Pause.h"
#include "Engine/Objects/Object Control.h"

// cPauseModeController (the base of the objects that are told about pausing): Pause.h.

// The pause screen's data, a non-virtual second base of cLegoPauseController (at 0x08): the overlay sprite and
// four int fields reset whenever the pause menu opens.
struct sPauseScreenData {
	sPauseScreenData()
	{
		m_unused0x14 = 0;
		m_unused0x10 = 0;
		m_unused0x0c = 0;
		m_unused0x08 = 0;
		m_pSprite = 0;
	}

	int m_unused0x08;        // 0x08 role unknown UNSURE-NAME
	int m_unused0x0c;        // 0x0c role unknown UNSURE-NAME
	int m_unused0x10;        // 0x10 role unknown UNSURE-NAME
	int m_unused0x14;        // 0x14 role unknown UNSURE-NAME
	cOverlay* m_pSprite; // 0x18 the pause screen overlay
};

// The listener that shows the pause screen: a half-transparent white full-screen sprite on overlay layer 5,
// created when the game pauses and freed when it resumes. UNSURE-NAME: no factory string names it.
// SIZE 0x1c
// VTABLE: LEGORACERS2 0x52f5d8
class cLegoPauseController : public cPauseModeController, public sPauseScreenData {
public:
	// Inline: the Game Manager's init builds the only instance.
	cLegoPauseController() {}

	virtual void Initialise();         // VTable0x00: 0x40b670: base only
	virtual void ShutDown();         // 0x40b680: frees the sprite, then the base
	virtual void BeginPauseMode(cObject* p_a);  // 0x40b6f0: opens the pause menu and creates the sprite
	virtual void EndPauseMode();         // 0x40b850: closes the menu, frees the sprite, unblocks pause time
	virtual void UpdatePauseMode(float p_dt); // 0x40b6a0: network or menu update
};

// The "Pause Detector" object: a cObject with no members or virtual overrides; the update lives in cPauseDetector.
// Inline constructor (PS2 has no out-of-line copy); the PC compiler emits one copy, called by its user.
// VTABLE: LEGORACERS2 0x52f63c
class cPauseModeDetector : public cObject {
public:
	// FUNCTION: LEGORACERS2 0x407f00
	cPauseModeDetector(sInitCObject* p_desc) : cObject(tGeneral, p_desc, 0) {}
};

// The pause detector: built inline by the Game Manager's init (the base constructor, then this vtable). It decides
// every frame whether the game should pause itself.
// SIZE 0x58
// VTABLE: LEGORACERS2 0x52f5ec
class cPauseDetector : public cPauseModeDetector {
public:
	cPauseDetector(sInitCObject* p_desc) : cPauseModeDetector(p_desc) {}
	// No destructor declared: the original uses the shared scalar deleting destructor; an empty one would store
	// the vptr and stop the fold.

	virtual int UpdateObject(float p_dt); // VTable0x18: 0x40b4e0
};

#endif // PAUSESCREEN_H
