// PLUS: the names above the other players' cars. Drawing only: called once for each view, before what lies over the race, so the HUD covers
// them. It changes nothing of the game's, draws no random numbers, and this unit's own data is outside netplay's snapshots.
#ifndef PLUS_NAME_TAGS_H
#define PLUS_NAME_TAGS_H

namespace NameTags
{
int On(); // the player's choice; on until he turns them off
void Set(int p_on);
void Draw(); // the view of gpCurrentCamera, from the overlay manager
// Beside the view's weapon ring, a smaller one for the oil and ice cards: red after a drop, draining until the next
// can be made; then the button for it.
void DrawDrop();
void DrawCards(); // a tour's cards along the bottom of each view, lit while they work
void HideCards(int p_hide); // while the pause page of an online race is up, which has them itself
} // namespace NameTags

class cCamera;

// Before a race: the camera goes once round the track, with the race's name and conditions over it. It runs in the start
// lights' flyover state (Race Start.cpp); in a game that is not online the accelerator cuts it short.
class cStartOfRace;
namespace Flyover
{
cStartOfRace* Flying();      // the start it is running in, or 0
float Seconds();             // 0: this race has none
int Camera(cCamera* p_camera); // puts the camera where it is now; 0: the flyover is not on
void DrawTitle();            // over the view of gpCurrentCamera
} // namespace Flyover

#endif
