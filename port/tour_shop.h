// PLUS: the screen between a tour's races where points are spent on the car's stats and on cards (PLUS.md "Tour"). One
// screen for a tour alone, on a split screen and online; the menu that shows it only passes on which row was chosen.
#ifndef PLUS_TOUR_SHOP_H
#define PLUS_TOUR_SHOP_H

namespace TourShop
{
// The rows of the menu: the three stats (side by side), then two more. While a card is picked: the three cards, NEW
// CARDS and BACK.
enum { c_rows = 5 };

struct sShop {
	int* held; // by eTourCard
	int earned;
	unsigned int seed;
	int round;  // races done
	int player; // 0 to 7
	int races;  // in the tour
	const char* who;  // whose turn it is on a split screen, else ""
	const char* next; // the next race's world
	int standing, points, racers;
};

const char* Row(const sShop& p_shop, int p_row);
int Choose(const sShop& p_shop, int p_row); // 1: done
int Side(const sShop& p_shop, int p_row, int p_step); // left or right -> the row to select
int Back(const sShop& p_shop); // leaves the cards, or takes back the last stat bought here; 0: nothing to do
void RowPlace(const sShop& p_shop, int p_row, float& p_x, float& p_y); // parts of the screen
void Draw(const sShop& p_shop, int p_selected);
void DrawCar(const int* p_held); // what the car has, in the lobby: between its car and driver
void Buy(const sShop& p_shop); // a choice of its own, for /netauto: a card if it can, then stats

// The tour that was started here (not netplay): its shop for whoever's turn it is, and the page over the menu.
sShop Local();
void DrawMenu();
} // namespace TourShop

#endif
