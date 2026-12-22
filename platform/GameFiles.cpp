// PLUS: GameFiles.h. All memory is SDL's: operator new is the game's own heap, which is not there yet.
#include "platform/GameFiles.h"
#include "platform/Platform.h"

#include <SDL3/SDL.h>

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/statvfs.h>
#ifdef __linux__
#include <sys/vfs.h>
#endif
#endif

namespace GameFiles
{
namespace
{
// --- Paths

void Join(char* p_out, const char* p_folder, const char* p_name)
{
	size_t length = strlen(p_folder);
	SDL_snprintf(p_out, c_path, "%s%s%s", p_folder, length && p_folder[length - 1] == '/' ? "" : "/", p_name);
}

const char* BaseName(const char* p_path)
{
	const char* slash = strrchr(p_path, '/');
	return slash ? slash + 1 : p_path;
}

const char* Extension(const char* p_name)
{
	const char* dot = strrchr(p_name, '.');
	return dot ? dot : "";
}

// A path with either slash and any case -> as it is on the disk; 0 if it is not there.
int Find(const char* p_folder, const char* p_name, char* p_out, SDL_PathInfo* p_info)
{
	char path[c_path];
	Join(path, p_folder, p_name);
	Platform::ResolvePath(path, p_out, c_path);
	return SDL_GetPathInfo(p_out, p_info);
}

int IsDisc(const char* p_folder)
{
#ifdef _WIN32
	char root[4] = {p_folder[0], ':', '\\', 0};
	return p_folder[0] && p_folder[1] == ':' && GetDriveTypeA(root) == DRIVE_CDROM;
#elif defined(__linux__)
	struct statfs info;
	return !statfs(p_folder, &info) && ((unsigned int) info.f_type == 0x9660 || (unsigned int) info.f_type == 0x15013346);
#else
	return 0;
#endif
}

// --- What a copy consists of

struct sPart {
	char* m_pName;   // in the copy
	char* m_pSource; // a file; an image: null
	unsigned int m_Sector;
	long long m_Size;
};
struct sParts {
	sPart* m_pParts;
	int m_Count;
};

const char* const c_core[3] = {"COMPRESS.INF", "FILELIST.INF", "GAMEDATA.GTC"};

void FreeParts(sParts* p_parts)
{
	for (int i = 0; i < p_parts->m_Count; i++) {
		SDL_free(p_parts->m_pParts[i].m_pName);
		SDL_free(p_parts->m_pParts[i].m_pSource);
	}
	SDL_free(p_parts->m_pParts);
	p_parts->m_pParts = NULL;
	p_parts->m_Count = 0;
}

void AddPart(sParts* p_parts, const char* p_name, const char* p_source, unsigned int p_sector, long long p_size)
{
	for (int i = 0; i < p_parts->m_Count; i++) {
		if (!SDL_strcasecmp(p_parts->m_pParts[i].m_pName, p_name)) {
			return; // the first one counts
		}
	}
	if (p_parts->m_Count >= 512) {
		return;
	}
	sPart* parts = (sPart*) SDL_realloc(p_parts->m_pParts, (p_parts->m_Count + 1) * sizeof(sPart));
	if (!parts) {
		return;
	}
	p_parts->m_pParts = parts;
	sPart* part = &parts[p_parts->m_Count++];
	part->m_pName = SDL_strdup(p_name);
	part->m_pSource = p_source ? SDL_strdup(p_source) : NULL;
	part->m_Sector = p_sector;
	part->m_Size = p_size;
}

// The name in the copy of a movie or a piece of music, from its own name and its folder's; 0 if it is neither.
int MediaName(const char* p_folder, const char* p_name, char* p_out)
{
	const char* extension = Extension(p_name);
	if (strpbrk(p_name, "/\\:") || p_name[0] == '.') {
		return 0;
	}
	if (!SDL_strcasecmp(p_folder, "movies") && !SDL_strcasecmp(extension, ".mpg")) {
		SDL_snprintf(p_out, c_path, "Game Data/Movies/%s", p_name);
		return 1;
	}
	if (!SDL_strcasecmp(p_folder, "music") && extension[0] && extension[1] >= '0' && extension[1] <= '9' && !extension[2]) {
		SDL_snprintf(p_out, c_path, "Game Data/Music/%s", p_name);
		return 1;
	}
	return 0;
}

// --- An image of a disc: ISO 9660, with Joliet's long names if it has them. The sectors' 2048 bytes may lie in raw ones.

struct sImage {
	SDL_IOStream* m_pStream;
	long long m_Bytes;
	long long m_Base;  // of sector 0
	int m_Sector;      // bytes from one to the next
	int m_Data;        // where in it the 2048 are
	unsigned int m_Root, m_RootSize;
	int m_Joliet;
};

unsigned int Long(const unsigned char* p_at)
{
	return p_at[0] | p_at[1] << 8 | p_at[2] << 16 | (unsigned int) p_at[3] << 24;
}

int ReadAt(SDL_IOStream* p_stream, long long p_at, void* p_buf, size_t p_size)
{
	return SDL_SeekIO(p_stream, p_at, SDL_IO_SEEK_SET) == p_at && SDL_ReadIO(p_stream, p_buf, p_size) == p_size;
}

int ReadSectors(sImage* p_image, unsigned int p_sector, unsigned int p_count, unsigned char* p_buf)
{
	long long at = p_image->m_Base + (long long) p_sector * p_image->m_Sector;
	if (p_image->m_Sector == 2048) {
		return ReadAt(p_image->m_pStream, at, p_buf, (size_t) p_count * 2048);
	}
	unsigned char raw[16 * 2448];
	while (p_count) {
		unsigned int count = SDL_min(p_count, 16u);
		// The last one's end may be missing: only its data is asked for.
		if (!ReadAt(p_image->m_pStream, at, raw, (count - 1) * p_image->m_Sector + p_image->m_Data + 2048)) {
			return 0;
		}
		for (unsigned int i = 0; i < count; i++, p_buf += 2048) {
			memcpy(p_buf, raw + i * p_image->m_Sector + p_image->m_Data, 2048);
		}
		p_count -= count;
		at += (long long) count * p_image->m_Sector;
	}
	return 1;
}

void CloseImage(sImage* p_image)
{
	if (p_image->m_pStream) {
		SDL_CloseIO(p_image->m_pStream);
		p_image->m_pStream = NULL;
	}
}

int OpenImage(const char* p_path, sImage* p_image)
{
	SDL_zerop(p_image);
	p_image->m_pStream = SDL_IOFromFile(p_path, "rb");
	if (!p_image->m_pStream) {
		return 0;
	}
	p_image->m_Bytes = SDL_GetIOSize(p_image->m_pStream);
	// Sizes with and without the sector's head, its checksums and the subchannels; Nero's images start with the 150 sectors
	// before the first.
	static const short c_shapes[][2] = {{2048, 0}, {2352, 16}, {2352, 24}, {2448, 16}, {2448, 24}, {2336, 8}, {2336, 0}};
	for (int lead = 0; lead < 2; lead++) {
		for (size_t i = 0; i < SDL_arraysize(c_shapes); i++) {
			unsigned char mark[6];
			p_image->m_Sector = c_shapes[i][0];
			p_image->m_Data = c_shapes[i][1];
			p_image->m_Base = lead * 150LL * p_image->m_Sector;
			if (!ReadAt(p_image->m_pStream, p_image->m_Base + 16LL * p_image->m_Sector + p_image->m_Data, mark, 6) ||
				memcmp(mark, "\1CD001", 6)) {
				continue;
			}
			for (unsigned int sector = 16; sector < 48; sector++) {
				unsigned char data[2048];
				if (!ReadSectors(p_image, sector, 1, data) || memcmp(data + 1, "CD001", 5) || data[0] == 255) {
					break;
				}
				int joliet = data[0] == 2 && data[88] == '%' && data[89] == '/' && strchr("@CE", data[90]) && data[90];
				if ((data[0] == 1 && !p_image->m_Root) || (joliet && !p_image->m_Joliet)) {
					p_image->m_Root = Long(data + 156 + 2);
					p_image->m_RootSize = Long(data + 156 + 10);
					p_image->m_Joliet = joliet;
				}
			}
			if (p_image->m_Root) {
				return 1;
			}
		}
	}
	CloseImage(p_image);
	return 0;
}

// A name in a folder of the image, as UTF-8 and without its version.
void ImageName(const sImage* p_image, const unsigned char* p_name, int p_length, char* p_out)
{
	size_t at = 0;
	for (int i = 0; i + p_image->m_Joliet < p_length && at < 700; i += p_image->m_Joliet ? 2 : 1) {
		Uint32 c = p_image->m_Joliet ? (Uint32) (p_name[i] << 8 | p_name[i + 1]) : p_name[i];
		if (c == ';') {
			break;
		}
		at = SDL_UCS4ToUTF8(c ? c : '_', p_out + at) - p_out;
	}
	p_out[at] = 0;
	if (at && p_out[at - 1] == '.') {
		p_out[at - 1] = 0;
	}
}

struct sTree {
	unsigned int m_Sector, m_Size;
	int m_Depth;
	char m_Name[64]; // the folder's own
};

// Everything of the game in the image, wherever it lies. p_packed: 3 if there are the installer's archives and the game's own program.
void ReadImage(sImage* p_image, sParts* p_parts, int* p_packed, int* p_cut)
{
	enum { c_folders = 2000 };
	sTree* folders = (sTree*) SDL_calloc(c_folders, sizeof(sTree));
	if (!folders) {
		return;
	}
	int count = 1;
	folders[0].m_Sector = p_image->m_Root;
	folders[0].m_Size = p_image->m_RootSize;
	for (int at = 0; at < count; at++) {
		sTree folder = folders[at];
		unsigned int sectors = (folder.m_Size + 2047) / 2048;
		if (!sectors || sectors > 2048) {
			continue;
		}
		unsigned char* data = (unsigned char*) SDL_malloc(sectors * 2048);
		if (!data || !ReadSectors(p_image, folder.m_Sector, sectors, data)) {
			SDL_free(data);
			continue;
		}
		for (unsigned int offset = 0; offset < sectors * 2048;) {
			const unsigned char* record = data + offset;
			unsigned int length = record[0];
			unsigned int left = 2048 - offset % 2048;
			if (!length) { // the rest of the sector is empty
				offset += left;
				continue;
			}
			offset += length;
			if (length < 34 || length > left || record[32] + 33u > length || (record[32] == 1 && record[33] < 2)) {
				if (length > left) {
					break;
				}
				continue; // damaged, or the folder itself and the one above
			}
			char name[c_path];
			char target[c_path];
			ImageName(p_image, record + 33, record[32], name);
			unsigned int sector = Long(record + 2) + record[1];
			unsigned int size = Long(record + 10);
			if (record[25] & 2) {
				int seen = folder.m_Depth >= 8 || count >= c_folders;
				for (int i = 0; i < count && !seen; i++) {
					seen = folders[i].m_Sector == sector;
				}
				if (!seen) {
					folders[count].m_Sector = sector;
					folders[count].m_Size = size;
					folders[count].m_Depth = folder.m_Depth + 1;
					SDL_strlcpy(folders[count].m_Name, name, sizeof(folders[count].m_Name));
					count++;
				}
				continue;
			}
			int wanted = MediaName(folder.m_Name, name, target);
			for (int i = 0; i < 3 && !wanted; i++) {
				if (!SDL_strcasecmp(name, c_core[i])) {
					SDL_strlcpy(target, c_core[i], sizeof(target));
					wanted = 1;
				}
			}
			if (!SDL_strcasecmp(name, "data1.cab")) {
				*p_packed |= 1;
			}
			if (!SDL_strcasecmp(name, "LEGO Racers 2.exe")) {
				*p_packed |= 2;
			}
			if (wanted) {
				if (p_image->m_Base + ((long long) sector + (size + 2047) / 2048 - 1) * p_image->m_Sector + p_image->m_Data +
						(size ? (size - 1) % 2048 + 1 : 0) > p_image->m_Bytes) {
					*p_cut = 1;
				}
				AddPart(p_parts, target, NULL, sector, size);
			}
		}
		SDL_free(data);
	}
	SDL_free(folders);
}

// --- Folders

struct sNames {
	char** m_pNames;
	int m_Count, m_Room;
};

SDL_EnumerationResult SDLCALL AddName(void* p_user, const char*, const char* p_name)
{
	sNames* names = (sNames*) p_user;
	if (names->m_Count == names->m_Room) {
		int room = names->m_Room ? names->m_Room * 2 : 64;
		char** grown = room > 65536 ? NULL : (char**) SDL_realloc(names->m_pNames, room * sizeof(char*));
		if (!grown) {
			return SDL_ENUM_SUCCESS;
		}
		names->m_pNames = grown;
		names->m_Room = room;
	}
	names->m_pNames[names->m_Count++] = SDL_strdup(p_name);
	return SDL_ENUM_CONTINUE;
}

int SDLCALL CompareNames(const void* p_a, const void* p_b)
{
	return SDL_strcasecmp(*(char* const*) p_a, *(char* const*) p_b);
}

int ReadNames(const char* p_folder, sNames* p_names)
{
	SDL_zerop(p_names);
	int ok = SDL_EnumerateDirectory(p_folder, AddName, p_names);
	if (p_names->m_Count) {
		SDL_qsort(p_names->m_pNames, p_names->m_Count, sizeof(char*), CompareNames);
	}
	return ok;
}

void FreeNames(sNames* p_names)
{
	for (int i = 0; i < p_names->m_Count; i++) {
		SDL_free(p_names->m_pNames[i]);
	}
	SDL_free(p_names->m_pNames);
	SDL_zerop(p_names);
}

// 0: neither, or a link (which may lead in a circle); 1: a file; 2: a folder.
int KindOf(const char* p_path, long long* p_size)
{
#ifdef _WIN32
	wchar_t path[c_path];
	WIN32_FILE_ATTRIBUTE_DATA info;
	if (!MultiByteToWideChar(CP_UTF8, 0, p_path, -1, path, c_path) ||
		!GetFileAttributesExW(path, GetFileExInfoStandard, &info)) {
		return 0;
	}
	*p_size = (long long) info.nFileSizeHigh << 32 | info.nFileSizeLow;
	if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
		return info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT ? 0 : 2;
	}
	return 1; // OneDrive's files are reparse points too
#else
	struct stat info;
	if (lstat(p_path, &info)) {
		return 0;
	}
	*p_size = info.st_size;
	return S_ISDIR(info.st_mode) ? 2 : S_ISREG(info.st_mode) ? 1 : 0;
#endif
}

void AddMedia(const char* p_folder, const char* p_kind, sParts* p_parts)
{
	char path[c_path];
	SDL_PathInfo info;
	char below[32];
	SDL_snprintf(below, sizeof(below), "game data/%s", p_kind);
	if (!Find(p_folder, below, path, &info)) {
		return;
	}
	sNames names;
	ReadNames(path, &names);
	for (int i = 0; i < names.m_Count; i++) {
		char file[c_path];
		char target[c_path];
		Join(file, path, names.m_pNames[i]);
		if (MediaName(p_kind, names.m_pNames[i], target) && SDL_GetPathInfo(file, &info) && info.type == SDL_PATHTYPE_FILE) {
			AddPart(p_parts, target, file, 0, (long long) info.size);
		}
	}
	FreeNames(&names);
}

int CountIn(const sParts* p_parts, const char* p_start)
{
	int count = 0;
	for (int i = 0; i < p_parts->m_Count; i++) {
		count += !strncmp(p_parts->m_pParts[i].m_pName, p_start, strlen(p_start));
	}
	return count;
}

// COMPRESS.INF lists the pieces of GAMEDATA.GTC (File Support.h sCompressedChunkInfo): the last one must be in it.
int Whole(const sParts* p_parts, sImage* p_image)
{
	const sPart* core[3] = {NULL, NULL, NULL};
	for (int i = 0; i < p_parts->m_Count; i++) {
		for (int k = 0; k < 3; k++) {
			if (!strcmp(p_parts->m_pParts[i].m_pName, c_core[k])) {
				core[k] = &p_parts->m_pParts[i];
			}
		}
	}
	if (!core[0] || !core[1] || !core[2] || core[0]->m_Size < 20 || core[0]->m_Size > 0x1000000 || !core[1]->m_Size) {
		return 0;
	}
	unsigned int size = (unsigned int) core[0]->m_Size;
	unsigned int last = size / 20 * 20 - 20;
	unsigned char data[4096];
	unsigned char* piece = data;
	int ok;
	if (p_image) {
		// It may go over a sector's end.
		unsigned int sectors = (last + 19) / 2048 - last / 2048 + 1;
		ok = ReadSectors(p_image, core[0]->m_Sector + last / 2048, sectors, data);
		piece += last % 2048;
	}
	else {
		SDL_IOStream* stream = SDL_IOFromFile(core[0]->m_pSource, "rb");
		ok = stream && ReadAt(stream, last, data, 20);
		if (stream) {
			SDL_CloseIO(stream);
		}
	}
	return ok && (long long) Long(piece) + Long(piece + 4) <= core[2]->m_Size;
}

// What p_source's path has. The image stays open if p_image is given.
int Collect(const char* p_path, sSource* p_source, sParts* p_parts, sImage* p_image)
{
	SDL_PathInfo info;
	SDL_zerop(p_parts);
	SDL_zerop(p_source);
	SDL_strlcpy(p_source->m_Path, p_path, c_path);
	if (!SDL_GetPathInfo(p_path, &info)) {
		return 0;
	}

	if (info.type == SDL_PATHTYPE_FILE) {
		sImage image;
		int packed = 0;
		int cut = 0;
		if (!OpenImage(p_path, &image)) {
			return 0;
		}
		ReadImage(&image, p_parts, &packed, &cut);
		if (CountIn(p_parts, c_core[2])) {
			p_source->m_Kind = !cut && Whole(p_parts, &image) ? eKind_Image : eKind_Damaged;
		}
		else if (packed == 3) {
			p_source->m_Kind = eKind_Packed;
		}
		if (p_image) {
			*p_image = image;
		}
		else {
			CloseImage(&image);
		}
	}
	else {
		// The folder itself, or the disc, which has the installed files in a folder of theirs.
		static const char* const c_below[] = {"", "install"};
		char found[c_path];
		for (size_t i = 0; i < SDL_arraysize(c_below); i++) {
			if (c_below[i][0]) {
				if (!Find(p_path, c_below[i], found, &info)) {
					continue;
				}
			}
			else {
				SDL_strlcpy(found, p_path, c_path);
			}
			if (!IsGameFolder(found)) {
				continue;
			}
			SDL_strlcpy(p_source->m_Folder, found, c_path);
			for (int k = 0; k < 3; k++) {
				char file[c_path];
				Find(found, c_core[k], file, &info);
				AddPart(p_parts, c_core[k], file, 0, (long long) info.size);
			}
			AddMedia(found, "movies", p_parts);
			AddMedia(found, "music", p_parts);
			int own = p_parts->m_Count;
			if (i) {
				AddMedia(p_path, "movies", p_parts);
				AddMedia(p_path, "music", p_parts);
			}
			p_source->m_InPlace = own == p_parts->m_Count && !IsDisc(found);
			p_source->m_Kind = Whole(p_parts, NULL) ? eKind_Folder : eKind_Damaged;
			break;
		}
		if (p_source->m_Kind == eKind_None && Find(p_path, "data1.cab", found, &info)) {
			char exe[c_path];
			p_source->m_Kind = Find(p_path, "install/LEGO Racers 2.exe", exe, &info) ? eKind_Packed : eKind_None;
		}
	}

	p_source->m_Movies = CountIn(p_parts, "Game Data/Movies/");
	p_source->m_Music = CountIn(p_parts, "Game Data/Music/");
	for (int i = 0; i < p_parts->m_Count; i++) {
		p_source->m_Size += p_parts->m_pParts[i].m_Size;
	}
	return p_source->m_Kind != eKind_None;
}

void Forwards(char* p_path)
{
	for (; *p_path; p_path++) {
		if (*p_path == '\\') {
			*p_path = '/';
		}
	}
}

// No slash at the end, but for "/" and "C:/".
void Trim(char* p_path)
{
	size_t length = strlen(p_path);
	while (length > 1 && p_path[length - 1] == '/' && p_path[length - 2] != ':') {
		p_path[--length] = 0;
	}
}

// Every folder of a file that is to be made.
int MakeFolders(const char* p_file)
{
	char path[c_path];
	SDL_strlcpy(path, p_file, sizeof(path));
	char* slash = strrchr(path, '/');
	if (!slash) {
		return 1;
	}
	*slash = 0;
	return SDL_CreateDirectory(path); // with those above
}
} // namespace

