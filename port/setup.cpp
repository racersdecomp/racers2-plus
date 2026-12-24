// PLUS: setup.h, the launcher. There is no game yet: no heap, no font, no renderer. The picture is drawn here, pixel by pixel, and handed
// to the graphics card (or, without one, to the window) as a whole.
#include "port/setup.h"
#include "port/strokes.h"
#include "port/netplay_transport.h"
#include "port/online/online.h"
#include "port/online/server.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "platform/GameFiles.h"
#include "platform/Platform.h"
#include "platform/Replay.h"

#include <SDL3/SDL.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <unistd.h>
#endif
#ifdef __linux__
#define SETUP_STEAM // the package's part for Steam's library
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#endif

using GameFiles::c_path;

namespace Setup
{
namespace
{
int s_chosen;

// --- The picture

Uint32* s_pixels; // blue, green, red
int s_width, s_height;
float s_unit; // a twentieth of the picture's height, or less where it is narrow

const Uint32 c_back = 0x101a3c;
const Uint32 c_panel = 0x1b2a5c;
const Uint32 c_mark = 0x2f55b8;
const Uint32 c_white = 0xffffff;
const Uint32 c_soft = 0xa9b6dc;
const Uint32 c_yellow = 0xffd21e;
const Uint32 c_red = 0xff8a78;

const sLetter c_more[] = {{'(', "30212536"}, {')', "10212516"}, {':', "2122 2425"}, {'_', "0646"}, {'!', "2024 2626"},
	{'?', "01103041422324 2626"}, {'&', "46122130312205163644"}, {'%', "4006 0001 4546"}, {'"', "1011 3031"}, {'>', "113315"},
	{'|', "2026"}, {'~', "0312233443"}, {'@', "332313143440100105163646"}, {'$', "413010010213334445361605 2026"},
	{'{', "3021221304242536"}, {'}', "1021223344242516"}};

void Pixel(int p_x, int p_y, float p_cover, Uint32 p_colour)
{
	Uint32& pixel = s_pixels[p_y * s_width + p_x];
	if (p_cover >= 1.0f) {
		pixel = p_colour;
		return;
	}
	int part = (int) (p_cover * 256.0f);
	Uint32 result = 0;
	for (int shift = 0; shift < 24; shift += 8) {
		int under = pixel >> shift & 255;
		int over = p_colour >> shift & 255;
		result |= (Uint32) (under + (over - under) * part / 256) << shift;
	}
	pixel = result;
}

void Fill(float p_x, float p_y, float p_width, float p_height, Uint32 p_colour)
{
	int right = SDL_min((int) (p_x + p_width), s_width);
	int bottom = SDL_min((int) (p_y + p_height), s_height);
	for (int y = SDL_max((int) p_y, 0); y < bottom; y++) {
		for (int x = SDL_max((int) p_x, 0); x < right; x++) {
			s_pixels[y * s_width + x] = p_colour;
		}
	}
}

// p_half: half its thickness. A point is a line without length.
void Line(float p_x0, float p_y0, float p_x1, float p_y1, float p_half, Uint32 p_colour)
{
	float vx = p_x1 - p_x0;
	float vy = p_y1 - p_y0;
	float length = vx * vx + vy * vy;
	int left = SDL_max((int) (SDL_min(p_x0, p_x1) - p_half - 1), 0);
	int right = SDL_min((int) (SDL_max(p_x0, p_x1) + p_half + 2), s_width);
	int top = SDL_max((int) (SDL_min(p_y0, p_y1) - p_half - 1), 0);
	int bottom = SDL_min((int) (SDL_max(p_y0, p_y1) + p_half + 2), s_height);
	for (int y = top; y < bottom; y++) {
		for (int x = left; x < right; x++) {
			float px = x + 0.5f - p_x0;
			float py = y + 0.5f - p_y0;
			float t = length > 0 ? SDL_clamp((px * vx + py * vy) / length, 0.0f, 1.0f) : 0;
			px -= vx * t;
			py -= vy * t;
			float cover = p_half + 0.5f - sqrtf(px * px + py * py);
			if (cover > 0) {
				Pixel(x, y, cover, p_colour);
			}
		}
	}
}

const char* Strokes(char p_char)
{
	for (size_t i = 0; i < SDL_arraysize(c_letters); i++) {
		if (c_letters[i].m_char == p_char) {
			return c_letters[i].m_strokes;
		}
	}
	for (size_t i = 0; i < SDL_arraysize(c_more); i++) {
		if (c_more[i].m_char == p_char) {
			return c_more[i].m_strokes;
		}
	}
	return "";
}

// The next letter: small ones are capitals, smaller. What has no strokes shows its letter without accents, or "?".
char Letter(const char** p_text, float* p_scale)
{
	Uint32 c = SDL_StepUTF8(p_text, NULL);
	if (c >= 0xc0 && c < 0x100) {
		c = "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYTSaaaaaaaceeeeiiiidnooooo/ouuuuyty"[c - 0xc0];
	}
	*p_scale = 1.0f;
	if (c >= 'a' && c <= 'z') {
		*p_scale = 0.8f;
		c -= 'a' - 'A';
	}
	return c == ' ' ? ' ' : c < 0x80 && *Strokes((char) c) ? (char) c : '?';
}

float TextWidth(const char* p_text, float p_height)
{
	float width = 0;
	while (*p_text) {
		float scale;
		Letter(&p_text, &scale);
		width += 5.8f * scale * p_height / 6.0f * 0.85f;
	}
	return width;
}

// p_y: the capitals' upper edge; p_height: theirs. Returns where the text ends.
float Text(const char* p_text, float p_x, float p_y, float p_height, Uint32 p_colour)
{
	while (*p_text) {
		float scale;
		char letter = Letter(&p_text, &scale);
		float sy = p_height / 6.0f * scale;
		float sx = sy * 0.85f;
		float top = p_y + p_height * (1.0f - scale);
		float x0 = 0;
		float y0 = 0;
		int have = 0;
		for (const char* s = letter == ' ' ? "" : Strokes(letter); *s; s++) {
			if (*s == ' ') {
				have = 0;
				continue;
			}
			float x1 = p_x + (s[0] - '0') * sx;
			float y1 = top + (s[1] - '0') * sy;
			s++;
			if (have) {
				Line(x0, y0, x1, y1, SDL_max(p_height * 0.075f, 0.7f), p_colour);
			}
			have = 1;
			x0 = x1;
			y0 = y1;
		}
		p_x += 5.8f * sx;
	}
	return p_x;
}

// In lines of p_width at most. Returns the y below them.
float Wrapped(const char* p_text, float p_x, float p_y, float p_width, float p_height, Uint32 p_colour)
{
	char line[512] = "";
	while (*p_text) {
		size_t word = strcspn(p_text, " \n");
		char longer[512];
		SDL_snprintf(longer, sizeof(longer), "%s%s%.*s", line, line[0] ? " " : "", (int) word, p_text);
		if (line[0] && TextWidth(longer, p_height) > p_width) {
			Text(line, p_x, p_y, p_height, p_colour);
			p_y += p_height * 1.7f;
			SDL_snprintf(longer, sizeof(longer), "%.*s", (int) word, p_text);
		}
		SDL_strlcpy(line, longer, sizeof(line));
		p_text += word;
		if (*p_text == '\n') {
			Text(line, p_x, p_y, p_height, p_colour);
			p_y += p_height * 1.7f;
			line[0] = 0;
		}
		p_text += *p_text != 0;
	}
	if (line[0]) {
		Text(line, p_x, p_y, p_height, p_colour);
		p_y += p_height * 1.7f;
	}
	return p_y;
}

// A path that is too long loses its middle: the start says which disk, the end what it is.
void Fitted(const char* p_text, float p_x, float p_y, float p_width, float p_height, Uint32 p_colour)
{
	char text[c_path + 8];
	SDL_strlcpy(text, p_text, sizeof(text));
#ifdef _WIN32
	for (char* c = text; *c; c++) {
		if (*c == '/') {
			*c = '\\';
		}
	}
#endif
	size_t length = strlen(text);
	size_t keep = 12;
	size_t from = keep;
	while (TextWidth(text, p_height) > p_width && from + 4 < length) {
		char shorter[c_path + 8];
		from++;
		while (from < length && (p_text[from] & 0xc0) == 0x80) {
			from++;
		}
		size_t start = SDL_min(keep, length);
		while (start && (p_text[start] & 0xc0) == 0x80) {
			start--;
		}
		SDL_snprintf(shorter, sizeof(shorter), "%.*s...%s", (int) start, p_text, p_text + from);
		SDL_strlcpy(text, shorter, sizeof(text));
#ifdef _WIN32
		for (char* c = text; *c; c++) {
			if (*c == '/') {
				*c = '\\';
			}
		}
#endif
	}
	Text(text, p_x, p_y, p_height, p_colour);
}

// --- To the screen

SDL_GPUDevice* s_gpu;
SDL_GPUTexture* s_texture;
SDL_GPUTransferBuffer* s_transfer;
int s_textureWidth, s_textureHeight;
int s_dirty = 1;

void OpenPicture()
{
	if (Replay::Active() && !getenv("LR2_REPLAY_SHOWN")) {
		return; // nobody looks
	}
	SDL_Window* window = (SDL_Window*) Platform::SdlWindow();
	s_gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL, false, NULL);
	if (s_gpu && !SDL_ClaimWindowForGPUDevice(s_gpu, window)) {
		SDL_DestroyGPUDevice(s_gpu);
		s_gpu = NULL;
	}
}

void ReleasePicture()
{
	if (s_texture) {
		SDL_ReleaseGPUTexture(s_gpu, s_texture);
		SDL_ReleaseGPUTransferBuffer(s_gpu, s_transfer);
		s_texture = NULL;
		s_transfer = NULL;
	}
}

void ClosePicture()
{
	if (s_gpu) {
		SDL_WaitForGPUIdle(s_gpu);
		ReleasePicture();
		SDL_ReleaseWindowFromGPUDevice(s_gpu, (SDL_Window*) Platform::SdlWindow());
		SDL_DestroyGPUDevice(s_gpu);
		s_gpu = NULL;
	}
	SDL_free(s_pixels);
	s_pixels = NULL;
}

int ShowByCard()
{
	if (!s_texture || s_textureWidth != s_width || s_textureHeight != s_height) {
		ReleasePicture();
		SDL_GPUTextureCreateInfo info;
		SDL_zero(info);
		info.type = SDL_GPU_TEXTURETYPE_2D;
		info.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
		info.width = s_width;
		info.height = s_height;
		info.layer_count_or_depth = 1;
		info.num_levels = 1;
		s_texture = SDL_CreateGPUTexture(s_gpu, &info);
		SDL_GPUTransferBufferCreateInfo buffer;
		SDL_zero(buffer);
		buffer.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		buffer.size = s_width * s_height * 4;
		s_transfer = SDL_CreateGPUTransferBuffer(s_gpu, &buffer);
		s_textureWidth = s_width;
		s_textureHeight = s_height;
		if (!s_texture || !s_transfer) {
			return 0;
		}
	}
	SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(s_gpu);
	if (!commands) {
		return 0;
	}
	SDL_GPUTexture* screen = NULL;
	Uint32 width = 0;
	Uint32 height = 0;
	if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, (SDL_Window*) Platform::SdlWindow(), &screen, &width, &height)) {
		SDL_CancelGPUCommandBuffer(commands);
		return 0;
	}
	if (screen) { // else minimised
		void* data = SDL_MapGPUTransferBuffer(s_gpu, s_transfer, true);
		if (data) {
			memcpy(data, s_pixels, s_width * s_height * 4);
			SDL_UnmapGPUTransferBuffer(s_gpu, s_transfer);
		}
		SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
		SDL_GPUTextureTransferInfo from;
		SDL_zero(from);
		from.transfer_buffer = s_transfer;
		SDL_GPUTextureRegion to;
		SDL_zero(to);
		to.texture = s_texture;
		to.w = s_width;
		to.h = s_height;
		to.d = 1;
		SDL_UploadToGPUTexture(pass, &from, &to, true);
		SDL_EndGPUCopyPass(pass);
		SDL_GPUBlitInfo blit;
		SDL_zero(blit);
		blit.source.texture = s_texture;
		blit.source.w = s_width;
		blit.source.h = s_height;
		blit.destination.texture = screen;
		blit.destination.w = width;
		blit.destination.h = height;
		blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
		blit.filter = SDL_GPU_FILTER_LINEAR;
		SDL_BlitGPUTexture(commands, &blit);
	}
	return SDL_SubmitGPUCommandBuffer(commands) && screen;
}

