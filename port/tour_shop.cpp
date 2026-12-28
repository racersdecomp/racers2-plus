// PLUS: tour_shop.h.
#include "port/tour_shop.h"

#include "Game Code/Front End/Menu.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Tour Control.h"
#include "port/netplay_screen.h"

#include <stdio.h>
#include <string.h>

namespace
{
using TourShop::sShop;

const float c_step = 0.3f, c_nameY = 0.27f;
float ColumnX(int p_column) { return 0.5f + c_step * (float) (p_column - 1); }

const unsigned int c_colours[tTourCardCount] = {0xff8c1c18u, 0xff55606cu, 0xff1c6c30u, // the stats
	0xff1c4c9cu, 0xff33281cu, 0xff1c7488u, 0xff94500cu, 0xff4c6418u, 0xff6c4434u, 0xff5c2c94u, 0xff2c7c54u, 0xff8c2430u,
	0xff74388cu, 0xffa0600cu, 0xff1c6c8cu, 0xff3c4c7cu, 0xff6c6018u, 0xff245c6cu, 0xff7a1c50u, 0xff7c3c14u, 0xffa02c10u};

// What the player is looking at; nothing of it matters to anybody else.
unsigned int s_seed;
int s_round = -1, s_player = -1;
int s_offering;                      // the three cards are up
int s_bought[32], s_numBought;       // stats bought on this visit, to take back
unsigned int s_rerollSeed[Tour::Players];
int s_rerollRound[Tour::Players];    // + 1: the race that the one new offer was asked before
int s_rerollCards[Tour::Players];    // the cards held then

void Look(const sShop& p_shop)
{
	if (p_shop.seed != s_seed || p_shop.round != s_round || p_shop.player != s_player) {
		s_seed = p_shop.seed;
		s_round = p_shop.round;
		s_player = p_shop.player;
		s_offering = s_numBought = 0;
	}
}

int Money(const sShop& p_shop) { return p_shop.earned - Tour::Spent(p_shop.held); }

int CardsHeld(const sShop& p_shop)
{
	int sum = 0;
	for (int i = Tour::Stats; i < tTourCardCount; i++) {
		sum += p_shop.held[i];
	}
	return sum;
}

int Rerolled(const sShop& p_shop)
{
	return s_rerollSeed[p_shop.player] == p_shop.seed && s_rerollRound[p_shop.player] == p_shop.round + 1;
}

void Offer(const sShop& p_shop, int* p_offered)
{
	const int again = Rerolled(p_shop) && s_rerollCards[p_shop.player] == CardsHeld(p_shop);
	Tour::Deal(p_shop.seed, p_shop.round, p_shop.player, again, p_shop.held, p_offered);
}

int CanBuyStat(const sShop& p_shop, int p_stat)
{
	return p_shop.held[p_stat] < Tour::CardMax(p_stat) && Money(p_shop) >= Tour::StatCost(p_shop.held[p_stat]);
}

void BuyStat(const sShop& p_shop, int p_stat)
{
	if (CanBuyStat(p_shop, p_stat)) {
		p_shop.held[p_stat]++;
		if (s_numBought < 32) {
			s_bought[s_numBought++] = p_stat;
		}
	}
}

// The cards held, each a chip of its colour, from p_top down: in rows of p_across.
void DrawHeld(const int* p_held, float p_top, int p_across, float p_height)
{
	int shown = 0, total = 0, i;
	for (i = Tour::Stats; i < tTourCardCount; i++) {
		total += p_held[i] > 0;
	}
	const int rows = (total + p_across - 1) / p_across;
	const float line = rows * 0.038f > p_height ? p_height / (float) rows : 0.038f;
	for (i = Tour::Stats; i < tTourCardCount; i++) {
		if (!p_held[i]) {
			continue;
		}
		const int left = total - shown / p_across * p_across; // in this row and those below
		const float x = 0.5f + 0.156f * ((float) (shown % p_across) - 0.5f * (float) ((left < p_across ? left : p_across) - 1));
		const float y = p_top + line * (float) (shown / p_across);
		char text[48];
		snprintf(text, sizeof(text), p_held[i] > 1 ? "%s X%d" : "%s", Tour::CardName(i), p_held[i]);
		Screen::Box(x - 0.074f, y, x + 0.074f, y + line - 0.004f, c_colours[i]);
		Screen::Text(text, x, y + 0.11f * line, line < 0.03f ? 0.22f : 0.27f, 0xffffffffu, Screen::eCentre, 0.14f);
		shown++;
	}
}

// A card or a stat: its box, name, two lines about it, a line below and a stud for each level.
void Panel(int p_column, int p_card, int p_held, int p_on, float p_bottom, const char* p_first, unsigned int p_firstColour,
	const char* p_second, const char* p_third, int p_next)
{
	const float x = ColumnX(p_column);
	if (p_on) {
		Screen::Box(x - 0.138f, 0.23f, x + 0.138f, p_bottom + 0.01f, 0xffffd820u);
	}
	Screen::Box(x - 0.13f, 0.24f, x + 0.13f, p_bottom, c_colours[p_card]);
	Screen::Box(x - 0.13f, 0.35f, x + 0.13f, p_bottom - 0.13f, 0x90000000u);
	Screen::Text(Tour::CardName(p_card), x, c_nameY, 0.55f, p_on ? 0xffffd820u : 0xffffffffu, Screen::eCentre, 0.23f);
	Screen::Text(p_first, x, 0.37f, 0.5f, p_firstColour, Screen::eCentre, 0.235f);
	Screen::Text(p_second, x, 0.435f, 0.38f, 0xffffffffu, Screen::eCentre, 0.235f);
	Screen::Text(p_third, x, p_bottom - 0.115f, 0.35f, 0xffffffffu, Screen::eCentre, 0.23f);
	const int most = Tour::CardMax(p_card);
	for (int k = 0; k < most; k++) {
		const float at = x + 0.036f * ((float) k - 0.5f * (float) (most - 1));
		Screen::Box(at - 0.013f, p_bottom - 0.05f, at + 0.013f, p_bottom - 0.018f,
			k < p_held ? 0xffffffffu : p_next && k == p_held ? 0xffffd820u : 0x50ffffffu);
	}
}

void Line(const char* p_text, float p_y, int p_on, int p_may)
{
	Screen::Text(p_text, 0.5f, p_y, 0.5f, !p_may ? (p_on ? 0xffa09040u : 0xff606060u) : p_on ? 0xffffd820u : 0xffffffffu,
		Screen::eCentre, 0.9f);
}
} // namespace