int HasGameData(const char* p_folder)
{
	char path[c_path];
	SDL_PathInfo info;
	return Find(p_folder, c_core[2], path, &info) || Find(p_folder, "GAMEDATA.DAT", path, &info);
}

int IsGameFolder(const char* p_folder)
{
	char path[c_path];
	SDL_PathInfo info;
	for (int i = 2; i >= 0; i--) {
		if (!Find(p_folder, c_core[i], path, &info) || info.type != SDL_PATHTYPE_FILE) {
			return 0;
		}
	}
	return 1;
}

int Look(const char* p_path, sSource* p_source)
{
	sParts parts;
	int found = Collect(p_path, p_source, &parts, NULL);
	FreeParts(&parts);
	return found;
}

int IsImageName(const char* p_name)
{
	static const char* const c_kinds[] = {".iso", ".bin", ".img", ".mdf", ".nrg"};
	for (size_t i = 0; i < SDL_arraysize(c_kinds); i++) {
		if (!SDL_strcasecmp(Extension(p_name), c_kinds[i])) {
			return 1;
		}
	}
	return 0;
}

void DataFolder(char* p_out)
{
#ifdef _WIN32
	// Not My Documents, where the saves are: it may be copied to the network.
	const char* local = SDL_getenv("LOCALAPPDATA");
	if (!SDL_getenv("LR2_USER_DIR") && local && *local) {
		SDL_snprintf(p_out, c_path, "%s/LEGO Racers 2 plus", local);
	}
	else
#endif
	{
		Platform::UserPath(p_out, c_path);
	}
	Forwards(p_out);
	SDL_CreateDirectory(p_out);
}

