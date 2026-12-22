#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Cinematics/CinematicDirector.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "Engine/Core/maths.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Core/Random.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Cinematics/CinematicOperator.h"

// Unit 0x45c230 - 0x45c490. Static initialisers in order: 2 pi (0x45c230/0x45c240), RS_PowerOptimumTime
// (0x45c250/0x45c260), RS_PowerDownInv (0x45c280/0x45c290), NoName (0x45c2b0/0x45c2c0),
// MF_IntoRunBlend (0x45c2d0/0x45c2e0), MF_FromBuilderAnimBlend (0x45c300/0x45c310). The destructor at 0x45c340
// (stores the abstract base's vtable 0x5324a0, deletes if bit 0 is set) is shared by both classes'
// vtables; the base class has pure virtuals in slots 1 to 5.

// FUNCTION: LEGORACERS2 0x45c330
cCinematicGameInterfaceLR2::cCinematicGameInterfaceLR2()
{
}

// Out of line and not annotated: the original's copy is folded into the shared function named in the comment
// (an inline body folds into a different shared group in our link).
// Slots 1 and 2: the shared empty function 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cCinematicGameInterfaceLR2::InitGameInterface()
{
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cCinematicGameInterfaceLR2::ShutdownGameInterface()
{
}

// FUNCTION: LEGORACERS2 0x45c360
int cCinematicGameInterfaceLR2::GetNumViewports()
{
	return gpRaceData->GameType == tGameTypeSplitScreen && NetLocalRacer() < 0 ? 2 : 1; // PLUS
}

// FUNCTION: LEGORACERS2 0x45c370
cCamera* cCinematicGameInterfaceLR2::GetViewportCamera(int p_slot)
{
	return gTheGameManager.pCameras[p_slot];
}

// Fill p_entries with one candidate shot per player: the player's car is the followed object, the
// priority comes from the AI object (at least 8 for the player the slot belongs to).
// FUNCTION: LEGORACERS2 0x45c380
int cCinematicGameInterfaceLR2::BuildShotList(int p_slot, int p_count, sCinematicShot* p_entries)
{
	float extra = (cRandom::GetRandomWrapper()->m_Float1.Next01()) * 3.0f;
	sCinematicShot* entry = p_entries;
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		cLegoRacer* player = (cLegoRacer*) gpRaceData->m_pRacer[i];
		entry[i] = cCinematicOperator::m_ClearShot;
		int priority = player->GetCinematicInterestRating();
		if ((NetLocalRacer() < 0 ? p_slot : NetLocalRacer()) == player->m_RacerID && priority < 8) { // PLUS
			priority = 8;
		}
		entry[i].m_pFollowTarget = player->GetCurrentMobile() ? player->GetCurrentMobile() : 0;
		entry[i].m_Priority = priority;
		entry[i].m_maxDuration = 7.5f;
		if (priority == 9) {
			entry[i].m_minDuration = 1.5f;
		}
		else {
			entry[i].m_minDuration = extra + 1.5f;
		}
	}

	return gpRaceData->NumberOfRacers;
}

// SYNTHETIC: LEGORACERS2 0x45c340
// cCinematicGameInterface::`scalar deleting destructor'
