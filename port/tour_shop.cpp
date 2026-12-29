// PLUS: tour_shop.h.
#include "port/tour_shop.h"

#include "Game Code/Front End/Menu.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Tour Control.h"
#include "Engine/Core/Net Play.h"
#include "Engine/Render/Camera.h"
#include "Engine/Objects/Pause.h"
#include "port/lobby.h"
#include "port/netplay_screen.h"

#include "Engine/Render/Overlay.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Render/Texture Blend.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "platform/Platform.h"

#include <stdio.h>
#include <string.h>

namespace
{
using TourShop::sShop;

// Parts of the screen: the stats in a column on the left, the cards beside them.
const float c_statTop = 0.27f, c_statStep = 0.14f, c_statHeight = 0.128f;
const float c_cardTop = 0.27f, c_cardBottom = 0.682f, c_cardStep = 0.208f, c_cardWidth = 0.196f, c_cardLeft = 0.35f;
const float c_newY = 0.706f, c_doneY = 0.868f;
float CardX(int p_slot) { return c_cardLeft + c_cardStep * (float) p_slot; }

const unsigned int c_cream = 0xffffffa0u, c_yellow = 0xffffd820u, c_white = 0xffffffffu, c_grey = 0xff8890b8u,
	c_coral = 0xffff6868u, c_green = 0xff80ff80u;

const unsigned int c_colours[tTourCardCount] = {0xff8c1c18u, 0xff55606cu, 0xff1c6c30u, // the stats
	0xff1c4c9cu, 0xff33281cu, 0xff1c7488u, 0xff94500cu, 0xff4c6418u, 0xff6c4434u, 0xff5c2c94u, 0xff2c7c54u, 0xff8c2430u,
	0xff74388cu, 0xffa0600cu, 0xff1c6c8cu, 0xff3c4c7cu, 0xff6c6018u, 0xff245c6cu, 0xff7a1c50u, 0xff7c3c14u, 0xffa02c10u};

// The cards' pictures, seven by seven; a bit for a square, the first row's left one the highest.
const unsigned char c_pictures[tTourCardCount - Tour::Stats][7] = {
	{0x08, 0x18, 0x30, 0x7e, 0x0c, 0x18, 0x10}, // TURBO: a flash of lightning
	{0x08, 0x08, 0x1c, 0x3e, 0x7f, 0x7f, 0x3e}, // OIL SLICK: a drop
	{0x08, 0x08, 0x1c, 0x5d, 0x5d, 0x7f, 0x7f}, // ICE SPIKES
	{0x7f, 0x77, 0x77, 0x41, 0x36, 0x36, 0x08}, // MARS SHIELD: a shield with a cross
	{0x2a, 0x3e, 0x63, 0x6b, 0x63, 0x3e, 0x2a}, // OFF-ROAD TYRES: a knobbly wheel
	{0x66, 0x66, 0x7e, 0x3c, 0x18, 0x18, 0x18}, // SCRAPPER: a spanner
	{0x1c, 0x22, 0x02, 0x0c, 0x08, 0x00, 0x08}, // LUCKY DIP: ?
	{0x7a, 0x56, 0x6a, 0x56, 0x40, 0x40, 0x40}, // HEAD START: a chequered flag
	{0x48, 0x24, 0x12, 0x09, 0x12, 0x24, 0x48}, // DOUBLE SHOT: two arrows
	{0x36, 0x7f, 0x7f, 0x00, 0x08, 0x3e, 0x08}, // LUCKY BRICKS: a brick and a star
	{0x08, 0x3e, 0x2a, 0x77, 0x2a, 0x3e, 0x08}, // TRIGGER HAPPY: a gun sight
	{0x08, 0x08, 0x2a, 0x7f, 0x2a, 0x08, 0x08}, // CLEAN RUN: a sparkle
	{0x77, 0x77, 0x00, 0x5d, 0x00, 0x77, 0x77}, // BRICK ARMOUR: a wall
	{0x3e, 0x41, 0x7f, 0x49, 0x41, 0x41, 0x7f}, // HOARDER: a chest
	{0x3c, 0x02, 0x7e, 0x00, 0x7c, 0x02, 0x0c}, // SLIPSTREAM: wind
	{0x08, 0x1c, 0x3e, 0x6b, 0x08, 0x08, 0x3e}, // BIG AIR: up, off the ground
	{0x0e, 0x10, 0x10, 0x0c, 0x02, 0x22, 0x1c}, // DRIFTER: a slide
	{0x09, 0x0d, 0x7f, 0x7f, 0x7f, 0x0d, 0x09}, // BATTERING RAM
};

// What the player is looking at; nothing of it matters to anybody else.
unsigned int s_seed;
int s_round = -1, s_player = -1;
int s_bought[32], s_numBought;       // stats bought on this visit, to take back
unsigned int s_rerollSeed[Tour::Players];
int s_rerollRound[Tour::Players];    // + 1: the race that the one new offer was asked before
int s_rerollCards[Tour::Players];    // the cards held then
int s_rerollPaid[Tour::Players];     // points spent on new offers in this tour

void Look(const sShop& p_shop)
{
	if (p_shop.seed != s_seed || p_shop.round != s_round || p_shop.player != s_player) {
		s_seed = p_shop.seed;
		s_round = p_shop.round;
		s_player = p_shop.player;
		s_numBought = 0;
	}
}

// What this tour's rerolls have cost. Another seed, or an earlier race, is another tour.
int Paid(const sShop& p_shop)
{
	const int p = p_shop.player;
	return s_rerollSeed[p] == p_shop.seed && s_rerollRound[p] <= p_shop.round + 1 ? s_rerollPaid[p] : 0;
}

int Money(const sShop& p_shop) { return p_shop.earned - Tour::Spent(p_shop.held) - Paid(p_shop); }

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

void BuyCard(const sShop& p_shop, int p_slot)
{
	int offered[Tour::CardsOffered];
	Offer(p_shop, offered);
	if (offered[p_slot] >= 0 && Money(p_shop) >= Tour::CardCost) {
		p_shop.held[offered[p_slot]]++;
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
		const float x = 0.5f + 0.17f * ((float) (shown % p_across) - 0.5f * (float) ((left < p_across ? left : p_across) - 1));
		const float y = p_top + line * (float) (shown / p_across);
		char text[48];
		snprintf(text, sizeof(text), p_held[i] > 1 ? "%s X%d" : "%s", Tour::CardName(i), p_held[i]);
		Screen::Box(x - 0.08f, y, x + 0.08f, y + line - 0.004f, c_colours[i]);
		Screen::Text(text, x, y + 0.11f * line, line < 0.03f ? 0.22f : 0.27f, 0xffffffffu, Screen::eCentre, 0.15f);
		shown++;
	}
}

// The first line of at most p_across letters of p_text; -> what is left.
const char* NextLine(const char* p_text, int p_across, char* p_line)
{
	int take = (int) strlen(p_text);
	if (take > p_across) {
		take = p_across;
		while (take > 0 && p_text[take] != ' ') {
			take--;
		}
		if (!take) {
			take = (int) strcspn(p_text, " ");
		}
	}
	snprintf(p_line, Tour::AboutLength, "%.*s", take, p_text);
	p_text += take;
	while (*p_text == ' ') {
		p_text++;
	}
	return p_text;
}

float WidestLine(const char* p_text, int p_across, float p_scale)
{
	float widest = 0.0f;
	while (*p_text) {
		char line[Tour::AboutLength];
		p_text = NextLine(p_text, p_across, line);
		const float width = Screen::Width(line, p_scale);
		widest = width > widest ? width : widest;
	}
	return widest;
}

// p_text in lines of at most p_across letters, each p_step below the last; -> how many.
int Wrapped(const char* p_text, float p_x, float p_y, float p_step, float p_scale, unsigned int p_colour, int p_across,
	float p_most, Screen::eAlign p_align = Screen::eCentre)
{
	// One size for all of it: the widest line's.
	const float widest = WidestLine(p_text, p_across, p_scale);
	if (widest > p_most) {
		p_scale *= p_most / widest;
	}
	int lines = 0;
	while (*p_text) {
		char line[Tour::AboutLength];
		p_text = NextLine(p_text, p_across, line);
		Screen::Text(line, p_x, p_y + p_step * (float) lines++, p_scale, p_colour, p_align);
	}
	return lines;
}

// A box with its corners off.
void Rounded(float p_left, float p_top, float p_right, float p_bottom, unsigned int p_colour, float p_corner)
{
	const float c = p_corner, high = c * 4.0f / 3.0f; // parts of a 4:3 screen
	Screen::Box(p_left + c, p_top, p_right - c, p_top + high * 0.4f, p_colour);
	Screen::Box(p_left + c * 0.4f, p_top + high * 0.4f, p_right - c * 0.4f, p_top + high, p_colour);
	Screen::Box(p_left, p_top + high, p_right, p_bottom - high, p_colour);
	Screen::Box(p_left + c * 0.4f, p_bottom - high, p_right - c * 0.4f, p_bottom - high * 0.4f, p_colour);
	Screen::Box(p_left + c, p_bottom - high * 0.4f, p_right - c, p_bottom, p_colour);
}

// The edge of a Rounded box, drawn along its steps.
void Rim(float p_left, float p_top, float p_right, float p_bottom, unsigned int p_colour, float p_corner)
{
	const float c = p_corner, high = c * 4.0f / 3.0f, x = 0.006f, y = 0.008f;
	Screen::Box(p_left + c, p_top, p_right - c, p_top + y, p_colour);
	Screen::Box(p_left + c, p_bottom - y, p_right - c, p_bottom, p_colour);
	Screen::Box(p_left, p_top + high, p_left + x, p_bottom - high, p_colour);
	Screen::Box(p_right - x, p_top + high, p_right, p_bottom - high, p_colour);
	for (int side = 0; side < 2; side++) { // the corners' two steps
		const float edge = side ? p_right : p_left, in = side ? -1.0f : 1.0f;
		for (int end = 0; end < 2; end++) {
			const float from = end ? p_bottom : p_top, down = end ? -1.0f : 1.0f;
			const float a = edge + in * c * 0.4f, b = edge + in * c;
			const float step = from + down * high * 0.4f, deep = from + down * high;
			Screen::Box(side ? b : a, end ? step - y : step, side ? a : b + x, end ? step : step + y, p_colour);
			Screen::Box(side ? a - x : a, end ? deep : step, side ? a : a + x, end ? step : deep, p_colour);
			Screen::Box(side ? a - x : edge, end ? deep - y : deep, side ? edge : a + x, end ? deep : deep + y, p_colour);
		}
	}
}

// A panel that can be chosen: marked with the menu's colour.
void Choice(float p_left, float p_top, float p_right, float p_bottom, int p_on)
{
	Rounded(p_left, p_top, p_right, p_bottom, p_on ? c_yellow : 0xff0840c8u, 0.012f);
	Rounded(p_left + 0.005f, p_top + 0.0067f, p_right - 0.005f, p_bottom - 0.0067f, p_on ? 0xff1c2cb0u : 0xff081070u, 0.01f);
}

// One of the pictures the race has for the car's upgrades.
void Icon(int p_stat, int p_lit, float p_left, float p_top, float p_width)
{
	static const int c_pictures[Tour::Stats] = {4, 2, 0}; // engine, shield, wheels; the next of each is the unlit one
	cOverlayTextureManager* pictures = gTheGameManager.pOverlayTextureManager;
	if (!pictures) {
		return;
	}
	cTextureBlends state;
	state.Reset(1);
	state.AddLayer(0, 0, 0, 0);
	sOverlayProps quad;
	quad.Texture = *pictures->GetTextureRect(c_pictures[p_stat] + !p_lit);
	state.Blends[0].TextureIndex = quad.Texture.Page;
	quad.Transparency = tAdditiveAlpha;
	quad.Colour = 0xffffffffu;
	quad.Positions[0] = sPoint(p_left, p_top);
	quad.Positions[1] = sPoint(p_left + p_width, p_top + p_width * 4.0f / 3.0f);
	cRenderer::Instance()->RenderOverlay(&quad, state);
}

void Pips(int p_held, int p_most, float p_left, float p_top, float p_step, int p_next)
{
	for (int k = 0; k < p_most; k++) {
		const float at = p_left + p_step * (float) k;
		Screen::Box(at, p_top, at + p_step * 0.78f, p_top + 0.018f,
			k < p_held ? c_white : p_next && k == p_held ? c_yellow : 0x50ffffffu);
	}
}

void DrawStat(const sShop& p_shop, int p_stat, int p_on)
{
	const float top = c_statTop + c_statStep * (float) p_stat;
	const int held = p_shop.held[p_stat], full = held >= Tour::CardMax(p_stat), may = CanBuyStat(p_shop, p_stat);
	Choice(0.045f, top, 0.325f, top + c_statHeight, p_on);
	Icon(p_stat, held > 0, 0.056f, top + 0.014f, 0.07f);
	Screen::Text(Tour::CardName(p_stat), 0.138f, top + 0.012f, 0.44f, p_on ? c_yellow : c_white, Screen::eLeft, 0.175f);
	Pips(held, Tour::CardMax(p_stat), 0.138f, top + 0.062f, 0.035f, may);
	char text[32];
	snprintf(text, sizeof(text), full ? "FULL" : Tour::StatCost(held) > 1 ? "%d POINTS" : "%d POINT", Tour::StatCost(held));
	Screen::Text(text, 0.138f, top + 0.085f, 0.3f, full ? c_grey : may ? c_green : c_coral, Screen::eLeft, 0.175f);
}

void DrawCard(const sShop& p_shop, int p_slot, int p_card, int p_on)
{
	const float left = CardX(p_slot), right = left + c_cardWidth, x = 0.5f * (left + right);
	Choice(left, c_cardTop, right, c_cardBottom, p_on);
	if (p_card < 0) {
		Screen::Text("NO MORE", x, 0.45f, 0.35f, c_grey, Screen::eCentre, c_cardWidth - 0.02f);
		return;
	}
	const int held = p_shop.held[p_card], most = Tour::CardMax(p_card), may = Money(p_shop) >= Tour::CardCost;
	// Its colour, its picture and its name.
	Screen::Box(left + 0.01f, c_cardTop + 0.013f, right - 0.01f, c_cardTop + 0.132f, c_colours[p_card]);
	TourShop::DrawIcon(p_card, x - 0.03f, c_cardTop + 0.019f, x + 0.03f, c_cardTop + 0.099f, c_white, tOverlayCameraFull);
	Screen::Text(Tour::CardName(p_card), x, c_cardTop + 0.101f, 0.32f, c_white, Screen::eCentre, c_cardWidth - 0.026f);
	char text[Tour::AboutLength];
	Tour::CardAbout(p_card, held + 1, text);
	Wrapped(text, x, c_cardTop + 0.146f, 0.031f, 0.27f, c_white, 16, c_cardWidth - 0.022f);
	if (held) {
		snprintf(text, sizeof(text), "UPGRADE TO LEVEL %d", held + 1);
	}
	else {
		snprintf(text, sizeof(text), "NEW");
	}
	Screen::Text(text, x, c_cardBottom - 0.072f, 0.26f, held ? c_yellow : c_green, Screen::eCentre, c_cardWidth - 0.022f);
	Pips(held, most, x - 0.018f * (float) most, c_cardBottom - 0.034f, 0.036f, may);
}

void Line(const char* p_text, float p_x, float p_y, float p_scale, int p_on, int p_may)
{
	Screen::Text(p_text, p_x, p_y, p_scale, p_on ? (p_may ? c_coral : 0xffa04848u) : p_may ? c_white : c_grey, Screen::eCentre);
}

// A shoulder button, drawn as a key's cap.
void Cap(const char* p_text, float p_x, float p_y)
{
	Rounded(p_x - 0.025f, p_y, p_x + 0.025f, p_y + 0.036f, 0xffd8d8e8u, 0.007f);
	Screen::Text(p_text, p_x, p_y + 0.004f, 0.3f, 0xff101050u, Screen::eCentre, 0.04f);
}
} // namespace

