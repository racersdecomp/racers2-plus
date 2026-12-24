// PLUS: the player's profile for playing online: name, driver and car, as text (PLUS.md "The profile"). It is a file of its own, profile.cfg beside
// plus.cfg, and never a part of a save. Here is only the text: what the numbers in it mean, and whether they are a driver and a car at all, is
// for port/lobby.cpp to say. port/platform_test.cpp tests this.
//
//   racer 1                       the format
//   name TURBO FOX
//   driver HEAD FACE TORSO LEGS MALE
//   car WORLD WORDS               its bricks, all of an sBrickCreationWrapper, in hexadecimal; the world whose cars it stands with
//   vehicle SEA PLANE             in place of "car": a PLUS vehicle, by its title
#ifndef PLUS_PROFILE_H
#define PLUS_PROFILE_H

#include "port/player_name.h"

#include <stdio.h>
#include <string.h>

namespace Profile
{
enum { c_words = 189, c_textSize = 4096, c_titleSize = 32 };
enum eRead {
	eRead_Good,
	eRead_Partly, // a part is missing or is not what it should be; the others are there
	eRead_Unknown // not a profile, or a later version's
};

struct sProfile {
	char name[PlayerName::c_size]; // "" for none
	int hasDriver, driver[5];      // head, face, torso, legs, male
	int hasCar, world;
	unsigned int car[c_words];
	char vehicle[c_titleSize];     // "" for none
};

// Up to eight digits; 0: there is none, or something else follows.
inline int Hex(const char*& p_from, unsigned int& p_value)
{
	int digits = 0;
	for (p_value = 0; digits < 9; p_from++, digits++) {
		char c = *p_from;
		int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
		if (digit < 0) {
			break;
		}
		p_value = p_value << 4 | (unsigned int) digit;
	}
	return digits > 0 && digits < 9 && (*p_from == ' ' || !*p_from);
}

// -> its length
inline int Write(const sProfile& p_from, char (&p_text)[c_textSize])
{
	int at = snprintf(p_text, sizeof(p_text), "racer 1\n");
	if (p_from.name[0]) {
		at += snprintf(p_text + at, sizeof(p_text) - at, "name %.*s\n", (int) PlayerName::c_length, p_from.name);
	}
	if (p_from.hasDriver) {
		const int* d = p_from.driver;
		at += snprintf(p_text + at, sizeof(p_text) - at, "driver %d %d %d %d %d\n", d[0], d[1], d[2], d[3], d[4]);
	}
	if (p_from.vehicle[0]) {
		at += snprintf(p_text + at, sizeof(p_text) - at, "vehicle %s\n", p_from.vehicle);
	}
	else if (p_from.hasCar) {
		at += snprintf(p_text + at, sizeof(p_text) - at, "car %d", p_from.world);
		for (int i = 0; i < c_words; i++) { // at most 9 letters each: there is room for all
			at += snprintf(p_text + at, sizeof(p_text) - at, " %x", p_from.car[i]);
		}
		at += snprintf(p_text + at, sizeof(p_text) - at, "\n");
	}
	return at;
}

// p_text ends with a zero, and is changed. What is not there or is no good is left out: each part by itself.
inline eRead Read(sProfile& p_to, char* p_text)
{
	memset(&p_to, 0, sizeof(p_to));
	int lines = 0, bad = 0;
	for (char* next = p_text; *next; lines++) {
		char* line = next;
		next += strcspn(next, "\r\n");
		while (*next == '\r' || *next == '\n') {
			*next++ = 0;
		}
		if (!lines) {
			if (strcmp(line, "racer 1")) {
				return eRead_Unknown;
			}
		}
		else if (!strncmp(line, "name ", 5)) {
			PlayerName::Clean(p_to.name, line + 5, (int) strlen(line + 5));
			bad |= strcmp(p_to.name, line + 5) != 0; // somebody has written it by hand: it is taken, as far as it goes
		}
		else if (!strncmp(line, "driver ", 7)) {
			int* d = p_to.driver;
			char more;
			p_to.hasDriver = sscanf(line + 7, "%d %d %d %d %d%c", &d[0], &d[1], &d[2], &d[3], &d[4], &more) == 5;
		}
		else if (!strncmp(line, "vehicle ", 8) && strlen(line + 8) < sizeof(p_to.vehicle)) {
			strcpy(p_to.vehicle, line + 8);
		}
		else if (!strncmp(line, "car ", 4) && line[4] >= '0' && line[4] <= '4') {
			const char* from = line + 5;
			int i = 0;
			while (i < c_words && *from == ' ' && Hex(++from, p_to.car[i])) {
				i++;
			}
			p_to.hasCar = i == c_words && !*from;
			p_to.world = line[4] - '0';
		}
		else {
			bad = 1;
		}
	}
	return !lines ? eRead_Unknown : bad || !p_to.name[0] || !p_to.hasDriver || p_to.hasCar == (p_to.vehicle[0] != 0) ? eRead_Partly : eRead_Good;
}
} // namespace Profile

#endif
