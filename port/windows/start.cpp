// PLUS: "LEGO Racers 2 Plus.exe", what a player of the Windows package starts. What port/linux/lr2.sh, update.sh and play.sh do on Linux, in one
// program without a console window (LINUX.md "Updates", WINDOWS.md):
//
//   LEGO Racers 2 Plus.exe [the game's switches]    lets the version in use look for another one, picks the version, plays it, and goes back
//                                                   to the one before when a new one does not run. An update never replaces this file.
//   update.exe /update THIS-VERSION BAD-VERSION     the same program, which comes with every version, beside its LEGORacers2.exe: is there
//                                                   another version on the site? Then it is fetched, checked and unpacked to
//                                                   updates\VERSION, and updates\next names it. When anything fails, nothing has changed.
//
// The folder: this program, "program" (the version put there by hand), "updates" (the others, and the state), lr2.log.
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "platform/Inflate.h"

typedef std::wstring Text;

namespace
{
const wchar_t c_host[] = L"goldenbrick.racing"; // no other, only https, and no forwarding
const wchar_t c_title[] = L"LEGO Racers 2 Plus";
const char c_inside[] = "lr2-plus-windows/program/"; // what an update takes of a package
const DWORD c_listTime = 5000, c_loadTime = 90000, c_silentTime = 15000, c_updateTime = 150000;
const DWORD c_noProgram = 0xffffffff;

Text s_install; // the folder of the program that the player starts
Text s_updates;

// --- Files

Text Wide(const std::string& p_text)
{
	Text out(MultiByteToWideChar(CP_UTF8, 0, p_text.data(), (int) p_text.size(), 0, 0), 0);
	MultiByteToWideChar(CP_UTF8, 0, p_text.data(), (int) p_text.size(), &out[0], (int) out.size());
	return out;
}

std::string Narrow(const Text& p_text)
{
	std::string out(WideCharToMultiByte(CP_UTF8, 0, p_text.data(), (int) p_text.size(), 0, 0, 0, 0), 0);
	WideCharToMultiByte(CP_UTF8, 0, p_text.data(), (int) p_text.size(), &out[0], (int) out.size(), 0, 0);
	return out;
}

int Exists(const Text& p_path)
{
	return GetFileAttributesW(p_path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

int Read(const Text& p_path, std::string* p_out, unsigned long long p_most = 65536)
{
	p_out->clear();
	HANDLE file = CreateFileW(p_path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
	if (file == INVALID_HANDLE_VALUE) {
		return 0;
	}
	LARGE_INTEGER size;
	DWORD got = 0;
	int ok = GetFileSizeEx(file, &size) && (unsigned long long) size.QuadPart <= p_most;
	if (ok) {
		p_out->resize((size_t) size.QuadPart);
		ok = !size.QuadPart || (ReadFile(file, &(*p_out)[0], (DWORD) size.QuadPart, &got, 0) && got == size.QuadPart);
	}
	CloseHandle(file);
	return ok;
}

// On the disk before it returns: nothing may name a file that a power cut can still take away.
int Write(const Text& p_path, const void* p_data, size_t p_size)
{
	HANDLE file = CreateFileW(p_path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
	if (file == INVALID_HANDLE_VALUE) {
		return 0;
	}
	DWORD done = 0;
	int ok = (!p_size || (WriteFile(file, p_data, (DWORD) p_size, &done, 0) && done == p_size)) && FlushFileBuffers(file);
	return CloseHandle(file) && ok;
}

int Rename(const Text& p_from, const Text& p_to)
{
	for (int i = 0; i < 40; i++) { // a virus scanner has new files open for a moment
		if (MoveFileExW(p_from.c_str(), p_to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
			return 1;
		}
		DWORD error = GetLastError();
		if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION) {
			return 0;
		}
		Sleep(100);
	}
	return 0;
}

int Replace(const Text& p_path, const std::string& p_text) // as a whole or not at all
{
	return Write(p_path + L".new", p_text.data(), p_text.size()) && Rename(p_path + L".new", p_path);
}

struct sEntry {
	Text m_Name;
	int m_Folder;
};

std::vector<sEntry> List(const Text& p_folder)
{
	std::vector<sEntry> out;
	WIN32_FIND_DATAW found;
	HANDLE find = FindFirstFileW((p_folder + L"\\*").c_str(), &found);
	if (find == INVALID_HANDLE_VALUE) {
		return out;
	}
	do {
		if (wcscmp(found.cFileName, L".") && wcscmp(found.cFileName, L"..")) {
			// A link to a folder counts as a file: what it leads to is not ours.
			DWORD kind = found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT);
			sEntry entry = {found.cFileName, kind == FILE_ATTRIBUTE_DIRECTORY};
			out.push_back(entry);
		}
	} while (FindNextFileW(find, &found));
	FindClose(find);
	return out;
}

void Empty(const Text& p_folder)
{
	for (const sEntry& entry : List(p_folder)) {
		Text path = p_folder + L"\\" + entry.m_Name;
		if (entry.m_Folder) {
			Empty(path);
		}
		else {
			DeleteFileW(path.c_str());
		}
	}
	RemoveDirectoryW(p_folder.c_str());
}

// A version's folder goes under another name first, so that half of one never looks like a whole one. One that is running stays.
int Remove(const Text& p_folder)
{
	if (!Exists(p_folder)) {
		return 1;
	}
	Text old = s_updates + L"\\old";
	Empty(old);
	if (!MoveFileExW(p_folder.c_str(), old.c_str(), 0)) {
		return 0;
	}
	Empty(old);
	return 1;
}

// --- Words

std::vector<std::string> Words(const std::string& p_text)
{
	std::vector<std::string> out;
	std::string word;
	for (size_t i = 0; i <= p_text.size(); i++) {
		char c = i < p_text.size() ? p_text[i] : ' ';
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
			if (!word.empty()) {
				out.push_back(word);
			}
			word.clear();
		}
		else {
			word += c;
		}
	}
	return out;
}

std::string Word(const std::string& p_text, size_t p_index)
{
	std::vector<std::string> words = Words(p_text);
	return p_index < words.size() ? words[p_index] : "";
}

int Only(const std::string& p_text, const char* p_letters, size_t p_least, size_t p_most)
{
	return p_text.size() >= p_least && p_text.size() <= p_most && p_text.find_first_not_of(p_letters) == std::string::npos;
}

const char c_digits[] = "0123456789";
const char c_hex[] = "0123456789abcdef";

// The version that lies in a folder; empty if it is not whole.
std::string Version(const Text& p_folder)
{
	std::string text;
	if (!Exists(p_folder + L"\\LEGORacers2.exe") || !Exists(p_folder + L"\\update.exe") || !Read(p_folder + L"\\BUILD", &text)) {
		return "";
	}
	std::string version = Word(text, 0);
	return Only(version, c_hex, 16, 16) ? version : "";
}

// --- Programs

std::vector<wchar_t> Environment(const std::vector<std::pair<Text, Text>>& p_more)
{
	std::vector<wchar_t> out;
	wchar_t* all = GetEnvironmentStringsW();
	for (wchar_t* at = all; *at; at += wcslen(at) + 1) {
		int ours = 0;
		for (const std::pair<Text, Text>& more : p_more) {
			ours |= !_wcsnicmp(at, more.first.c_str(), more.first.size()) && at[more.first.size()] == L'=';
		}
		if (!ours) {
			out.insert(out.end(), at, at + wcslen(at) + 1);
		}
	}
	FreeEnvironmentStringsW(all);
	for (const std::pair<Text, Text>& more : p_more) {
		Text line = more.first + L"=" + more.second;
		out.insert(out.end(), line.c_str(), line.c_str() + line.size() + 1);
	}
	out.push_back(0);
	return out;
}

// p_out: a file for what it prints, or 0. p_job: what ends it with this program, or 0.
HANDLE Start(const Text& p_program, const Text& p_arguments, const Text& p_folder, const std::vector<std::pair<Text, Text>>& p_more, HANDLE p_out,
	HANDLE p_job)
{
	Text line = L"\"" + p_program + L"\"" + (p_arguments.empty() ? L"" : L" ") + p_arguments;
	std::vector<wchar_t> command(line.c_str(), line.c_str() + line.size() + 1), environment = Environment(p_more);
	STARTUPINFOW start = {};
	start.cb = sizeof(start);
	if (p_out) {
		start.dwFlags = STARTF_USESTDHANDLES;
		start.hStdOutput = start.hStdError = p_out;
	}
	PROCESS_INFORMATION info;
	if (!CreateProcessW(p_program.c_str(), &command[0], 0, 0, p_out != 0, CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED, &environment[0], p_folder.c_str(),
			&start, &info)) {
		return 0;
	}
	if (p_job) {
		AssignProcessToJobObject(p_job, info.hProcess);
	}
	AllowSetForegroundWindow(info.dwProcessId);
	ResumeThread(info.hThread);
	CloseHandle(info.hThread);
	return info.hProcess;
}

HANDLE Job()
{
	HANDLE job = CreateJobObjectW(0, 0);
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits = {};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
	return job;
}

// ---------------------------------------------------------------- update.exe

HANDLE s_window; // the page that shows the download
std::string s_told;

void Tell(const char* p_format, ...)
{
	char line[512];
	va_list args;
	va_start(args, p_format);
	vsnprintf(line, sizeof(line), p_format, args);
	va_end(args);
	s_told += std::string(line) + "\r\n";
	Write(s_updates + L"\\update.log", s_told.data(), s_told.size());
}

__attribute__((noreturn)) void Stop(const char* p_format, ...)
{
	char line[512];
	va_list args;
	va_start(args, p_format);
	vsnprintf(line, sizeof(line), p_format, args);
	va_end(args);
	Tell("%s", line);
	if (s_window) {
		TerminateProcess(s_window, 0);
		WaitForSingleObject(s_window, 2000);
	}
	Empty(s_updates + L"\\new");
	DeleteFileW((s_updates + L"\\skip").c_str());
	ExitProcess(0); // whatever a thread is still waiting for
}

struct sFetch {
	Text m_Path;
	unsigned long long m_Most;  // more is an error
	unsigned long long m_From;  // the part before that is there already
	Text m_File;                // where it goes, or
	std::string m_Data;         // here
	volatile unsigned long long m_Got; // for who watches
	int m_Status;               // the server's answer
	DWORD m_Error;              // 0: all of it is here
};

DWORD Fetch(sFetch* p_fetch)
{
	// The proxy that is set in Windows. Without one directly: looking for one by itself (WPAD) takes seconds.
	WINHTTP_CURRENT_USER_IE_PROXY_CONFIG proxy = {};
	WinHttpGetIEProxyConfigForCurrentUser(&proxy);
	int named = proxy.lpszProxy && *proxy.lpszProxy;
	HINTERNET session = WinHttpOpen(L"lr2-plus-windows", named ? WINHTTP_ACCESS_TYPE_NAMED_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY,
		named ? proxy.lpszProxy : WINHTTP_NO_PROXY_NAME, named ? proxy.lpszProxyBypass : WINHTTP_NO_PROXY_BYPASS, 0);
	if (!session) {
		return GetLastError();
	}
	WinHttpSetTimeouts(session, 3000, 3000, 5000, c_silentTime);
	DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
	if (!WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) { // Windows 10 does not know 1.3 here
		protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
		if (!WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
			return GetLastError();
		}
	}
	HINTERNET connection = WinHttpConnect(session, c_host, INTERNET_DEFAULT_HTTPS_PORT, 0);
	HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", p_fetch->m_Path.c_str(), 0, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
										 WINHTTP_FLAG_SECURE) : 0;
	DWORD off = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION;
	if (!request || !WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off))) {
		return GetLastError();
	}
	wchar_t range[64] = L"Cache-Control: no-cache";
	if (p_fetch->m_From) {
		swprintf(range, 64, L"Range: bytes=%llu-", p_fetch->m_From);
	}
	if (!WinHttpSendRequest(request, range, (DWORD) -1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(request, 0)) {
		return GetLastError();
	}
	DWORD status = 0;
	DWORD size = sizeof(status);
	WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &status, &size, 0);
	p_fetch->m_Status = (int) status;
	unsigned long long at = 0;
	if (status == 206 && p_fetch->m_From) {
		wchar_t part[128] = L"";
		unsigned long long from = 0;
		size = sizeof(part);
		WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_RANGE, 0, part, &size, 0);
		if (swscanf(part, L"bytes %llu-", &from) != 1 || from != p_fetch->m_From) {
			return ERROR_WINHTTP_INVALID_SERVER_RESPONSE;
		}
		at = from;
	}
	else if (status != 200) {
		return ERROR_WINHTTP_INVALID_SERVER_RESPONSE;
	}
	HANDLE file = 0;
	if (!p_fetch->m_File.empty()) {
		file = CreateFileW(p_fetch->m_File.c_str(), GENERIC_WRITE, FILE_SHARE_READ, 0, at ? OPEN_EXISTING : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
		if (file == INVALID_HANDLE_VALUE) {
			return GetLastError();
		}
		SetFilePointer(file, 0, 0, FILE_END);
	}
	p_fetch->m_Got = at;
	DWORD error = 0;
	while (!error) {
		char buffer[16384];
		DWORD got = 0;
		DWORD written = 0;
		if (!WinHttpReadData(request, buffer, sizeof(buffer), &got)) {
			error = GetLastError();
			break;
		}
		if (!got) {
			break;
		}
		if (at + got > p_fetch->m_Most) {
			error = ERROR_FILE_TOO_LARGE;
			break;
		}
		if (!file) {
			p_fetch->m_Data.append(buffer, got);
		}
		else if (!WriteFile(file, buffer, got, &written, 0) || written != got) {
			error = ERROR_DISK_FULL;
			break;
		}
		at += got;
		p_fetch->m_Got = at;
	}
	if (file) {
		CloseHandle(file); // else nobody can delete it
	}
	return error;
}