void ShowPicture()
{
	if (Replay::Active() && !getenv("LR2_REPLAY_SHOWN")) {
		return;
	}
	if (s_gpu) {
		s_dirty = !ShowByCard();
		return;
	}
	SDL_Window* window = (SDL_Window*) Platform::SdlWindow();
	SDL_Surface* surface = SDL_GetWindowSurface(window);
	SDL_Surface* picture = SDL_CreateSurfaceFrom(s_width, s_height, SDL_PIXELFORMAT_XRGB8888, s_pixels, s_width * 4);
	if (surface && picture) {
		SDL_BlitSurface(picture, NULL, surface, NULL);
		SDL_UpdateWindowSurface(window);
	}
	SDL_DestroySurface(picture);
	s_dirty = 0;
}

// A scripted run's pictures (platform/Replay.h): setup-<frame>.bmp for the frames in LR2_FRAMEDUMP.
void DumpPicture(unsigned int p_frame)
{
	const char* list = getenv("LR2_FRAMEDUMP");
	const char* dir = getenv("LR2_FRAMEDUMP_DIR");
	while (Replay::Active() && dir && list && *list) {
		if ((unsigned int) strtoul(list, NULL, 10) == p_frame) {
			char path[c_path];
			SDL_snprintf(path, sizeof(path), "%s/setup-%06u.bmp", dir, p_frame);
			SDL_Surface* picture = SDL_CreateSurfaceFrom(s_width, s_height, SDL_PIXELFORMAT_XRGB8888, s_pixels, s_width * 4);
			SDL_Surface* plain = SDL_ConvertSurface(picture, SDL_PIXELFORMAT_BGR24);
			SDL_SaveBMP(plain, path);
			SDL_DestroySurface(plain);
			SDL_DestroySurface(picture);
			return;
		}
		list = strchr(list, ',');
		list = list ? list + 1 : NULL;
	}
}

// --- Input: the arrows, Enter and Escape; the d-pad or the left stick, A and B; the mouse

enum { eDo_Up = 1, eDo_Down = 2, eDo_PageUp = 4, eDo_PageDown = 8, eDo_Yes = 16, eDo_No = 32, eDo_Left = 64, eDo_Right = 128,
	eDo_Delete = 256, eDo_Done = 512 /* these two on the page for typing only */ };
int s_typing; // the page for typing is there: Enter and Backspace come as text
int s_lastPad = -1; // the pad used last; -1: the keyboard
unsigned int s_before, s_repeat;
int s_pointed; // the mouse has moved: what is under it is marked
int s_clicked;
float s_mouseX, s_mouseY;

unsigned int ReadInput()
{
	unsigned int now = 0;
	unsigned char keys[Platform::eKey_Count];
	Platform::ReadKeyboard(keys);
	static const struct {
		unsigned char m_key;
		unsigned char m_text; // comes as text too
		unsigned short m_do;
	} c_keys[] = {{0xc8, 0, eDo_Up}, {0xd0, 0, eDo_Down}, {0xc9, 0, eDo_PageUp}, {0xd1, 0, eDo_PageDown}, {0xcb, 0, eDo_Left}, {0xcd, 0, eDo_Right},
		{0x1c, 1, eDo_Yes}, {0x9c, 1, eDo_Yes}, {0x39, 0, eDo_Yes}, {0x01, 0, eDo_No}, {0x0e, 1, eDo_No}};
	for (size_t i = 0; i < SDL_arraysize(c_keys); i++) {
		if (keys[c_keys[i].m_key] && !(s_typing && c_keys[i].m_text)) {
			now |= c_keys[i].m_do;
			s_lastPad = -1;
		}
	}
	int pads = Platform::GamepadCount();
	for (int i = 0; i < pads; i++) {
		Platform::sGamepad pad;
		Platform::ReadGamepad(i, &pad);
		unsigned int bits = 0;
		bits |= pad.m_Buttons[Platform::ePad_Up] || pad.m_Axes[1] < -128 ? eDo_Up : 0;
		bits |= pad.m_Buttons[Platform::ePad_Down] || pad.m_Axes[1] > 128 ? eDo_Down : 0;
		bits |= pad.m_Buttons[Platform::ePad_LeftShoulder] ? eDo_PageUp : 0;
		bits |= pad.m_Buttons[Platform::ePad_RightShoulder] ? eDo_PageDown : 0;
		int sideways = SDL_abs(pad.m_Axes[0]) > SDL_abs(pad.m_Axes[1]);
		bits |= pad.m_Buttons[Platform::ePad_Left] || (sideways && pad.m_Axes[0] < -128) ? eDo_Left : 0;
		bits |= pad.m_Buttons[Platform::ePad_Right] || (sideways && pad.m_Axes[0] > 128) ? eDo_Right : 0;
		bits |= pad.m_Buttons[Platform::ePad_A] ? eDo_Yes : 0;
		bits |= pad.m_Buttons[Platform::ePad_Start] ? s_typing ? eDo_Done : eDo_Yes : 0;
		bits |= s_typing && pad.m_Buttons[Platform::ePad_X] ? eDo_Delete : 0;
		bits |= pad.m_Buttons[Platform::ePad_B] ? eDo_No : 0;
		if (bits) {
			s_lastPad = i;
			now |= bits;
		}
	}

	// Once when it goes down; the directions again and again while held.
	unsigned int time = Platform::Milliseconds();
	unsigned int result = now & ~s_before;
	if (result) {
		s_repeat = time + 400;
	}
	else if (now && time >= s_repeat && now == s_before) {
		result = now & (eDo_Up | eDo_Down | eDo_PageUp | eDo_PageDown | eDo_Left | eDo_Right | eDo_Delete);
		s_repeat = time + 80;
	}
	s_before = now;

	Platform::sMouse mouse;
	static unsigned char s_button;
	Platform::ReadMouse(&mouse);
	s_pointed = mouse.m_X || mouse.m_Y;
	s_clicked = 0;
	if (!Replay::Active()) {
		SDL_GetMouseState(&s_mouseX, &s_mouseY);
		float density = SDL_GetWindowPixelDensity((SDL_Window*) Platform::SdlWindow());
		s_mouseX *= density;
		s_mouseY *= density;
		s_clicked = mouse.m_Buttons[0] && !s_button;
		if (mouse.m_Buttons[1]) {
			result |= eDo_No & ~s_button;
		}
		s_button = mouse.m_Buttons[0] ? 1 : mouse.m_Buttons[1] ? eDo_No : 0;
		result |= mouse.m_Wheel > 0 ? eDo_Up : mouse.m_Wheel < 0 ? eDo_Down : 0;
	}
	if (s_pointed || s_clicked) {
		s_lastPad = -1;
	}
	return result;
}

// --- The pages: a heading, a text, a list to pick from

struct sItem {
	char m_Label[c_path];
	char m_Detail[c_path]; // a second, smaller line
	char m_Value[64];      // ePage_Settings: what left and right change
	int m_Id;
};
enum { eId_Play = -20, eId_Files, eId_Settings, eId_Online, eId_Address, eId_Usual, eId_Check, eId_Steam, eId_SteamAdd, eId_SteamRemove };
enum { eId_Browse = -1, eId_Again = -2, eId_Quit = -3, eId_Up = -4, eId_Use = -5, eId_Copy = -6, eId_Back = -7, eId_Start = -8, eId_Skip = -9 };

enum ePage { ePage_Home, ePage_Settings, ePage_Online, ePage_Type, ePage_Search, ePage_Places, ePage_Folder, ePage_Found, ePage_Copy, ePage_Message,
	ePage_Update, ePage_Steam };
