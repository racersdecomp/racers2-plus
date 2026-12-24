// touch.h.
#include "port/touch.h"

#include "Engine/Core/Net Play.h"
#include "Engine/Core/Timing.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Objects/Pause.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Battle Control.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "platform/Platform.h"
#include "port/input.h"
#include "port/lobby.h"

namespace
{
int s_shown;
int s_pause, s_pauseHeld;
unsigned int s_pausedAt;
float s_climb;
unsigned int s_letter; // held on the code's or the name's page

// Whoever drives needs the pedals; a menu, a dialogue, the results: arrows, confirm and back.
Platform::eTouchSet Wanted()
{
	const cSecondaryManager* menus = gTheGameManager.pSecondaryManager;
	if (!menus) {
		return Platform::eTouch_Nothing;
	}
	int driving = menus->SecState == tSSSleep && !gPauseMode.m_Paused && !cEventList::m_bAnyScriptActive;
	switch (gTheGameManager.GetGameState()) {
	case tGSSecondaries:
		return Lobby::Naming()                   ? Platform::eTouch_Name
			   : Lobby::Typing()                 ? Platform::eTouch_Code
			   : menus->SecState == tSSCarBuilder ? Platform::eTouch_Builder
												  : Platform::eTouch_Menu;
	case tGSRace: {
		const cRaceManager* race = gTheGameManager.pRaceManager;
		if (!driving || !race || race->m_IsReplay || race->m_State > tRaceManagerStateRacing || gpRaceData->RaceType == tRaceTypeDemo) {
			return Platform::eTouch_Menu;
		}
		// The oil and ice cards are dropped with the talk button.
		for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
			const char* name;
			float wait;
			if (gpRaceData->m_pRacer[i] && Tour::DropState(gpRaceData->m_pRacer[i], name, wait)) {
				return Platform::eTouch_Explore;
			}
		}
		return Platform::eTouch_Drive;
	}
	case tGSBattle:
	case tGSBonus:
		return driving ? Platform::eTouch_Drive : Platform::eTouch_Menu;
	case tGSFoyer:
		return driving ? Platform::eTouch_Explore : Platform::eTouch_Menu;
	default:
		return Platform::eTouch_Nothing; // a world is loaded
	}
}
} // namespace

namespace Touch
{
int Shown()
{
	return s_shown;
}

void Apply(cController* p_controller)
{
	int driver = p_controller->m_PlusUser == Input::eUser_Player1; // netplay's own record too
	if (!driver && p_controller->m_PlusUser != Input::eUser_MenuKeys) {
		return;
	}
	Platform::sTouch touch;
	Platform::eTouchSet set = Wanted();
	int any = Platform::ReadTouch(set, &touch);
	s_shown = touch.m_Shown;
	if (set == Platform::eTouch_Code || set == Platform::eTouch_Name) {
		if (touch.m_Race != s_letter && touch.m_Race) {
			Lobby::Typed(touch.m_Race);
		}
		s_letter = touch.m_Race;
		touch.m_Race = 0;
	}
	if (driver) {
		s_climb = 0.0f;
	}
	if (!any) {
		return;
	}
	cControlData& data = p_controller->CurrentData;
	int i;
	if (driver) {
		s_climb = -(float) touch.m_Down;
		if (touch.m_Steer != 0.0f) {
			data.SetAxis(0, touch.m_Steer);
		}
		// Not pause (9): Pause() below. Online nothing pauses, but who watches leaves with it.
		int buttons = gpNetplay && gpNetplay->Active() ? 10 : 9;
		for (i = 0; i < buttons; i++) {
			if (touch.m_Race >> i & 1) {
				data.SetButton(i, 1.0f);
			}
		}
		return;
	}
	if (touch.m_Across) {
		data.SetAxis(0, (float) touch.m_Across);
	}
	if (touch.m_Down) {
		data.SetAxis(1, (float) touch.m_Down);
	}
	int pause = touch.m_Menu >> 6 & 1;
	if (pause && !s_pauseHeld) {
		s_pausedAt = gpTimer()->GetTimeInMilliSeconds();
		s_pause = 1;
	}
	s_pauseHeld = pause;
	for (i = 0; i < 6; i++) {
		if (touch.m_Menu >> i & 1) {
			data.SetButton(i, 1.0f);
		}
	}
}

float Climb()
{
	return s_climb;
}

int Pause()
{
	int now = s_pause && gpTimer()->GetTimeInMilliSeconds() - s_pausedAt < 2000;
	s_pause = 0;
	return now;
}
} // namespace Touch