DWORD WINAPI FetchThread(void* p_fetch)
{
	((sFetch*) p_fetch)->m_Error = Fetch((sFetch*) p_fetch);
	return 0;
}

std::string Sum(const std::string& p_data)
{
	unsigned char sum[32];
	BCRYPT_ALG_HANDLE algorithm = 0;
	if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, 0, 0) ||
		BCryptHash(algorithm, 0, 0, (PUCHAR) p_data.data(), (ULONG) p_data.size(), sum, sizeof(sum))) {
		return "";
	}
	std::string out;
	for (int i = 0; i < 32; i++) {
		out += c_hex[sum[i] >> 4];
		out += c_hex[sum[i] & 15];
	}
	return out;
}

unsigned int Number(const std::string& p_data, size_t p_at, int p_bytes)
{
	unsigned int out = 0;
	for (int i = p_bytes - 1; i >= 0; i--) {
		out = out << 8 | (unsigned char) (p_at + i < p_data.size() ? p_data[p_at + i] : 0);
	}
	return out;
}

// The part of a package that is the program, into a folder that is made here. 0: it is damaged, or cannot be written.
int Unpack(const std::string& p_zip, const Text& p_folder)
{
	size_t end = p_zip.rfind("PK\5\6"); // the zip's table of contents
	if (end == std::string::npos || !CreateDirectoryW(p_folder.c_str(), 0)) {
		return 0;
	}
	unsigned int files = Number(p_zip, end + 10, 2);
	size_t at = Number(p_zip, end + 16, 4);
	size_t all = 0;
	int count = 0;
	std::vector<sInflate> inflate(1);
	for (unsigned int i = 0; i < files; i++) {
		if (at + 46 > p_zip.size() || p_zip.compare(at, 4, "PK\1\2")) {
			return 0;
		}
		unsigned int kind = Number(p_zip, at + 10, 2), packed = Number(p_zip, at + 20, 4), size = Number(p_zip, at + 24, 4), length = Number(p_zip, at + 28, 2);
		size_t local = Number(p_zip, at + 42, 4);
		std::string name = p_zip.substr(at + 46, length);
		at += 46 + length + Number(p_zip, at + 30, 2) + Number(p_zip, at + 32, 2);
		if (name.compare(0, sizeof(c_inside) - 1, c_inside) || name.back() == '/') {
			continue;
		}
		name.erase(0, sizeof(c_inside) - 1);
		size_t slash = name.find('/');
		if (!Only(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-/", 1, 80) || name.find("..") != std::string::npos ||
			(slash != std::string::npos && (!slash || name.find('/', slash + 1) != std::string::npos))) {
			return 0;
		}
		size_t data = local + 30 + Number(p_zip, local + 26, 2) + Number(p_zip, local + 28, 2);
		all += size;
		if (p_zip.compare(local, 4, "PK\3\4") || data + packed > p_zip.size() || all > 64000000 || (kind != 0 && kind != 8) || (!kind && packed != size)) {
			return 0;
		}
		std::vector<Byte> out(size + 1);
		if (kind) {
			if (Inflate(&inflate[0], (const Byte*) p_zip.data() + data, packed, &out[0], size) != (int) size) {
				return 0;
			}
		}
		else {
			memcpy(&out[0], p_zip.data() + data, size);
		}
		if (slash != std::string::npos) {
			CreateDirectoryW((p_folder + L"\\" + Wide(name.substr(0, slash))).c_str(), 0);
			name[slash] = '\\';
		}
		if (!Write(p_folder + L"\\" + Wide(name), &out[0], size)) {
			return 0;
		}
		count++;
	}
	return count;
}

__attribute__((noreturn)) void Take(const std::string& p_version)
{
	Replace(s_updates + L"\\next", p_version);
	Stop("version %s is next", p_version.c_str());
}

int Late(const Text& p_file, const std::string& p_version) // less than two hours ago
{
	std::string text;
	WIN32_FILE_ATTRIBUTE_DATA data;
	FILETIME now;
	if (!Read(p_file, &text) || Word(text, 0) != p_version || !GetFileAttributesExW(p_file.c_str(), GetFileExInfoStandard, &data)) {
		return 0;
	}
	GetSystemTimeAsFileTime(&now);
	ULARGE_INTEGER a = {{now.dwLowDateTime, now.dwHighDateTime}}, b = {{data.ftLastWriteTime.dwLowDateTime, data.ftLastWriteTime.dwHighDateTime}};
	return a.QuadPart - b.QuadPart < 7200ULL * 10000000; // a clock that was put back: not late
}

// -> 0: all is here
DWORD Download(const Text& p_file, const std::string& p_version, unsigned long long p_size, unsigned long long p_have, int* p_status)
{
	static sFetch s_fetch;
	s_fetch = sFetch();
	s_fetch.m_Path = L"/windows/lr2-plus-windows." + Wide(p_version) + L".zip";
	s_fetch.m_Most = p_size;
	s_fetch.m_From = s_fetch.m_Got = p_have;
	s_fetch.m_File = p_file;
	HANDLE thread = CreateThread(0, 0, FetchThread, &s_fetch, 0, 0);
	ULONGLONG begin = GetTickCount64();
	ULONGLONG checked = begin;
	unsigned long long before = p_have;
	while (WaitForSingleObject(thread, 50) == WAIT_TIMEOUT) {
		ULONGLONG now = GetTickCount64();
		if (Exists(s_updates + L"\\skip")) {
			Stop("the player did not want to wait");
		}
		if (now - begin > c_loadTime) {
			return ERROR_WINHTTP_TIMEOUT;
		}
		if (now - checked > c_silentTime) {
			if (s_fetch.m_Got - before < 30000) {
				return ERROR_WINHTTP_TIMEOUT;
			}
			checked = now;
			before = s_fetch.m_Got;
		}
	}
	*p_status = s_fetch.m_Status;
	return s_fetch.m_Error;
}

void Update(const Text& p_here, const std::string& p_mine, const std::string& p_bad)
{
	Text made = s_updates + L"\\new";
	Text skip = s_updates + L"\\skip";
	Empty(made);
	Empty(s_updates + L"\\old");
	DeleteFileW(skip.c_str());

	static sFetch s_list;
	s_list.m_Path = L"/windows/latest.txt";
	s_list.m_Most = 4096;
	if (WaitForSingleObject(CreateThread(0, 0, FetchThread, &s_list, 0, 0), c_listTime) == WAIT_TIMEOUT) {
		Stop("no answer from the site in time");
	}
	if (s_list.m_Error) {
		Stop("no answer from the site (%lu, %d)", s_list.m_Error, s_list.m_Status);
	}
	std::string format, version, sum, time, size;
	for (size_t at = 0; at < s_list.m_Data.size();) {
		size_t end = s_list.m_Data.find('\n', at);
		end = end == std::string::npos ? s_list.m_Data.size() : end;
		std::string line = s_list.m_Data.substr(at, end - at), key = Word(line, 0), value = Word(line, 1);
		at = end + 1;
		(key == "lr2-plus-windows" ? format : key == "version" ? version : key == "sha256" ? sum : key == "time" ? time : key == "size" ? size : line) = value;
	}
	if (format != "1" || !Only(version, c_hex, 16, 16) || !Only(sum, c_hex, 64, 64) || !Only(time, c_digits, 1, 12) || !Only(size, c_digits, 5, 8)) {
		Stop("the site's list is not one for this program");
	}
	if (version == p_mine) {
		Stop("this is the newest version");
	}
	if (version == p_bad) {
		Stop("%s did not run here before: waiting for another", version.c_str());
	}
	std::string build;
	Read(p_here + L"\\BUILD", &build);
	if (Word(build, 2) == "own" && _strtoui64(Word(build, 1).c_str(), 0, 10) > _strtoui64(time.c_str(), 0, 10)) {
		Stop("this version was made by hand and is newer than the site's");
	}
	Text folder = s_updates + L"\\" + Wide(version);
	if (Version(s_install + L"\\program") == version || Version(folder) == version) { // the one before, when the site has gone back
		Take(version);
	}
	Text late = s_updates + L"\\late";
	if (Late(late, version)) {
		Stop("version %s took too long to load less than two hours ago", version.c_str());
	}

	// The download goes on where an earlier one stopped, if the site can do that; else it begins again.
	Text name = Wide(version) + L".zip";
	Text file = s_updates + L"\\" + name;
	for (const sEntry& entry : List(s_updates)) {
		size_t length = entry.m_Name.size();
		if (length > 4 && !_wcsicmp(entry.m_Name.c_str() + length - 4, L".zip") && entry.m_Name != name) {
			DeleteFileW((s_updates + L"\\" + entry.m_Name).c_str());
		}
	}
	unsigned long long wanted = _strtoui64(size.c_str(), 0, 10);
	WIN32_FILE_ATTRIBUTE_DATA part;
	unsigned long long have = GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &part) ? (unsigned long long) part.nFileSizeHigh << 32 | part.nFileSizeLow : 0;
	if (have > wanted) {
		DeleteFileW(file.c_str());
		have = 0;
	}
	s_window = Start(p_here + L"\\LEGORacers2.exe", L"/updating", p_here,
		{{L"LR2_UPDATE_FILE", file}, {L"LR2_UPDATE_SIZE", Wide(size)}, {L"LR2_UPDATE_SKIP", skip}}, 0, 0);
	if (have < wanted) {
		int status = 0;
		DWORD error = Download(file, version, wanted, have, &status);
		if (error && have && status == 416) { // it cannot go on in the middle
			error = Download(file, version, wanted, 0, &status);
		}
		if (error == ERROR_DISK_FULL) {
			DeleteFileW(file.c_str()); // leave no more behind
		}
		if (error == ERROR_WINHTTP_TIMEOUT) {
			Write(late, version.data(), version.size());
		}
		if (error) {
			Stop("the download failed (%lu, %d)", error, status);
		}
	}
	std::string zip;
	if (!Read(file, &zip, wanted) || zip.size() != wanted) {
		Stop("the download broke off"); // the rest comes at the next start
	}
	if (Sum(zip) != sum) {
		DeleteFileW(file.c_str());
		Stop("the download is damaged");
	}
	if (!Unpack(zip, made)) {
		DeleteFileW(file.c_str());
		Stop("it cannot be unpacked");
	}
	if (Version(made) != version) {
		DeleteFileW(file.c_str());
		Stop("the package is not what the list says");
	}
	if (!Remove(folder) || !Rename(made, folder)) {
		Stop("it cannot be put in its place (%lu)", GetLastError());
	}
	DeleteFileW(file.c_str());
	DeleteFileW(late.c_str());
	Take(version);
}