ePage s_page;
ePage s_from; // the page the player came from to ePage_Found or a message: the search, the places or a folder
int s_again;  // the message is about a copy: back to ePage_Found

sItem* s_items;
int s_count, s_room, s_at, s_top, s_shown;
float s_listY, s_rowHeight;
float s_valueX; // the middle of the settings' values
char s_heading[128];
char s_text[2048];
char s_status[c_path];
char s_message[1024];
int s_isError;

GameFiles::sScan* s_scan;
int s_scanning;
int s_listed; // of the results
int s_touched; // the player has moved: the search leaves the mark alone
GameFiles::sSource s_source;
GameFiles::sCopy* s_copy;
char s_folder[c_path];
char s_places[16][c_path];
char s_game[c_path]; // the game's files; empty: none yet
int s_here;          // they are where the program was started: it always uses them then
char s_typed[PlusSettings::c_roomsLength];
int s_key; // the one marked on ePage_Type
int s_enterFree; // Enter has been let go since that page came: from then on it ends it
int s_done;

void ClearList(const char* p_heading, const char* p_text)
{
	s_count = s_at = s_top = 0;
	SDL_strlcpy(s_heading, p_heading, sizeof(s_heading));
	SDL_strlcpy(s_text, p_text, sizeof(s_text));
	s_status[0] = 0;
	s_dirty = 1;
}

void AddItem(int p_id, const char* p_label, const char* p_detail)
{
	if (s_count == s_room) {
		int room = s_room ? s_room * 2 : 32;
		sItem* items = (sItem*) SDL_realloc(s_items, room * sizeof(sItem));
		if (!items) {
			return;
		}
		s_items = items;
		s_room = room;
	}
	sItem* item = &s_items[s_count++];
	item->m_Id = p_id;
	SDL_strlcpy(item->m_Label, p_label, sizeof(item->m_Label));
	SDL_strlcpy(item->m_Detail, p_detail, sizeof(item->m_Detail));
	item->m_Value[0] = 0;
}

#ifdef SETUP_STEAM
// In headers for the file list's sake: port/CMakeLists.txt is part of netplay's version (tools/netplay_build.py), and a player's program
// need not become another version over Steam's pictures.
#include "port/linux/steam_art.h"
#include "port/linux/steam_shortcut.h"

// --- The page for Steam's library

Uint64 s_steamLook; // when to look again whether it was done: something waits for Steam to close; 0: nothing does

void SteamPage(const char* p_text)
{
	int plain;
	int there = InSteam(&plain);
	ClearList("Steam's library", p_text ? p_text : there ? "It is in the library." : "");
	AddItem(eId_SteamAdd, there ? "Do it again" : "Add to Steam", "");
	if (there) {
		AddItem(eId_SteamRemove, "Remove from Steam", "");
	}
	AddItem(eId_Back, "Back", "");
	s_page = ePage_Steam;
}

void SteamDo(int p_flags)
{
	s_steamLook = 0;
	s_quiet = 1;
	int result = SteamShortcut(s_game, p_flags);
	s_quiet = 0;
	SDL_Log("launcher: Steam: %s", s_told);
	if (result == eResult_SteamRuns) {
		// Something else waits for it: this program ends with Steam, if Steam started it.
		char script[c_path];
		const char* own = SDL_GetBasePath();
		SDL_snprintf(script, sizeof(script), "%sadd-to-steam.sh", own ? own : "");
		const char* arguments[] = {"sh", script, "--later", p_flags & eSteam_Remove ? "--remove" : NULL, NULL};
		SDL_Process* process = SDL_CreateProcess(arguments, false);
		int code = -1;
		if (process) {
			SDL_WaitProcess(process, true, &code);
			SDL_DestroyProcess(process);
		}
		char text[1024];
		if (code) {
			SDL_snprintf(text, sizeof(text), "Steam is running. Close it, start launcher.sh from the desktop and do this again.");
		}
		else {
			SDL_snprintf(text, sizeof(text), "Steam is running. %s when it closes.\nGaming Mode: STEAM button > Power > Switch to Desktop\nDesktop: Steam > Exit\n"
				"Not if the computer is restarted or switched off instead.", p_flags & eSteam_Remove ? "Removed" : "Added");
			s_steamLook = SDL_GetTicks() + 1000;
		}
		SteamPage(text);
		return;
	}
	SteamPage(result == eResult_Done ? p_flags & eSteam_Remove ? "Removed. Steam shows it from its next start." :
		"Done. Steam shows it from its next start." : result == eResult_NoSteam ? "No Steam was found here that somebody has signed in to." : s_told);
}
#endif

// --- The first page

void SettingText(int p_setting, char* p_out, int p_size);

void HomePage(int p_mark)
{
	char detail[c_path];
	ClearList(s_game[0] ? "Ready to race" : "Welcome", s_game[0] ? "" :
		"Your own copy of LEGO Racers 2 (PC, 2001) is needed.");
	if (s_game[0]) {
		AddItem(eId_Play, "PLAY", s_game);
	}
	if (!s_here) {
		AddItem(eId_Files, s_game[0] ? "Use other game files" : "Find the game's files", s_game[0] ? "" : "Disc, disc image or installed game");
	}
	SettingText(0, detail, sizeof(detail));
	for (int i = 1; i < 3; i++) {
		char more[64];
		SettingText(i, more, sizeof(more));
		SDL_strlcat(detail, ", ", sizeof(detail));
		SDL_strlcat(detail, more, sizeof(detail));
	}
	AddItem(eId_Settings, "Settings", detail);
	const char* rooms = Net::RoomService();
	AddItem(eId_Online, "Online play", *rooms ? rooms : "No room service is set");
#ifdef SETUP_STEAM
	char target[c_path];
	if (SteamTarget(target)) {
		FindSteamUsers();
		if (s_userCount) {
			int plain;
			AddItem(eId_Steam, "Add to Steam", InSteam(&plain) ? "In the library" : "");
		}
	}
#endif
	AddItem(eId_Quit, "Quit", "");
	for (int i = 0; i < s_count; i++) {
		if (s_items[i].m_Id == p_mark) {
			s_at = i;
		}
	}
	s_page = ePage_Home;
}

// --- The settings: those of the game's own menus (Menu.cpp PlusGraphicsPage), kept in the same place (Plus Settings.h)

enum eSettingRow { eRow_Display, eRow_Size, eRow_Limit, eRow_Distance, eRow_Renderer, eRow_Effects, eRow_Music, eRow_Language, eRow_Updates,
	eRow_Count };
const int c_limits[] = {0, 30, 60, 90, 120, 144, 165, 240, PlusSettings::c_noLimit};
const char* const c_languages[9] = {"Dansk", "Nederlands", "English (UK)", "English (US)", "Fran\xc3\xa7" "ais", "Deutsch", "Italiano",
	"Espa\xc3\xb1ol", "Svenska"};
int s_sizes[64][2];
int s_sizeCount;

void AddSize(int p_width, int p_height, int p_most)
{
	int screenWidth;
	int screenHeight;
	Platform::GetDesktopSize(&screenWidth, &screenHeight);
	if (s_sizeCount >= p_most || p_width < 640 || p_height < 480 || p_width > screenWidth || p_height > screenHeight) {
		return; // the game ignores one larger than the screen
	}
	int at = 1;
	for (; at < s_sizeCount && (s_sizes[at][0] < p_width || (s_sizes[at][0] == p_width && s_sizes[at][1] <= p_height)); at++) {
		if (s_sizes[at][0] == p_width && s_sizes[at][1] == p_height) {
			return;
		}
	}
	memmove(s_sizes + at + 1, s_sizes + at, (s_sizeCount - at) * sizeof(s_sizes[0]));
	s_sizes[at][0] = p_width;
	s_sizes[at][1] = p_height;
	s_sizeCount++;
}

// As the game lists them (gfx/DeviceSDL.cpp ListModes): the driver's, and the usual heights in the screen's own shape where a
// picture is scaled to the screen. The first is the screen's own (0 x 0).
void ListSizes()
{
	s_sizes[0][0] = s_sizes[0][1] = 0;
	s_sizeCount = 1;
	const int most = SDL_arraysize(s_sizes);
	int count = 0;
	SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &count);
	for (int i = 0; modes && i < count; i++) {
		AddSize(modes[i]->w, modes[i]->h, most - 14);
	}
	SDL_free(modes);
#ifndef _WIN32
	static const int c_heights[] = {480, 540, 600, 720, 800, 900, 1080, 1200, 1440, 1600, 1800, 2160};
	int width;
	int height;
	Platform::GetDesktopSize(&width, &height);
	for (size_t i = 0; i < SDL_arraysize(c_heights) && height; i++) {
		if (c_heights[i] < height) {
			AddSize((c_heights[i] * width / height + 1) & ~1, c_heights[i], most - 1);
		}
	}
#endif
	if (PlusSettings::Get(PlusSettings::eWidth) > 0) {
		AddSize(PlusSettings::Get(PlusSettings::eWidth), PlusSettings::Get(PlusSettings::eHeight), most);
	}
}

// The packages renew themselves (port/linux/lr2.sh and port/windows/start.cpp, which say in LR2_INSTALL where they are installed), unless this file
// is there.
int UpdatesOff(char* p_path)
{
	const char* install = SDL_getenv("LR2_INSTALL");
	SDL_PathInfo info;
	SDL_snprintf(p_path, c_path, "%s/updates/off", install ? install : "");
	return install && SDL_GetPathInfo(p_path, &info);
}

void SetUpdates(int p_off)
{
	char path[c_path];
	if (UpdatesOff(path) == p_off) {
		return;
	}
	if (!p_off) {
		SDL_RemovePath(path);
		return;
	}
	*strrchr(path, '/') = 0;
	SDL_CreateDirectory(path);
	UpdatesOff(path);
	SDL_SaveFile(path, "", 0);
}

int Setting(PlusSettings::eSetting p_setting, int p_otherwise)
{
	int value = PlusSettings::Get(p_setting);
	return value == PlusSettings::c_unset ? p_otherwise : value;
}

