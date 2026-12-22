// The calls of port/web/include: what is left of Windows outside platform/, for the browser, and for Linux (port/linux).
#include "platform/Platform.h"
#include "platform/PlatformWin32.h"

#include <windows.h>

#include <dsound.h>

// The GUIDs of dxguid.lib that SoundSDL.cpp and the sound code compare and pass.
const GUID IID_IDirectSound3DBuffer = {0x279afa86, 0x4981, 0x11ce, {0xa5, 0x21, 0, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
const GUID IID_IDirectSound3DListener = {0x279afa84, 0x4981, 0x11ce, {0xa5, 0x21, 0, 0x20, 0xaf, 0x0b, 0xe5, 0x60}};
const GUID IID_IDirectSoundNotify = {0xb0210783, 0x89cd, 0x11d0, {0xaf, 0x08, 0, 0xa0, 0xc9, 0x25, 0xcd, 0x16}};
const GUID DS3DALG_NO_VIRTUALIZATION = {0xc241333f, 0x1c1b, 0x11d2, {0x94, 0xf5, 0, 0xc0, 0x4f, 0xc2, 0x8a, 0xca}};

#ifdef __EMSCRIPTEN__ // Linux: port/linux/linux_compat.cpp
// --- The game's C runtime random numbers (when an intermittent sound plays, the corkscrew's trail) are Microsoft's, from
// seed 1: the original's and the Windows builds'. In place of Emscripten's generator, another sequence.
static unsigned int s_randSeed = 1;

extern "C" void srand(unsigned int p_seed)
{
	s_randSeed = p_seed;
}

extern "C" int rand()
{
	s_randSeed = s_randSeed * 214013 + 2531011;
	return (s_randSeed >> 16) & 0x7fff;
}

// --- Events. There are no threads: a set event runs its callback from the frame (gfx/Select.cpp).
namespace
{
struct sEventObject {
	int m_Used, m_Set;
	void (*m_Callback)(void*);
	void* m_User;
};
sEventObject s_events[64];
} // namespace

HANDLE CreateEvent(void*, BOOL, BOOL p_initialState, const char*)
{
	for (int i = 0; i < 64; i++) {
		if (!s_events[i].m_Used) {
			s_events[i].m_Used = 1;
			s_events[i].m_Set = p_initialState;
			s_events[i].m_Callback = 0;
			return &s_events[i];
		}
	}
	return 0;
}

BOOL SetEvent(HANDLE p_event)
{
	if (p_event) {
		((sEventObject*) p_event)->m_Set = 1;
	}
	return p_event != 0;
}

BOOL CloseHandle(HANDLE p_handle)
{
	if (p_handle) {
		((sEventObject*) p_handle)->m_Used = 0;
	}
	return p_handle != 0;
}

void WebOnEvent(HANDLE p_event, void (*p_callback)(void*), void* p_user)
{
	if (p_event) {
		((sEventObject*) p_event)->m_Callback = p_callback;
		((sEventObject*) p_event)->m_User = p_user;
	}
}

void WebPumpEvents()
{
	for (int i = 0; i < 64; i++) {
		sEventObject& e = s_events[i];
		if (e.m_Used && e.m_Set && e.m_Callback) {
			e.m_Set = 0;
			e.m_Callback(e.m_User);
		}
	}
}

#endif

// platform/PlatformWin32.h: what the game still asks for by handle. The window stands for itself.
namespace Platform
{
void* NativeWindow() { return SdlWindow(); }
void* NativeInstance() { return 0; }
} // namespace Platform

// --- The browser: the window is the canvas. Linux: a pixel of the picture is all the game asks about. The picture and its "screen" are the same.
int GetSystemMetrics(int p_index)
{
	int width, height;
	Platform::GetWindowSize(&width, &height);
	return p_index == SM_CXSCREEN ? width : height;
}

BOOL GetWindowRect(HWND, RECT* p_rect)
{
	int width, height;
	Platform::GetWindowSize(&width, &height);
	p_rect->left = p_rect->top = 0;
	p_rect->right = width;
	p_rect->bottom = height;
	return TRUE;
}

BOOL GetClientRect(HWND p_window, RECT* p_rect) { return GetWindowRect(p_window, p_rect); }

void GlobalMemoryStatus(MEMORYSTATUS* p_status)
{
	memset(p_status, 0, sizeof(*p_status));
	p_status->dwLength = sizeof(*p_status);
	p_status->dwTotalPhys = p_status->dwAvailPhys = p_status->dwTotalVirtual = p_status->dwAvailVirtual = 0x7fffffff;
}

// --- Only CD music converts (it never runs): ASCII.
int MultiByteToWideChar(UINT, DWORD, LPCSTR p_from, int p_fromLength, LPWSTR p_to, int p_toLength)
{
	int length = p_fromLength < 0 ? (int) strlen(p_from) + 1 : p_fromLength;
	for (int i = 0; i < length && i < p_toLength; i++) {
		p_to[i] = (unsigned char) p_from[i];
	}
	return length;
}

int WideCharToMultiByte(UINT, DWORD, LPCWSTR p_from, int p_fromLength, LPSTR p_to, int p_toLength, LPCSTR, BOOL*)
{
	int length = p_fromLength;
	if (length < 0) {
		for (length = 1; p_from[length - 1]; length++) {
		}
	}
	for (int i = 0; i < length && i < p_toLength; i++) {
		p_to[i] = p_from[i] < 256 ? (char) p_from[i] : '?';
	}
	return length;
}