// ---------------------------------------------------------------- LEGO Racers 2 Plus.exe

// updates\state, one line, replaced as a whole: the version put here by hand, the one to play, the last good one before it, how often the
// one to play was started without a sign that it runs ("ok": it does), and one that did not run.
std::string s_base, s_current, s_previous, s_tries = "ok", s_bad = "-";

// Where a version is: one that came as an update, or the one that was put here by hand. Empty: nowhere.
Text Folder(const std::string& p_version)
{
	if (p_version == s_base) {
		return s_base == "-" ? Text() : s_install + L"\\program";
	}
	Text folder = s_updates + L"\\" + Wide(p_version);
	return Only(p_version, c_hex, 16, 16) && Version(folder) == p_version ? folder : Text();
}

int Save()
{
	return Exists(s_updates) && Replace(s_updates + L"\\state", s_base + " " + s_current + " " + s_previous + " " + s_tries + " " + s_bad + "\r\n");
}

void GoBack()
{
	s_bad = s_current;
	if (Folder(s_previous).empty()) {
		s_previous = s_base;
	}
	s_current = s_previous;
	s_previous = s_base;
	s_tries = "ok";
	Save();
}

void LookForUpdate(const Text& p_folder)
{
	CreateDirectoryW(s_updates.c_str(), 0);
	if (Exists(s_updates + L"\\off")) {
		DeleteFileW((s_updates + L"\\update.log").c_str());
		return;
	}
	// Another one that is at it has this open: then the game starts as it is.
	HANDLE lock = CreateFileW((s_updates + L"\\lock").c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, 0);
	if (lock == INVALID_HANDLE_VALUE) {
		return;
	}
	Text next = s_updates + L"\\next";
	std::string version;
	DeleteFileW(next.c_str());
	// Whatever happens in there, the game starts: at the latest after this time.
	HANDLE job = Job();
	HANDLE process = Start(p_folder + L"\\update.exe", L"/update " + Wide(s_current + " " + s_bad), p_folder, {{L"LR2_INSTALL", s_install}}, 0, job);
	if (process) {
		WaitForSingleObject(process, c_updateTime);
		CloseHandle(process);
	}
	TerminateJobObject(job, 0);
	CloseHandle(job);
	if (Read(next, &version)) {
		version = Word(version, 0);
	}
	DeleteFileW(next.c_str());
	if (!version.empty() && version != s_current && !Folder(version).empty()) {
		if (s_tries == "ok") {
			s_previous = s_current;
		}
		s_current = version;
		s_tries = version == s_base ? "ok" : "0";
		DeleteFileW((s_updates + L"\\started").c_str()); // that was the other one's
		if (Save()) {
			for (const sEntry& entry : List(s_updates)) { // only this one and the one before are kept
				std::string name = Narrow(entry.m_Name);
				if (entry.m_Folder && name != s_current && name != s_previous) {
					Remove(s_updates + L"\\" + entry.m_Name);
				}
			}
		}
	}
	CloseHandle(lock);
}