void CopyFolder(char* p_out)
{
	char folder[c_path];
	DataFolder(folder);
	Join(p_out, folder, "game");
}

int Remembered(char* p_out)
{
	char folder[c_path];
	char path[c_path];
	DataFolder(folder);
	Join(path, folder, "gamefolder.txt");
	char* text = (char*) SDL_LoadFile(path, NULL);
	if (!text) {
		return 0;
	}
	text[strcspn(text, "\r\n")] = 0;
	SDL_strlcpy(p_out, text, c_path);
	SDL_free(text);
	return p_out[0] && IsGameFolder(p_out);
}

int Remember(const char* p_folder)
{
	char folder[c_path];
	char path[c_path];
	char line[c_path + 1];
	DataFolder(folder);
	Join(path, folder, "gamefolder.txt");
	SDL_snprintf(line, sizeof(line), "%s\n", p_folder);
	return Platform::SaveFile(path, line, (unsigned int) strlen(line));
}

long long FreeSpace(const char* p_folder)
{
#ifdef _WIN32
	wchar_t path[c_path];
	ULARGE_INTEGER space;
	if (!MultiByteToWideChar(CP_UTF8, 0, p_folder, -1, path, c_path) || !GetDiskFreeSpaceExW(path, &space, NULL, NULL)) {
		return -1;
	}
	return (long long) space.QuadPart;
#else
	struct statvfs info;
	return statvfs(p_folder, &info) ? -1 : (long long) info.f_bavail * (long long) info.f_frsize;
#endif
}

