#ifndef SAVESLOTS_H
#define SAVESLOTS_H

#include "Game Code/Game Objects/Character Info.h"

// PLUS: several saves (PLUS.md "Save slots"). A slot is one plain file in "Saved Games", in the original's format: "GameSave",
// which is also what the original reads, then "GameSave2" to "GameSave8". One of them is in play: the autosave and SAVE write
// to that one and to no other. No file is ever thrown away: what goes is moved to "Old saves". Under "/stretch" there is
// only the first.
namespace SaveSlots
{
enum { c_count = 8 };
enum eState { eEmpty, eGood, eDamaged };

struct sInfo {
	eState m_State;
	int m_Adventure;       // 0: settings, cars and times only
	int m_HasDriver;
	sCharacterInfo m_Driver;
	wchar_t m_Name[12];
	int m_Bricks;          // golden ones
	int m_World;
	char m_Date[24];       // "22 DEC 2026 19:45"
};

int Active();
int InPlay();
void Start();              // before the first load: the slot last used
void GetInfo(int p_slot, sInfo& p_info); // reads the file
int FirstEmpty();          // -1: none

// Loading. LoadNext names the slot the next load is for (-1: the one in play).
void LoadNext(int p_slot);
int Load();                // into the game's data; 0: nothing there or damaged, and nothing has changed
// Copy or move a good save to another slot. What is there goes to "Old saves" first, with its backups. A copy starts without backups; a
// move takes them along, and "in play" and "the slot last used" with it. If the slot in play is replaced, what is in it now is loaded.
// 0: it could not be done, and all files are where they were.
int Copy(int p_from, int p_to);
int Move(int p_from, int p_to);
int Unsaved(int p_slot);   // in play with an adventure that has no file yet
int Delete(int p_slot);    // to "Old saves", with its backups; the one in play goes on as an empty one

// Writes LoadSaveDataBuffer to the slot in play. The file before a run's first write stays as "<name>.bak".
int Write(int p_newGame);  // p_newGame: an adventure in the file is another one: kept as "<name>.previous"

// A new adventure never takes the place of one: it goes to p_slot, or if -1 to the slot in play while that has none, else to
// the first empty one, which starts with nothing opened and the player's settings. 0: no slot is free.
int CanStartNew();
int NewGame(int p_slot);
void CancelNewGame();      // back in the menu before it began: all as before
void BeginNewGame();       // the adventure starts
void LeaveNewGame();       // the main menu again: if it was left before it was ever saved, the last save is loaded again
} // namespace SaveSlots

#endif // SAVESLOTS_H