int HasRow(int p_row)
{
	switch (p_row) {
	case eRow_Renderer:
#if defined(_WIN32) && !defined(_WIN64)
		return !SDL_getenv("LR2_GFX");
#else
		return 0; // there is only one
#endif
	case eRow_Language: {
		unsigned int languages = s_game[0] ? GameFiles::Languages(s_game) : 0;
		return (languages & (languages - 1)) != 0;
	}
	case eRow_Updates:
		return SDL_getenv("LR2_INSTALL") != NULL;
	default:
		return 1;
	}
}

// Each row is a list of values: how many, and which is chosen.
int RowCount(int p_row)
{
	static const int c_counts[eRow_Count] = {2, 0, SDL_arraysize(c_limits), PlusSettings::eDistance_Count, 2, 11, 11, 9, 2};
	return p_row == eRow_Size ? s_sizeCount : c_counts[p_row];
}

int RowValue(int p_row)
{
	int i;
	char path[c_path];
	switch (p_row) {
	case eRow_Updates:
		return UpdatesOff(path);
	case eRow_Display:
		return PlusSettings::WantsWindow();
	case eRow_Size:
		for (i = s_sizeCount - 1; i > 0; i--) {
			if (s_sizes[i][0] == PlusSettings::Get(PlusSettings::eWidth) && s_sizes[i][1] == PlusSettings::Get(PlusSettings::eHeight)) {
				break;
			}
		}
		return SDL_max(i, 0);
	case eRow_Limit:
		for (i = SDL_arraysize(c_limits) - 1; i > 0 && c_limits[i] != PlusSettings::Get(PlusSettings::eFrameLimit); i--) {
		}
		return i;
	case eRow_Distance:
		return Setting(PlusSettings::eDrawDistance, PlusSettings::eDistance_Far); // what the detail level gives at the start
	case eRow_Renderer:
		return Setting(PlusSettings::eRenderer, PlusSettings::eRenderer_SDL);
	case eRow_Effects:
		return (Setting(PlusSettings::eSfxVolume, 800) + 50) / 100; // 0.8: InitialiseGameData
	case eRow_Music:
		return (Setting(PlusSettings::eMusicVolume, 800) + 50) / 100;
	default:
		return SDL_clamp(PlusSettings::Language(), 0, 8);
	}
}

void SetRow(int p_row, int p_value)
{
	switch (p_row) {
	case eRow_Display:
		PlusSettings::Set(PlusSettings::eWindowed, p_value);
		// The size of the one says nothing about the other.
		PlusSettings::Set(PlusSettings::eWidth, 0);
		PlusSettings::Set(PlusSettings::eHeight, 0);
		break;
	case eRow_Size:
		PlusSettings::Set(PlusSettings::eWidth, s_sizes[p_value][0]);
		PlusSettings::Set(PlusSettings::eHeight, s_sizes[p_value][1]);
		break;
	case eRow_Limit:
		PlusSettings::Set(PlusSettings::eFrameLimit, c_limits[p_value]);
		break;
	case eRow_Distance:
		PlusSettings::Set(PlusSettings::eDrawDistance, p_value);
		break;
	case eRow_Renderer:
		PlusSettings::Set(PlusSettings::eRenderer, p_value);
		break;
	case eRow_Effects:
		PlusSettings::Set(PlusSettings::eSfxVolume, p_value * 100);
		break;
	case eRow_Music:
		PlusSettings::Set(PlusSettings::eMusicVolume, p_value * 100);
		break;
	case eRow_Language:
		PlusSettings::SetLanguage(p_value);
		break;
	case eRow_Updates:
		SetUpdates(p_value);
		break;
	}
}

void SettingText(int p_row, char* p_out, int p_size)
{
	static const char* const c_distances[] = {"Near", "Medium", "Far", "Furthest"};
	int value = RowValue(p_row);
	switch (p_row) {
	case eRow_Display:
		SDL_strlcpy(p_out, value ? "Window" : "Full screen", p_size);
		break;
	case eRow_Size:
		if (value) {
			SDL_snprintf(p_out, p_size, "%d x %d", s_sizes[value][0], s_sizes[value][1]);
		}
		else {
			SDL_strlcpy(p_out, RowValue(eRow_Display) ? "3/4 of the screen" : "The screen's own size", p_size);
		}
		break;
	case eRow_Limit:
		if (!value) {
			SDL_snprintf(p_out, p_size, "The screen's rate (%d)", Platform::GetDesktopRefresh());
		}
		else if (c_limits[value] == PlusSettings::c_noLimit) {
			SDL_strlcpy(p_out, "No limit", p_size);
		}
		else {
			SDL_snprintf(p_out, p_size, "%d a second", c_limits[value]);
		}
		break;
	case eRow_Distance:
		SDL_strlcpy(p_out, c_distances[value], p_size);
		break;
	case eRow_Renderer:
		SDL_strlcpy(p_out, value == PlusSettings::eRenderer_D3D8 ? "Direct3D 8" : "SDL", p_size);
		break;
	case eRow_Effects:
	case eRow_Music:
		SDL_snprintf(p_out, p_size, value ? "%d %%" : "Off", value * 10);
		break;
	case eRow_Updates:
		SDL_strlcpy(p_out, value ? "Off" : "Automatic", p_size);
		break;
	default:
		SDL_strlcpy(p_out, c_languages[value], p_size);
		break;
	}
}

void SettingsPage()
{
	static const char* const c_rows[eRow_Count] = {"Display", "Picture size", "Frame rate limit", "Draw distance", "Renderer", "Sound effects",
		"Music", "Language", "Updates"};
	ClearList("Settings", "");
	for (int i = 0; i < eRow_Count; i++) {
		if (HasRow(i)) {
			AddItem(i, c_rows[i], "");
			SettingText(i, s_items[s_count - 1].m_Value, sizeof(s_items[0].m_Value));
		}
	}
	AddItem(eId_Back, "Back", "");
	s_page = ePage_Settings;
}

void Change(int p_by, int p_around)
{
	int row = s_items[s_at].m_Id;
	if (row < 0) {
		return;
	}
	int count = RowCount(row);
	int value = RowValue(row);
	unsigned int languages = row == eRow_Language ? GameFiles::Languages(s_game) : ~0u;
	for (int i = 0; i < count; i++) {
		value += p_by;
		if (value < 0 || value >= count) {
			if (!p_around) {
				return;
			}
			value = value < 0 ? count - 1 : 0;
		}
		if (languages >> SDL_min(value, 31) & 1) {
			break;
		}
	}
	SetRow(row, value);
	for (int i = 0; i < s_count; i++) { // the size's follows the display's
		if (s_items[i].m_Id >= 0) {
			SettingText(s_items[i].m_Id, s_items[i].m_Value, sizeof(s_items[i].m_Value));
		}
	}
	s_dirty = 1;
}

// --- Online play: where the room service is, and whether it answers

const Online::sApi* s_online; // while a check goes on
Uint64 s_checkUntil;
int s_onlineUsed;

void StopCheck()
{
	if (s_online) {
		s_online->SocketClose();
		s_online = NULL;
	}
}

void OnlinePage()
{
	Net::eRooms from;
	const char* rooms = Net::RoomService(&from);
	char text[1024];
	SDL_snprintf(text, sizeof(text), "%s%s", *rooms ? rooms : "No address", from == Net::eRooms_Switch ? "\nSet by /roomserver" :
		from == Net::eRooms_Environment ? "\nSet by LR2_ROOMS" : "");
	ClearList("Online play", text);
	AddItem(eId_Check, "Check whether it answers", "");
	AddItem(eId_Address, "Change the address", "");
	if (*PlusSettings::Rooms()) {
		AddItem(eId_Usual, "Back to the usual address", "");
	}
	AddItem(eId_Back, "Back", "");
	s_page = ePage_Online;
}

void CheckResult(const char* p_text)
{
	StopCheck();
	SDL_strlcpy(s_status, p_text, sizeof(s_status));
	SDL_Log("launcher: %s: %s", Net::RoomService(), p_text);
	s_dirty = 1;
}

void StartCheck()
{
	static char s_authorities[c_path];
	char url[300];
	StopCheck();
	const Online::sApi* online = Online::Get();
	if (!online) {
		CheckResult("The part for online play (lr2online) is missing beside the program.");
		return;
	}
	if (!*Net::RoomService()) {
		CheckResult("No address is set.");
		return;
	}
	if (!Net::MayAskRooms()) {
		CheckResult("Not asked: this is a test.");
		return;
	}
	// No room has this name: the service says so, and nothing is opened there.
	SDL_snprintf(url, sizeof(url), "%s/v1/check", Net::RoomService());
	NetSystem::BesideProgram(s_authorities, sizeof(s_authorities), "cacert.pem");
	CheckResult("Asking ...");
	s_online = online;
	s_onlineUsed = 1;
	s_checkUntil = SDL_GetTicks() + 12000;
	online->Socket(url, s_authorities);
}

void WorkOnCheck()
{
	static char s_data[Online::c_maxText];
	Online::sEvent event;
	while (s_online && s_online->Poll(event, s_data, sizeof(s_data))) {
		if (event.type == Online::eSocketText) {
			CheckResult(!strncmp(s_data, "no version", 10) ? "It answers, but it is for another version of the game." : !strncmp(s_data, "no ", 3) ?
				"It answers." : "Something answers there, but it is not a room service.");
		}
		else if (event.type == Online::eSocketClosed) {
			char text[c_path];
			SDL_Log("launcher: room service: %s", s_data);
			SDL_snprintf(text, sizeof(text), "No room service answers there (%s).", event.size ? s_data : "closed");
			CheckResult(text);
		}
	}
	if (s_online && SDL_GetTicks() > s_checkUntil) {
		CheckResult("No answer. Is the address right, and is this computer online?");
	}
	if (s_online && Replay::Active()) {
		SDL_Delay(5); // a script's clock does not wait for the network
	}
}

// Typing it: on a keyboard, or key by key on the screen.
const char* const c_keyRows[] = {"1234567890", "abcdefghij", "klmnopqrst", "uvwxyz.-:/"};
const char* const c_wideKeys[] = {"wss://", "Delete", "Usual", "Cancel", "Done"};
enum { c_keyColumns = 10, c_plainKeys = 40, c_keyCount = 45 };
enum { eKey_Scheme = c_plainKeys, eKey_Delete, eKey_Usual, eKey_Cancel, eKey_Done };

