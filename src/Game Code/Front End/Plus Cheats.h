#ifndef PLUSCHEATS_H
#define PLUSCHEATS_H

#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Game Objects/Character Info.h"

class cLegoMiniFig;

// PLUS: the cheats as the player's own settings (PLUS.md "Cheats"): the five lasting ones are kept in plus.cfg, whether the CHEATS
// page or the original's button code changed them. cLegoCheatDetector::m_CheatsActivated stays what the game asks. Under
// "/stretch" all is as in the original: nothing kept, everything off at the start.
namespace PlusCheats
{
int On(eLegoCheats p_cheat);               // the player's choice; the wide angle camera is on until he turns it off
void Set(eLegoCheats p_cheat, int p_on);   // kept, and in the running game at once
void Keep(unsigned int p_activated);       // a button code has changed the mask
unsigned int Chosen();                     // the mask of the lasting ones
unsigned int Online();                     // of these, what a race of netplay leaves on: they change this player's view only
void Restore();                            // the running game's mask from the choice, after a race of netplay

// The alien: the driver's looks, not his car. It is put on where a driver is shown or built, never into the racers' data, which
// a new adventure takes its driver from.
const sCharacterInfo& AlienCharacter();
void TakeLook();             // when a world is loaded: who is an alien in it
int Alien(int p_racer);      // in the loaded world
int AlienInMenus();
// The front end's figure is a human one, with other bones and another body: a second one for the alien.
void MakeFigure();
void DropFigure();
void HideFigure();
cLegoMiniFig* Figure(); // 0: none
} // namespace PlusCheats

#endif // PLUSCHEATS_H
