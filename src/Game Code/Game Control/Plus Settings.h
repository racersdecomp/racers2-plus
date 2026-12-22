#ifndef PLUSSETTINGS_H
#define PLUSSETTINGS_H

// PLUS: settings the original does not have, kept in plus.cfg in the user's folder (the save's format stays the game's).
namespace PlusSettings
{
const int c_maxUiOffset = 10;
int UiOffset(); // 0 - c_maxUiOffset: the race HUD comes in from the screen's edges by this many hundredths
void SetUiOffset(int p_offset);
} // namespace PlusSettings

#endif // PLUSSETTINGS_H