void TypePage()
{
	SDL_strlcpy(s_typed, Net::RoomService(), sizeof(s_typed));
	ClearList("Address of the room service", "");
	s_page = ePage_Type;
	s_typing = 1;
	s_key = eKey_Done;
	s_count = 0;
	s_enterFree = 0;
	s_before = ~0u; // what is still held was for the page before
	SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0"); // not Steam's over ours
	Platform::SetTextInput(1);
}

void EndTyping()
{
	Platform::SetTextInput(0);
	s_typing = 0;
	s_before = ~0u;
	OnlinePage();
	s_at = 1;
}

void Type(const char* p_text)
{
	for (; *p_text; p_text++) {
		size_t length = strlen(s_typed);
		if (*p_text > ' ' && *p_text <= '~' && length + 1 < sizeof(s_typed)) {
			s_typed[length] = *p_text;
			s_typed[length + 1] = 0;
		}
	}
	s_status[0] = 0;
	s_dirty = 1;
}

void Untype()
{
	size_t length = strlen(s_typed);
	if (length) {
		s_typed[length - 1] = 0;
	}
	s_status[0] = 0;
	s_dirty = 1;
}

// What was typed as an address; 0: it cannot be one.
int MakeAddress(char* p_out, int p_size)
{
	static const char* const c_schemes[][2] = {{"wss://", "wss://"}, {"ws://", "ws://"}, {"https://", "wss://"}, {"http://", "ws://"}, {"", "wss://"}};
	for (size_t i = 0; i < SDL_arraysize(c_schemes); i++) {
		size_t length = strlen(c_schemes[i][0]);
		if (SDL_strncasecmp(s_typed, c_schemes[i][0], length)) {
			continue;
		}
		const char* host = s_typed + length;
		SDL_snprintf(p_out, p_size, "%s%s", c_schemes[i][1], host);
		size_t end = strlen(p_out);
		while (end && p_out[end - 1] == '/') {
			p_out[--end] = 0;
		}
		return SDL_isalnum((unsigned char) *host) || *host == '[' ? !strstr(host, "://") && !strpbrk(host, "?#@\\\"") : 0;
	}
	return 0;
}

void FinishTyping()
{
	char address[PlusSettings::c_roomsLength];
	if (!s_typed[0]) {
		PlusSettings::SetRooms("");
	}
	else if (!MakeAddress(address, sizeof(address))) {
		SDL_strlcpy(s_status, "This is not an address. It looks like wss://rooms.example.com", sizeof(s_status));
		s_dirty = 1;
		return;
	}
	else {
		PlusSettings::SetRooms(strcmp(address, NETPLAY_ROOMS) ? address : "");
	}
	EndTyping();
}

void PressKey()
{
	if (s_key < c_plainKeys) {
		char text[2] = {c_keyRows[s_key / c_keyColumns][s_key % c_keyColumns], 0};
		Type(text);
		return;
	}
	switch (s_key) {
	case eKey_Scheme:
		s_typed[0] = 0;
		Type("wss://");
		break;
	case eKey_Delete:
		Untype();
		break;
	case eKey_Usual:
		s_typed[0] = 0;
		Type(NETPLAY_ROOMS);
		break;
	case eKey_Cancel:
		EndTyping();
		break;
	case eKey_Done:
		FinishTyping();
		break;
	}
}

float s_keysY, s_keyWidth, s_keyHeight;

void HandleTyping(unsigned int p_input)
{
	int row = s_key < c_plainKeys ? s_key / c_keyColumns : 4;
	int column = s_key < c_plainKeys ? s_key % c_keyColumns : (s_key - c_plainKeys) * 2;
	int before = s_key;
	int step = row == 4 ? 2 : 1;
	row = (row + (p_input & eDo_Up ? 4 : 0) + (p_input & eDo_Down ? 1 : 0)) % 5;
	column = (column + (p_input & eDo_Left ? c_keyColumns - step : 0) + (p_input & eDo_Right ? step : 0)) % c_keyColumns;
	int pressed = p_input & eDo_Yes;
	if ((s_pointed || s_clicked) && s_keyWidth > 0 && s_mouseY >= s_keysY) {
		int x = (int) ((s_mouseX - s_unit * 1.4f) / s_keyWidth);
		int y = (int) ((s_mouseY - s_keysY) / s_keyHeight);
		if (y < 5 && x >= 0 && x < c_keyColumns) {
			row = y;
			column = x;
			pressed |= s_clicked;
		}
	}
	s_key = row < 4 ? row * c_keyColumns + column : c_plainKeys + column / 2;
	s_dirty |= s_key != before;
	unsigned char keys[Platform::eKey_Count];
	static int s_pasted;
	Platform::ReadKeyboard(keys);
	s_enterFree |= !keys[0x1c] && !keys[0x9c];
	int paste = (keys[0x1d] || keys[0x9d]) && keys[0x2f];
	if (paste && !s_pasted) {
		char* text = SDL_GetClipboardText();
		Type(text ? text : "");
		SDL_free(text);
	}
	s_pasted = paste;
	if (p_input & eDo_No) {
		EndTyping();
	}
	else if (p_input & eDo_Done) {
		FinishTyping();
	}
	else if (p_input & eDo_Delete) {
		Untype();
	}
	else if (pressed) {
		PressKey();
	}
}

void TextEvent(unsigned int p_char)
{
	if (!s_typing) {
		return;
	}
	s_lastPad = -1;
	if (p_char == '\b') {
		Untype();
	}
	else if (p_char == '\r') {
		if (s_enterFree) {
			FinishTyping();
		}
	}
	else if (p_char > ' ' && p_char <= '~') {
		char text[2] = {(char) p_char, 0};
		Type(text);
	}
}

// --- Finding the game's files

void SearchPage()
{
	int at = s_at;
	ClearList("The game's files", "");
	s_listed = GameFiles::ScanCount(s_scan);
	for (int i = 0; i < s_listed; i++) {
		const GameFiles::sSource* source = GameFiles::ScanResult(s_scan, i);
		AddItem(i, source->m_Kind == GameFiles::eKind_Image ? "Disc image" :
			source->m_Kind == GameFiles::eKind_Folder ? source->m_InPlace ? "Installed game" : "Game disc" :
			source->m_Kind == GameFiles::eKind_Packed ? "Disc that cannot be read here" : "Incomplete copy", source->m_Path);
	}
	AddItem(eId_Browse, "Look for it myself", "");
	if (!s_scanning) {
		AddItem(eId_Again, "Search again", "");
	}
	AddItem(eId_Back, "Back", "");
	s_at = s_touched ? SDL_min(at, s_count - 1) : 0;
	s_page = ePage_Search;
}

void Search()
{
	if (s_scan) {
		GameFiles::EndScan(s_scan);
	}
	s_scan = GameFiles::BeginScan();
	s_scanning = 1;
	s_touched = 0;
	SearchPage();
}

void PlacesPage()
{
	ClearList("Where is it?", "");
	int count = GameFiles::Places(s_places, 16);
	for (int i = 0; i < count; i++) {
		AddItem(i, s_places[i], "");
	}
	AddItem(eId_Back, "Back", "");
	s_page = ePage_Places;
}

void Message(const char* p_text, int p_error)
{
	s_again = s_page == ePage_Found || s_page == ePage_Copy;
	if (!s_again) {
		s_from = s_page;
	}
	ClearList(p_error ? "That did not work" : "The game's files", p_text);
	s_isError = p_error;
	AddItem(eId_Back, "Back", "");
	s_page = ePage_Message;
}

const char* Megabytes(long long p_bytes)
{
	static char s_text[4][32];
	static int s_next;
	char* text = s_text[s_next = (s_next + 1) % 4];
	SDL_snprintf(text, 32, "%d MB", (int) ((p_bytes + 999999) / 1000000));
	return text;
}

// 0: nothing of the game there.
int FoundPage(const char* p_path)
{
	char path[c_path]; // it may be s_source's own
	SDL_strlcpy(path, p_path, sizeof(path));
	if (!GameFiles::Look(path, &s_source)) {
		return 0;
	}
	if (s_source.m_Kind == GameFiles::eKind_Packed) {
		Message("The game's files are packed for its installer here, in a way that this program cannot read. Install the game from this disc "
			"(on another computer, or with Wine), then choose the installed folder.", 1);
		return 1;
	}
	if (s_source.m_Kind == GameFiles::eKind_Damaged) {
		Message("This copy of the game is incomplete: its files are cut off, or some are missing. Another copy or a new image of the disc is needed.", 1);
		return 1;
	}

	char folder[c_path];
	char text[2048];
	GameFiles::CopyFolder(folder);
	int same = s_source.m_Folder[0] && !strcmp(folder, s_source.m_Folder);
	char data[c_path];
	GameFiles::DataFolder(data);
	SDL_snprintf(text, sizeof(text), "%s\n", s_source.m_Path);
	if (!s_source.m_Movies || !s_source.m_Music) {
		SDL_strlcat(text, !s_source.m_Movies && !s_source.m_Music ? "No movies and no music here\n" :
			!s_source.m_Movies ? "No movies here\n" :
			"No music here\n", sizeof(text));
	}
	if (s_page != ePage_Found && s_page != ePage_Copy && s_page != ePage_Message) {
		s_from = s_page;
	}
	ClearList("The game is here", text);
	if (s_source.m_InPlace) {
		AddItem(eId_Use, "Use the files where they are", "");
	}
	if (!same) {
		char detail[c_path];
		SDL_snprintf(detail, sizeof(detail), "%s to %s (%s free)", Megabytes(s_source.m_Size), folder, Megabytes(GameFiles::FreeSpace(data)));
		AddItem(eId_Copy, "Copy the files to this computer", detail);
	}
	AddItem(eId_Back, "Back", "");
	s_page = ePage_Found;
	return 1;
}

