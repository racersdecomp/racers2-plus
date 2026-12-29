// PLUS: the screen between a tour's races where points are spent on the car's stats and on cards (PLUS.md "Tour"). One
// screen for a tour alone, on a split screen and online; the menu that shows it only passes on which row was chosen.
#ifndef PLUS_TOUR_SHOP_H
#define PLUS_TOUR_SHOP_H

namespace TourShop
{
// The rows of the menu: the three stats (one under another), the three cards on offer (side by side), REROLL, DONE.
enum { c_cardRow = 3, c_newRow = 6, c_doneRow = 7, c_rows = 8 };
const int c_rerollCost = 1; // points

struct sShop {
	int* held; // by eTourCard
	int earned;
	unsigned int seed;
	int round;  // races done
	int player; // 0 to 7
	int races;  // in the tour
	const char* who;  // whose turn it is on a split screen, else ""
	const char* next; // the next race's world
	const char* sky;  // its weather and mirroring, "" for neither
	const char* done; // what leaving the shop is called
	int over;         // a race is behind it, which stays in sight
};

const char* Row(const sShop& p_shop, int p_row);
int Choose(const sShop& p_shop, int p_row); // 1: done
int Side(const sShop& p_shop, int p_row, int p_step); // left or right -> the row to select
// Up (-1) or down (1) -> the row to select, by where things are. p_count: the menu's rows, more than c_rows where it
// has one of its own after DONE.
int Vertical(int p_row, int p_step, int p_count);
int Back(const sShop& p_shop); // takes back the last stat bought here; 0: nothing to do
// The shoulder buttons (Q and E on a keyboard) go between the stats and the cards. Once a frame: -> the row to select.
int Bumper(int p_row);
void RowPlace(const sShop& p_shop, int p_row, float& p_x, float& p_y); // parts of the screen
void Draw(const sShop& p_shop, int p_selected);
void DrawCar(const int* p_held); // what the car has, in the lobby: between its car and driver
// A card's picture, in the box given, of the view given (an eOverlayCamera).
void DrawIcon(int p_card, float p_left, float p_top, float p_right, float p_bottom, unsigned int p_colour, int p_view);
unsigned int CardColour(int p_card);
// The cards held and what they do, in one column or two: for the pause menu.
void DrawHand(const int* p_held, float p_left, float p_top, float p_right, float p_bottom, int p_columns);
void Panel(float p_left, float p_top, float p_right, float p_bottom, int p_over); // the menu's kind of box; p_over a race
void Buy(const sShop& p_shop); // a choice of its own, for /netauto: a card if it can, then stats

// After a race, over the results: the shop of the tour started here, for whoever's turn it is, or of the one online.
int Due(); // online, and this player has not been in the shop for the next race
sShop Local();
void DrawMenu();
// The tour's standings after a race: everybody, the most points first.
struct sStanding {
	char name[48];
	int gained, total; // in this race, and in the tour
	int mine;
};
void DrawStandings(const sStanding* p_rows, int p_count, float p_top);
// A tour player's cards and what they do, in the box given. Nothing outside a tour.
void DrawCards(int p_player, float p_left, float p_top, float p_right, float p_bottom, int p_columns);
} // namespace TourShop

#endif