// --- Copying

struct sCopy {
	sParts m_Parts;
	sImage m_Image; // its stream: null for a folder
	SDL_IOStream* m_pFrom;
	SDL_IOStream* m_pTo;
	int m_Part;
	int m_Written; // how many are in the new folder, whole or in part
	long long m_At; // in the part
	long long m_Done, m_Total;
	int m_Finished;
	char m_Error[256];
	char m_New[c_path];
	char m_Game[c_path];
};

static const unsigned int c_piece = 1 << 20;
static unsigned char* s_piece;

sCopy* BeginCopy(const sSource* p_source)
{
	sCopy* copy = (sCopy*) SDL_calloc(1, sizeof(sCopy));
	if (!s_piece) {
		s_piece = (unsigned char*) SDL_malloc(c_piece);
	}
	sSource now;
	if (!copy || !s_piece) {
		SDL_free(copy);
		return NULL;
	}
	Collect(p_source->m_Path, &now, &copy->m_Parts, &copy->m_Image);
	if (now.m_Kind != eKind_Folder && now.m_Kind != eKind_Image) {
		EndCopy(copy);
		return NULL;
	}
	copy->m_Total = now.m_Size;
	char folder[c_path];
	DataFolder(folder);
	Join(copy->m_New, folder, "game.new");
	CopyFolder(copy->m_Game);
	return copy;
}

