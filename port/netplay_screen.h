// PLUS: what netplay shows over the game: messages, the countdown after the winner, the emotes and their wheel. Drawn after
// everything else from texts of its own, so that a rollback has nothing to put back.
#ifndef NETPLAY_SCREEN_H
#define NETPLAY_SCREEN_H

namespace Screen
{
enum { c_emotes = 8 };
enum eAlign { eLeft, eCentre, eRight };

void Message(const char* p_text, unsigned int p_ms); // 0 ms: until the next; an empty text takes it away
void Countdown(int p_seconds);                       // -1: none
void ShowEmote(int p_slot, int p_emote);
// Keyboard: F1 to F8 say it, T shows the wheel. Pad: the right stick opens it and picks, letting go says it. -> the emote or -1
int UpdateWheel(unsigned int p_now, int p_mayOpen);
void Draw(int p_lobby); // from the overlay manager

void Copy(const char* p_text); // to the system's clipboard
int Copied();                 // 1: it is there, -1: it was refused, 0: not known yet

void Text(const char* p_text, float p_x, float p_y, float p_scale, unsigned int p_colour, eAlign p_align);
void Box(float p_left, float p_top, float p_right, float p_bottom, unsigned int p_colour);
} // namespace Screen

#endif