void FolderPage()
{
	GameFiles::sEntry* entries;
	int count = GameFiles::ListFolder(s_folder, &entries);
	char folder[c_path];
	SDL_strlcpy(folder, s_folder, sizeof(folder));
	ClearList("Where is it?", folder);
	AddItem(eId_Up, "..", "");
	for (int i = 0; i < count; i++) {
		char label[c_path];
		SDL_snprintf(label, sizeof(label), "%s%s", entries[i].m_pName, entries[i].m_Folder ? "/" : "");
		AddItem(i, label, "");
	}
	if (count <= 0) {
		SDL_strlcpy(s_status, count < 0 ? "This folder cannot be read." : "No folders and no disc images here.", sizeof(s_status));
	}
	s_at = count > 0 ? 1 : 0;
	GameFiles::FreeList(entries, count);
	s_page = ePage_Folder;
}

void Mark(const char* p_label)
{
	for (int i = 0; i < s_count; i++) {
		if (!strcmp(s_items[i].m_Label, p_label)) {
			s_at = i;
		}
	}
}

// The way into a folder: straight to the game if it is the game's.
void Enter(const char* p_folder)
{
	SDL_strlcpy(s_folder, p_folder, sizeof(s_folder));
	s_page = ePage_Folder;
	if (!FoundPage(p_folder)) {
		FolderPage();
	}
}

void Up()
{
	for (int i = 0; i < (int) SDL_arraysize(s_places); i++) {
		if (!strcmp(s_folder, s_places[i])) {
			PlacesPage();
			return;
		}
	}
	char* slash = strrchr(s_folder, '/');
	if (!slash || !slash[1]) {
		PlacesPage();
		return;
	}
	char name[c_path];
	SDL_snprintf(name, sizeof(name), "%s/", slash + 1);
	slash[slash == s_folder || slash[-1] == ':'] = 0; // "/" and "C:/" keep theirs
	FolderPage();
	Mark(name);
}

void Finish(const char* p_folder)
{
	SDL_strlcpy(s_game, p_folder, sizeof(s_game));
	GameFiles::Remember(p_folder); // failing that, it asks again next time
#ifdef SETUP_STEAM
	RenewPlainPictures(p_folder);
#endif
	HomePage(eId_Play);
	SDL_strlcpy(s_status, "The game's files are set up.", sizeof(s_status));
}

void StartCopy()
{
	char data[c_path];
	GameFiles::DataFolder(data);
	long long space = GameFiles::FreeSpace(data);
	if (space >= 0 && space < s_source.m_Size + 20000000) {
		char text[512];
		SDL_snprintf(text, sizeof(text), "There is not enough room: %s are needed and %s are free.", Megabytes(s_source.m_Size + 20000000),
			Megabytes(space));
		Message(text, 1);
		return;
	}
	s_copy = GameFiles::BeginCopy(&s_source);
	if (!s_copy) {
		Message("The copy of the game cannot be read any more.", 1);
		return;
	}
	ClearList("Copying the game", s_source.m_Path);
	AddItem(eId_Back, "Stop", "");
	s_page = ePage_Copy;
}

void StopCopy()
{
	GameFiles::EndCopy(s_copy);
	s_copy = NULL;
}

// --- "/updating": port/linux/update.sh or port/windows/start.cpp has a new version coming and shows it with this page. LR2_UPDATE_FILE is what it has got so
// far, of LR2_UPDATE_SIZE bytes; it stops this program when it is done. LR2_UPDATE_SKIP: a file to make when the player does not want to wait.

int s_updating;

void UpdatePage()
{
	ClearList("Updating", "There is a new version of the game. It starts as soon as it is here.");
	AddItem(eId_Skip, "Play now, without it", "");
	s_page = ePage_Update;
	s_before = ~0u; // what is still held started the game
	s_lastPad = Platform::GamepadCount() > 0 ? 0 : -1; // nothing was pressed yet, and it must say how to leave
}

void SkipUpdate()
{
	const char* path = SDL_getenv("LR2_UPDATE_SKIP");
	if (path) {
		SDL_SaveFile(path, "", 0);
	}
	s_done = -1;
}

void Back()
{
	switch (s_page) {
	case ePage_Update:
		SkipUpdate();
		break;
	case ePage_Home:
		s_at = s_count - 1; // "Quit" is marked first
		s_dirty = 1;
		break;
	case ePage_Settings:
		HomePage(eId_Settings);
		break;
	case ePage_Online:
		StopCheck();
		HomePage(eId_Online);
		break;
	case ePage_Steam:
		HomePage(eId_Steam);
		break;
	case ePage_Search:
		HomePage(eId_Files);
		break;
	case ePage_Places:
		SearchPage();
		break;
	case ePage_Folder:
		Up();
		break;
	case ePage_Copy:
		StopCopy();
		if (!FoundPage(s_source.m_Path)) {
			SearchPage();
		}
		break;
	default:
		if (s_page == ePage_Message && s_again && FoundPage(s_source.m_Path)) {
			break;
		}
		if (s_from == ePage_Folder) {
			// A folder that is the game's was entered from the one above.
			SDL_PathInfo info;
			if (SDL_GetPathInfo(s_source.m_Path, &info) && info.type == SDL_PATHTYPE_FILE) {
				FolderPage();
				const char* slash = strrchr(s_source.m_Path, '/');
				Mark(slash ? slash + 1 : "");
			}
			else {
				Up();
			}
		}
		else if (s_from == ePage_Places) {
			PlacesPage();
		}
		else {
			SearchPage();
		}
		break;
	}
}

void Choose()
{
	int id = s_items[s_at].m_Id;
	switch (id) {
	case eId_Browse:
		PlacesPage();
		return;
	case eId_Again:
		Search();
		return;
	case eId_Quit:
		s_done = -1;
		return;
	case eId_Skip:
		SkipUpdate();
		return;
	case eId_Play:
		PlusSettings::Set(PlusSettings::eLauncher, 1);
		s_done = 1;
		return;
	case eId_Files:
		if (s_scan) {
			SearchPage();
		}
		else {
			Search();
		}
		return;
	case eId_Settings:
		SettingsPage();
		return;
	case eId_Online:
		OnlinePage();
		return;
#ifdef SETUP_STEAM
	case eId_Steam:
		SteamPage(NULL);
		return;
	case eId_SteamAdd:
	case eId_SteamRemove:
		SteamDo(id == eId_SteamRemove ? eSteam_Remove : 0);
		return;
#endif
	case eId_Address:
		StopCheck();
		TypePage();
		return;
	case eId_Usual:
		PlusSettings::SetRooms("");
		StopCheck();
		OnlinePage();
		return;
	case eId_Check:
		StartCheck();
		return;
	case eId_Up:
		Up();
		return;
	case eId_Back:
		Back();
		return;
	case eId_Use:
		Finish(s_source.m_Folder);
		return;
	case eId_Copy:
		StartCopy();
		return;
	}
	char path[c_path];
	switch (s_page) {
	case ePage_Settings:
		Change(s_clicked && s_mouseX < s_valueX ? -1 : 1, 1);
		break;
	case ePage_Search:
		if (!FoundPage(GameFiles::ScanResult(s_scan, id)->m_Path)) {
			Message("It is not there any more.", 1);
		}
		break;
	case ePage_Places:
		Enter(s_places[id]);
		break;
	case ePage_Folder: {
		size_t length = strlen(s_folder);
		SDL_snprintf(path, sizeof(path), "%s%s%s", s_folder, length && s_folder[length - 1] == '/' ? "" : "/", s_items[s_at].m_Label);
		length = strlen(path);
		if (path[length - 1] == '/') {
			path[length - 1] = 0;
			Enter(path);
		}
		else if (!FoundPage(path)) {
			SDL_strlcpy(s_source.m_Path, path, sizeof(s_source.m_Path));
			Message("This is not an image of the LEGO Racers 2 disc, or of a kind this program cannot read (.iso and .bin work best).", 1);
		}
		break;
	}
	default:
		break;
	}
}

// --- Drawing the page

void Button(const char* p_sign, float* p_x, float p_y, const char* p_what)
{
	float size = s_unit * 0.42f;
	if (s_lastPad >= 0) {
		float half = s_unit * 0.4f;
		Line(*p_x + half, p_y + size / 2, *p_x + half, p_y + size / 2, half, c_soft);
		Line(*p_x + half, p_y + size / 2, *p_x + half, p_y + size / 2, half * 0.85f, 0x26282e);
		Text(p_sign, *p_x + half - TextWidth(p_sign, size) * 0.42f, p_y, size, c_white);
		*p_x += half * 2 + s_unit * 0.3f;
	}
	else {
		float width = TextWidth(p_sign, size) + s_unit * 0.4f;
		Fill(*p_x, p_y - s_unit * 0.2f, width, size + s_unit * 0.4f, c_mark);
		Text(p_sign, *p_x + s_unit * 0.22f, p_y, size, c_white);
		*p_x += width + s_unit * 0.3f;
	}
	*p_x = Text(p_what, *p_x, p_y, size, c_soft) + s_unit * 0.8f;
}

void Hints(float p_x, float p_y)
{
	static const char* const c_signs[5][2] = {{"1", "2"}, {"A", "B"}, {"*", "0"}, {"B", "A"}, {"A", "B"}}; // Platform::ePadKind
	const char* const* signs = c_signs[1];
	if (s_lastPad >= 0) {
		Platform::sGamepadInfo info;
		Platform::GetGamepadInfo(s_lastPad, &info);
		signs = c_signs[info.m_Kind];
	}
	if (s_page == ePage_Type) {
		static const char* const c_deletes[5] = {"3", "X", "#", "Y", "X"};
		static const char* const c_starts[5] = {"8", "=", "=", "+", "="};
		if (s_lastPad >= 0) {
			Platform::sGamepadInfo info;
			Platform::GetGamepadInfo(s_lastPad, &info);
			Button(signs[0], &p_x, p_y, "Type");
			Button(c_deletes[info.m_Kind], &p_x, p_y, "Delete");
			Button(c_starts[info.m_Kind], &p_x, p_y, "Done");
			Button(signs[1], &p_x, p_y, "Cancel");
		}
		else {
			Button("Enter", &p_x, p_y, "Done");
			Button("Ctrl+V", &p_x, p_y, "Paste");
			Button("Esc", &p_x, p_y, "Cancel");
		}
		return;
	}
	if (s_page != ePage_Copy) {
		Button(s_lastPad >= 0 ? signs[0] : "Enter", &p_x, p_y, s_page == ePage_Settings && s_items[s_at].m_Id >= 0 ? "Next" : "Choose");
	}
	if (s_page != ePage_Home && s_page != ePage_Update) {
		Button(s_lastPad >= 0 ? signs[1] : "Esc", &p_x, p_y, s_page == ePage_Copy ? "Stop" : s_page == ePage_Folder ? "Folder above" : "Back");
	}
}

