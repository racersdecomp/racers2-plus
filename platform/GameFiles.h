#ifndef PLATFORM_GAMEFILES_H
#define PLATFORM_GAMEFILES_H

// PLUS: finding the player's own copy of the game and setting it up (port/setup.cpp is the screen for it). A source is an
// installed folder, the game's disc in a drive, or an image of the disc (.iso, .bin, .img, .mdf, .nrg). The files may lie there
// as they are or in the installer's archives (platform/Cabinet.h), or some of each. Nothing here ever changes or deletes a source. Paths are UTF-8, with '/' between the parts.

namespace GameFiles
{

enum { c_path = 1024 };

enum eKind {
	eKind_None,      // no copy of the game
	eKind_Folder,    // a folder with the game's files
	eKind_Image,     // an image of the disc
	eKind_Packed,    // packed for the installer in a way that Cabinet.cpp cannot read
	eKind_Damaged    // the game's files, but cut off
};

struct sSource {
	eKind m_Kind;
	char m_Path[c_path];
	char m_Folder[c_path]; // eKind_Folder: where GAMEDATA.GTC is (the disc has it further down)
	int m_InPlace;         // the game can run from m_Folder as it is: no disc, and nothing lies elsewhere
	int m_Packed;          // how many of its files are in the installer's archives
	int m_Movies, m_Music; // how many
	long long m_Size;      // of what a copy takes, in bytes
};

int IsGameFolder(const char* p_folder); // GAMEDATA.GTC and its two lists are in it
int HasGameData(const char* p_folder);  // PLUS: GAMEDATA.GTC or the unpacked GAMEDATA.DAT is
unsigned int Languages(const char* p_folder); // PLUS: a bit for each of the game's nine (eLanguageType) that it has the texts of
int Look(const char* p_path, sSource* p_source); // 0: nothing of the game there (eKind_None)
int IsImageName(const char* p_name);

void DataFolder(char* p_out);           // the program's own folder for the copy and the note of the chosen folder; made if needed
void CopyFolder(char* p_out);           // DataFolder's "game"
int Remembered(char* p_out);            // the folder chosen before; 0: none, or it is gone
int Remember(const char* p_folder);
long long FreeSpace(const char* p_folder); // bytes; -1 if not known

// Copying: in steps, so that the screen can go on. The files are written beside the old ones and take their place at the end.
struct sCopy;
sCopy* BeginCopy(const sSource* p_source); // 0 if the source cannot be read any more
int CopyStep(sCopy* p_copy, unsigned int p_bytes); // 1: more to do, 0: done, -1: failed
long long CopyDone(const sCopy* p_copy);
long long CopyTotal(const sCopy* p_copy);
const char* CopyName(const sCopy* p_copy);  // the one that is copied now
const char* CopyError(const sCopy* p_copy);
void EndCopy(sCopy* p_copy); // before CopyStep said 0: what was written is removed again

// Looking through the places where a copy may be, in steps.
struct sScan;
sScan* BeginScan();
int ScanStep(sScan* p_scan, int p_folders); // that many folders; 0: finished
int ScanCount(const sScan* p_scan);
const sSource* ScanResult(const sScan* p_scan, int p_index);
const char* ScanPlace(const sScan* p_scan); // the folder it is at
void EndScan(sScan* p_scan);

// A folder's folders and disc images, in order, for the player to look through.
struct sEntry {
	char* m_pName;
	int m_Folder;
};
int ListFolder(const char* p_folder, sEntry** p_entries); // how many; -1: it cannot be read
void FreeList(sEntry* p_entries, int p_count);
int Places(char (*p_paths)[c_path], int p_count); // where looking starts: home, other disks

} // namespace GameFiles

#endif // PLATFORM_GAMEFILES_H