// Where the log goes; %LOCALAPPDATA% if this folder cannot be written to.
Text s_log;

std::string Head(const Text& p_folder, const Text& p_arguments)
{
	std::string text, out;
	char line[256];
	SYSTEMTIME now;
	GetLocalTime(&now);
	snprintf(line, sizeof(line), "%04d-%02d-%02d %02d:%02d:%02d\r\n", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
	out = line;
	Read(p_folder + L"\\VERSION", &text);
	out += text;
	typedef LONG(WINAPI * fVersion)(OSVERSIONINFOW*);
	fVersion get = (fVersion) (void*) GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
	OSVERSIONINFOW system = {};
	system.dwOSVersionInfoSize = sizeof(system);
	if (get && !get(&system)) {
		snprintf(line, sizeof(line), "system: Windows %lu.%lu.%lu\r\n", system.dwMajorVersion, system.dwMinorVersion, system.dwBuildNumber);
		out += line;
	}
	out += "arguments: " + Narrow(p_arguments) + "\r\n";
	if (Read(s_updates + L"\\update.log", &text)) {
		for (size_t at = 0, end; (end = text.find('\n', at)) != std::string::npos; at = end + 1) {
			out += "update: " + text.substr(at, end + 1 - at);
		}
	}
	if (Read(s_updates + L"\\state", &text)) {
		out += "versions: " + text;
	}
	return out;
}

int Stopped(DWORD p_code) // from outside: Task Manager and Steam (1), the console, the end of the session
{
	return p_code == 1 || p_code == STATUS_CONTROL_C_EXIT || p_code == (DWORD) DBG_TERMINATE_PROCESS || p_code == (DWORD) DBG_CONTROL_C;
}

DWORD Play(const Text& p_arguments)
{
	Text started = s_updates + L"\\started";
	Text folder = Folder(s_current);
	DeleteFileW(started.c_str());
	if (s_tries != "ok") { // before it: it may take the whole machine with it
		s_tries = std::to_string(atoi(s_tries.c_str()) + 1);
		Save();
	}
	std::string head = Head(folder, p_arguments);
	SECURITY_ATTRIBUTES inherit = {sizeof(inherit), 0, TRUE};
	HANDLE log = CreateFileW(s_log.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
	DWORD written;
	if (log != INVALID_HANDLE_VALUE) {
		WriteFile(log, head.data(), (DWORD) head.size(), &written, 0);
	}
	DWORD code = c_noProgram;
	HANDLE process = Start(folder + L"\\LEGORacers2.exe", p_arguments, s_install,
		{{L"LR2_INSTALL", s_install}, {L"LR2_STARTED", started}, {L"LR2_GFX_LOG", s_log}}, log == INVALID_HANDLE_VALUE ? 0 : log, 0);
	if (process) {
		WaitForSingleObject(process, INFINITE);
		GetExitCodeProcess(process, &code);
		CloseHandle(process);
	}
	if (log != INVALID_HANDLE_VALUE) {
		char line[64];
		snprintf(line, sizeof(line), "exit 0x%lx\r\n", code);
		WriteFile(log, line, (DWORD) strlen(line), &written, 0);
		CloseHandle(log);
	}
	if (s_tries != "ok") {
		if (Exists(started)) {
			s_tries = "ok";
		}
		else if (!code) {
			s_tries = "0"; // left at once: that says nothing
		}
		Save();
	}
	return code;
}

void Say(const Text& p_text)
{
	wchar_t quiet[4];
	if (!GetEnvironmentVariableW(L"LR2_QUIET", quiet, 4)) { // tools/update_windows_test.py
		MessageBoxW(0, p_text.c_str(), c_title, MB_ICONERROR | MB_OK | MB_SETFOREGROUND);
	}
}

DWORD Main(const Text& p_arguments)
{
	s_base = Version(s_install + L"\\program");
	if (s_base.empty()) {
		s_base = "-";
	}
	s_current = s_previous = s_base;
	std::string text;
	if (Read(s_updates + L"\\state", &text)) {
		std::vector<std::string> words = Words(text);
		if (words.size() == 5 && words[0] == s_base) { // else a newer package was put here by hand
			s_current = words[1];
			if (Folder(s_current).empty()) { // files are missing
				s_current = s_base;
			}
			else {
				s_previous = words[2], s_tries = words[3], s_bad = words[4];
			}
		}
	}
	if (Exists(s_updates + L"\\started")) {
		s_tries = "ok";
	}
	if (s_tries != "ok" && s_tries != "0" && s_tries != "1") { // it was started twice, and stopped from outside before it had come up
		GoBack();
	}
	if (Folder(s_current).empty()) {
		Say(L"The folder \"program\" is missing beside this program, or something in it.\n\nIf you opened the zip file and started this from in there: "
			L"extract all of it first (right click on the zip file > Extract All), then start it from the new folder.");
		return 2;
	}
	s_log = s_install + L"\\lr2.log";
	if (!Exists(s_log) ? !Write(s_log, "", 0) : 0) {
		wchar_t local[MAX_PATH] = L"";
		GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH);
		s_log = Text(local) + L"\\lr2.log";
	}
	LookForUpdate(Folder(s_current));
	DWORD code = Play(p_arguments);
	if (code && !Stopped(code) && s_tries != "ok") {
		std::string made = s_current;
		GoBack();
		code = Play(p_arguments);
		if (code && !Exists(s_updates + L"\\started")) { // neither runs: not the new version's fault
			s_previous = s_current;
			s_current = made;
			s_tries = "0";
			s_bad = "-";
			Save();
		}
	}
	if (code == c_noProgram) {
		Say(L"Windows did not let the game start. A virus scanner may have taken LEGORacers2.exe away, or Smart App Control may be blocking it.\n\n"
			L"More is on https://goldenbrick.racing under Download.");
	}
	else if (code && !Stopped(code)) {
		wchar_t number[16];
		swprintf(number, 16, L"0x%lx", code);
		Say(Text(L"LEGO Racers 2 ended with an error (") + number + L").\n\nDetails are in " + s_log);
	}
	return code;
}
} // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	SetErrorMode(SEM_FAILCRITICALERRORS); // no box from Windows about a version that lacks something: it goes back. The game inherits this.
	wchar_t program[4096];
	GetModuleFileNameW(0, program, 4096);
	Text here = program;
	here.erase(here.rfind(L'\\'));

	const wchar_t* line = GetCommandLineW(); // what comes after the program, as it is
	int quoted = 0;
	for (; *line && (quoted || (*line != L' ' && *line != L'\t')); line++) {
		quoted ^= *line == L'"';
	}
	line += wcsspn(line, L" \t");

	wchar_t install[4096] = L"";
	std::vector<std::string> words = Words(Narrow(line));
	if (words.size() == 3 && words[0] == "/update" && GetEnvironmentVariableW(L"LR2_INSTALL", install, 4096)) {
		s_install = install;
		s_updates = s_install + L"\\updates";
		Update(here, words[1], words[2]);
		return 0;
	}
	s_install = here;
	s_updates = s_install + L"\\updates";
	return (int) Main(line);
}
