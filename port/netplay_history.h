// PLUS: the controls of a whole netplay race, for who comes in while it runs (NETWORKING.md "Spectators"): a race follows from its
// start and the controls of every tick, so this is all that has to be sent. Not the game's memory: that holds addresses and is
// laid out differently in each build. Nothing here is rolled back; only ticks that are final come in.
#ifndef NETPLAY_HISTORY_H
#define NETPLAY_HISTORY_H

#include "netplay_room.h"

namespace History
{
enum { c_hashes = 4, c_maxTicks = 200000 }; // almost two hours

void Begin(unsigned int p_race, int p_racers); // race 0: there is none
unsigned int Race();
int Ticks(); // how many are here, from the race's first in lockstep
void Add(const unsigned int* p_controls, const unsigned short* p_hash); // the next one, by racer
const unsigned int* Controls(int p_tick);
const unsigned short* Hash(int p_tick); // 0: not known

// Ticks p_from to p_to (not itself) as far as they fit; -> how many. The receiver has all before p_from.
int Write(Room::cOut& p_out, int p_from, int p_to);
// What Write wrote. Takes the ticks that are not here yet. 0: nonsense, or there is a gap before it; nothing is taken then.
int Read(Room::cIn& p_in, int p_from, int p_count);
int Bytes(); // all that Read has taken
} // namespace History

#endif