static int CopyFailed(sCopy* p_copy, const char* p_what)
{
	if (!p_copy->m_Error[0]) {
		SDL_snprintf(p_copy->m_Error, sizeof(p_copy->m_Error), "%s: %s", p_what, CopyName(p_copy));
		SDL_Log("setup: %s (%s)", p_copy->m_Error, SDL_GetError());
	}
	return -1;
}

int CopyStep(sCopy* p_copy, unsigned int p_bytes)
{
	char path[c_path];
	if (p_copy->m_Error[0]) {
		return -1;
	}
	while (p_copy->m_Part < p_copy->m_Parts.m_Count) {
		if (!p_bytes) {
			return 1;
		}
		sPart* part = &p_copy->m_Parts.m_pParts[p_copy->m_Part];
		if (!p_copy->m_pTo) {
			Join(path, p_copy->m_New, part->m_pName);
			if (!MakeFolders(path) || !(p_copy->m_pTo = SDL_IOFromFile(path, "wb"))) {
				return CopyFailed(p_copy, "Cannot write");
			}
			p_copy->m_Written = p_copy->m_Part + 1;
			if (part->m_pSource && !(p_copy->m_pFrom = SDL_IOFromFile(part->m_pSource, "rb"))) {
				return CopyFailed(p_copy, "Cannot read");
			}
			p_copy->m_At = 0;
		}
		unsigned int size = (unsigned int) SDL_min(part->m_Size - p_copy->m_At, (long long) SDL_min(c_piece, p_bytes));
		if (size) {
			int ok;
			if (part->m_pSource) {
				ok = SDL_ReadIO(p_copy->m_pFrom, s_piece, size) == size;
			}
			else {
				if (size < part->m_Size - p_copy->m_At) {
					// whole sectors, but for the last
					size = (unsigned int) SDL_min((long long) SDL_max(size & ~2047u, 2048u), part->m_Size - p_copy->m_At);
				}
				ok = ReadSectors(&p_copy->m_Image, part->m_Sector + (unsigned int) (p_copy->m_At / 2048), (size + 2047) / 2048, s_piece);
			}
			if (!ok) {
				return CopyFailed(p_copy, "Cannot read");
			}
			if (SDL_WriteIO(p_copy->m_pTo, s_piece, size) != size) {
				return CopyFailed(p_copy, "Cannot write");
			}
			p_copy->m_At += size;
			p_copy->m_Done += size;
			p_bytes -= SDL_min(size, p_bytes);
		}
		if (p_copy->m_At >= part->m_Size) {
			int ok = SDL_FlushIO(p_copy->m_pTo);
			ok = SDL_CloseIO(p_copy->m_pTo) && ok;
			p_copy->m_pTo = NULL;
			if (p_copy->m_pFrom) {
				SDL_CloseIO(p_copy->m_pFrom);
				p_copy->m_pFrom = NULL;
			}
			if (!ok) {
				return CopyFailed(p_copy, "Cannot write");
			}
			p_copy->m_Part++;
		}
	}

	// All there: over to their place. GAMEDATA.GTC goes last, without which the folder does not count as the game's.
	for (int last = 0; last < 2; last++) {
		for (int i = 0; i < p_copy->m_Parts.m_Count; i++) {
			const char* name = p_copy->m_Parts.m_pParts[i].m_pName;
			char target[c_path];
			if (!strcmp(name, c_core[2]) != last) {
				continue;
			}
			p_copy->m_Part = i;
			Join(path, p_copy->m_New, name);
			Join(target, p_copy->m_Game, name);
			if (!MakeFolders(target) || !SDL_RenamePath(path, target)) {
				return CopyFailed(p_copy, "Cannot write");
			}
		}
	}
	p_copy->m_Finished = 1;
	return 0;
}