namespace TourShop
{
const char* Row(const sShop& p_shop, int p_row)
{
	Look(p_shop);
	static char s_text[c_rows][64];
	char* text = s_text[p_row];
	if (p_row < Tour::Stats) {
		snprintf(text, 64, "%s", Tour::CardName(p_row));
	}
	else if (p_row < c_newRow) {
		int offered[Tour::CardsOffered];
		Offer(p_shop, offered);
		const int card = offered[p_row - c_cardRow];
		snprintf(text, 64, "%s", card < 0 ? "-" : Tour::CardName(card));
	}
	else {
		snprintf(text, 64, "%s", p_row == c_doneRow ? p_shop.done : "REROLL");
	}
	return text;
}

void RowPlace(const sShop& p_shop, int p_row, float& p_x, float& p_y)
{
	Look(p_shop);
	if (p_row < Tour::Stats) {
		p_x = 0.185f;
		p_y = c_statTop + c_statStep * (float) p_row + 0.04f;
	}
	else if (p_row < c_newRow) {
		p_x = CardX(p_row - c_cardRow) + 0.5f * c_cardWidth;
		p_y = 0.45f;
	}
	else {
		p_x = p_row == c_newRow ? CardX(1) + 0.5f * c_cardWidth : 0.5f;
		p_y = p_row == c_newRow ? c_newY : c_doneY;
	}
}

int Choose(const sShop& p_shop, int p_row)
{
	Look(p_shop);
	if (p_row < Tour::Stats) {
		BuyStat(p_shop, p_row);
	}
	else if (p_row < c_newRow) {
		BuyCard(p_shop, p_row - c_cardRow);
	}
	else if (p_row == c_newRow) {
		if (!Rerolled(p_shop) && Money(p_shop) >= c_rerollCost) {
			s_rerollPaid[p_shop.player] = Paid(p_shop) + c_rerollCost;
			s_rerollSeed[p_shop.player] = p_shop.seed;
			s_rerollRound[p_shop.player] = p_shop.round + 1;
			s_rerollCards[p_shop.player] = CardsHeld(p_shop);
		}
	}
	else {
		return 1;
	}
	return 0;
}

int Side(const sShop& p_shop, int p_row, int p_step)
{
	Look(p_shop);
	static int s_stat; // the stat that was left for the cards
	if (p_row < Tour::Stats) {
		s_stat = p_row;
		return p_step > 0 ? c_cardRow : c_cardRow + Tour::CardsOffered - 1;
	}
	if (p_row < c_newRow) {
		const int slot = p_row - c_cardRow + p_step;
		return slot < 0 || slot >= Tour::CardsOffered ? s_stat : c_cardRow + slot;
	}
	return p_row;
}

int Vertical(int p_row, int p_step, int p_count)
{
	static int s_card = c_cardRow + 1; // the one REROLL was come to from
	const int last = p_count - 1;      // DONE, or what the menu has after it
	if (p_row < Tour::Stats) {
		const int row = p_row + p_step;
		return row < 0 ? last : row < Tour::Stats ? row : c_doneRow;
	}
	if (p_row < c_newRow) {
		s_card = p_row;
		return p_step > 0 ? c_newRow : last;
	}
	if (p_row == c_newRow) {
		return p_step > 0 ? c_doneRow : s_card;
	}
	if (p_row == c_doneRow) {
		return p_step < 0 ? c_newRow : p_row < last ? p_row + 1 : 0;
	}
	return p_step < 0 ? c_doneRow : 0;
}

int Bumper(int p_row)
{
	static int s_down = 3; // nothing held from before counts
	unsigned char keys[Platform::eKey_Count];
	Platform::ReadKeyboard(keys);
	int down = (keys[0x10] ? 1 : 0) | (keys[0x12] ? 2 : 0); // Q, E
	for (int p = 0; p < Platform::GamepadCount(); p++) {
		Platform::sGamepad pad;
		Platform::ReadGamepad(p, &pad);
		down |= (pad.m_Buttons[Platform::ePad_LeftShoulder] ? 1 : 0) | (pad.m_Buttons[Platform::ePad_RightShoulder] ? 2 : 0);
	}
	const int pressed = down & ~s_down;
	s_down = down;
	if (pressed & 1) {
		return p_row < Tour::Stats ? p_row : 0;
	}
	if (pressed & 2) {
		return p_row >= c_cardRow && p_row < c_newRow ? p_row : c_cardRow;
	}
	return p_row;
}

int Back(const sShop& p_shop)
{
	Look(p_shop);
	if (s_numBought) {
		p_shop.held[s_bought[--s_numBought]]--;
		return 1;
	}
	return 0;
}

void Panel(float p_left, float p_top, float p_right, float p_bottom, int p_over)
{
	if (p_over) { // see through: a rim, and one coat
		Rounded(p_left, p_top, p_right, p_bottom, 0xb8000868u, 0.03f);
		Rim(p_left, p_top, p_right, p_bottom, 0xff0840c0u, 0.03f);
		return;
	}
	Rounded(p_left, p_top, p_right, p_bottom, 0xff000048u, 0.03f);
	Rounded(p_left + 0.006f, p_top + 0.008f, p_right - 0.006f, p_bottom - 0.008f, 0xff0840c0u, 0.027f);
	Rounded(p_left + 0.016f, p_top + 0.021f, p_right - 0.016f, p_bottom - 0.021f, 0xff000878u, 0.022f);
}

unsigned int CardColour(int p_card)
{
	return c_colours[p_card];
}

void DrawIcon(int p_card, float p_left, float p_top, float p_right, float p_bottom, unsigned int p_colour, int p_view)
{
	if (p_card < Tour::Stats || p_card >= tTourCardCount) {
		return;
	}
	cTextureBlends state;
	state.Reset(1);
	state.AddLayer(0, -1, 0, 0);
	sOverlayProps quad;
	quad.Texture = cTextureRect(-1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
	quad.Transparency = tAdditiveAlpha;
	quad.Colour = p_colour;
	quad.OverlayCamera = (eOverlayCamera) p_view;
	quad.ClipWindow[0] = sPoint(0.0f, 0.0f);
	quad.ClipWindow[1] = sPoint(1.0f, 1.0f);
	const float wide = (p_right - p_left) / 7.0f, high = (p_bottom - p_top) / 7.0f;
	const unsigned char* rows = c_pictures[p_card - Tour::Stats];
	for (int y = 0; y < 7; y++) {
		for (int x = 0; x < 7;) { // a run of squares at a time
			int end = x;
			while (end < 7 && (rows[y] & (0x40 >> end))) {
				end++;
			}
			if (end > x) {
				quad.Positions[0] = sPoint(p_left + wide * (float) x, p_top + high * (float) y);
				quad.Positions[1] = sPoint(p_left + wide * (float) end, p_top + high * (float) (y + 1));
				cRenderer::Instance()->RenderOverlay(&quad, state);
			}
			x = end + 1;
		}
	}
}

void DrawHand(const int* p_held, float p_left, float p_top, float p_right, float p_bottom, int p_columns)
{
	Panel(p_left, p_top, p_right, p_bottom, 1);
	int total = 0, i;
	for (i = Tour::Stats; i < tTourCardCount; i++) {
		total += p_held[i] > 0;
	}
	const float middle = 0.5f * (p_left + p_right);
	Screen::Text("YOUR CARDS", middle, p_top + 0.028f, 0.45f, c_cream, Screen::eCentre, p_right - p_left - 0.05f);
	if (!total) {
		Screen::Text("NONE YET", middle, p_top + 0.11f, 0.34f, c_grey, Screen::eCentre, p_right - p_left - 0.05f);
		return;
	}
	const int rows = (total + p_columns - 1) / p_columns;
	const float width = (p_right - p_left - 0.04f) / (float) p_columns;
	const float top = p_top + 0.09f, room = p_bottom - 0.03f - top;
	const float line = room / (float) rows < 0.145f ? room / (float) rows : 0.145f;
	const int small = line < 0.1f; // too many for what each does
	int shown = 0;
	for (i = Tour::Stats; i < tTourCardCount; i++) {
		if (!p_held[i]) {
			continue;
		}
		const float x = p_left + 0.02f + width * (float) (shown % p_columns);
		const float y = top + line * (float) (shown / p_columns);
		Screen::Box(x + 0.002f, y + 0.002f, x + 0.026f, y + 0.034f, c_colours[i]);
		TourShop::DrawIcon(i, x + 0.004f, y + 0.005f, x + 0.024f, y + 0.031f, c_white, tOverlayCameraFull);
		char text[Tour::AboutLength];
		snprintf(text, sizeof(text), p_held[i] > 1 ? "%s %d" : "%s", Tour::CardName(i), p_held[i]);
		Screen::Text(text, x + 0.032f, y + 0.002f, 0.32f, c_yellow, Screen::eLeft, width - 0.04f);
		if (!small) {
			Tour::CardAbout(i, p_held[i], text);
			Wrapped(text, x + 0.006f, y + 0.036f, 0.027f, 0.25f, c_white, (int) (width * (p_columns > 1 ? 90.0f : 108.0f)), width - 0.012f, Screen::eLeft);
		}
		shown++;
	}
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
	BuyCard(p_shop, p_shop.player % Tour::CardsOffered);
	for (int i = 0; i < 20; i++) {
		BuyStat(p_shop, (p_shop.player + i) % Tour::Stats);
	}
}

int Due()
{
	sShop shop;
	return gpNetplay && gpNetplay->InLobbyRace() && Lobby::ShopNow(shop);
}

sShop Local()
{
	if (gpNetplay && gpNetplay->InLobbyRace()) {
		sShop online;
		Lobby::ShopNow(online);
		online.done = "BACK TO THE LOBBY";
		online.over = 1;
		return online;
	}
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
	shop.sky = Tour::Conditions(shop.seed, shop.round, gpRaceData->LeagueWorldIDs[shop.round],
								 gpRaceData->LeagueTrackIDs[shop.round]);
	shop.done = Tour::Couch() && !player ? "NEXT PLAYER" : "NEXT RACE";
	shop.over = 1;
	return shop;
}

void DrawCards(int p_player, float p_left, float p_top, float p_right, float p_bottom, int p_columns)
{
	if (!Tour::Active() || p_player < 0) {
		return;
	}
	int held[tTourCardCount];
	for (int i = 0; i < tTourCardCount; i++) {
		held[i] = Tour::Cards(i, p_player);
	}
	DrawHand(held, p_left, p_top, p_right, p_bottom, p_columns);
}

void DrawStandings(const sStanding* p_rows, int p_count, float p_top)
{
	const float line = 0.044f;
	Panel(0.17f, p_top, 0.83f, p_top + line * (float) p_count + 0.04f, 1);
	int order[Tour::Players], i;
	for (i = 0; i < p_count; i++) { // the most first; of two equal, who got more just now
		int k = i;
		for (; k > 0 && (p_rows[order[k - 1]].total < p_rows[i].total ||
					   (p_rows[order[k - 1]].total == p_rows[i].total && p_rows[order[k - 1]].gained < p_rows[i].gained));
			k--) {
			order[k] = order[k - 1];
		}
		order[k] = i;
	}
	for (i = 0; i < p_count; i++) {
		const sStanding& row = p_rows[order[i]];
		const float y = p_top + 0.022f + line * (float) i;
		const unsigned int colour = row.mine ? c_yellow : c_white;
		char text[64];
		snprintf(text, sizeof(text), "%d %s", i + 1, row.name);
		Screen::Text(text, 0.2f, y, 0.4f, colour, Screen::eLeft, 0.4f);
		snprintf(text, sizeof(text), "+%d", row.gained);
		Screen::Text(text, 0.69f, y, 0.4f, c_green, Screen::eRight);
		snprintf(text, sizeof(text), "%d", row.total);
		Screen::Text(text, 0.8f, y, 0.4f, colour, Screen::eRight);
	}
}

void DrawMenu()
{
	// Beside the pause menu, what the car has: a split screen's two each on their side.
	if (gPauseMode.m_Paused && Tour::Active()) {
		const int own = gpNetplay ? gpNetplay->LocalRacer() : -1;
		DrawCards(own < 0 ? 0 : own, 0.012f, 0.215f, 0.3f, 0.985f, 1);
		if (Tour::Couch() && own < 0) {
			DrawCards(1, 0.7f, 0.215f, 0.988f, 0.985f, 1);
		}
	}
	cMenuManager* menu = gTheGameManager.pMenuManager;
	// Under the box at the end of a race of a tour that was started here (online: port/netplay.cpp).
	if (Tour::Active() && !Tour::Net() && menu && menu->CurrMenuType == tMenuPostRace && menu->FadeMode == tMenuFadeModeNormal) {
		sStanding rows[Tour::Players];
		const int racers = Tour::Racers();
		for (int i = 0; i < racers; i++) {
			sStanding& row = rows[i];
			row.mine = i < (Tour::Couch() ? 2 : 1);
			if (row.mine) {
				snprintf(row.name, sizeof(row.name), Tour::Couch() ? "PLAYER %d" : "YOU", i + 1);
			}
			else {
				Lobby::MadeName(Tour::Seed() + (unsigned int) i * (Lobby::c_nameWords * 7 + 5), row.name, sizeof(row.name));
			}
			row.gained = Tour::Gained(i);
			row.total = Tour::RacePoints(i);
		}
		if (racers) {
			DrawStandings(rows, racers, 0.56f);
		}
	}
	if (menu && menu->MenuDepth > 0 && menu->CurrMenuType == tMenuTourCard) { // the type stays on once the menu has gone
		Draw(Local(), menu->Selected(menu->MenuDepth));
	}
}

void Draw(const sShop& p_shop, int p_selected)
{
	Look(p_shop);
	const int money = Money(p_shop);
	char text[128];
	if (!p_shop.over) {
		Screen::Box(0.0f, 0.0f, 1.0f, 1.0f, 0xff000000u);
	}
	Panel(0.012f, 0.012f, 0.988f, 0.988f, p_shop.over);
	snprintf(text, sizeof(text), "%s%sUPGRADE YOUR CAR", p_shop.who, p_shop.who[0] ? " - " : "");
	Screen::Text(text, 0.5f, 0.035f, 0.75f, c_cream, Screen::eCentre, 0.9f);
	snprintf(text, sizeof(text), "NEXT: RACE %d OF %d, %s%s%s", p_shop.round + 1, p_shop.races, p_shop.next, p_shop.sky,
		p_shop.round + 1 == p_shop.races ? " - THE DECIDER" : "");
	Screen::Text(text, 0.5f, 0.116f, 0.32f, c_white, Screen::eCentre, 0.92f);
	snprintf(text, sizeof(text), money == 1 ? "%d POINT TO SPEND" : "%d POINTS TO SPEND", money);
	Screen::Text(text, 0.5f, 0.162f, 0.55f, c_yellow, Screen::eCentre, 0.9f);

	const int pad = Platform::GamepadCount() > 0;
	Cap(pad ? "LB" : "Q", 0.07f, 0.226f);
	Screen::Text("YOUR CAR", 0.205f, 0.228f, 0.42f, c_cream, Screen::eCentre, 0.2f);
	Cap(pad ? "RB" : "E", 0.375f, 0.226f);
	snprintf(text, sizeof(text), "CARDS - %d POINTS EACH", Tour::CardCost);
	Screen::Text(text, CardX(1) + 0.5f * c_cardWidth, 0.228f, 0.42f, c_cream, Screen::eCentre, 0.45f);

	for (int i = 0; i < Tour::Stats; i++) {
		DrawStat(p_shop, i, p_selected == i);
	}
	int offered[Tour::CardsOffered];
	Offer(p_shop, offered);
	for (int i = 0; i < Tour::CardsOffered; i++) {
		DrawCard(p_shop, i, offered[i], p_selected == c_cardRow + i);
	}
	snprintf(text, sizeof(text), Rerolled(p_shop) ? "REROLL (USED)" : "REROLL - %d POINT", c_rerollCost);
	Line(text, CardX(1) + 0.5f * c_cardWidth, c_newY, 0.45f, p_selected == c_newRow,
		!Rerolled(p_shop) && money >= c_rerollCost);
	DrawHeld(p_shop.held, 0.763f, 5, 0.09f);
	Line(p_shop.done, 0.5f, c_doneY, 0.6f, p_selected == c_doneRow, 1);
}
} // namespace TourShop