namespace TourShop
{
const char* Row(const sShop& p_shop, int p_row)
{
	Look(p_shop);
	static char s_text[c_rows][64];
	char* text = s_text[p_row];
	if (s_offering) {
		int offered[Tour::CardsOffered];
		Offer(p_shop, offered);
		snprintf(text, 64, "%s", p_row < Tour::CardsOffered ? (offered[p_row] < 0 ? "-" : Tour::CardName(offered[p_row]))
								 : p_row == Tour::CardsOffered ? (Rerolled(p_shop) ? "NEW CARDS (USED)" : "NEW CARDS")
															   : "BACK");
	}
	else if (p_row < Tour::Stats) {
		snprintf(text, 64, "%s", Tour::CardName(p_row));
	}
	else {
		snprintf(text, 64, p_row == Tour::Stats ? "BUY A CARD: %d POINTS" : "DONE", Tour::CardCost);
	}
	return text;
}

void RowPlace(const sShop& p_shop, int p_row, float& p_x, float& p_y)
{
	Look(p_shop);
	p_x = p_row < Tour::Stats ? ColumnX(p_row) : 0.5f;
	p_y = p_row < Tour::Stats ? c_nameY : s_offering ? (p_row == 3 ? 0.77f : 0.84f) : (p_row == 3 ? 0.68f : 0.77f);
}

int Choose(const sShop& p_shop, int p_row)
{
	Look(p_shop);
	if (s_offering) {
		if (p_row == Tour::CardsOffered) {
			if (!Rerolled(p_shop)) {
				s_rerollSeed[p_shop.player] = p_shop.seed;
				s_rerollRound[p_shop.player] = p_shop.round + 1;
				s_rerollCards[p_shop.player] = CardsHeld(p_shop);
			}
		}
		else if (p_row < Tour::CardsOffered) {
			int offered[Tour::CardsOffered];
			Offer(p_shop, offered);
			if (offered[p_row] >= 0 && Money(p_shop) >= Tour::CardCost) {
				p_shop.held[offered[p_row]]++;
				s_offering = 0;
			}
		}
		else {
			s_offering = 0;
		}
		return 0;
	}
	if (p_row < Tour::Stats) {
		BuyStat(p_shop, p_row);
	}
	else if (p_row == Tour::Stats) {
		s_offering = Money(p_shop) >= Tour::CardCost;
	}
	else {
		return 1;
	}
	return 0;
}

int Side(const sShop& p_shop, int p_row, int p_step)
{
	Look(p_shop);
	return p_row < Tour::CardsOffered ? (p_row + p_step + Tour::CardsOffered) % Tour::CardsOffered : p_row;
}

int Back(const sShop& p_shop)
{
	Look(p_shop);
	if (s_offering) {
		s_offering = 0;
		return 1;
	}
	if (s_numBought) {
		p_shop.held[s_bought[--s_numBought]]--;
		return 1;
	}
	return 0;
}

void DrawCar(const int* p_held)
{
	int any = 0;
	for (int i = 0; i < tTourCardCount; i++) {
		any |= p_held[i];
	}
	if (!any) {
		return;
	}
	// One under the other.
	Screen::Text("YOUR UPGRADES", 0.5f, 0.555f, 0.3f, 0xffc0c0c0u, Screen::eCentre);
	for (int i = 0; i < Tour::Stats; i++) {
		char text[32];
		snprintf(text, sizeof(text), "%s %d", Tour::CardName(i), p_held[i]);
		Screen::Text(text, 0.5f, 0.588f + 0.026f * (float) i, 0.27f, 0xffffffffu, Screen::eCentre, 0.14f);
	}
	DrawHeld(p_held, 0.672f, 1, 0.24f);
}

void Buy(const sShop& p_shop)
{
	Look(p_shop);
	if (Money(p_shop) >= Tour::CardCost) {
		s_offering = 1;
		Choose(p_shop, p_shop.player % Tour::CardsOffered);
		s_offering = 0;
	}
	for (int i = 0; i < 20; i++) {
		BuyStat(p_shop, (p_shop.player + i) % Tour::Stats);
	}
}

sShop Local()
{
	const int player = Tour::Shopper();
	sShop shop;
	shop.held = Tour::Held(player);
	shop.earned = Tour::Earned(player);
	shop.seed = Tour::Seed();
	shop.round = gpRaceData->CurrLeagueRace;
	shop.player = player;
	shop.races = gpRaceData->NumLeagueRaces;
	shop.who = !Tour::Couch() ? "" : player ? "PLAYER 2" : "PLAYER 1";
	shop.next = Tour::NextRaceName(gpRaceData->CurrLeagueRace);
	shop.standing = Tour::Standing(player);
	shop.points = Tour::RacePoints(player);
	shop.racers = Tour::Couch() ? 2 : Tour::Players;
	return shop;
}

void DrawMenu()
{
	cMenuManager* menu = gTheGameManager.pMenuManager;
	if (menu && menu->MenuDepth > 0 && menu->CurrMenuType == tMenuTourCard) { // the type stays on once the menu has gone
		Draw(Local(), menu->Selected(menu->MenuDepth));
	}
}

void Draw(const sShop& p_shop, int p_selected)
{
	Look(p_shop);
	const int money = Money(p_shop);
	char text[128], gain[Tour::StatLength], total[Tour::StatLength];
	Screen::Box(0.0f, 0.0f, 1.0f, 1.0f, 0xff0c1424u);
	snprintf(text, sizeof(text), "%s%sPOINTS TO SPEND: %d", p_shop.who, p_shop.who[0] ? "  -  " : "", money);
	Screen::Text(text, 0.5f, 0.035f, 0.8f, 0xffffd820u, Screen::eCentre, 0.96f);
	snprintf(text, sizeof(text), "NEXT: RACE %d OF %d, %s%s", p_shop.round + 1, p_shop.races, p_shop.next,
		p_shop.round + 1 == p_shop.races ? " - IT DECIDES THE TOUR" : "");
	Screen::Text(text, 0.5f, 0.11f, 0.38f, 0xffc0c0c0u, Screen::eCentre, 0.96f);
	snprintf(text, sizeof(text), "TOUR STANDING: %d OF %d, WITH %d", p_shop.standing, p_shop.racers, p_shop.points);
	Screen::Text(text, 0.5f, 0.16f, 0.38f, 0xffc0c0c0u, Screen::eCentre, 0.96f);
	if (s_offering) {
		int offered[Tour::CardsOffered];
		Offer(p_shop, offered);
		for (int i = 0; i < Tour::CardsOffered; i++) {
			const int card = offered[i];
			if (card < 0) {
				continue;
			}
			const int held = p_shop.held[card];
			Tour::CardStats(card, held, gain, total);
			snprintf(text, sizeof(text), "LEVEL %d OF %d", held + 1, Tour::CardMax(card));
			Panel(i, card, held, p_selected == i, 0.72f, gain, 0xff80ff80u, total, text, 1);
		}
		Line(Rerolled(p_shop) ? "NEW CARDS (USED)" : "NEW CARDS", 0.77f, p_selected == 3, !Rerolled(p_shop));
		Line("BACK", 0.84f, p_selected == 4, 1);
		return;
	}
	for (int i = 0; i < Tour::Stats; i++) {
		const int held = p_shop.held[i], full = held >= Tour::CardMax(i);
		Tour::CardStats(i, held, gain, total);
		if (!full) {
			snprintf(total, sizeof(total), Tour::StatCost(held) > 1 ? "COSTS %d POINTS" : "COSTS %d POINT", Tour::StatCost(held));
		}
		snprintf(text, sizeof(text), full ? "FULL" : "LEVEL %d OF %d", held, Tour::CardMax(i));
		Panel(i, i, held, p_selected == i, 0.62f, gain, CanBuyStat(p_shop, i) ? 0xff80ff80u : 0xff808080u, full ? "" : total,
			text, CanBuyStat(p_shop, i));
	}
	snprintf(text, sizeof(text), "BUY A CARD: %d POINTS", Tour::CardCost);
	Line(text, 0.68f, p_selected == 3, money >= Tour::CardCost);
	Line("DONE", 0.77f, p_selected == 4, 1);
	DrawHeld(p_shop.held, 0.845f, 6, 0.08f);
}
} // namespace TourShop
