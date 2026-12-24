// For tools/update_windows_test.py: stands in for LEGORacers2.exe, writes down what was started, then does what the file "does" beside it
// says. "trust FILE" puts a certificate among those that this (Wine) user trusts.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>

#include <stdio.h>
#include <string>

typedef std::wstring Text;

static Text Get(const wchar_t* p_name)
{
	wchar_t out[4096] = L"";
	GetEnvironmentVariableW(p_name, out, 4096);
	return out;
}

static std::string Read(const Text& p_path)
{
	char out[8192];
	DWORD got = 0;
	HANDLE file = CreateFileW(p_path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
	if (file != INVALID_HANDLE_VALUE) {
		ReadFile(file, out, sizeof(out), &got, 0);
		CloseHandle(file);
	}
	return std::string(out, got);
}

static void Write(const Text& p_path, const std::string& p_text)
{
	DWORD done;
	HANDLE file = CreateFileW(p_path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_ALWAYS, 0, 0);
	WriteFile(file, p_text.data(), (DWORD) p_text.size(), &done, 0);
	CloseHandle(file);
}

static std::string Narrow(const Text& p_text)
{
	char out[8192] = "";
	WideCharToMultiByte(CP_UTF8, 0, p_text.c_str(), -1, out, sizeof(out), 0, 0);
	return out;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	Text line = GetCommandLineW();
	size_t trust = line.find(L"trust ");
	if (trust != Text::npos) {
		std::string data = Read(line.substr(trust + 6));
		HCERTSTORE store = CertOpenSystemStoreW(0, L"ROOT");
		return CertAddEncodedCertificateToStore(store, X509_ASN_ENCODING, (const BYTE*) data.data(), (DWORD) data.size(), CERT_STORE_ADD_ALWAYS, 0) &&
			CertCloseStore(store, 0) ? 0 : 1;
	}
	wchar_t program[4096];
	GetModuleFileNameW(0, program, 4096);
	Text here = program;
	here.erase(here.rfind(L'\\') + 1);
	std::string version = Read(here + L"BUILD").substr(0, 16);
	int window = line.find(L"/updating") != Text::npos;
	Write(Get(L"TEST_LOG"), (window ? "window " : "play ") + version + " [" + Narrow(Get(L"LR2_INSTALL")) + "] " + Narrow(line.substr(line.find(L'"', 1) + 1)) + "\n");
	if (window) {
		Text skip = Get(L"TEST_SKIP");
		Sleep(skip.empty() ? 100000 : 1000);
		Write(Get(L"LR2_UPDATE_SKIP"), "");
		return 0;
	}
	if (!Get(L"TEST_ALL_FAIL").empty()) {
		return 3;
	}
	std::string does = Read(here + L"does");
	if (does.find("good") != std::string::npos) {
		Write(Get(L"LR2_STARTED"), "");
	}
	if (does.find("crash") != std::string::npos) {
		*(volatile int*) 0 = 1;
	}
	if (does.find("hang") != std::string::npos) {
		Sleep(100000);
	}
	return does.find("fail") != std::string::npos ? 3 : 0;
}
