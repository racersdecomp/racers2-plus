// PLUS: the names above the other players' cars. Drawing only: called once for each view, before what lies over the race, so the HUD covers
// them. It changes nothing of the game's, draws no random numbers, and this unit's own data is outside netplay's snapshots.
#ifndef PLUS_NAME_TAGS_H
#define PLUS_NAME_TAGS_H

namespace NameTags
{
int On(); // the player's choice; on until he turns them off
void Set(int p_on);
void Draw(); // the view of gpCurrentCamera, from the overlay manager
} // namespace NameTags

#endif