long long CopyDone(const sCopy* p_copy)
{
	return p_copy->m_Done;
}

long long CopyTotal(const sCopy* p_copy)
{
	return p_copy->m_Total;
}

const char* CopyName(const sCopy* p_copy)
{
	int last = p_copy->m_Parts.m_Count - 1;
	return last < 0 ? "" : BaseName(p_copy->m_Parts.m_pParts[SDL_min(p_copy->m_Part, last)].m_pName);
}

const char* CopyError(const sCopy* p_copy)
{
	return p_copy->m_Error;
}

void EndCopy(sCopy* p_copy)
{
	if (p_copy->m_pTo) {
		SDL_CloseIO(p_copy->m_pTo);
	}
	if (p_copy->m_pFrom) {
		SDL_CloseIO(p_copy->m_pFrom);
	}
	char path[c_path];
	for (int i = 0; i < p_copy->m_Written && !p_copy->m_Finished; i++) {
		Join(path, p_copy->m_New, p_copy->m_Parts.m_pParts[i].m_pName);
		SDL_RemovePath(path);
	}
	static const char* const c_made[] = {"Game Data/Movies", "Game Data/Music", "Game Data", ""};
	for (size_t i = 0; p_copy->m_Written && i < SDL_arraysize(c_made); i++) {
		Join(path, p_copy->m_New, c_made[i]);
		if (!c_made[i][0]) {
			SDL_strlcpy(path, p_copy->m_New, sizeof(path));
		}
		SDL_RemovePath(path); // only empty ones go
	}
	CloseImage(&p_copy->m_Image);
	FreeParts(&p_copy->m_Parts);
	SDL_free(p_copy);
}

