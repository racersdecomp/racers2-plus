// PLUS: the game in Steam's library, as a "non-Steam game": a name, an icon and pictures (steam_art.h). Part of port/setup.cpp; the launcher
// and add-to-steam.sh use it. LINUX.md "Steam's library".
//
// Steam keeps these shortcuts in userdata/USER/config/shortcuts.vdf and their pictures in config/grid/. It reads the file when it
// starts and writes the whole of it whenever it changes something in it, so it must not run while this does. Nothing here ever stops it.
// The file has the player's other shortcuts too: they are copied byte for byte, the file is replaced as a whole or not at all, the one
// before is kept beside it, and one that is not understood to its last byte is left alone.

const char c_steamName[] = "LEGO Racers 2 Plus";

char s_told[8192]; // the last run's report, for the launcher
int s_quiet;       // only there

void Tell(const char* p_format, ...)
{
	char text[2048];
	va_list arguments;
	va_start(arguments, p_format);
	SDL_vsnprintf(text, sizeof(text), p_format, arguments);
	va_end(arguments);
	SDL_strlcat(s_told, text, sizeof(s_told));
	SDL_strlcat(s_told, "\n", sizeof(s_told));
	if (!s_quiet) {
		printf("%s\n", text);
		fflush(stdout);
	}
}

// --- shortcuts.vdf. Each thing in it: a byte for its kind, its name, a 0, what it holds. Kinds: 0 a list of things up to a byte 8;
// 1 text up to a 0; 2 a number of 4 bytes. (Others do not occur there, but are known.)

struct sBytes {
	unsigned char* m_pData;
	size_t m_Size;
};

// Where the thing at p_at ends; 0: damaged.
size_t ThingEnd(const sBytes* p_file, size_t p_at, int p_depth)
{
	if (p_at >= p_file->m_Size || p_depth > 16) {
		return 0;
	}
	int kind = p_file->m_pData[p_at++];
	const unsigned char* zero = (const unsigned char*) memchr(p_file->m_pData + p_at, 0, p_file->m_Size - p_at);
	if (!zero) {
		return 0;
	}
	p_at = zero + 1 - p_file->m_pData;
	size_t size = 0;
	switch (kind) {
	case 0:
		while (p_at < p_file->m_Size && p_file->m_pData[p_at] != 8) {
			p_at = ThingEnd(p_file, p_at, p_depth + 1);
			if (!p_at) {
				return 0;
			}
		}
		size = 1;
		break;
	case 1:
		zero = (const unsigned char*) memchr(p_file->m_pData + p_at, 0, p_file->m_Size - p_at);
		if (!zero) {
			return 0;
		}
		return zero + 1 - p_file->m_pData;
	case 2: // number
	case 3: // with a fraction
	case 4: // pointer
	case 6: // colour
		size = 4;
		break;
	case 7: // large number
	case 10:
		size = 8;
		break;
	default:
		return 0;
	}
	return p_file->m_Size - p_at >= size ? p_at + size : 0;
}

struct sEntryAt {
	size_t m_Start, m_Body, m_End; // its kind; behind its name; behind its 8
};
struct sShortcuts {
	sEntryAt* m_pEntries;
	int m_Count;
	size_t m_End; // the 8 behind the last one
};

void FreeShortcuts(sShortcuts* p_list)
{
	SDL_free(p_list->m_pEntries);
	SDL_zerop(p_list);
}

// 0: this is not such a file, or damaged.
int ReadShortcuts(const sBytes* p_file, sShortcuts* p_list)
{
	static const char c_top[] = "shortcuts";
	const size_t head = 1 + sizeof(c_top);
	SDL_zerop(p_list);
	if (p_file->m_Size < head + 2 || p_file->m_pData[0] || memchr(p_file->m_pData + 1, 0, sizeof(c_top)) != p_file->m_pData + head - 1 ||
		SDL_strcasecmp((const char*) p_file->m_pData + 1, c_top)) {
		return 0;
	}
	size_t at = head;
	while (at < p_file->m_Size && p_file->m_pData[at] != 8) {
		size_t end = p_file->m_pData[at] ? 0 : ThingEnd(p_file, at, 0);
		sEntryAt* entries = end ? (sEntryAt*) SDL_realloc(p_list->m_pEntries, (p_list->m_Count + 1) * sizeof(sEntryAt)) : NULL;
		if (!entries) {
			FreeShortcuts(p_list);
			return 0;
		}
		p_list->m_pEntries = entries;
		entries[p_list->m_Count].m_Start = at;
		entries[p_list->m_Count].m_Body = at + 2 + strlen((const char*) p_file->m_pData + at + 1);
		entries[p_list->m_Count++].m_End = end;
		at = end;
	}
	p_list->m_End = at;
	if (at + 2 != p_file->m_Size || p_file->m_pData[at + 1] != 8) {
		FreeShortcuts(p_list);
		return 0;
	}
	return 1;
}

