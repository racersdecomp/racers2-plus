// PLUS: netplay_history.h.
//
// The code of a datagram: the hash of its last tick, then again and again how many ticks changed nothing (seven bits a byte,
// the low ones first), and a tick that did: a bit for each racer, and for each of those a bit for each byte of his controls
// that is another one now, and these bytes. Keys change a few times a second, so most ticks cost nothing.
#include "netplay_history.h"

#include <stdlib.h>
#include <string.h>

namespace History
{
namespace
{
struct sTick {
	unsigned int controls[Room::c_players];
	unsigned short hash[c_hashes];
	int hashed;
};

sTick* s_ticks;
int s_count, s_room, s_racers, s_bytes;
unsigned int s_race;

sTick* Next()
{
	if (s_count >= c_maxTicks) {
		return 0;
	}
	if (s_count == s_room) {
		int room = s_room ? s_room * 2 : 4096;
		sTick* ticks = (sTick*) realloc(s_ticks, room * sizeof(sTick)); // the system's, not the game's heap
		if (!ticks) {
			return 0;
		}
		s_ticks = ticks;
		s_room = room;
	}
	memset(&s_ticks[s_count], 0, sizeof(sTick));
	return &s_ticks[s_count++];
}

int Number(unsigned char* p_to, unsigned int p_value)
{
	int size = 0;
	while (p_value > 127) {
		p_to[size++] = (unsigned char) (p_value | 128);
		p_value >>= 7;
	}
	p_to[size++] = (unsigned char) p_value;
	return size;
}
} // namespace

void Begin(unsigned int p_race, int p_racers)
{
	s_race = p_race;
	s_racers = p_racers;
	s_count = s_bytes = 0;
}

unsigned int Race() { return s_race; }
int Ticks() { return s_count; }
int Bytes() { return s_bytes; }
const unsigned int* Controls(int p_tick) { return s_ticks[p_tick].controls; }
const unsigned short* Hash(int p_tick) { return s_ticks[p_tick].hashed ? s_ticks[p_tick].hash : 0; }

void Add(const unsigned int* p_controls, const unsigned short* p_hash)
{
	sTick* tick = s_race ? Next() : 0;
	if (tick) {
		memcpy(tick->controls, p_controls, s_racers * sizeof(unsigned int));
		memcpy(tick->hash, p_hash, sizeof(tick->hash));
		tick->hashed = 1;
	}
}

int Write(Room::cOut& p_out, int p_from, int p_to)
{
	unsigned char code[Net::c_maxSize];
	static const unsigned int c_nothing[Room::c_players] = {0};
	const int space = Net::c_maxSize - p_out.size - c_hashes * 2;
	int size = 0, still = 0, at;
	for (at = p_from; at < p_to; at++) {
		const unsigned int* now = s_ticks[at].controls;
		const unsigned int* before = at ? s_ticks[at - 1].controls : c_nothing;
		unsigned char change[4 + 1 + Room::c_players * 5];
		int racers = 0, length = Number(change, still), mask = length++;
		for (int i = 0; i < s_racers; i++) {
			unsigned int other = now[i] ^ before[i];
			if (!other) {
				continue;
			}
			racers |= 1 << i;
			int which = length++;
			change[which] = 0;
			for (int k = 0; k < 4; k++) {
				if (other >> k * 8 & 0xff) {
					change[which] |= 1 << k;
					change[length++] = (unsigned char) (now[i] >> k * 8);
				}
			}
		}
		if (!racers) {
			still++;
			continue;
		}
		if (size + length > space) {
			break;
		}
		change[mask] = (unsigned char) racers;
		memcpy(code + size, change, length);
		size += length;
		still = 0;
	}
	const sTick* last = at > p_from ? &s_ticks[at - 1] : 0;
	for (int h = 0; h < c_hashes; h++) {
		p_out.Short(last ? last->hash[h] : 0);
	}
	p_out.Bytes(code, size);
	return at - p_from;
}

static int Decode(Room::cIn& p_in, int p_from, int p_count)
{
	unsigned int controls[Room::c_players] = {0};
	unsigned short hash[c_hashes];
	if (!s_race || p_from < 0 || p_from > s_count || p_count < 0 || p_count > c_maxTicks) {
		return 0;
	}
	if (p_from) {
		memcpy(controls, s_ticks[p_from - 1].controls, sizeof(controls));
	}
	int length = p_in.left;
	for (int h = 0; h < c_hashes; h++) {
		hash[h] = (unsigned short) p_in.Short();
	}
	int at = p_from, end = p_from + p_count;
	while (at < end && !p_in.bad) {
		int still = end - at; // nothing more: the rest is as it was
		if (p_in.left) {
			unsigned int value = 0;
			int shift = 0, byte;
			do {
				byte = p_in.Byte();
				value |= (unsigned int) (byte & 127) << shift;
				shift += 7;
			} while (byte & 128 && shift < 28);
			if (value >= (unsigned int) (end - at)) {
				return 0;
			}
			still = (int) value;
		}
		for (; still > 0; still--, at++) {
			if (at >= s_count) {
				sTick* tick = Next();
				if (!tick) {
					return 0;
				}
				memcpy(tick->controls, controls, sizeof(controls));
			}
		}
		if (at == end) {
			break;
		}
		int racers = p_in.Byte();
		if (racers >> s_racers) {
			return 0;
		}
		for (int i = 0; i < s_racers; i++) {
			int which = racers >> i & 1 ? p_in.Byte() : 0;
			for (int k = 0; k < 4; k++) {
				if (which >> k & 1) {
					controls[i] = (controls[i] & ~(0xffu << k * 8)) | (unsigned int) p_in.Byte() << k * 8;
				}
			}
		}
		if (p_in.bad) {
			return 0;
		}
		if (at >= s_count) {
			sTick* tick = Next();
			if (!tick) {
				return 0;
			}
			memcpy(tick->controls, controls, sizeof(controls));
		}
		at++;
	}
	if (!p_in.Done()) {
		return 0;
	}
	if (p_count && end == s_count) {
		memcpy(s_ticks[end - 1].hash, hash, sizeof(hash));
		s_ticks[end - 1].hashed = hash[0] || hash[1] || hash[2] || hash[3];
	}
	s_bytes += length;
	return 1;
}

int Read(Room::cIn& p_in, int p_from, int p_count)
{
	int had = s_count;
	if (Decode(p_in, p_from, p_count)) {
		return 1;
	}
	s_count = had; // all of it or nothing
	return 0;
}
} // namespace History
