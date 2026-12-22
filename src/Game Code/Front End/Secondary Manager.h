#ifndef SECONDARY_MANAGER_H
#define SECONDARY_MANAGER_H

#include "Game Code/Game Control/Game Data.h"
class cSecondaryManager;

// The secondary manager (cSecondaryManager, Secondaries.h; the Game Manager member at 0x554470 =
// Game Data.h gTheGameManager.m_pSecondaryManager). The units below read it through this inline accessor: the original
// loads the object before the call arguments at these sites (an inline accessor returning the
// pointer).
#include "Game Code/Overlay/HUD Widget.h" // includes Secondaries.h (cSecondaryManager)

// UNSURE-NAME: invented helper name.
inline cSecondaryManager* GetSecondaryManager() { return gTheGameManager.pSecondaryManager; }

#endif // SECONDARY_MANAGER_H
