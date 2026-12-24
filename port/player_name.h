// PLUS: the names that players type for online play: what is let through, and how one is shown. Whatever comes from another player goes through
// Clean first. Names travel between the players only, in a player's car and driver (port/lobby.h), never to the room service. port/platform_test.cpp
// tests this.
#ifndef PLUS_PLAYER_NAME_H
#define PLUS_PLAYER_NAME_H

#include <stdio.h>
#include <string.h>

namespace PlayerName
{
// As it is kept and sent: letters, zeros behind them, all of the array. As it is shown it may have the player's number too.
enum { c_length = 14, c_size = 16, c_shownSize = 24 };

// The letter as names have it, 0 for one they have not. p_letter: Latin-1, which is also how Unicode begins.
inline unsigned int Letter(unsigned int p_letter)
{
	if ((p_letter >= 'a' && p_letter <= 'z') || (p_letter >= 0xe0 && p_letter <= 0xfe && p_letter != 0xf7)) {
		p_letter -= 0x20;
	}
	if ((p_letter >= 'A' && p_letter <= 'Z') || (p_letter >= '0' && p_letter <= '9')) {
		return p_letter;
	}
	// What else both of the game's fonts have (Font.cpp): one that is not there would be read from behind the font's table. No '~', with
	// which the game's codes for signs begin, no '%' and '\\', and no '#', which Shown puts before a number.
	const char* const others = " -.'!?\xc0\xc1\xc2\xc4\xc5\xc6\xc7\xc8\xc9\xca\xcb\xcc\xcd\xce\xcf\xd1\xd2\xd3\xd4\xd6\xd8\xd9\xda\xdb\xdc\xdf";
	return p_letter && p_letter < 0x100 && strchr(others, (int) p_letter) ? p_letter : 0;
}

// p_from, at most p_size letters or up to a zero -> p_to, which may be the same place. All that Letter does not know is left out. "" if no
// letter or number is left.
inline void Clean(char (&p_to)[c_size], const char* p_from, int p_size)
{
	char name[c_size] = "";
	int length = 0, any = 0;
	for (int i = 0; i < p_size && p_from[i] && length < c_length; i++) {
		unsigned int letter = Letter((unsigned char) p_from[i]);
		if (letter && (letter != ' ' || (length && name[length - 1] != ' '))) {
			name[length++] = (char) letter;
			any |= letter >= '0' && letter != '?';
		}
	}
	if (length && name[length - 1] == ' ') {
		name[length - 1] = 0;
	}
	memset(p_to, 0, sizeof(p_to));
	if (any) {
		memcpy(p_to, name, sizeof(p_to));
	}
}

// "PLAYER 2" for who has none.
inline void Plain(char (&p_to)[c_shownSize], const char* p_name, int p_number)
{
	if (p_name[0]) {
		snprintf(p_to, sizeof(p_to), "%.*s", (int) c_length, p_name);
	}
	else {
		snprintf(p_to, sizeof(p_to), "PLAYER %d", p_number);
	}
}

// Of p_count players' names, 0 for nobody, the one of player p_index as it is shown: of those with the same one each has his number behind it.
inline void Shown(char (&p_to)[c_shownSize], const char* const* p_names, const int* p_numbers, int p_count, int p_index)
{
	Plain(p_to, p_names[p_index], p_numbers[p_index]);
	int twins = 0;
	for (int i = 0; i < p_count; i++) {
		if (i != p_index && p_names[i]) {
			char other[c_shownSize];
			Plain(other, p_names[i], p_numbers[i]);
			twins += !strcmp(other, p_to);
		}
	}
	if (twins) {
		int length = (int) strlen(p_to);
		snprintf(p_to + length, sizeof(p_to) - length, " #%d", p_numbers[p_index]);
	}
}
} // namespace PlayerName

#endif