// What an entry holds under a name (Steam changed their case over the years): where its value begins; 0: it has none of this kind.
size_t FindValue(const sBytes* p_file, const sEntryAt* p_entry, int p_kind, const char* p_name)
{
	for (size_t at = p_entry->m_Body; at < p_entry->m_End - 1; at = ThingEnd(p_file, at, 1)) {
		const char* name = (const char*) p_file->m_pData + at + 1;
		if (p_file->m_pData[at] == p_kind && !SDL_strcasecmp(name, p_name)) {
			return at + 2 + strlen(name);
		}
	}
	return 0;
}

const char* EntryText(const sBytes* p_file, const sEntryAt* p_entry, const char* p_name)
{
	size_t at = FindValue(p_file, p_entry, 1, p_name);
	return at ? (const char*) p_file->m_pData + at : "";
}

unsigned int EntryNumber(const sBytes* p_file, const sEntryAt* p_entry, const char* p_name)
{
	size_t at = FindValue(p_file, p_entry, 2, p_name);
	return at ? Word(p_file->m_pData + at) : 0;
}

// p_old bytes at p_at become p_new others.
int Splice(sBytes* p_file, size_t p_at, size_t p_old, const void* p_bytes, size_t p_new)
{
	unsigned char* data = (unsigned char*) SDL_malloc(p_file->m_Size - p_old + p_new + 1);
	if (!data) {
		return 0;
	}
	if (p_file->m_Size) {
		memcpy(data, p_file->m_pData, p_at);
		memcpy(data + p_at + p_new, p_file->m_pData + p_at + p_old, p_file->m_Size - p_at - p_old);
	}
	memcpy(data + p_at, p_bytes, p_new);
	SDL_free(p_file->m_pData);
	p_file->m_pData = data;
	p_file->m_Size += p_new - p_old;
	return 1;
}

int Append(sBytes* p_out, const void* p_bytes, size_t p_size)
{
	return Splice(p_out, p_out->m_Size, 0, p_bytes, p_size);
}

int AppendText(sBytes* p_out, const char* p_name, const char* p_value)
{
	return Append(p_out, "\1", 1) && Append(p_out, p_name, strlen(p_name) + 1) && Append(p_out, p_value, strlen(p_value) + 1);
}

int AppendNumber(sBytes* p_out, const char* p_name, unsigned int p_value)
{
	unsigned char value[4] = {(unsigned char) p_value, (unsigned char) (p_value >> 8), (unsigned char) (p_value >> 16), (unsigned char) (p_value >> 24)};
	return Append(p_out, "\2", 1) && Append(p_out, p_name, strlen(p_name) + 1) && Append(p_out, value, 4);
}

// In entry p_index; it is added at the entry's end (a number: at its start, where Steam has it) if there is none.
int SetValue(sBytes* p_file, int p_index, const char* p_name, const char* p_text, unsigned int p_number)
{
	sShortcuts list;
	sBytes thing = {NULL, 0};
	if (!ReadShortcuts(p_file, &list) || p_index >= list.m_Count) {
		FreeShortcuts(&list);
		return 0;
	}
	const sEntryAt entry = list.m_pEntries[p_index];
	FreeShortcuts(&list);
	int good = p_text ? AppendText(&thing, p_name, p_text) : AppendNumber(&thing, p_name, p_number);
	size_t head = strlen(p_name) + 2;
	size_t at = FindValue(p_file, &entry, p_text ? 1 : 2, p_name);
	if (good && at) {
		good = Splice(p_file, at, p_text ? strlen((const char*) p_file->m_pData + at) + 1 : 4, thing.m_pData + head, thing.m_Size - head);
	}
	else if (good) {
		good = Splice(p_file, p_text ? entry.m_End - 1 : entry.m_Body, 0, thing.m_pData, thing.m_Size);
	}
	SDL_free(thing.m_pData);
	return good;
}

// --- Steam's folders

struct sSteamUser {
	char m_Config[c_path]; // .../userdata/USER/config
	int m_Boxed;           // Steam is a Flatpak or a Snap, which does not see all of the disk
};
sSteamUser s_users[16];
int s_userCount;