void DrawKeys(float p_y, float p_width)
{
	float left = s_unit * 1.4f;
	Fill(left, p_y, p_width, s_unit * 1.4f, c_panel);
	// Its end is what is worked on.
	const char* text = s_typed;
	while (*text && TextWidth(text, s_unit * 0.6f) > p_width - s_unit) {
		text++;
	}
	float end = Text(text, left + s_unit * 0.4f, p_y + s_unit * 0.4f, s_unit * 0.6f, c_white);
	Fill(end + s_unit * 0.05f, p_y + s_unit * 0.3f, SDL_max(s_unit * 0.08f, 1.0f), s_unit * 0.8f, c_yellow);
	s_keysY = p_y + s_unit * 2.0f;
	s_keyWidth = p_width / c_keyColumns;
	s_keyHeight = s_unit * 1.75f;
	float gap = s_unit * 0.12f;
	for (int i = 0; i < c_keyCount; i++) {
		int wide = i >= c_plainKeys;
		char letter[2] = {wide ? '\0' : c_keyRows[i / c_keyColumns][i % c_keyColumns], 0};
		const char* label = wide ? c_wideKeys[i - c_plainKeys] : letter;
		float x = left + (wide ? (i - c_plainKeys) * 2 : i % c_keyColumns) * s_keyWidth;
		float y = s_keysY + (wide ? 4 : i / c_keyColumns) * s_keyHeight;
		float width = s_keyWidth * (wide ? 2 : 1) - gap;
		float height = s_unit * (wide ? 0.5f : 0.65f);
		Fill(x, y, width, s_keyHeight - gap, i == s_key ? c_mark : c_panel);
		Text(label, x + (width - TextWidth(label, height)) / 2, y + (s_keyHeight - gap - height) / 2, height, i == s_key ? c_yellow : c_white);
	}
}

void DrawPage()
{
	s_unit = SDL_min(s_height / 20.0f, s_width / 30.0f);
	float left = s_unit * 1.4f;
	float width = s_width - left * 2;
	Fill(0, 0, (float) s_width, (float) s_height, c_back);
	Fill(0, 0, (float) s_width, s_unit * 2.6f, c_panel);
	Fill(0, s_unit * 2.6f, (float) s_width, SDL_max(s_unit * 0.1f, 1.0f), c_yellow);
	Text(s_heading, left, s_unit * 0.9f, s_unit * 0.85f, c_yellow);
	const char* name = "LEGO Racers 2 plus";
	Text(name, s_width - left - TextWidth(name, s_unit * 0.45f), s_unit * 1.2f, s_unit * 0.45f, c_soft);

	float y = s_unit * 3.6f;
	if (s_page == ePage_Folder || s_page == ePage_Copy || s_page == ePage_Found || s_page == ePage_Online) {
		// The path in one line, what follows it as text.
		char path[c_path];
		SDL_strlcpy(path, s_text, sizeof(path));
		size_t length = strcspn(path, "\n");
		path[length] = 0;
		Fitted(path, left, y, width, s_unit * 0.55f, c_white);
		y += s_unit * 1.2f;
		if (s_text[length]) {
			y = Wrapped(s_text + length + 1, left, y, width, s_unit * 0.5f, s_page == ePage_Online ? c_soft : c_yellow);
		}
	}
	else {
		y = Wrapped(s_text, left, y, width, s_unit * 0.55f, s_page == ePage_Message && s_isError ? c_red : c_white);
	}
	y += s_unit * 0.4f;

	if (s_page == ePage_Copy || s_page == ePage_Update) {
		long long total;
		long long done;
		const char* name = "";
		if (s_page == ePage_Copy) {
			total = GameFiles::CopyTotal(s_copy);
			done = GameFiles::CopyDone(s_copy);
			name = GameFiles::CopyName(s_copy);
		}
		else {
			const char* size = SDL_getenv("LR2_UPDATE_SIZE");
			const char* file = SDL_getenv("LR2_UPDATE_FILE");
			SDL_PathInfo info;
			total = size ? SDL_strtoll(size, NULL, 10) : 0;
			done = file && SDL_GetPathInfo(file, &info) ? (long long) info.size : 0;
		}
		total = SDL_max(total, 1LL);
		done = SDL_clamp(done, 0LL, total);
		Fill(left, y, width, s_unit * 1.2f, c_panel);
		Fill(left, y, width * (float) ((double) done / total), s_unit * 1.2f, c_yellow);
		y += s_unit * 1.8f;
		char text[c_path];
		SDL_snprintf(text, sizeof(text), "%d %%   %s of %s   %s", (int) (done * 100 / total), Megabytes(done), Megabytes(total), name);
		Fitted(text, left, y, width, s_unit * 0.5f, c_soft);
		y += s_unit * 1.6f;
	}

	if (s_page == ePage_Type) {
		DrawKeys(s_unit * 3.6f, width);
	}

	int details = 0;
	for (int i = 0; i < s_count; i++) {
		details |= s_items[i].m_Detail[0];
	}
	float bottom = s_height - s_unit * 2.6f;
	s_listY = y;
	s_rowHeight = s_unit * (details ? 1.8f : 1.2f);
	s_shown = SDL_max((int) ((bottom - y) / s_rowHeight), 1);
	s_top = SDL_clamp(s_top, s_at - s_shown + 1, s_at);
	s_top = SDL_clamp(s_top, 0, SDL_max(s_count - s_shown, 0));
	s_valueX = left + width * 0.7f;
	for (int i = s_top; i < s_count && i < s_top + s_shown; i++) {
		float row = y + (i - s_top) * s_rowHeight;
		const sItem* item = &s_items[i];
		if (i == s_at) {
			Fill(left - s_unit * 0.4f, row, width + s_unit * 0.8f, s_rowHeight - s_unit * 0.12f, c_mark);
		}
		float middle = row + (s_rowHeight - s_unit * 0.12f) / 2;
		if (s_page == ePage_Settings) {
			float height = s_unit * 0.55f;
			float half = width * 0.27f;
			Fitted(item->m_Label, left, middle - height / 2, width * 0.42f, height, i == s_at ? c_yellow : c_white);
			if (item->m_Value[0]) {
				Text(item->m_Value, s_valueX - TextWidth(item->m_Value, height) / 2, middle - height / 2, height, i == s_at ? c_white : c_soft);
				if (i == s_at) {
					Text("<", s_valueX - half, middle - height / 2, height, c_yellow);
					Text(">", s_valueX + half - TextWidth(">", height), middle - height / 2, height, c_yellow);
				}
			}
		}
		else if (item->m_Detail[0]) {
			Fitted(item->m_Label, left, middle - s_unit * 0.62f, width, s_unit * 0.55f, i == s_at ? c_yellow : c_white);
			Fitted(item->m_Detail, left, middle + s_unit * 0.2f, width, s_unit * 0.44f, c_soft);
		}
		else {
			Fitted(item->m_Label, left, middle - s_unit * 0.28f, width, s_unit * 0.55f, i == s_at ? c_yellow : c_white);
		}
	}
	if (s_count > s_shown) { // how far down the list is
		float height = s_shown * s_rowHeight;
		float x = s_width - left * 0.55f;
		Fill(x, y, s_unit * 0.2f, height, c_panel);
		Fill(x, y + height * s_top / s_count, s_unit * 0.2f, height * s_shown / s_count, c_soft);
	}

	if (s_page == ePage_Search) {
		char text[c_path + 32];
		if (s_scanning) {
			SDL_snprintf(text, sizeof(text), "Searching: %s", GameFiles::ScanPlace(s_scan));
		}
		else {
			SDL_strlcpy(text, s_listed ? "The search is finished." : "Nothing found.", sizeof(text));
		}
		Fitted(text, left, s_height - s_unit * 2.2f, width, s_unit * 0.42f, s_scanning || s_listed ? c_soft : c_yellow);
	}
	else if (s_status[0]) {
		Fitted(s_status, left, s_height - s_unit * 2.2f, width, s_unit * 0.42f, c_yellow);
	}
	Hints(left, s_height - s_unit * 1.1f);
}

int FitPicture()
{
	int width;
	int height;
	Platform::GetWindowSize(&width, &height);
	width = SDL_max(width, 320);
	height = SDL_max(height, 200);
	if (width != s_width || height != s_height || !s_pixels) {
		Uint32* pixels = (Uint32*) SDL_realloc(s_pixels, (size_t) width * height * 4);
		if (!pixels) {
			return 0;
		}
		s_pixels = pixels;
		s_width = width;
		s_height = height;
		s_dirty = 1;
	}
	return 1;
}

