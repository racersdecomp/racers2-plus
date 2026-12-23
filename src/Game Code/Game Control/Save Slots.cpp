// PLUS: Save Slots.h.

#include "Game Code/Game Control/Save Slots.h"

#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Plus Settings.h"
#include "Game Code/Game Control/Story Control.h"
#include "platform/Platform.h"
#include "port/lobby.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace SaveSlots
{
namespace
{

enum { c_size = 0x9df0, c_path = 1200 };
const char* const c_backups[] = {".bak", ".previous"};

int s_inPlay;
int s_loadNext = -1;
int s_backedUp[c_count]; // the file before this run is kept
int s_newSlot = -1;      // where the adventure being set up will go
int s_unsaved;           // begun in an empty slot and not yet written
unsigned int s_buffer[c_size / 4];

void Folder(char* p_path, const char* p_sub)
{
	gTheGameManager.GetUserDataPath(p_path, 0, 1024);
	strcat(p_path, "\\");
	strcat(p_path, g_savedGamesDir);
	strcat(p_path, p_sub);
}

void Path(char* p_path, int p_slot, const char* p_suffix)
{
	Folder(p_path, "\\");
	strcat(p_path, g_saveFileName);
	if (p_slot) {
		sprintf(p_path + strlen(p_path), "%d", p_slot + 1);
	}
	strcat(p_path, p_suffix);
}

int Exists(int p_slot, const char* p_suffix)
{
	char path[c_path];
	Path(path, p_slot, p_suffix);
	return Platform::PathExists(path);
}

// A save the game would take, checked before anything is copied out of it.
int Valid(const unsigned int* p_data)
{
	const sGameData* settings = (const sGameData*) p_data;
	const sSaveData* story = (const sSaveData*) (settings + 1);
	cSecondaryManager* flow = gTheGameManager.pSecondaryManager;
	return settings->m_MagicNumber == 0xf00cf00c && settings->m_CheckSum == flow->CalculateCheckSum(settings, 0x7fb8)
		&& story->m_CheckSum == flow->CalculateCheckSum(story, 0x1e30)
		&& (!story->m_Valid || story->m_Magic == (int) 0xb00bface);
}

eState Read(int p_slot, unsigned int* p_data)
{
	if (!Exists(p_slot, "")) {
		return eEmpty;
	}
	char path[c_path];
	Path(path, p_slot, "");
	Platform::sFile* file = Platform::FileOpen(path, Platform::eOpen_Read);
	int good = file && Platform::FileSize(file) == c_size && Platform::FileRead(file, p_data, c_size) == c_size;
	Platform::FileClose(file);
	return good && Valid(p_data) ? eGood : eDamaged;
}

// Copies a slot's file to p_to, whatever it holds. The copy is read again before it counts.
int CopyFile(const char* p_from, const char* p_to)
{
	Platform::sFile* file = Platform::FileOpen(p_from, Platform::eOpen_Read);
	static unsigned char s_bytes[2][c_size];
	int good = file && Platform::FileSize(file) == c_size && Platform::FileRead(file, s_bytes[0], c_size) == c_size;
	Platform::FileClose(file);
	if (!good || !Platform::SaveFile(p_to, s_bytes[0], c_size)) {
		return 0;
	}
	file = Platform::FileOpen(p_to, Platform::eOpen_Read);
	good = file && Platform::FileRead(file, s_bytes[1], c_size) == c_size && !memcmp(s_bytes[0], s_bytes[1], c_size);
	Platform::FileClose(file);
	return good;
}

// The files that a copy or a move has renamed so far, to put them back if it cannot be finished.
struct sRenamed {
	enum { c_max = 6 };
	char m_From[c_max][c_path];
	char m_To[c_max][c_path];
	int m_Count;
};

int Rename(const char* p_from, const char* p_to, sRenamed* p_done)
{
	if (!Platform::RenameFile(p_from, p_to)) {
		return 0;
	}
	if (p_done && p_done->m_Count < sRenamed::c_max) {
		strcpy(p_done->m_From[p_done->m_Count], p_from);
		strcpy(p_done->m_To[p_done->m_Count++], p_to);
	}
	return 1;
}

// Moves a slot's file to "Old saves", under a name nothing has. 1: done, or there is none.
int SetAside(int p_slot, const char* p_suffix, sRenamed* p_done = 0)
{
	if (!Exists(p_slot, p_suffix)) {
		return 1;
	}
	char from[c_path];
	char to[c_path];
	Path(from, p_slot, p_suffix);
	Folder(to, "\\Old saves");
	Platform::MakeDirectory(to);
	Platform::sDate now;
	Platform::Now(&now);
	int length = (int) strlen(to);
	char number[4] = "";
	if (p_slot) {
		snprintf(number, sizeof(number), "%d", p_slot + 1);
	}
	for (int i = 1; i < 1000; i++) {
		snprintf(to + length, sizeof(to) - length, "\\%04d-%02d-%02d %02d.%02d.%02d-%d %s%s%s", now.m_Year, now.m_Month, now.m_Day,
			now.m_Hour, now.m_Minute, now.m_Second, i, g_saveFileName, number, p_suffix);
		if (!Platform::PathExists(to)) {
			return Rename(from, to, p_done);
		}
	}
	return 0;
}

// The game's data as at the very start, but for what the player has set: sound, picture, controls, language, catch-up.
void FreshGameData()
{
	static sGameData s_new; // its unlocks, cars and times are those of a constructed one, as in InitialiseGameData
	sGameData& data = *gpGameData;
	int i;
	for (i = 0; i < 2; i++) {
		data.SetPlayerName(sPlayerName(i ? "2UP" : "1UP"), i);
		data.m_StoredCharacters[i] = sCharacterInfo(-1, -1, -1, -1);
		data.m_LastSelectedCharacter[i] = 0;
		data.m_LastSelectedCar[i] = 0;
	}
	for (i = 0; i < 25; i++) {
		data.m_NumberOfLapsPerTrack[i] = DefaultNumberOfLapsPerTrack[i];
	}
	data.m_TrackLockData = s_new.m_TrackLockData;
	data.m_TrackLockData.UnlockWorld(0);
	data.m_TrackLockData.UnlockAllTracksForUnlockedWorlds(1, 0);
	data.m_CarLockData = s_new.m_CarLockData;
	data.m_BestTimes = s_new.m_BestTimes;
	for (i = 0; i < 40; i++) {
		data.m_GarageCars[i].ActiveBricks = 0;
	}
	data.m_LastSelectedWorld = 0;
	for (i = 0; i < sGameData::c_flagCount0x80d0; i++) {
		data.m_LastSelectedTrack[i] = 1;
	}
}

// The adventure CONTINUE would go on with, and every save writes. A save without one leaves it as it is when it is loaded, so
// it would go from one slot to another.
void ForgetAdventure()
{
	memset((void*) &gTheGameManager.pStoryManager->m_Backup, 0, sizeof(sSaveData));
}

sGameData& Kept()
{
	static sGameData s_kept;
	return s_kept;
}

} // namespace

int Active()
{
	return !PlusSettings::Original();
}

int InPlay()
{
	return s_inPlay;
}

void Start()
{
	s_inPlay = 0;
	if (!Active()) {
		return;
	}
	int last = PlusSettings::Get(PlusSettings::eSlot);
	if (last >= 1 && last <= c_count && Exists(last - 1, "")) {
		s_inPlay = last - 1;
		return;
	}
	for (int i = 0; i < c_count; i++) {
		if (Exists(i, "")) {
			s_inPlay = i;
			return;
		}
	}
}

void GetInfo(int p_slot, sInfo& p_info)
{
	memset((void*) &p_info, 0, sizeof(p_info));
	p_info.m_State = Read(p_slot, s_buffer);
	if (p_info.m_State == eEmpty) {
		return;
	}
	char path[c_path];
	Path(path, p_slot, "");
	Platform::sDate date;
	if (Platform::FileDate(path, &date)) {
		static const char* const c_months[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
		snprintf(p_info.m_Date, sizeof(p_info.m_Date), "%d %s %d %02d:%02d", date.m_Day, c_months[(date.m_Month - 1) % 12u], date.m_Year,
			date.m_Hour, date.m_Minute);
	}
	if (p_info.m_State == eDamaged) {
		return;
	}
	const sGameData* settings = (const sGameData*) s_buffer;
	const sSaveData* story = (const sSaveData*) (settings + 1);
	p_info.m_Adventure = story->m_Valid != 0;
	p_info.m_Driver = p_info.m_Adventure ? story->m_Colours[0] : settings->m_StoredCharacters[0];
	p_info.m_HasDriver = Lobby::IsCharacter(p_info.m_Driver);
	const sPlayerName& name = p_info.m_Adventure ? story->m_Names[0] : settings->m_PlayerName[0];
	for (int i = 0; i < 10 && name.Chars[i]; i++) {
		p_info.m_Name[i] = name.Chars[i];
	}
	p_info.m_Bricks = p_info.m_Adventure ? story->m_Unlocks.GetNumGoldenBricks() : 0;
	p_info.m_World = story->m_WorldID;
}

int FirstEmpty()
{
	for (int i = 0; i < c_count; i++) {
		if (!Exists(i, "")) {
			return i;
		}
	}
	return -1;
}

void LoadNext(int p_slot)
{
	s_loadNext = p_slot;
}

int Load()
{
	int slot = s_loadNext < 0 ? s_inPlay : s_loadNext;
	s_loadNext = -1;
	if (Read(slot, LoadSaveDataBuffer) != eGood) {
		return 0;
	}
	ForgetAdventure();
	if (!gTheGameManager.pSecondaryManager->CopyLoadedDataFromBuffer()) {
		return 0; // cannot be: Valid asks the same
	}
	s_inPlay = slot;
	s_unsaved = 0;
	PlusSettings::Set(PlusSettings::eSlot, slot + 1);
	return 1;
}

static int Place(int p_from, int p_to, int p_move)
{
	if (p_from == p_to || Read(p_from, s_buffer) != eGood) {
		return 0;
	}
	static const char* const c_files[3] = {"", c_backups[0], c_backups[1]};
	static sRenamed s_done;
	s_done.m_Count = 0;
	int i;
	int good = 1;
	for (i = 0; i < 3 && good; i++) {
		good = SetAside(p_to, c_files[i], &s_done); // backups that were left without their save, too
	}
	char from[c_path];
	char to[c_path];
	if (!p_move && good) {
		Path(from, p_from, "");
		Path(to, p_to, "");
		good = CopyFile(from, to);
		if (!good) {
			SetAside(p_to, ""); // written, but not what it should be
		}
	}
	for (i = 0; i < 3 && p_move && good; i++) { // the save first: if the program ends here, only a backup is left behind
		if (Exists(p_from, c_files[i])) {
			Path(from, p_from, c_files[i]);
			Path(to, p_to, c_files[i]);
			good = Rename(from, to, &s_done);
		}
	}
	if (!good) {
		while (s_done.m_Count > 0) {
			s_done.m_Count--;
			Platform::RenameFile(s_done.m_To[s_done.m_Count], s_done.m_From[s_done.m_Count]);
		}
		return 0;
	}

	s_backedUp[p_to] = p_move && s_backedUp[p_from];
	if (p_move) {
		s_backedUp[p_from] = 0;
		if (PlusSettings::Get(PlusSettings::eSlot) == p_from + 1) {
			PlusSettings::Set(PlusSettings::eSlot, p_to + 1);
		}
	}
	if (p_move && p_from == s_inPlay) {
		s_inPlay = p_to; // the game's data goes on as it is
	}
	else if (p_to == s_inPlay) {
		// The next autosave would write the replaced one over it.
		LoadNext(p_to);
		gTheGameManager.pSecondaryManager->ReadSaveGameFile();
	}
	return 1;
}

int Copy(int p_from, int p_to)
{
	return Place(p_from, p_to, 0);
}

int Move(int p_from, int p_to)
{
	return Place(p_from, p_to, 1);
}

int Unsaved(int p_slot)
{
	return p_slot == s_inPlay && s_unsaved;
}

int Delete(int p_slot)
{
	if (!SetAside(p_slot, "")) {
		return 0;
	}
	for (unsigned int i = 0; i < sizeof(c_backups) / sizeof(c_backups[0]); i++) {
		SetAside(p_slot, c_backups[i]);
	}
	s_backedUp[p_slot] = 0;
	if (p_slot == s_inPlay) {
		FreshGameData();
		ForgetAdventure();
	}
	return 1;
}

int Write(int p_newGame)
{
	BeginNewGame();
	char path[c_path];
	Folder(path, "");
	Platform::MakeDirectory(path);
	Path(path, s_inPlay, "");
	eState old = Read(s_inPlay, s_buffer);
	if (old == eDamaged) {
		// Not to ".bak", which may be the last good one.
		if (!SetAside(s_inPlay, "")) {
			return 0;
		}
	}
	else if (old == eGood) {
		char backup[c_path];
		if (!s_backedUp[s_inPlay]) {
			Path(backup, s_inPlay, c_backups[0]);
			if (!CopyFile(path, backup)) {
				return 0;
			}
		}
		if (p_newGame && ((const sSaveData*) ((const sGameData*) s_buffer + 1))->m_Valid) {
			Path(backup, s_inPlay, c_backups[1]);
			if (!CopyFile(path, backup)) {
				return 0;
			}
		}
	}
	s_backedUp[s_inPlay] = 1; // also with nothing to keep: our own file must not pass for the old one later
	if (!Platform::SaveFile(path, LoadSaveDataBuffer, c_size)) {
		return 0;
	}
	s_unsaved = 0;
	PlusSettings::Set(PlusSettings::eSlot, s_inPlay + 1);
	return 1;
}

int CanStartNew()
{
	return !Active() || !gTheGameManager.pStoryManager->m_Backup.m_Valid || FirstEmpty() >= 0;
}

int NewGame(int p_slot)
{
	CancelNewGame();
	if (!Active() || (p_slot < 0 && !gTheGameManager.pStoryManager->m_Backup.m_Valid)) {
		return 1;
	}
	int slot = p_slot < 0 ? FirstEmpty() : p_slot;
	if (slot < 0 || Exists(slot, "")) {
		return 0;
	}
	Kept() = *gpGameData;
	FreshGameData();
	s_newSlot = slot;
	return 1;
}

void CancelNewGame()
{
	if (s_newSlot >= 0) {
		*gpGameData = Kept();
		s_newSlot = -1;
	}
}

void BeginNewGame()
{
	if (s_newSlot < 0) {
		return;
	}
	s_inPlay = s_newSlot;
	s_newSlot = -1;
	s_backedUp[s_inPlay] = 0;
	s_unsaved = 1;
	ForgetAdventure();
}

void LeaveNewGame()
{
	int last = PlusSettings::Get(PlusSettings::eSlot);
	if (!Active() || !s_unsaved || last < 1 || !Exists(last - 1, "")) {
		return;
	}
	s_unsaved = 0;
	LoadNext(last - 1);
	gTheGameManager.pSecondaryManager->ReadSaveGameFile();
}

} // namespace SaveSlots