void FindSteamUsers()
{
	static const struct {
		const char* m_pPath;
		int m_Boxed;
	} c_roots[] = {{".steam/steam", 0}, {".steam/root", 0}, {".local/share/Steam", 0}, {".var/app/com.valvesoftware.Steam/.local/share/Steam", 1},
		{".var/app/com.valvesoftware.Steam/data/Steam", 1}, {".var/app/com.valvesoftware.Steam/.steam/steam", 1},
		{"snap/steam/common/.local/share/Steam", 2}, {"snap/steam/common/.steam/steam", 2}};
	const char* home = SDL_getenv("HOME");
	s_userCount = 0;
	for (size_t i = 0; home && *home && i < SDL_arraysize(c_roots); i++) {
		char users[c_path];
		SDL_snprintf(users, sizeof(users), "%s/%s/userdata", home, c_roots[i].m_pPath);
		DIR* folder = opendir(users);
		for (dirent* entry; folder && (entry = readdir(folder)) != NULL;) {
			// "0" and "ac", "anonymous" are nobody's.
			if (entry->d_name[strspn(entry->d_name, "0123456789")] || !SDL_atoi(entry->d_name) || s_userCount == SDL_arraysize(s_users)) {
				continue;
			}
			char path[c_path];
			char real[PATH_MAX];
			struct stat info;
			SDL_snprintf(path, sizeof(path), "%s/%s/config", users, entry->d_name);
			if (!realpath(path, real) || strlen(real) >= c_path || stat(real, &info) || !S_ISDIR(info.st_mode)) {
				continue;
			}
			int known = 0; // the same by another way
			for (int k = 0; k < s_userCount; k++) {
				known |= !strcmp(s_users[k].m_Config, real);
			}
			if (!known) {
				SDL_strlcpy(s_users[s_userCount].m_Config, real, c_path);
				s_users[s_userCount++].m_Boxed = c_roots[i].m_Boxed;
			}
		}
		if (folder) {
			closedir(folder);
		}
	}
}

// Its main program is called just that, in a Flatpak as well.
int SteamRuns()
{
	int runs = 0;
	DIR* folder = opendir("/proc");
	for (dirent* entry; folder && !runs && (entry = readdir(folder)) != NULL;) {
		if (entry->d_name[0] < '1' || entry->d_name[0] > '9') {
			continue;
		}
		char path[300];
		char text[256];
		struct stat info;
		SDL_snprintf(path, sizeof(path), "/proc/%s", entry->d_name);
		if (stat(path, &info) || info.st_uid != getuid()) {
			continue;
		}
		SDL_strlcat(path, "/stat", sizeof(path)); // "123 (steam) S ..."
		int file = open(path, O_RDONLY | O_CLOEXEC);
		ssize_t size = file < 0 ? -1 : read(file, text, sizeof(text) - 1);
		if (file >= 0) {
			close(file);
		}
		text[SDL_max(size, 0)] = 0;
		const char* name = strchr(text, '(');
		runs = name && !strncmp(name, "(steam) ", 8) && name[8] != 'Z' && name[8] != 'X';
	}
	if (folder) {
		closedir(folder);
	}
	return runs;
}

// The script that a shortcut names. -> 0: this program was not started by the package's scripts.
int SteamTarget(char* p_out)
{
	const char* install = SDL_getenv("LR2_INSTALL");
	SDL_snprintf(p_out, c_path, "%s/lr2.sh", install ? install : "");
	return install && *install == '/' && !strchr(p_out, '"') && !access(p_out, R_OK);
}

int IsTarget(const char* p_exe, const char* p_target)
{
	char path[PATH_MAX];
	char real[PATH_MAX];
	char target[PATH_MAX];
	SDL_strlcpy(path, *p_exe == '"' ? p_exe + 1 : p_exe, sizeof(path));
	if (*p_exe == '"') {
		path[strcspn(path, "\"")] = 0;
	}
	return !strcmp(path, p_target) || (*path == '/' && realpath(path, real) && realpath(p_target, target) && !strcmp(real, target));
}

// The entry for this lr2.sh; -1: none. With several, first the one that has our name, then one that Steam named after the file: the player may
// have made others on purpose, with other switches.
int FindOurs(const sBytes* p_file, const sShortcuts* p_list, const char* p_target)
{
	int found = -1;
	int best = 0;
	for (int i = 0; i < p_list->m_Count; i++) {
		const char* name = EntryText(p_file, &p_list->m_pEntries[i], "AppName");
		if (IsTarget(EntryText(p_file, &p_list->m_pEntries[i], "Exe"), p_target)) {
			int rank = !strcmp(name, c_steamName) ? 3 : !SDL_strcasecmp(name, "lr2.sh") || !SDL_strcasecmp(name, "lr2") ? 2 : 1;
			if (rank > best) {
				best = rank;
				found = i;
			}
		}
	}
	return found;
}

// --- Files

// 0: it cannot be read. One that is not there is an empty one (*p_there: 0).
int LoadBytes(const char* p_path, sBytes* p_out, int* p_there)
{
	SDL_zerop(p_out);
	struct stat info;
	*p_there = !stat(p_path, &info);
	if (!*p_there) {
		return errno == ENOENT;
	}
	if (!S_ISREG(info.st_mode) || info.st_size > 64000000) {
		return 0;
	}
	p_out->m_pData = (unsigned char*) SDL_LoadFile(p_path, &p_out->m_Size);
	return p_out->m_pData != NULL;
}

int SameBytes(const sBytes* p_a, const sBytes* p_b)
{
	return p_a->m_Size == p_b->m_Size && (!p_a->m_Size || !memcmp(p_a->m_pData, p_b->m_pData, p_a->m_Size));
}