void HandleInput()
{
	int pad = s_lastPad;
	unsigned int input = ReadInput();
	if (s_page == ePage_Type) {
		HandleTyping(input);
		s_dirty |= pad != s_lastPad;
		return;
	}
	if (s_page != ePage_Settings) { // through a list by the page
		input |= (input & eDo_Left ? eDo_PageUp : 0) | (input & eDo_Right ? eDo_PageDown : 0);
	}
	int at = s_at;
	if (input & eDo_Up) {
		at = at ? at - 1 : s_before & eDo_Up && s_repeat > Platform::Milliseconds() + 300 ? s_count - 1 : 0; // around, but not while held
	}
	if (input & eDo_Down) {
		at = at + 1 < s_count ? at + 1 : s_before & eDo_Down && s_repeat > Platform::Milliseconds() + 300 ? 0 : s_count - 1;
	}
	if (input & eDo_PageUp) {
		at = SDL_max(at - s_shown, 0);
	}
	if (input & eDo_PageDown) {
		at = SDL_min(at + s_shown, s_count - 1);
	}
	if ((s_pointed || s_clicked) && s_rowHeight > 0 && s_mouseY >= s_listY) {
		int row = s_top + (int) ((s_mouseY - s_listY) / s_rowHeight);
		if (row < s_count && row < s_top + s_shown) {
			at = row;
			if (s_clicked) {
				input |= eDo_Yes;
			}
		}
	}
	if (at != s_at) {
		s_at = at;
		s_touched = 1;
		s_dirty = 1;
	}
	if (pad != s_lastPad) {
		s_dirty = 1;
	}
	if (s_page == ePage_Copy && !s_clicked) {
		input &= ~eDo_Yes; // a second press on "Copy" is not to stop it
	}
	if (input & eDo_No) {
		Back();
	}
	else if (input & eDo_Yes) {
		Choose();
	}
	else if (s_page == ePage_Settings && input & (eDo_Left | eDo_Right)) {
		Change(input & eDo_Left ? -1 : 1, 0);
	}
}

// A slice of the work that goes on beside the picture: about a sixtieth of a second, or as much as a script counts on.
void Work()
{
	Uint64 until = SDL_GetTicks() + 16;
	if (s_online) {
		WorkOnCheck();
	}
#ifdef SETUP_STEAM
	if (s_page == ePage_Steam && s_steamLook && SDL_GetTicks() > s_steamLook) {
		s_steamLook = SDL_GetTicks() + 1000;
		if (!SteamRuns()) {
			s_steamLook = 0;
			SDL_Delay(1500); // the other one is at it
			SteamPage(NULL);
		}
	}
#endif
	if (s_page == ePage_Update) {
		s_dirty = 1;
	}
	else if (s_page == ePage_Copy) {
		int result;
		do {
			result = GameFiles::CopyStep(s_copy, 1 << 20);
		} while (result > 0 && SDL_GetTicks() < until && !Replay::Active());
		s_dirty = 1;
		if (result < 0) {
			char text[512];
			SDL_snprintf(text, sizeof(text), "%s. Is the disk full, or was a disc or card taken out?", GameFiles::CopyError(s_copy));
			StopCopy();
			Message(text, 1);
		}
		else if (!result) {
			StopCopy();
			char folder[c_path];
			GameFiles::CopyFolder(folder);
			Finish(folder);
		}
	}
	else if (s_scanning) {
		int more;
		int steps = 0;
		do {
			more = GameFiles::ScanStep(s_scan, 1);
		} while (more && (Replay::Active() ? ++steps < 500 : SDL_GetTicks() < until));
		s_scanning = more;
		if (s_page == ePage_Search) {
			if (!more || s_listed != GameFiles::ScanCount(s_scan)) {
				SearchPage();
			}
			s_dirty = 1;
		}
	}
}

int Screen()
{
	if (!Platform::Init()) {
		return -1;
	}
	// A window, as a program that asks something has on a desktop. A Deck's Game Mode shows it over the whole screen anyway;
	// there it gets the screen's own size.
	int width = 0;
	int height = 0;
	const char* desktop = SDL_getenv("XDG_CURRENT_DESKTOP");
	if (SDL_getenv("SteamDeck") || (desktop && !SDL_strcasecmp(desktop, "gamescope"))) {
		Platform::GetDesktopSize(&width, &height);
	}
	if (!Platform::OpenWindow("LEGO Racers 2", 0, 0, width, height, 0)) {
		return -1;
	}
	OpenPicture();
	ListSizes();
	s_updating ? UpdatePage() : HomePage(eId_Play);
	unsigned int frame = 0;
	while (!s_done) {
		Platform::sEvent event;
		while (Platform::PollEvent(&event)) {
			if (event.m_Type == Platform::eEvent_Close) {
				s_updating ? SkipUpdate() : (void) (s_done = -1);
			}
			else if (event.m_Type == Platform::eEvent_Text) {
				TextEvent(event.m_Char);
			}
		}
		if (s_done) {
			break;
		}
		HandleInput();
		if (!s_done) {
			Work();
		}
		if (!s_done && FitPicture() && Platform::WindowVisible()) {
			if (s_dirty || Replay::Active()) {
				DrawPage();
				ShowPicture();
			}
			DumpPicture(++frame);
		}
		Replay::Frame();
		Platform::Delay(s_page == ePage_Copy || s_scanning ? 1 : 15);
	}
	if (s_copy) {
		StopCopy();
	}
	if (s_scan) {
		GameFiles::EndScan(s_scan);
		s_scan = NULL;
	}
	StopCheck();
	if (s_onlineUsed) {
		Online::Get()->Shutdown();
	}
	SDL_free(s_items);
	s_items = NULL;
	ClosePicture();
	Platform::CloseWindow();
	Platform::Quit();
	return s_done > 0;
}

const char* const c_again = "LR2_SETUP_DONE"; // for the second start: "here" if in the folder the first was started in

int Restart()
{
	if (!Platform::ChangeDirectory(s_game)) {
		return eRun_Failed;
	}
#ifdef _WIN32
	wchar_t program[c_path];
	STARTUPINFOW start = {sizeof(start)};
	PROCESS_INFORMATION info;
	SetEnvironmentVariableA(c_again, s_here ? "here" : "1");
	if (!GetModuleFileNameW(NULL, program, c_path) || !CreateProcessW(program, GetCommandLineW(), NULL, NULL, TRUE, 0, NULL, NULL, &start, &info)) {
		return eRun_Failed;
	}
	AllowSetForegroundWindow(info.dwProcessId);
	CloseHandle(info.hThread);
	// Whoever started this one (Steam) waits for it.
	WaitForSingleObject(info.hProcess, INFINITE);
	DWORD code = 0;
	GetExitCodeProcess(info.hProcess, &code);
	CloseHandle(info.hProcess);
	return (int) code;
#else
	static char text[65536];
	static char* arguments[1024];
	char program[c_path];
	FILE* file = fopen("/proc/self/cmdline", "rb");
	size_t length = file ? fread(text, 1, sizeof(text) - 1, file) : 0;
	ssize_t end = readlink("/proc/self/exe", program, sizeof(program) - 1);
	if (!length || end <= 0) {
		return eRun_Failed;
	}
	fclose(file);
	program[end] = 0;
	int count = 0;
	for (size_t at = 0; at < length && count < 1023; at += strlen(text + at) + 1) {
		arguments[count++] = text + at;
	}
	setenv(c_again, s_here ? "here" : "1", 1);
	execv(program, arguments);
	return eRun_Failed;
#endif
}

// Nothing was ever chosen, neither here nor in the game's menus.
int FirstTime()
{
	return !PlusSettings::Original() && !PlusSettings::Exists();
}

int Take(const char* p_folder)
{
	if (!p_folder || !*p_folder || !GameFiles::IsGameFolder(p_folder)) {
		return 0;
	}
	SDL_strlcpy(s_game, p_folder, sizeof(s_game));
	return 1;
}

// The game's files outside the launcher: s_game. p_base: the package's folder, with a "/". -> 1: there are some; *p_known: they were chosen once.
int FindGame(const char* p_base, int* p_known)
{
	char folder[c_path];
	char remembered[c_path];
	SDL_snprintf(folder, sizeof(folder), "%sgame", p_base);
	*p_known = GameFiles::Remembered(remembered);
	// What was chosen in the launcher goes before a folder that lies beside the program.
	return Take(SDL_getenv("LR2_GAME_DIR")) || (*p_known && Take(remembered)) || Take(p_base) || Take(folder);
}

void PackageFolder(char* p_out)
{
	const char* install = SDL_getenv("LR2_INSTALL"); // an updated version lies further down
	const char* own = SDL_GetBasePath();
	SDL_snprintf(p_out, c_path, "%s%s", install ? install : own ? own : "", install ? "/" : "");
}
} // namespace

int Chosen()
{
	return s_chosen;
}

int Run(const char* p_cmdLine)
{
	const char* again = SDL_getenv(c_again);
	if (again) {
		s_chosen = strcmp(again, "here") != 0;
		return GameFiles::HasGameData(".") ? eRun_Here : eRun_Failed;
	}
	if (SDL_strcasestr(p_cmdLine, "/updating")) {
		s_updating = 1;
		return Screen() < 0 ? eRun_Failed : 0;
	}
#ifdef SETUP_STEAM
	const char* steam = SDL_strcasestr(p_cmdLine, "/steamshortcut"); // add-to-steam.sh, without a window
	if (steam) {
		char base[c_path];
		int known;
		PackageFolder(base);
		FindGame(base, &known);
		const char* images = SDL_getenv("LR2_STEAM_IMAGES");
		return images ? WriteArt(s_game, images) : SteamShortcut(s_game, (SDL_strcasestr(steam, "remove") ? eSteam_Remove : 0) |
			(SDL_strcasestr(steam, "dry") ? eSteam_Dry : 0) | (SDL_strcasestr(steam, "wait") ? eSteam_Wait : 0));
	}
#endif
	int asked = SDL_strcasestr(p_cmdLine, "/setup") != NULL;
	int plain = !p_cmdLine[strspn(p_cmdLine, " ")];
	if (GameFiles::HasGameData(".")) {
		// Started in the game's folder: with a switch (the test harness always has one), or once it is set up, as ever.
		if (!asked && !(plain && FirstTime())) {
			return eRun_Here;
		}
		char* folder = SDL_GetCurrentDirectory();
		SDL_strlcpy(s_game, folder ? folder : ".", sizeof(s_game));
		SDL_free(folder);
		s_here = 1;
		asked = 1;
	}
	else {
		char base[c_path];
		int known;
		PackageFolder(base);
		if (FindGame(base, &known)) {
			asked |= plain && !known && FirstTime();
		}
		else {
			asked = 1;
		}
	}
	if (asked) {
		int result = Screen();
		if (result <= 0) {
			return result ? eRun_Failed : 0;
		}
	}
	return Restart();
}
} // namespace Setup
