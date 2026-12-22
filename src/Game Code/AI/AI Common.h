#ifndef AICOMMON_H
#define AICOMMON_H

#include "Game Code/Game Control/Game Data.h"

// Declarations shared by the AI units (0x4483b0 Lego Racer.cpp and 0x455ae0 Car AI.cpp).

class cLegoRacer;
class cAISupervisor;

// The race / battle mode objects are read directly: gTheGameManager.m_pRaceManager (Race Control.h)
// and m_pBattleManager (Battle Control.h).

// The camera code tests the active cheats: gTheGameManager.m_pSecondaryManager->m_pCheatDetector->m_active
// (Secondaries.h cSecondaryManager, Lego Cheats.h cLegoCheatDetector).

// The object at 0x5544b0 is cNetworkControl (Network Control.h; m_mode).

// 0x5544bc is cReverbAreaManager (cReverbArea.h); 0x43dc40 returns its area at a point (0 = none).
class cReverbAreaManager;

// The track object at 0x5544b8 (0x4b55c0 tests whether a point is blocked).
class cAIWorld {
public:
	inline int TestPosition(struct Vector* p_pos); // 0x4b55c0 = cKillSphereSupervisor's (AI System.h; defined in Lego Racer.h)
};


class cWeaponsManager;
// The weapons manager (Game Manager +0xac): the AI asks it which weapon a racer holds and sends it messages.
// UNSURE-NAME: invented helper name.
inline cWeaponsManager* GetWeaponsManager() { return gTheGameManager.pWeaponsManager; }
#include "Game Code/Weapons/Weapons Manager.h"


// The event names (0x576f50 ...) are Lego Object Messages.h's.

#endif // AICOMMON_H