// A new file with all of it, on the disk and read again. p_mode: its rights.
int WriteNew(const char* p_path, const void* p_bytes, size_t p_size, int p_mode)
{
	int file = open(p_path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, p_mode);
	if (file < 0) {
		return 0;
	}
	size_t done = 0;
	while (done < p_size) {
		ssize_t part = write(file, (const char*) p_bytes + done, p_size - done);
		if (part <= 0) {
			break;
		}
		done += part;
	}
	int good = done == p_size && !fchmod(file, p_mode) && !fsync(file);
	good = !close(file) && good;
	sBytes wrote = {(unsigned char*) p_bytes, p_size};
	sBytes there;
	int exists;
	good = good && LoadBytes(p_path, &there, &exists);
	if (good) {
		good = SameBytes(&wrote, &there);
		SDL_free(there.m_pData);
	}
	if (!good) {
		int error = errno;
		unlink(p_path);
		errno = error;
	}
	return good;
}

void SyncFolder(const char* p_folder)
{
	int folder = open(p_folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
	if (folder >= 0) {
		fsync(folder);
		close(folder);
	}
}

// --- Adding and removing

enum { eSteam_Remove = 1, eSteam_Dry = 2, eSteam_Wait = 4 };

struct sSteamPlan {
	sBytes m_Old, m_New;
	int m_There;
	unsigned int m_Id;  // the shortcut's number, which its pictures are named after; 0: there is none
	char m_What[1024];  // what changes in the file; empty: nothing
};

void FreePlan(sSteamPlan* p_plan)
{
	SDL_free(p_plan->m_Old.m_pData);
	SDL_free(p_plan->m_New.m_pData);
	SDL_zerop(p_plan);
}

// Everything but entry p_ours is in the new file as it was in the old, and in the same order. p_removed: the new one does not have ours.
int OthersAreKept(const sBytes* p_old, const sBytes* p_new, int p_ours, int p_removed)
{
	sShortcuts before = {};
	sShortcuts after = {};
	int good = (!p_old->m_Size || ReadShortcuts(p_old, &before)) && ReadShortcuts(p_new, &after);
	int count = before.m_Count - (p_removed ? 1 : 0);
	good = good && (p_removed || p_ours < before.m_Count ? after.m_Count == count : after.m_Count == count + 1);
	for (int i = 0, k = 0; good && i < before.m_Count; i++) {
		if (i == p_ours) {
			k += !p_removed;
			continue;
		}
		const sEntryAt* a = &before.m_pEntries[i];
		const sEntryAt* b = &after.m_pEntries[k++];
		good = a->m_End - a->m_Body == b->m_End - b->m_Body && !memcmp(p_old->m_pData + a->m_Body, p_new->m_pData + b->m_Body, a->m_End - a->m_Body);
	}
	FreeShortcuts(&before);
	FreeShortcuts(&after);
	return good;
}

// What is to be in the file. 0: it cannot be done, and the reason was told.
int MakePlan(const sSteamUser* p_user, const char* p_target, int p_remove, sSteamPlan* p_plan)
{
	static const unsigned char c_empty[] = "\0shortcuts\0\b\b";
	char path[c_path];
	SDL_zerop(p_plan);
	SDL_snprintf(path, sizeof(path), "%s/shortcuts.vdf", p_user->m_Config);
	if (!LoadBytes(path, &p_plan->m_Old, &p_plan->m_There)) {
		Tell("  shortcuts.vdf cannot be read (%s). Nothing is changed.", strerror(errno));
		return 0;
	}
	if (p_plan->m_Old.m_Size ? !Append(&p_plan->m_New, p_plan->m_Old.m_pData, p_plan->m_Old.m_Size) : !Append(&p_plan->m_New, c_empty, sizeof(c_empty) - 1)) {
		return 0;
	}
	sBytes* file = &p_plan->m_New;
	sShortcuts list;
	if (!ReadShortcuts(file, &list)) {
		Tell("  shortcuts.vdf is damaged, or of a kind that is not known here. Nothing is changed.");
		return 0;
	}
	int ours = FindOurs(file, &list, p_target);
	char exe[c_path + 2];
	SDL_snprintf(exe, sizeof(exe), "\"%s\"", p_target);
	int good = 1;
	if (p_remove) {
		if (ours >= 0 && !strcmp(EntryText(file, &list.m_pEntries[ours], "AppName"), c_steamName)) {
			const sEntryAt entry = list.m_pEntries[ours];
			p_plan->m_Id = EntryNumber(file, &entry, "appid");
			SDL_snprintf(p_plan->m_What, sizeof(p_plan->m_What), "the shortcut \"%s\" is removed", c_steamName);
			int counted = 1; // they are called 0, 1, 2 ...: those behind move up
			for (int i = 0; i < list.m_Count; i++) {
				counted &= SDL_atoi((const char*) file->m_pData + list.m_pEntries[i].m_Start + 1) == i;
			}
			for (int i = list.m_Count - 1; good && counted && i > ours; i--) {
				char name[16];
				SDL_snprintf(name, sizeof(name), "%d", i - 1);
				size_t at = list.m_pEntries[i].m_Start + 1;
				good = Splice(file, at, list.m_pEntries[i].m_Body - at, name, strlen(name) + 1);
			}
			good = good && Splice(file, entry.m_Start, entry.m_End - entry.m_Start, "", 0);
		}
		else {
			ours = -1;
		}
	}
	else if (ours >= 0) {
		const sEntryAt* entry = &list.m_pEntries[ours];
		char name[256];
		char icon[c_path];
		SDL_strlcpy(name, EntryText(file, entry, "AppName"), sizeof(name));
		SDL_strlcpy(icon, EntryText(file, entry, "icon"), sizeof(icon));
		p_plan->m_Id = EntryNumber(file, entry, "appid");
		if (!p_plan->m_Id) { // Steam before 2021 worked it out like this each time
			const char* own = EntryText(file, entry, "Exe");
			p_plan->m_Id = SDL_crc32(SDL_crc32(0, own, strlen(own)), name, strlen(name)) | 0x80000000u;
			good = SetValue(file, ours, "appid", NULL, p_plan->m_Id);
		}
		char picture[c_path];
		SDL_snprintf(picture, sizeof(picture), "%s/grid/%u_icon.png", p_user->m_Config, p_plan->m_Id);
		if (strcmp(name, c_steamName)) {
			SDL_snprintf(p_plan->m_What, sizeof(p_plan->m_What), "the shortcut \"%s\" is renamed to \"%s\"", name, c_steamName);
			good = good && SetValue(file, ours, "AppName", c_steamName, 0);
		}
		if (strcmp(icon, picture)) {
			SDL_strlcat(p_plan->m_What, p_plan->m_What[0] ? " and gets an icon" : "the shortcut gets an icon", sizeof(p_plan->m_What));
			good = good && SetValue(file, ours, "icon", picture, 0);
		}
		if (!p_plan->m_What[0] && !SameBytes(&p_plan->m_Old, file)) {
			SDL_strlcpy(p_plan->m_What, "the shortcut gets its number", sizeof(p_plan->m_What));
		}
	}
	else {
		ours = list.m_Count;
		unsigned int number = 0; // its place in the list
		p_plan->m_Id = SDL_crc32(SDL_crc32(0, exe, strlen(exe)), c_steamName, strlen(c_steamName)) | 0x80000000u;
		for (int i = 0; i < list.m_Count; i++) {
			unsigned int other = (unsigned int) SDL_atoi((const char*) file->m_pData + list.m_pEntries[i].m_Start + 1);
			number = SDL_max(number, other + 1);
		}
		for (int i = 0; i < list.m_Count; i++) {
			if (EntryNumber(file, &list.m_pEntries[i], "appid") == p_plan->m_Id) {
				p_plan->m_Id = (p_plan->m_Id + 1) | 0x80000000u;
				i = -1;
			}
		}
		char name[16];
		char folder[c_path + 2];
		char picture[c_path];
		SDL_snprintf(name, sizeof(name), "%u", number);
		SDL_snprintf(folder, sizeof(folder), "\"%.*s\"", (int) (strlen(p_target) - strlen("lr2.sh")), p_target);
		SDL_snprintf(picture, sizeof(picture), "%s/grid/%u_icon.png", p_user->m_Config, p_plan->m_Id);
		SDL_snprintf(p_plan->m_What, sizeof(p_plan->m_What), "a shortcut \"%s\" is added", c_steamName);
		// As Steam itself writes one
		sBytes entry = {NULL, 0};
		good = Append(&entry, "", 1) && Append(&entry, name, strlen(name) + 1) && AppendNumber(&entry, "appid", p_plan->m_Id) &&
			AppendText(&entry, "AppName", c_steamName) && AppendText(&entry, "Exe", exe) && AppendText(&entry, "StartDir", folder) &&
			AppendText(&entry, "icon", picture) && AppendText(&entry, "ShortcutPath", "") && AppendText(&entry, "LaunchOptions", "") &&
			AppendNumber(&entry, "IsHidden", 0) && AppendNumber(&entry, "AllowDesktopConfig", 1) && AppendNumber(&entry, "AllowOverlay", 1) &&
			AppendNumber(&entry, "OpenVR", 0) && AppendNumber(&entry, "Devkit", 0) && AppendText(&entry, "DevkitGameID", "") &&
			AppendNumber(&entry, "DevkitOverrideAppID", 0) && AppendNumber(&entry, "LastPlayTime", 0) && AppendText(&entry, "FlatpakAppID", "") &&
			Append(&entry, "\0tags\0\b\b", 8) && Splice(file, list.m_End, 0, entry.m_pData, entry.m_Size);
		SDL_free(entry.m_pData);
	}
	FreeShortcuts(&list);
	if (!good || !OthersAreKept(&p_plan->m_Old, file, ours, p_remove && ours >= 0)) {
		Tell("  shortcuts.vdf could not be worked out safely. Nothing is changed.");
		return 0;
	}
	return 1;
}

// The new file in the old one's place. 0: failed, the old one is still there, and the reason was told.
int WriteShortcuts(const sSteamUser* p_user, const sSteamPlan* p_plan)
{
	char path[c_path];
	char real[PATH_MAX];
	char side[PATH_MAX + 40];
	char kept[PATH_MAX + 80] = "";
	SDL_snprintf(path, sizeof(path), "%s/shortcuts.vdf", p_user->m_Config);
	if (!p_plan->m_There || !realpath(path, real)) { // a link stays one
		SDL_strlcpy(real, path, sizeof(real));
	}
	struct stat info;
	int mode = p_plan->m_There && !stat(real, &info) ? info.st_mode & 0777 : 0644;
	if (p_plan->m_There) {
		char when[32];
		time_t now = time(NULL);
		strftime(when, sizeof(when), "%Y%m%d-%H%M%S", localtime(&now));
		int wrote = 0;
		for (int i = 0; i < 50 && !wrote; i++) {
			SDL_snprintf(kept, sizeof(kept), i ? "%s.before-lr2-%s-%d" : "%s.before-lr2-%s", real, when, i);
			errno = 0;
			wrote = WriteNew(kept, p_plan->m_Old.m_pData, p_plan->m_Old.m_Size, mode);
			if (!wrote && errno != EEXIST) {
				break;
			}
		}
		if (!wrote) {
			Tell("  No copy of shortcuts.vdf could be kept (%s). Nothing is changed.", strerror(errno));
			return 0;
		}
	}
	SDL_snprintf(side, sizeof(side), "%s.lr2-new", real);
	unlink(side); // of a run that was cut off
	if (!WriteNew(side, p_plan->m_New.m_pData, p_plan->m_New.m_Size, mode)) {
		Tell("  shortcuts.vdf cannot be written (%s). The old one is as it was.", strerror(errno));
		if (*kept) {
			unlink(kept);
		}
		return 0;
	}
	// Is all still as it was when this began?
	sBytes now;
	int there;
	int same = LoadBytes(real, &now, &there) && there == p_plan->m_There && SameBytes(&now, &p_plan->m_Old);
	SDL_free(now.m_pData);
	if (!same || SteamRuns() || rename(side, real)) {
		Tell("  shortcuts.vdf was not replaced: %s. The old one is as it was.", !same ? "something else has just changed it" :
			SteamRuns() ? "Steam has just started" : strerror(errno));
		unlink(side);
		if (*kept) {
			unlink(kept);
		}
		return 0;
	}
	SyncFolder(p_user->m_Config);
	if (*kept) {
		Tell("  The old shortcuts.vdf is kept: %s", kept);
	}
	return 1;
}

enum { eOwner_None, eOwner_Player, eOwner_Us, eOwner_UsPlain };

// Whose picture is it? p_out: its file, if there is one; else the one to make.
int PictureOwner(const char* p_config, unsigned int p_id, int p_kind, char* p_out)
{
	static const char* const c_kinds[] = {"png", "jpg", "jpeg", "webp", "ico", "tga"};
	int owner = eOwner_None;
	for (int i = SDL_arraysize(c_kinds) - 1; i >= 0 && owner != eOwner_Player; i--) { // the PNG last: it is the one to make
		SDL_snprintf(p_out, c_path, "%s/grid/%u%s.%s", p_config, p_id, c_art[p_kind].m_pSuffix, c_kinds[i]);
		char head[256];
		int file = open(p_out, O_RDONLY | O_CLOEXEC);
		if (file < 0) {
			struct stat info;
			owner = lstat(p_out, &info) ? owner : eOwner_Player; // there, but not to be read
			continue;
		}
		ssize_t size = read(file, head, sizeof(head));
		close(file);
		const size_t at = 33 + 8;
		const size_t mark = sizeof(c_artMark) - 1;
		owner = i || size < (ssize_t) sizeof(head) || memcmp(head + at, c_artMark, mark) ? eOwner_Player :
			!memcmp(head + at + mark, c_artPlain, sizeof(c_artPlain) - 1) ? eOwner_UsPlain : eOwner_Us;
	}
	return owner;
}

// -> how many files were changed (or would be); -1: one could not be.
int PutPictures(const sSteamUser* p_user, unsigned int p_id, const sArt* p_art, int p_flags)
{
	char path[c_path];
	char side[c_path + 8];
	int changed = 0;
	int others = 0;
	int failed = 0;
	SDL_snprintf(path, sizeof(path), "%s/grid", p_user->m_Config);
	if (!(p_flags & (eSteam_Dry | eSteam_Remove)) && mkdir(path, 0755) && errno != EEXIST) {
		Tell("  The folder for the pictures cannot be made (%s).", strerror(errno));
		return -1;
	}
	for (int i = 0; i < eArt_Count; i++) {
		int owner = PictureOwner(p_user->m_Config, p_id, i, path);
		if (owner == eOwner_Player) {
			others++;
			continue;
		}
		if (p_flags & eSteam_Remove) {
			if (owner != eOwner_None) {
				changed++;
				failed += !(p_flags & eSteam_Dry) && unlink(path);
			}
			continue;
		}
		sBytes wanted = {p_art->m_pFile[i], p_art->m_Size[i]};
		sBytes now;
		int there;
		int same = LoadBytes(path, &now, &there) && there && SameBytes(&now, &wanted);
		SDL_free(now.m_pData);
		if (same) {
			continue;
		}
		changed++;
		if (!(p_flags & eSteam_Dry)) {
			SDL_snprintf(side, sizeof(side), "%s.new", path);
			unlink(side);
			if (!WriteNew(side, wanted.m_pData, wanted.m_Size, 0644) || rename(side, path)) {
				Tell("  %s cannot be written (%s).", path, strerror(errno));
				unlink(side);
				failed++;
			}
		}
	}
	if (others) {
		Tell("  %d picture%s of your own stay%s.", others, others == 1 ? "" : "s", others == 1 ? "s" : "");
	}
	return failed ? -1 : changed;
}

const char c_quitSteam[] = "On a Steam Deck in Gaming Mode: STEAM button > Power > Switch to Desktop. On a desktop: Steam > Exit.";

// One go over all users. *p_changes: what was changed, or would be. -> 0: something failed.
int SteamPass(const char* p_target, const sArt* p_art, int p_flags, int* p_changes)
{
	sSteamPlan plans[SDL_arraysize(s_users)];
	int good = 1;
	const char* would = p_flags & eSteam_Dry ? "would be: " : "";
	*p_changes = 0;
	SDL_zeroa(plans);
	// The lists first: Steam may start again at any time, and does not mind pictures that come later.
	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < s_userCount; i++) {
			sSteamPlan* plan = &plans[i];
			if (!pass) {
				Tell("%s", s_users[i].m_Config);
				int folder = open(s_users[i].m_Config, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
				if (folder >= 0 && flock(folder, LOCK_EX | LOCK_NB)) {
					Tell("  Another add-to-steam is at it.");
					good = 0;
				}
				else if (!MakePlan(&s_users[i], p_target, p_flags & eSteam_Remove, plan)) {
					good = 0;
					FreePlan(plan);
				}
				else if (plan->m_What[0]) {
					if (!(p_flags & eSteam_Dry) && !WriteShortcuts(&s_users[i], plan)) {
						good = 0;
						FreePlan(plan);
					}
					else {
						(*p_changes)++;
						Tell("  %s%s", would, plan->m_What);
					}
				}
				if (folder >= 0) {
					close(folder);
				}
			}
			else if (plan->m_Id) {
				int count = PutPictures(&s_users[i], plan->m_Id, p_art, p_flags);
				good &= count >= 0;
				*p_changes += SDL_max(count, 0);
				if (count > 0) {
					Tell("  %s%d picture%s %s in %s/grid (number %u)", would, count, count == 1 ? "" : "s", p_flags & eSteam_Remove ? "removed" : "written",
						s_users[i].m_Config, plan->m_Id);
				}
			}
		}
	}
	for (size_t i = 0; i < SDL_arraysize(plans); i++) {
		FreePlan(&plans[i]);
	}
	return good;
}