// --- Looking for a copy

struct sPlace {
	char* m_pPath;
	int m_Depth; // how far down from here
};
enum { c_results = 24, c_places = 60000 };
struct sScan {
	sPlace* m_pPlaces;
	int m_Count, m_At;
	sSource m_Results[c_results];
	int m_Found;
};

static void AddPlace(sScan* p_scan, const char* p_path, int p_depth)
{
	if (p_scan->m_Count < c_places) {
		char path[c_path];
		SDL_strlcpy(path, p_path, sizeof(path));
		Trim(path);
		p_scan->m_pPlaces[p_scan->m_Count].m_pPath = SDL_strdup(path);
		p_scan->m_pPlaces[p_scan->m_Count++].m_Depth = p_depth;
	}
}

static void AddBelow(sScan* p_scan, const char* p_folder, const char* p_name, int p_depth)
{
	char path[c_path];
	if (p_folder && *p_folder) {
		Join(path, p_folder, p_name);
		Forwards(path);
		AddPlace(p_scan, path, p_depth);
	}
}

static void AddResult(sScan* p_scan, const char* p_path)
{
	sSource source;
	if (p_scan->m_Found >= c_results || !Look(p_path, &source)) {
		return;
	}
	for (int i = 0; i < p_scan->m_Found; i++) {
		const char* old = p_scan->m_Results[i].m_Path;
#ifdef _WIN32
		if (!SDL_strcasecmp(old, p_path) || (source.m_Folder[0] && !SDL_strcasecmp(p_scan->m_Results[i].m_Folder, source.m_Folder))) {
#else
		if (!strcmp(old, p_path) || (source.m_Folder[0] && !strcmp(p_scan->m_Results[i].m_Folder, source.m_Folder))) {
#endif
			return;
		}
	}
	p_scan->m_Results[p_scan->m_Found++] = source;
}

sScan* BeginScan()
{
	sScan* scan = (sScan*) SDL_calloc(1, sizeof(sScan));
	scan->m_pPlaces = (sPlace*) SDL_malloc(c_places * sizeof(sPlace));
	AddBelow(scan, SDL_GetBasePath(), "", 2);
	static const SDL_Folder c_folders[] = {SDL_FOLDER_DOWNLOADS, SDL_FOLDER_DESKTOP, SDL_FOLDER_DOCUMENTS};
	for (size_t i = 0; i < SDL_arraysize(c_folders); i++) {
		AddBelow(scan, SDL_GetUserFolder(c_folders[i]), "", 3);
	}
#ifdef _WIN32
	SetErrorMode(SEM_FAILCRITICALERRORS); // no box for a card reader without a card
	static const char* const c_values[] = {"moviespath", "CDpath"};
	for (size_t i = 0; i < SDL_arraysize(c_values); i++) {
		char path[c_path];
		if (Platform::InstallSetting("SOFTWARE\\LEGO media\\games\\LEGO Racers 2", c_values[i], path, sizeof(path))) {
			AddBelow(scan, path, "", 0);
		}
	}
	AddBelow(scan, SDL_getenv("ProgramFiles(x86)"), "", 3);
	AddBelow(scan, SDL_getenv("ProgramFiles"), "", 3);
	AddBelow(scan, SDL_getenv("USERPROFILE"), "", 4);
	DWORD drives = GetLogicalDrives();
	for (int i = 0; i < 26; i++) {
		char root[] = {(char) ('A' + i), ':', '\\', 0};
		UINT type = drives & 1 << i ? GetDriveTypeA(root) : DRIVE_NO_ROOT_DIR;
		if (type == DRIVE_CDROM || type == DRIVE_FIXED || (type == DRIVE_REMOVABLE && i > 1)) {
			AddBelow(scan, root, "", type == DRIVE_CDROM ? 1 : 3);
		}
	}
#else
	const char* home = SDL_getenv("HOME");
	AddBelow(scan, home, "Games", 4);
	AddPlace(scan, "/run/media", 6);
	AddPlace(scan, "/media", 5);
	AddBelow(scan, home, ".wine/drive_c", 4);
	AddBelow(scan, home, ".local/share/Steam/steamapps/compatdata", 3);
	AddBelow(scan, home, ".steam/steam/steamapps/compatdata", 3);
	AddBelow(scan, home, ".var/app/com.usebottles.bottles/data/bottles/bottles", 2);
	AddBelow(scan, home, "", 5);
	AddPlace(scan, "/mnt", 4);
#endif
	return scan;
}

static int Skipped(const char* p_folder, const char* p_name)
{
	static const char* const c_names[] = {"windows", "$recycle.bin", "system volume information", "programdata", "appdata",
		"dosdevices", "node_modules", "shadercache", "proc", "sys", "dev", "winsxs"};
	if (p_name[0] == '.') {
		return 1; // what is likely in there has its own place in the list
	}
	for (size_t i = 0; i < SDL_arraysize(c_names); i++) {
		if (!SDL_strcasecmp(p_name, c_names[i])) {
			return 1;
		}
	}
	return !SDL_strcasecmp(p_name, "common") && !SDL_strcasecmp(BaseName(p_folder), "steamapps"); // Steam's own games
}

int ScanStep(sScan* p_scan, int p_folders)
{
	for (; p_folders > 0 && p_scan->m_At < p_scan->m_Count; p_folders--, p_scan->m_At++) {
		sPlace place = p_scan->m_pPlaces[p_scan->m_At];
		sNames names;
		ReadNames(place.m_pPath, &names);
		for (int i = 0; i < names.m_Count; i++) {
			const char* name = names.m_pNames[i];
			char path[c_path];
			Join(path, place.m_pPath, name);
			if (!SDL_strcasecmp(name, c_core[2])) {
				AddResult(p_scan, place.m_pPath);
				continue;
			}
			if (!SDL_strcasecmp(name, "install")) {
				AddResult(p_scan, place.m_pPath); // the disc
			}
			// A disc with the game on it: more than GAMEDATA.GTC alone, less than the largest CD in its rawest form.
			int image = IsImageName(name);
			if (!image && (!place.m_Depth || Skipped(place.m_pPath, name))) {
				continue;
			}
			long long size = 0;
			int kind = KindOf(path, &size);
			if (kind == 1 && image && size > 50000000LL && size < 1200000000LL) {
				AddResult(p_scan, path);
			}
			else if (kind == 2 && place.m_Depth) {
				// A Windows program's disk under Linux starts anew: its Program Files are what is looked for.
				AddPlace(p_scan, path, !SDL_strcasecmp(name, "drive_c") ? 4 : place.m_Depth - 1);
			}
		}
		FreeNames(&names);
	}
	return p_scan->m_At < p_scan->m_Count;
}

int ScanCount(const sScan* p_scan)
{
	return p_scan->m_Found;
}

const sSource* ScanResult(const sScan* p_scan, int p_index)
{
	return &p_scan->m_Results[p_index];
}

const char* ScanPlace(const sScan* p_scan)
{
	return p_scan->m_At < p_scan->m_Count ? p_scan->m_pPlaces[p_scan->m_At].m_pPath : "";
}

void EndScan(sScan* p_scan)
{
	for (int i = 0; i < p_scan->m_Count; i++) {
		SDL_free(p_scan->m_pPlaces[i].m_pPath);
	}
	SDL_free(p_scan->m_pPlaces);
	SDL_free(p_scan);
}

// --- Looking through folders by hand

int ListFolder(const char* p_folder, sEntry** p_entries)
{
	sNames names;
	*p_entries = NULL;
	if (!ReadNames(p_folder, &names) && !names.m_Count) {
		return -1;
	}
	sEntry* entries = (sEntry*) SDL_calloc(names.m_Count + 1, sizeof(sEntry));
	int count = 0;
	for (int files = 0; files < 2; files++) { // the folders first
		for (int i = 0; i < names.m_Count; i++) {
			char* name = names.m_pNames[i];
			char path[c_path];
			SDL_PathInfo info;
			if (!name || name[0] == '.' || (files && !IsImageName(name))) {
				continue;
			}
			Join(path, p_folder, name);
			if (SDL_GetPathInfo(path, &info) && info.type == (files ? SDL_PATHTYPE_FILE : SDL_PATHTYPE_DIRECTORY)) {
				entries[count].m_pName = name;
				entries[count++].m_Folder = !files;
				names.m_pNames[i] = NULL;
			}
		}
	}
	FreeNames(&names);
	*p_entries = entries;
	return count;
}

void FreeList(sEntry* p_entries, int p_count)
{
	for (int i = 0; i < p_count; i++) {
		SDL_free(p_entries[i].m_pName);
	}
	SDL_free(p_entries);
}

int Places(char (*p_paths)[c_path], int p_count)
{
	int count = 0;
	const char* folders[] = {SDL_GetUserFolder(SDL_FOLDER_HOME), SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS),
		SDL_GetUserFolder(SDL_FOLDER_DESKTOP)};
	for (size_t i = 0; i < SDL_arraysize(folders) && count < p_count; i++) {
		SDL_PathInfo info;
		if (folders[i] && SDL_GetPathInfo(folders[i], &info)) {
			SDL_strlcpy(p_paths[count], folders[i], c_path);
			Forwards(p_paths[count]);
			Trim(p_paths[count++]);
		}
	}
#ifdef _WIN32
	DWORD drives = GetLogicalDrives();
	for (int i = 0; i < 26 && count < p_count; i++) {
		if (drives & 1 << i) {
			SDL_snprintf(p_paths[count++], c_path, "%c:/", 'A' + i);
		}
	}
#else
	// Cards and sticks: /run/media/<name> or /run/media/<user>/<name>.
	static const char* const c_roots[] = {"/run/media", "/media", "/mnt"};
	for (size_t i = 0; i < SDL_arraysize(c_roots); i++) {
		sNames names;
		ReadNames(c_roots[i], &names);
		for (int k = 0; k < names.m_Count && count < p_count - 1; k++) {
			Join(p_paths[count++], c_roots[i], names.m_pNames[k]);
		}
		FreeNames(&names);
	}
	if (count < p_count) {
		SDL_strlcpy(p_paths[count++], "/", c_path);
	}
#endif
	return count;
}

} // namespace GameFiles
