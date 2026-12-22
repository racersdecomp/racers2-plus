// The browser and the Linux build's stand-in for <windows.h>: the Windows types the game's sources still name, at their 32-bit Windows
// sizes, and the few calls left outside platform/ (port/web/web_compat.cpp). Not a Windows emulation: add only what a
// unit needs. Never on the include path of a Windows build.
#ifndef WEB_WINDOWS_H
#define WEB_WINDOWS_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef unsigned char BYTE, UCHAR, BOOLEAN;
typedef unsigned short WORD, USHORT;
typedef short SHORT;
typedef char CHAR;
#ifdef __LP64__ // Linux: long is 64 bits
typedef unsigned int DWORD, ULONG;
typedef int LONG, HRESULT;
#else
typedef unsigned long DWORD, ULONG;
typedef long LONG, HRESULT;
#endif
typedef int BOOL, INT;
typedef unsigned int UINT;
typedef float FLOAT;
typedef long long LONGLONG;
typedef unsigned long long ULONGLONG;
typedef uintptr_t UINT_PTR, ULONG_PTR, DWORD_PTR, WPARAM;
typedef intptr_t INT_PTR, LONG_PTR, LPARAM, LRESULT;
typedef void VOID, *LPVOID, *PVOID, *HANDLE, *HWND, *HINSTANCE, *HMODULE, *HDC, *HKEY, *HGLOBAL;
typedef const void* LPCVOID;
typedef BYTE *PBYTE, *LPBYTE;
typedef DWORD *PDWORD, *LPDWORD;
typedef LONG *PLONG, *LPLONG;
typedef WORD* LPWORD;
typedef char *LPSTR, *PSTR;
typedef const char *LPCSTR, *PCSTR;
typedef wchar_t WCHAR, *LPWSTR, *PWSTR; // 16 bits: the build has -fshort-wchar
typedef const wchar_t *LPCWSTR, *PCWSTR;

#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#define WINAPI __stdcall
#define CALLBACK __stdcall
#define APIENTRY __stdcall
#define MAX_PATH 260

#define S_OK ((HRESULT) 0)
#define S_FALSE ((HRESULT) 1)
#define E_NOTIMPL ((HRESULT) 0x80004001L)
#define E_NOINTERFACE ((HRESULT) 0x80004002L)
#define E_FAIL ((HRESULT) 0x80004005L)
#define E_OUTOFMEMORY ((HRESULT) 0x8007000EL)
#define E_INVALIDARG ((HRESULT) 0x80070057L)
#define SUCCEEDED(hr) ((HRESULT) (hr) >= 0)
#define FAILED(hr) ((HRESULT) (hr) < 0)

typedef struct tagRECT {
	LONG left, top, right, bottom;
} RECT, *LPRECT;
typedef struct tagPOINT {
	LONG x, y;
} POINT, *LPPOINT;

// --- COM, as far as the sound code's interfaces need it
struct GUID {
	DWORD Data1;
	WORD Data2, Data3;
	BYTE Data4[8];
};
typedef GUID IID, CLSID, *LPGUID;
typedef const GUID* LPCGUID;
typedef const GUID& REFIID;
typedef const GUID& REFGUID;
inline int IsEqualGUID(REFGUID a, REFGUID b) { return !memcmp(&a, &b, sizeof(GUID)); }

#define STDMETHOD(m) virtual HRESULT WINAPI m
#define STDMETHOD_(type, m) virtual type WINAPI m
#define PURE = 0

struct IUnknown {
	STDMETHOD(QueryInterface)(REFIID p_iid, void** p_out) PURE;
	STDMETHOD_(ULONG, AddRef)() PURE;
	STDMETHOD_(ULONG, Release)() PURE;
};
typedef IUnknown* LPUNKNOWN;

#define MAKEFOURCC(a, b, c, d) \
	((DWORD) (BYTE) (a) | ((DWORD) (BYTE) (b) << 8) | ((DWORD) (BYTE) (c) << 16) | ((DWORD) (BYTE) (d) << 24))
#define LOWORD(v) ((WORD) ((DWORD_PTR) (v) & 0xffff))
#define HIWORD(v) ((WORD) (((DWORD_PTR) (v) >> 16) & 0xffff))

