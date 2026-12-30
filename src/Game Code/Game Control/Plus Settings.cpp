// PLUS: Plus Settings.h.

#include "Game Code/Game Control/Plus Settings.h"

#include "Engine/Render/Display Options.h"
#include "Game Code/Game Control/Game Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "gfx/Device.h"
#include "platform/Platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Vr
{
int Wanted(); // gfx/Vr.h
}

int HasCommandLineSwitch(const char* p_switch); // Window Setup.h, which brings windows.h

namespace PlusSettings
{
namespace
{

const char* const c_names[eCount] = {"uioffset", "width", "height", "framelimit", "drawdistance", "renderer", "sfxvolume",
	"musicvolume", "detail", "quality", "compression", "windowed", "netname", "slot", "launcher",
	"alien", "topdown", "mirror", "wideangle", "superspeed", "elo", "nametags", "vr", "cockpit"};
const int c_ranges[eCount][2] = {{0, c_maxUiOffset}, {0, 16384}, {0, 16384}, {c_noLimit, 1000}, {0, eDistance_Count - 1},
	{0, eRenderer_D3D8}, {0, 1000}, {0, 1000}, {1, 10}, {1, 10}, {1, 5}, {0, 1}, {0, 575}, {1, 8}, {0, 1},
	{0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {100, 3000}, {0, 1}, {0, 1}, {0, 1}};
const int c_distances[eDistance_Count] = {150, 400, 750, 8142}; // 750: the original's at the highest detail level
int s_values[eCount];
int s_read;
char s_rooms[c_roomsLength];
char s_name[c_nameLength];

void Path(char* p_path, int p_size)
{
	gTheGameManager.GetUserDataPath(p_path, 0, p_size);
	Platform::MakeDirectory(p_path);
	strcat(p_path, "\\plus.cfg");
}

void Read()
{
	if (s_read) {
		return;
	}
	s_read = 1;
	int i;
	for (i = 0; i < eCount; i++) {
		s_values[i] = c_unset;
	}
	char path[1024];
	Path(path, sizeof(path));
	char text[2048] = "";
	Platform::sFile* file = Platform::FileOpen(path, Platform::eOpen_Read);
	Platform::FileRead(file, text, sizeof(text) - 1);
	Platform::FileClose(file);
	for (char* line = strtok(text, "\r\n"); line; line = strtok(0, "\r\n")) {
		char* space = strchr(line, ' ');
		if (!space) {
			continue;
		}
		*space = 0;
		if (!strcmp(line, "rooms")) {
			snprintf(s_rooms, sizeof(s_rooms), "%s", space + 1);
		}
		if (!strcmp(line, "name")) {
			snprintf(s_name, sizeof(s_name), "%s", space + 1);
			continue;
		}
		for (i = 0; i < eCount; i++) {
			int value = atoi(space + 1);
			if (!strcmp(line, c_names[i]) && value >= c_ranges[i][0] && value <= c_ranges[i][1]) {
				s_values[i] = value;
			}
		}
	}
}

void Write()
{
	char path[1024];
	Path(path, sizeof(path));
	char text[2048];
	int length = 0;
	for (int i = 0; i < eCount; i++) {
		if (s_values[i] != c_unset) {
			length += snprintf(text + length, sizeof(text) - length, "%s %d\n", c_names[i], s_values[i]);
		}
	}
	if (s_rooms[0]) {
		length += snprintf(text + length, sizeof(text) - length, "rooms %s\n", s_rooms);
	}
	if (s_name[0]) {
		length += snprintf(text + length, sizeof(text) - length, "name %s\n", s_name);
	}
	Platform::SaveFile(path, text, length);
}

} // namespace

int Original()
{
	static int s_original = -1;
	if (s_original < 0) {
		s_original = HasCommandLineSwitch("/stretch") != 0;
	}
	return s_original;
}

int WantsWindow()
{
	return HasCommandLineSwitch("/windowed") || Get(eWindowed) == 1;
}

int Get(eSetting p_setting)
{
	Read();
	return Original() && p_setting != eUiOffset ? c_unset : s_values[p_setting];
}

void Set(eSetting p_setting, int p_value)
{
	Read();
	if (p_value < c_ranges[p_setting][0]) {
		p_value = c_ranges[p_setting][0];
	}
	if (p_value > c_ranges[p_setting][1]) {
		p_value = c_ranges[p_setting][1];
	}
	if (s_values[p_setting] == p_value || (Original() && p_setting != eUiOffset)) {
		return;
	}
	s_values[p_setting] = p_value;
	Write();
}

int Exists()
{
	char path[1024];
	Path(path, sizeof(path));
	return Platform::PathExists(path);
}

const char* Rooms()
{
	Read();
	return s_rooms;
}

void SetRooms(const char* p_address)
{
	Read();
	if (strcmp(s_rooms, p_address)) {
		snprintf(s_rooms, sizeof(s_rooms), "%s", p_address);
		Write();
	}
}

const char* Name()
{
	Read();
	return s_name;
}

int Language()
{
	int language = tLanguageAmerican; // as InitialiseGameData
	gTheGameManager.LanguageSetting(0, &language);
	return language;
}

void SetLanguage(int p_language)
{
	gTheGameManager.LanguageSetting(1, &p_language);
}

void ApplyToGame()
{
	if (Get(eSfxVolume) != c_unset) {
		gpGameData->m_SFXVolume = Get(eSfxVolume) * 0.001f;
	}
	if (Get(eMusicVolume) != c_unset) {
		gpGameData->m_MusicVolume = Get(eMusicVolume) * 0.001f;
	}
	if (Get(eDetail) != c_unset) {
		gpGameData->m_DetailLevel = Get(eDetail);
	}
	if (Get(eQuality) != c_unset) {
		gpGameData->m_ImageQuality = Get(eQuality);
	}
	if (Get(eCompression) != c_unset) {
		gpGameData->m_GraphicsCompression = Get(eCompression);
	}
}

void ApplyFrameLimit()
{
	if (Original()) {
		return;
	}
	if (Vr::Wanted()) { // the headset sets the pace (gfx/Vr.cpp); the limit is for while it has not started
		gfx::VerticalSync() = 0;
		if (gpDisplayChars) {
			gpDisplayChars->m_Vsync = 0;
		}
		Platform::SetFrameLimit(144);
		return;
	}
	int limit = Get(eFrameLimit) == c_unset ? 0 : Get(eFrameLimit);
	int refresh = Platform::GetDesktopRefresh();
	// Waiting for the screen gives whole pictures; it only has to go where it would hold the frames back.
	int sync = limit == 0 || (limit > 0 && limit <= refresh);
	gfx::VerticalSync() = sync;
	if (gpDisplayChars) {
		gpDisplayChars->m_Vsync = sync;
	}
	if (sync && limit >= refresh - 1) {
		limit += 1 + limit / 50; // the screen keeps the time: two clocks for one rate would drop a frame now and then
	}
	Platform::SetFrameLimit(limit > 0 ? limit : 0);
}

int DrawDistance()
{
	int distance = Get(eDrawDistance);
	return distance == c_unset ? 0 : c_distances[distance];
}

int NearestDistance(int p_front)
{
	int i = 0;
	while (i < eDistance_Count - 1 && p_front > (c_distances[i] + c_distances[i + 1]) / 2) {
		i++;
	}
	return i;
}

int UiOffset()
{
	return Get(eUiOffset) == c_unset ? 0 : Get(eUiOffset);
}

void SetUiOffset(int p_offset)
{
	if (p_offset != UiOffset()) {
		Set(eUiOffset, p_offset);
	}
}

} // namespace PlusSettings

// gfx/Select.cpp asks, before there is a device.
int PlusWantsD3D8()
{
	return HasCommandLineSwitch("/stretch") || PlusSettings::Get(PlusSettings::eRenderer) == PlusSettings::eRenderer_D3D8;
}
