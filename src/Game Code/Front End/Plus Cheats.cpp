// PLUS: Plus Cheats.h.

#include "Game Code/Front End/Plus Cheats.h"

#include "Engine/Core/Net Play.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Game Objects/Minifigs.h"

namespace PlusCheats
{
namespace
{

const struct {
	eLegoCheats cheat;
	PlusSettings::eSetting setting;
	int standard; // until the player chooses
} c_lasting[] = {
	{tLegoCheatBeMartian, PlusSettings::eAlien, 0},
	{tLegoCheatTopDown, PlusSettings::eTopDown, 0},
	{tLegoCheatMirrorMode, PlusSettings::eMirror, 0},
	{tLegoCheatWideAngleCam, PlusSettings::eWideAngle, 1},
	{tLegoCheatSuperSpeed, PlusSettings::eSuperSpeed, 0},
};
enum { c_count = sizeof(c_lasting) / sizeof(c_lasting[0]) };

int s_alien[8];
cLegoMiniFig* s_figure;

} // namespace

unsigned int Chosen()
{
	unsigned int mask = 0;
	for (int i = 0; i < c_count && !PlusSettings::Original(); i++) {
		int value = PlusSettings::Get(c_lasting[i].setting);
		if (value == PlusSettings::c_unset ? c_lasting[i].standard : value) {
			mask |= 1u << c_lasting[i].cheat;
		}
	}
	return mask;
}

int On(eLegoCheats p_cheat)
{
	return Chosen() >> p_cheat & 1;
}

void Keep(unsigned int p_activated)
{
	unsigned int changed = p_activated ^ Chosen();
	for (int i = 0; i < c_count; i++) {
		if (changed >> c_lasting[i].cheat & 1) {
			PlusSettings::Set(c_lasting[i].setting, p_activated >> c_lasting[i].cheat & 1);
		}
	}
}

void Set(eLegoCheats p_cheat, int p_on)
{
	unsigned int& activated = gTheGameManager.pSecondaryManager->m_pCheatDetector->m_CheatsActivated;
	activated = p_on ? activated | 1u << p_cheat : activated & ~(1u << p_cheat);
	Keep(activated);
}

// Super speed is a better car, and the mirrored world turns the steering of all racers round inside the tick. An alien is a part of
// what each player tells the others (port/lobby.h).
unsigned int Online()
{
	return Chosen() & (1u << tLegoCheatWideAngleCam | 1u << tLegoCheatTopDown);
}

void Restore()
{
	if (!PlusSettings::Original() && gTheGameManager.pSecondaryManager && gTheGameManager.pSecondaryManager->m_pCheatDetector) {
		gTheGameManager.pSecondaryManager->m_pCheatDetector->m_CheatsActivated = Chosen();
	}
}

const sCharacterInfo& AlienCharacter()
{
	static sCharacterInfo s_character;
	gTheGameManager.pBodypartManager->GetCharacterInfo((char*) "cassiopeia", s_character); // whom the original's cheat takes
	return s_character;
}

void TakeLook()
{
	int on = !NetRacers() && On(tLegoCheatBeMartian);
	for (int i = 0; i < 8; i++) {
		int control = gpRaceData->RacerData[i].ControlType;
		s_alien[i] = on && i < gpRaceData->NumberOfRacers && (control == tRacerControlHuman || control == tRacerControlCopy);
	}
}

int Alien(int p_racer)
{
	return p_racer >= 0 && p_racer < 8 && s_alien[p_racer];
}

int AlienInMenus()
{
	return s_figure && On(tLegoCheatBeMartian);
}

void MakeFigure()
{
	if (PlusSettings::Original() || s_figure) {
		return;
	}
	const sCharacterInfo& alien = AlienCharacter();
	sInitLegoMiniFig figure(0, tMiniFigModeNoAnimation, alien.HeadID, alien.TorsoID, 0, NoName);
	figure.m_FaceID = alien.FaceID;
	s_figure = new cLegoMiniFig(figure);
	s_figure->InitialiseObject();
}

void DropFigure()
{
	if (s_figure) {
		s_figure->ShutDownObject();
		delete s_figure;
		s_figure = 0;
	}
}

void HideFigure()
{
	if (s_figure) {
		s_figure->ChangeMiniFigMode(tMiniFigModeNoAnimation);
		s_figure->m_pBody->HeadOverride(0);
	}
}

cLegoMiniFig* Figure()
{
	return s_figure;
}

} // namespace PlusCheats