enum { eResult_Done, eResult_Failed, eResult_NoSteam, eResult_SteamRuns };

// p_game: the folder of the game's files, or empty. The result is the program's exit code too (add-to-steam.sh says what each means).
int SteamShortcut(const char* p_game, int p_flags)
{
	char target[c_path];
	s_told[0] = 0;
	if (!getuid()) {
		Tell("Not as root: the files would then not be yours, and Steam could not change them. Run it as the user that Steam runs as (on a Deck: deck).");
		return eResult_Failed;
	}
	if (!SteamTarget(target)) {
		Tell("lr2.sh is not where it should be: %s", target);
		return eResult_Failed;
	}
	FindSteamUsers();
	if (!s_userCount) {
		Tell("No Steam was found here that somebody has signed in to.");
		return eResult_NoSteam;
	}
	sArt art = {};
	if (!(p_flags & eSteam_Remove)) {
		if (!MakeArt(p_game, &art)) {
			FreeArt(&art);
			Tell("The pictures could not be made.");
			return eResult_Failed;
		}
		if (art.m_Plain) {
			Tell(*p_game ? "The game's own pictures could not be read: plain ones instead." :
				"The game's files are not set up yet: plain pictures for now. The launcher puts the game's own in their place once they are.");
		}
	}
	int result = eResult_Done;
	int changes = 0;
	// What is there to do? With nothing to change Steam may run.
	s_quiet = !(p_flags & eSteam_Dry);
	if (!SteamPass(target, &art, p_flags | eSteam_Dry, &changes)) {
		result = eResult_Failed; // the other users' are done anyway
	}
	if (s_quiet) {
		s_quiet = 0;
		if (!changes) {
			printf("%s", s_told);
		}
	}
	if (p_flags & eSteam_Dry) {
		Tell(changes ? "This was a trial: nothing was changed." : "Nothing to do.");
		if (changes && SteamRuns()) {
			Tell("Steam is running. It must be closed for this. %s", c_quitSteam);
		}
	}
	else if (changes) {
		int runs = SteamRuns();
		if (runs && !(p_flags & eSteam_Wait)) {
			Tell("Steam is running and would undo this: nothing was changed. Close it and do this again, or let it be done as soon as Steam closes (--later).\n%s",
				c_quitSteam);
			FreeArt(&art);
			return eResult_SteamRuns;
		}
		for (;;) {
			if (runs) {
				Tell("Waiting until Steam closes. %s", c_quitSteam);
				while (SteamRuns()) {
					SDL_Delay(250);
				}
			}
			s_told[0] = 0;
			result = SteamPass(target, &art, p_flags, &changes) ? eResult_Done : eResult_Failed;
			runs = SteamRuns();
			if (!runs || !(p_flags & eSteam_Wait) || !changes) {
				break;
			}
			Tell("Steam has started again meanwhile and may not have seen it: looking again when it closes next.");
		}
		Tell(result == eResult_Done ? "Done. Steam shows it from its next start on." : "Not all of it could be done.");
		if (runs && changes) {
			Tell("Steam has started meanwhile. Should it not show it after its next start, do this again.");
		}
		for (int i = 0; i < s_userCount && !(p_flags & eSteam_Remove); i++) {
			if (s_users[i].m_Boxed == 1) {
				char folder[c_path];
				SDL_strlcpy(folder, target, sizeof(folder));
				*strrchr(folder, '/') = 0;
				Tell("Steam is a Flatpak here, which sees only some folders. If the game does not start from it:\n"
					"  flatpak override --user --filesystem=\"%s\" --filesystem=\"$HOME/.local/share/LEGO Media\" com.valvesoftware.Steam", folder);
				break;
			}
		}
	}
	else {
		Tell(p_flags & eSteam_Remove ? "It is not in Steam: nothing to do." : result == eResult_Done ? "It is in Steam already, as it should be." : "Not all of it could be done.");
	}
	FreeArt(&art);
	return result;
}

