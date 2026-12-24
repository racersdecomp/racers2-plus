// PLUS: glyphs.h.
#include "port/glyphs.h"
#include "port/input.h"
#include "port/strokes.h"

#include "Engine/Render/Renderer.h"
#include "Engine/Render/Special Chars.h"
#include "Engine/Render/TGA Reader.h"
#include "Engine/Render/Texture Slot.h"
#include "platform/Platform.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

namespace Glyphs
{
namespace
{
enum { c_cell = 64, c_across = 16, c_size = c_cell * c_across, c_levels = 4,
	   c_bytes = 4 * (c_size * c_size + c_size * c_size / 4 + c_size * c_size / 16 + c_size * c_size / 64) };
// What each pad has where. First letter: c a round button (its colour, its sign), s a shoulder button, t a trigger, k a stick
// that is pressed, m a small button, d the d-pad (the lit arms), a a stick (which, where to), p a paddle, b a numbered button.
const char* const c_inputs[5][Platform::ePad_Count] = {
	{"b1", "b2", "b3", "b4", "b5", "b6", "b7", "b8", "b9", "b10", "du", "dd", "dl", "dr", "b11", "b12", "b13", "b14", "b15", "b16"},
	{"cgA", "crB", "cbX", "cyY", "sLB", "sRB", "mv", "mm", "kLS", "kRS", "du", "dd", "dl", "dr", "tLT", "tRT", "pP1", "pP3", "pP2", "pP4"},
	{"cb*", "cr0", "cp#", "cg^", "sL1", "sR1", "mc", "mo", "kL3", "kR3", "du", "dd", "dl", "dr", "tL2", "tR2", "pR4", "pL4", "pR5", "pL5"},
	{"cwB", "cwA", "cwY", "cwX", "sL", "sR", "m-", "m+", "kLS", "kRS", "du", "dd", "dl", "dr", "tZL", "tZR", "pGR", "pGL", "pP2", "pP4"},
	{"cwA", "cwB", "cwX", "cwY", "sL1", "sR1", "mv", "mm", "kL3", "kR3", "du", "dd", "dl", "dr", "tL2", "tR2", "pR4", "pL4", "pR5", "pL5"},
};
const char* const c_others[eInput_Count - eInput_Axis] = {"aLl", "aLr", "aLu", "aLd", "aL", "aL", "aRl", "aRr", "aRu", "aRd",
	"dud", "dlr", "dudlr", "aLud", "aLlr", "aLudlr"};

struct sColour {
	unsigned char r, g, b;
};
const sColour c_dark = {38, 40, 46};
const sColour c_rim = {205, 208, 214};
const sColour c_white = {255, 255, 255};
const sColour c_green = {120, 210, 80};
const sColour c_red = {240, 90, 80};
const sColour c_blue = {90, 170, 250};
const sColour c_yellow = {250, 205, 60};
const sColour c_pink = {240, 140, 205};

unsigned char* s_file; // the texture, blue, green, red, alpha, its lowest row first as in a TGA; from malloc, for the game's heap is not for keeps
unsigned char* s_at;   // the cell that is drawn
int s_page = -1;
int s_cells;
const char* s_names[c_across * c_across]; // of the cells that pads share
short s_cellOf[eGlyph_Count];             // -1: none
sSpecialCharIcon s_icons[eGlyph_Count];

// A shape is laid over what the cell has, p_distance pixels from its edge (negative: inside).
void Blend(int p_x, int p_y, float p_distance, const sColour& p_colour)
{
	float cover = 0.5f - p_distance;
	if (cover <= 0.0f) {
		return;
	}
	if (cover > 1.0f) {
		cover = 1.0f;
	}
	unsigned char* pixel = s_at - p_y * c_size * 4 + p_x * 4; // rows go up in the file
	float under = pixel[3] / 255.0f * (1.0f - cover);
	float all = cover + under;
	pixel[0] = (unsigned char) ((p_colour.b * cover + pixel[0] * under) / all);
	pixel[1] = (unsigned char) ((p_colour.g * cover + pixel[1] * under) / all);
	pixel[2] = (unsigned char) ((p_colour.r * cover + pixel[2] * under) / all);
	pixel[3] = (unsigned char) (all * 255.0f + 0.5f);
}

// All in pixels of the cell. A box with round corners; a disc is one that is all corner.
void Box(float p_x, float p_y, float p_halfX, float p_halfY, float p_round, const sColour& p_colour)
{
	for (int y = 0; y < c_cell; y++) {
		for (int x = 0; x < c_cell; x++) {
			float dx = (float) fabs(x + 0.5f - p_x) - (p_halfX - p_round);
			float dy = (float) fabs(y + 0.5f - p_y) - (p_halfY - p_round);
			float out = sqrtf((dx > 0 ? dx * dx : 0) + (dy > 0 ? dy * dy : 0));
			float in = dx > dy ? dx : dy;
			Blend(x, y, out + (in < 0 ? in : 0) - p_round, p_colour);
		}
	}
}

void Disc(float p_x, float p_y, float p_radius, const sColour& p_colour)
{
	Box(p_x, p_y, p_radius, p_radius, p_radius, p_colour);
}

void Line(float p_x0, float p_y0, float p_x1, float p_y1, float p_half, const sColour& p_colour)
{
	float vx = p_x1 - p_x0;
	float vy = p_y1 - p_y0;
	float length = vx * vx + vy * vy;
	for (int y = 0; y < c_cell; y++) {
		for (int x = 0; x < c_cell; x++) {
			float px = x + 0.5f - p_x0;
			float py = y + 0.5f - p_y0;
			float t = length > 0 ? (px * vx + py * vy) / length : 0;
			t = t < 0 ? 0 : t > 1 ? 1 : t;
			px -= vx * t;
			py -= vy * t;
			Blend(x, y, sqrtf(px * px + py * py) - p_half, p_colour);
		}
	}
}

// A filled triangle that points up (0, -1), down, left or right; p_x, p_y its middle.
void Arrow(float p_x, float p_y, float p_dx, float p_dy, float p_size, const sColour& p_colour)
{
	for (int y = 0; y < c_cell; y++) {
		for (int x = 0; x < c_cell; x++) {
			float along = (x + 0.5f - p_x) * p_dx + (y + 0.5f - p_y) * p_dy;
			float aside = (float) fabs((x + 0.5f - p_x) * p_dy + (y + 0.5f - p_y) * p_dx);
			float side = (aside * 0.8f + along * 0.6f) - p_size * 0.45f;
			float back = -along - p_size * 0.6f;
			Blend(x, y, side > back ? side : back, p_colour);
		}
	}
}

// One line, as high as p_height or as wide as p_width at most.
void Text(const char* p_text, float p_x, float p_y, float p_width, float p_height, const sColour& p_colour)
{
	int count = (int) strlen(p_text);
	float units = count * 5.6f - 1.6f; // of the grid
	float scaleY = p_height / 6.0f;
	float scaleX = scaleY * 0.95f;
	if (units * scaleX > p_width) {
		scaleX = p_width / units;
		if (scaleY > scaleX * 1.6f) {
			scaleY = scaleX * 1.6f;
		}
	}
	float half = scaleX * 0.62f;
	if (half < 1.6f) {
		half = 1.6f;
	}
	float left = p_x - units * scaleX * 0.5f;
	for (int i = 0; i < count; i++, left += 5.6f * scaleX) {
		for (unsigned int k = 0; k < sizeof(c_letters) / sizeof(c_letters[0]); k++) {
			if (c_letters[k].m_char != p_text[i]) {
				continue;
			}
			int have = 0;
			float x0 = 0;
			float y0 = 0;
			for (const char* s = c_letters[k].m_strokes; *s; s++) {
				if (*s == ' ') {
					have = 0;
					continue;
				}
				float x1 = left + (s[0] - '0') * scaleX;
				float y1 = p_y + (s[1] - '0' - 3) * scaleY;
				s++;
				if (have) {
					Line(x0, y0, x1, y1, half, p_colour);
				}
				have = 1;
				x0 = x1;
				y0 = y1;
			}
		}
	}
}

int Has(const char* p_text, char p_char) { return strchr(p_text, p_char) != 0; }

void DrawPad(const char* p_what)
{
	const char* rest = p_what + 1;
	switch (*p_what) {
	case 'c': {
		sColour colour = c_white;
		switch (*rest++) {
		case 'g': colour = c_green; break;
		case 'r': colour = c_red; break;
		case 'b': colour = c_blue; break;
		case 'y': colour = c_yellow; break;
		case 'p': colour = c_pink; break;
		}
		Disc(32, 32, 29, c_rim);
		Disc(32, 32, 26, c_dark);
		if (*rest == '0') {
			Disc(32, 32, 15, colour);
			Disc(32, 32, 10.5f, c_dark);
		}
		else if (*rest == '^') {
			Line(32, 17, 47, 42, 2.4f, colour);
			Line(47, 42, 17, 42, 2.4f, colour);
			Line(17, 42, 32, 17, 2.4f, colour);
		}
		else if (*rest == '*') {
			Line(21, 21, 43, 43, 2.6f, colour);
			Line(43, 21, 21, 43, 2.6f, colour);
		}
		else if (*rest == '#') {
			Text(rest, 32, 32, 40, 32, colour);
		}
		else {
			Text(rest, 32, 32, 40, 27, colour);
		}
		break;
	}
	case 's':
		Box(32, 32, 30, 19, 9, c_rim);
		Box(32, 32, 27, 16, 7, c_dark);
		Text(rest, 32, 32, 40, 19, c_white);
		break;
	case 't':
		Box(32, 24, 26, 20, 18, c_rim); // round above, flat below
		Box(32, 40, 26, 18, 6, c_rim);
		Box(32, 24, 23, 17, 15, c_dark);
		Box(32, 40, 23, 15, 4, c_dark);
		Text(rest, 32, 35, 36, 20, c_white);
		break;
	case 'k':
		Disc(32, 36, 25, c_rim);
		Disc(32, 36, 22, c_dark);
		Text(rest, 32, 37, 27, 17, c_white);
		Arrow(32, 8, 0, 1, 11, c_white);
		break;
	case 'p':
		Box(32, 32, 20, 29, 10, c_rim);
		Box(32, 32, 17, 26, 8, c_dark);
		Text(rest, 32, 32, 25, 19, c_white);
		break;
	case 'b':
		Box(32, 32, 27, 27, 13, c_rim);
		Box(32, 32, 24, 24, 10, c_dark);
		Text(rest, 32, 32, 34, 24, c_white);
		break;
	case 'm':
		if (*rest == 'c' || *rest == 'o') { // upright, rays or lines beside it
			Box(32, 38, 12, 21, 11, c_rim);
			Box(32, 38, 9, 18, 8, c_dark);
			if (*rest == 'c') {
				Line(32, 5, 32, 11, 1.8f, c_white);
				Line(20, 8, 23, 13, 1.8f, c_white);
				Line(44, 8, 41, 13, 1.8f, c_white);
			}
			else {
				for (int i = 0; i < 3; i++) {
					Line(24, 3.0f + i * 5, 40, 3.0f + i * 5, 1.4f, c_white);
				}
			}
			break;
		}
		Disc(32, 32, 26, c_rim);
		Disc(32, 32, 23, c_dark);
		if (*rest == 'v') { // two windows
			Box(27, 27, 10, 8, 2, c_white);
			Box(27, 27, 7, 5, 1, c_dark);
			Box(37, 37, 10, 8, 2, c_white);
			Box(37, 37, 7, 5, 1, c_dark);
		}
		else if (*rest == 'm') {
			for (int i = -1; i <= 1; i++) {
				Line(21, 32.0f + i * 8, 43, 32.0f + i * 8, 2.0f, c_white);
			}
		}
		else {
			Text(rest, 32, 32, 26, 26, c_white);
		}
		break;
	case 'd':
		Box(32, 32, 12, 29, 4, c_rim);
		Box(32, 32, 29, 12, 4, c_rim);
		Box(32, 32, 9.5f, 26.5f, 2, c_dark);
		Box(32, 32, 26.5f, 9.5f, 2, c_dark);
		if (Has(rest, 'u')) Box(32, 15, 9.5f, 10.5f, 2, c_white);
		if (Has(rest, 'd')) Box(32, 49, 9.5f, 10.5f, 2, c_white);
		if (Has(rest, 'l')) Box(15, 32, 10.5f, 9.5f, 2, c_white);
		if (Has(rest, 'r')) Box(49, 32, 10.5f, 9.5f, 2, c_white);
		break;
	case 'a': {
		char name[2] = {*rest++, 0};
		Disc(32, 32, 19, c_rim);
		Disc(32, 32, 16, c_dark);
		Text(name, 32, 32, 20, 17, c_white);
		if (Has(rest, 'u')) Arrow(32, 7, 0, -1, 13, c_white);
		if (Has(rest, 'd')) Arrow(32, 57, 0, 1, 13, c_white);
		if (Has(rest, 'l')) Arrow(7, 32, -1, 0, 13, c_white);
		if (Has(rest, 'r')) Arrow(57, 32, 1, 0, 13, c_white);
		break;
	}
	}
}

// A key: a cap with its sign or its name, in two lines when there are two words.
void DrawKey(int p_key, const wchar_t* p_name)
{
	Box(32, 32, 29, 29, 9, c_rim);
	Box(32, 30, 25, 25, 7, c_dark);
	float dx = p_key == 0xcb ? -1.0f : p_key == 0xcd ? 1.0f : 0.0f;
	float dy = p_key == 0xc8 ? -1.0f : p_key == 0xd0 ? 1.0f : 0.0f;
	if (dx != 0.0f || dy != 0.0f) {
		Line(32 - dx * 14, 30 - dy * 14, 32 + dx * 4, 30 + dy * 4, 3.0f, c_white);
		Arrow(32 + dx * 8, 30 + dy * 8, dx, dy, 17, c_white);
		return;
	}
	if (p_key == 0x39) { // space
		Line(16, 30, 16, 38, 2.4f, c_white);
		Line(16, 38, 48, 38, 2.4f, c_white);
		Line(48, 38, 48, 30, 2.4f, c_white);
		return;
	}
	if (p_key == 0x1c || p_key == 0x9c) { // enter
		Line(44, 18, 44, 34, 2.8f, c_white);
		Line(44, 34, 28, 34, 2.8f, c_white);
		Arrow(24, 34, -1, 0, 17, c_white);
		return;
	}
	char lines[2][24] = {"", ""};
	int line = 0;
	int n = 0;
	for (; *p_name; p_name++) {
		wchar_t c = *p_name;
		if (c == ' ' && !line && n) {
			line = 1;
			n = 0;
			continue;
		}
		if (c >= 'a' && c <= 'z') {
			c -= 0x20;
		}
		if (c < 0x80 && n < 6) {
			lines[line][n++] = (char) c;
			lines[line][n] = 0;
		}
	}
	if (lines[1][0]) {
		Text(lines[0], 32, 21, 42, 12, c_white);
		Text(lines[1], 32, 39, 42, strlen(lines[1]) < 3 ? 16.0f : 12.0f, c_white);
	}
	else {
		Text(lines[0], 32, 30, 42, strlen(lines[0]) < 2 ? 26.0f : 18.0f, c_white);
	}
}

// The controls on the screen (the site's TouchControls.svelte), as lines on a grid of 48. A point is four digits, a comma ends the line.
const char* const c_touch[Input::eAction_Count] = {
	"301217243036", "183031241812", "24382412,122424113624" /* go */, "241424272427,24342434,150915391539,330933393339" /* handbrake */,
	"24102434,132424353524" /* reverse */, "24062817391235233928293132422435173810341226082011192017" "2406" /* weapon */,
	"122424123624,123624243636" /* boost */, "091139113931223114391431093109110911" /* talk */, "0814401440320832081408" "14,24322438",
	"140624063406,14421442,24082440,08244024", "24082440,08244024", "18141834,30143034", "123024173630", "121824313618",
	"301217243036", "183031241812", "112520353613" /* confirm */, "181209211830,1021292133243730363532383839" "2339" /* back */,
	"271417242734,33163332", "211431242134,15161532", "141214222422,1522231731173624372830362438" "1534",
	"341234222422,3322251717171224112818362438" "3334"
};

void DrawTouch(int p_action)
{
	static const sColour s_green = {52, 148, 66}, s_red = {176, 48, 44};
	Disc(32, 32, 29, c_rim);
	Disc(32, 32, 26, p_action == Input::eAction_Accelerate || p_action == Input::eAction_Confirm ? s_green : p_action == Input::eAction_Reverse ? s_red : c_dark);
	float x0 = -1, y0 = 0;
	for (const char* s = c_touch[p_action]; *s;) {
		if (*s == ',') {
			x0 = -1;
			s++;
			continue;
		}
		float x1 = 32 + ((s[0] - '0') * 10 + s[1] - '0' - 24) * 1.1f;
		float y1 = 32 + ((s[2] - '0') * 10 + s[3] - '0' - 24) * 1.1f;
		if (x0 >= 0) {
			Line(x0, y0, x1, y1, 2.6f, c_white);
		}
		x0 = x1;
		y0 = y1;
		s += 4;
	}
}

int NewCell()
{
	if (s_cells == c_across * c_across) {
		return -1;
	}
	int cell = s_cells++;
	s_at = s_file + ((c_size - 1 - cell / c_across * c_cell) * c_size + cell % c_across * c_cell) * 4;
	return cell;
}

void Draw()
{
	if (!s_file) {
		s_file = (unsigned char*) malloc(c_bytes);
		if (!s_file) {
			return;
		}
	}
	memset(s_file, 0, c_bytes);
	s_cells = 0;
	memset(s_cellOf, -1, sizeof(s_cellOf));
	int i;
	for (int kind = 0; kind < 5; kind++) {
		for (int input = 0; input < eInput_Count; input++) {
			char number[4] = "b";
			const char* what = number;
			if (input < Platform::ePad_Count) {
				what = c_inputs[kind][input];
			}
			else if (input < eInput_Axis) {
				continue; // no recognised pad has them
			}
			else {
				what = c_others[input - eInput_Axis];
			}
			for (i = 0; i < s_cells && strcmp(s_names[i], what); i++) {
			}
			if (i == s_cells) {
				i = NewCell();
				if (i < 0) {
					return;
				}
				s_names[i] = what;
				DrawPad(what);
			}
			s_cellOf[Pad(kind, input)] = (short) i;
		}
	}
	for (int action = 0; action < Input::eAction_Count; action++) {
		i = NewCell();
		if (i < 0) {
			return;
		}
		s_cellOf[eGlyph_Touch + action] = (short) i;
		DrawTouch(action);
	}
	for (int key = 1; key < Platform::eKey_Count; key++) {
		Input::sBinding bind = {Input::eKind_Button, key};
		wchar_t name[64];
		if (Input::BindingName(bind, Input::eDevice_Keyboard, name, 64)) {
			i = NewCell();
			if (i < 0) {
				return;
			}
			s_cellOf[eGlyph_Key + key] = (short) i;
			DrawKey(key, name);
		}
	}
}

// Each size from the one before, four pixels to one; colours count by their alpha.
void Shrink()
{
	unsigned char* from = s_file;
	for (int size = c_size / 2; size >= c_size >> (c_levels - 1); size /= 2) {
		unsigned char* to = from + size * size * 16;
		for (int i = 0; i < size * size; i++) {
			const unsigned char* a = from + (i / size * size * 4 + i % size * 2) * 4;
			const unsigned char* four[4] = {a, a + 4, a + size * 8, a + size * 8 + 4};
			int alpha = 0;
			int sum[3] = {0, 0, 0};
			for (int k = 0; k < 4; k++) {
				alpha += four[k][3];
				for (int c = 0; c < 3; c++) {
					sum[c] += four[k][c] * four[k][3];
				}
			}
			for (int c = 0; c < 3; c++) {
				to[i * 4 + c] = (unsigned char) (alpha ? sum[c] / alpha : 0);
			}
			to[i * 4 + 3] = (unsigned char) (alpha / 4);
		}
		from = to;
	}
}

sSpecialCharIcon* Icon(int p_glyph, float p_scale)
{
	int cell = p_glyph >= 0 && s_page >= 0 ? s_cellOf[p_glyph] : -1;
	if (cell < 0) {
		return 0;
	}
	sSpecialCharIcon& icon = s_icons[p_glyph];
	Code(p_glyph, icon.Code);
	const float cell1 = 1.0f / c_across;
	icon.Texture.Page = s_page;
	icon.Texture.Uv[0].U = cell % c_across * cell1;
	icon.Texture.Uv[0].V = 1.0f - cell / c_across * cell1;
	icon.Texture.Uv[1].U = icon.Texture.Uv[0].U + cell1;
	icon.Texture.Uv[1].V = icon.Texture.Uv[0].V - cell1;
	icon.AspectRatio = 0.75f; // as the game's own
	icon.Scale = p_scale;
	return &icon;
}
} // namespace

void Load()
{
	Draw(); // again each time: the keys' names are in the player's language
	if (s_file) {
		Shrink();
		// The last free place, not the next as LoadTexture takes: the game's textures keep the numbers they always had.
		cTexture* texture = 0;
		for (int i = cRenderer::c_textures - 1; i >= 0 && !texture; i--) {
			if (!gpRenderer->GetTexture(i)->m_inUse) {
				texture = gpRenderer->GetTexture(i);
				s_page = i;
			}
		}
		if (!texture) {
			return;
		}
		texture->m_inUse = 1;
		texture->m_delayed = 0;
		texture->Initialise("", tMapTypeBase, 0);
		texture->m_Id = (short) s_page;
		cTGABitmap image;
		image.SetData(s_file);
		image.SetWidth(c_size);
		image.SetHeight(c_size);
		image.SetBitsPerPixel(32);
		image.SetLevels(c_levels);
		image.SetKind(1);
		image.m_FlagBits = 0;
		image.SetFlag11(1); // alpha
		if (!gpRenderer->UploadTexture(s_page, image, tMapTypeBase, (char*) "")) {
			texture->m_inUse = 0;
			s_page = -1;
		}
		image.SetData(0); // ours, not to be freed
	}
}

void Unload()
{
	if (s_page >= 0) {
		gpRenderer->GetTexture(s_page)->Remove();
		gpRenderer->GetTexture(s_page)->m_inUse = 0;
	}
	s_page = -1;
}

int Pad(int p_kind, int p_input)
{
	return p_kind * eInput_Count + p_input;
}

void Code(int p_glyph, wchar_t* p_out)
{
	static const char s_digits[] = "0123456789abcdef";
	p_out[0] = p_out[1] = '~';
	p_out[2] = '@';
	p_out[3] = s_digits[p_glyph >> 8 & 15];
	p_out[4] = s_digits[p_glyph >> 4 & 15];
	p_out[5] = s_digits[p_glyph & 15];
	p_out[6] = 0;
}

int Find(const wchar_t* p_text, int& p_length)
{
	if (p_text[0] != '~' || p_text[1] != '~') {
		return -1;
	}
	if (p_text[2] == '@') {
		int glyph = 0;
		for (int i = 3; i < 6; i++) {
			wchar_t c = p_text[i];
			if (c >= '0' && c <= '9') {
				glyph = glyph * 16 + c - '0';
			}
			else if (c >= 'a' && c <= 'f') {
				glyph = glyph * 16 + c - 'a' + 10;
			}
			else {
				return -1;
			}
		}
		p_length = 6;
		return glyph < eGlyph_Count ? c_first + glyph : -1;
	}
	// The builder's: the game writes the keypad's keys out.
	static const Input::eAction s_builder[4] = {Input::eAction_RotateLeft, Input::eAction_RotateRight, Input::eAction_PrevBrick,
		Input::eAction_NextBrick};
	int two = p_text[2] && p_text[3] == '2';
	if ((p_text[2] == 'L' || p_text[2] == 'R') && (two || p_text[3] == '1') && Input::HintsOwnKeys() == 0) {
		p_length = 4;
		return c_first + eGlyph_Action + s_builder[two * 2 + (p_text[2] == 'R')];
	}
	return -1;
}

sSpecialCharIcon* Shown(int p_icon)
{
	int glyph = p_icon - c_first;
	float scale = glyph >= 0 && glyph < eGlyph_Action ? 1.05f : 1.4f; // smaller on the binding page, for its rows are close
	if (glyph >= eGlyph_Action && glyph < eGlyph_Action + Input::eAction_Count) {
		glyph = Input::Glyph(glyph - eGlyph_Action);
	}
	else if (glyph < 0) {
		switch (p_icon) {
		case 0: // Enter
			glyph = Input::HintGlyph(Input::eAction_Confirm, 0x1c);
			break;
		case 1: // Escape, and the French one
		case 2:
			glyph = Input::HintGlyph(Input::eAction_Back, 0x01);
			scale = 1.2f; // as theirs, so that a text stays as wide when the device changes
			break;
		case 4:
		case 5:
		case 6:
			glyph = Input::DirectionsGlyph(p_icon - 4);
			break;
		}
	}
	return Icon(glyph, scale);
}
} // namespace Glyphs