// --- The calls left outside platform/ (port/web/web_compat.cpp)
typedef struct _MEMORYSTATUS {
	DWORD dwLength, dwMemoryLoad;
	size_t dwTotalPhys, dwAvailPhys, dwTotalPageFile, dwAvailPageFile, dwTotalVirtual, dwAvailVirtual;
} MEMORYSTATUS;
void GlobalMemoryStatus(MEMORYSTATUS* p_status);

typedef struct _OVERLAPPED {
	ULONG_PTR Internal, InternalHigh;
	DWORD Offset, OffsetHigh;
	HANDLE hEvent;
} OVERLAPPED;

typedef struct _EXCEPTION_POINTERS {
	void *ExceptionRecord, *ContextRecord;
} EXCEPTION_POINTERS;
#define EXCEPTION_EXECUTE_HANDLER 1
typedef LONG(WINAPI* LPTOP_LEVEL_EXCEPTION_FILTER)(EXCEPTION_POINTERS*);
inline LPTOP_LEVEL_EXCEPTION_FILTER SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER) { return 0; }
inline HRESULT CoInitializeEx(void*, DWORD) { return S_OK; }
inline void CoUninitialize() {}

inline LONG InterlockedExchange(volatile LONG* p, LONG v)
{
	return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST);
}
inline LONG InterlockedIncrement(volatile LONG* p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
inline LONG InterlockedDecrement(volatile LONG* p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }

#define CP_ACP 0
int MultiByteToWideChar(UINT p_page, DWORD p_flags, LPCSTR p_from, int p_fromLength, LPWSTR p_to, int p_toLength);
int WideCharToMultiByte(UINT p_page, DWORD p_flags, LPCWSTR p_from, int p_fromLength, LPSTR p_to, int p_toLength,
	LPCSTR p_default, BOOL* p_usedDefault);
inline BOOL GetKeyboardLayoutNameA(LPSTR) { return FALSE; }

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
int GetSystemMetrics(int p_index);
BOOL GetWindowRect(HWND p_window, RECT* p_rect);
BOOL GetClientRect(HWND p_window, RECT* p_rect);

// --- The screen shot's file
#pragma pack(push, 2)
typedef struct tagBITMAPFILEHEADER {
	WORD bfType;
	DWORD bfSize;
	WORD bfReserved1, bfReserved2;
	DWORD bfOffBits;
} BITMAPFILEHEADER;
#pragma pack(pop)
typedef struct tagBITMAPINFOHEADER {
	DWORD biSize;
	LONG biWidth, biHeight;
	WORD biPlanes, biBitCount;
	DWORD biCompression, biSizeImage;
	LONG biXPelsPerMeter, biYPelsPerMeter;
	DWORD biClrUsed, biClrImportant;
} BITMAPINFOHEADER;

// --- Events and the music stream's thread (a browser has no threads: WebOnEvent; see Wav Stream.cpp)
#define INFINITE 0xffffffffu
#define WAIT_OBJECT_0 0
HANDLE CreateEvent(void* p_attributes, BOOL p_manualReset, BOOL p_initialState, const char* p_name);
BOOL SetEvent(HANDLE p_event);
BOOL CloseHandle(HANDLE p_handle);
#define CreateEventA CreateEvent
#ifdef __EMSCRIPTEN__
// p_callback(p_user) runs at the next WebPumpEvents() after the event was set.
void WebOnEvent(HANDLE p_event, void (*p_callback)(void*), void* p_user);
void WebPumpEvents();
#else // port/linux/linux_compat.cpp: events reset themselves, waits are for ever, a handle is an event or a thread
#define WAIT_TIMEOUT 258
#define THREAD_PRIORITY_HIGHEST 2
HANDLE CreateThread(void* p_attributes, size_t p_stack, DWORD(WINAPI* p_proc)(void*), void* p_param, DWORD p_flags, DWORD* p_id);
BOOL SetThreadPriority(HANDLE p_thread, int p_priority);
DWORD WaitForSingleObject(HANDLE p_handle, DWORD p_ms);
#endif

// --- The /options dialog (Load World.cpp, left out here) keeps its check states in a global
#define BST_UNCHECKED 0
#define BST_CHECKED 1

#endif