// Is it in Steam's list, by our name? For the launcher. *p_plain: with a picture made without the game's files.
int InSteam(int* p_plain)
{
	char target[c_path];
	int found = 0;
	*p_plain = 0;
	FindSteamUsers();
	for (int i = 0; SteamTarget(target) && i < s_userCount; i++) {
		char path[c_path];
		sBytes file;
		sShortcuts list;
		int there;
		SDL_snprintf(path, sizeof(path), "%s/shortcuts.vdf", s_users[i].m_Config);
		if (LoadBytes(path, &file, &there) && ReadShortcuts(&file, &list)) {
			int ours = FindOurs(&file, &list, target);
			if (ours >= 0 && !strcmp(EntryText(&file, &list.m_pEntries[ours], "AppName"), c_steamName)) {
				found = 1;
				for (int k = 0; k < eArt_Count; k++) {
					*p_plain |= PictureOwner(s_users[i].m_Config, EntryNumber(&file, &list.m_pEntries[ours], "appid"), k, path) == eOwner_UsPlain;
				}
			}
			FreeShortcuts(&list);
		}
		SDL_free(file.m_pData);
	}
	return found;
}

// The game's files are there now: its own pictures for the plain ones. The list stays as it is, so Steam may run.
void RenewPlainPictures(const char* p_game)
{
	char target[c_path];
	int plain;
	sArt art;
	if (!SteamTarget(target) || !InSteam(&plain) || !plain) {
		return;
	}
	if (MakeArt(p_game, &art) && !art.m_Plain) {
		for (int i = 0; i < s_userCount; i++) {
			sSteamPlan plan;
			if (MakePlan(&s_users[i], target, 0, &plan) && !plan.m_What[0]) {
				PutPictures(&s_users[i], plan.m_Id, &art, 0);
			}
			FreePlan(&plan);
		}
	}
	FreeArt(&art);
}

// The five as files in a folder, to look at.
int WriteArt(const char* p_game, const char* p_folder)
{
	sArt art;
	int good = MakeArt(p_game, &art);
	SDL_CreateDirectory(p_folder);
	for (int i = 0; i < eArt_Count; i++) {
		static const char* const c_names[eArt_Count] = {"capsule", "wide", "hero", "logo", "icon"};
		char path[c_path];
		SDL_snprintf(path, sizeof(path), "%s/%s.png", p_folder, c_names[i]);
		good = good && SDL_SaveFile(path, art.m_pFile[i], art.m_Size[i]);
	}
	Tell(good ? "%s pictures are in %s" : "%s pictures could not be written to %s", art.m_Plain ? "Plain" : "The game's", p_folder);
	FreeArt(&art);
	return good ? eResult_Done : eResult_Failed;
}
