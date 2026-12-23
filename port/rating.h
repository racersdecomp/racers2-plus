// PLUS: the players' ratings (PLUS.md "Rating"): Elo for a whole field, every pair of racers taken as one game. Each player's
// machine keeps only its own, in plus.cfg ("elo"). All compute from the numbers in the race's start, and only with + - * /, so
// that every build gets the same.
#ifndef PLUS_RATING_H
#define PLUS_RATING_H

namespace Rating
{
enum { c_start = 1000, c_min = 100, c_max = 3000, c_most = 32 /* what one race can change */, c_scale = 400 };

inline int Clamp(int p_rating)
{
	return p_rating < c_min ? (int) c_min : p_rating > c_max ? (int) c_max : p_rating;
}

// What p_a may expect against p_b: 0 to 1.
inline double Expected(int p_a, int p_b)
{
	double odds = 1.0; // 10 ^ (difference / 400)
	for (int k = p_a < p_b ? p_b - p_a : p_a - p_b; k > 0; k--) {
		odds *= 1.0057730630017383;
	}
	return p_a < p_b ? 1.0 / (1.0 + odds) : odds / (1.0 + odds);
}

// p_who's change. p_places: from 1, the lower the better; 0: does not count. The mean of his games, so that a full grid moves
// nobody further than a race of two.
inline int Change(const int* p_ratings, const int* p_places, int p_count, int p_who)
{
	double sum = 0.0;
	int games = 0;
	for (int i = 0; i < p_count; i++) {
		if (i == p_who || !p_places[i] || !p_places[p_who]) {
			continue;
		}
		double won = p_places[p_who] < p_places[i] ? 1.0 : p_places[p_who] > p_places[i] ? 0.0 : 0.5;
		sum += won - Expected(p_ratings[p_who], p_ratings[i]);
		games++;
	}
	if (!games) {
		return 0;
	}
	double change = c_most * sum / games;
	int whole = change < 0.0 ? -(int) (0.5 - change) : (int) (change + 0.5);
	return Clamp(p_ratings[p_who] + whole) - p_ratings[p_who];
}
} // namespace Rating

#endif
