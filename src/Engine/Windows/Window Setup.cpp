#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Windows/Window Setup.h"

#include "Engine/Core/maths.h"
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Game Code/Load World.h"
#include "platform/Platform.h"
#include "platform/PlatformWin32.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// Compilation unit 0x4b4670 - 0x4b4ef0. 0x4b4670 (jmp thunk) / 0x4b4680: compiler-generated
// maths.h 2 pi initialiser (not annotated).

// PORT: the platform layer opens the window. Gone with the original's own code: the window class (0x4b4750), the editor's
// view window and accelerators, and FitWindowToChildren (0x4b4de0), which shrank the window to the picture's size
// *including* the frame, so that the picture was 630 x 447. Now the picture has the size asked for.

// FUNCTION: LEGORACERS2 0x4b4690
int SetWinMainArgs(char* p_cmdLine)
{
	g_appState.m_HInstance = (HINSTANCE) Platform::NativeInstance();
	g_appState.m_pCmdLine = p_cmdLine;
	StrToLower(p_cmdLine); // PORT: strlwr
	return 1;
}

// FUNCTION: LEGORACERS2 0x4b46c0
int CreateMainWindow()
{
	int x = 0;
	int y = 0;
	if (HasCommandLineSwitch("/windowx")) {
		x = GetCommandLineSwitchInt("/windowx");
	}
	if (HasCommandLineSwitch("/windowy")) {
		y = GetCommandLineSwitchInt("/windowy");
	}

	if (!Platform::OpenWindow(
			g_appState.m_Title,
			x,
			y,
			gpDisplayChars->m_Width,
			gpDisplayChars->m_Height,
			gpDisplayChars->m_Fullscreen
		)) {
		return 0;
	}

	// For Direct3D, DirectInput, DirectSound and the screen shots.
	g_appState.m_Hwnd = (HWND) Platform::NativeWindow();
	g_appState.m_View = g_appState.m_Hwnd;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4b49e0
char* FindSubstringNoCase(char* p_str, const char* p_sub)
{
	// PORT: the original copies both into 256 bytes and ends neither when they are longer: switches past that were lost,
	// and the search could run into the copy of p_sub and find a switch nobody gave.
	for (char* at = p_str; *at; at++) {
		size_t i = 0;
		while (p_sub[i] && tolower((unsigned char) at[i]) == tolower((unsigned char) p_sub[i])) {
			i++;
		}
		if (!p_sub[i]) {
			return at;
		}
	}
	return NULL;
}

// FUNCTION: LEGORACERS2 0x4b4a60
int HasCommandLineSwitch(const char* p_switch)
{
	return FindSubstringNoCase(g_appState.m_pCmdLine, p_switch) != NULL;
}

// FUNCTION: LEGORACERS2 0x4b4a80
int GetCommandLineSwitchString(const char* p_switch, char* p_value, int p_size)
{
	char* end = g_appState.m_pCmdLine + strlen(g_appState.m_pCmdLine);
	int n = 0;
	int quoted = 0;

	char* p = FindSubstringNoCase(g_appState.m_pCmdLine, p_switch);
	if (!p) {
		return 0;
	}

	p += strlen(p_switch);
	if (p < end) {
		if (*p == ' ') {
			p++;
		}
		if (*p == '"') {
			p++;
			quoted = 1;
		}

		while (p < end && n < p_size - 1) {
			char c = *p;
			if (c == '"') {
				quoted = !quoted;
			}
			if (!quoted && (c == ' ' || c == '"')) {
				break;
			}
			p_value[n] = c;
			n++;
			p++;
		}
	}

	p_value[n] = '\0';
	return 1;
}

// FUNCTION: LEGORACERS2 0x4b4b30
int GetCommandLineSwitchInt(const char* p_switch)
{
	unsigned char value[0x10];
	unsigned char* p = value;

	if (GetCommandLineSwitchString(p_switch, (char*) value, sizeof(value))) {
		do {
			if (*p >= '0' && *p <= '9') {
				break;
			}
			p++;
		} while (p < value + sizeof(value) - 1);

		return atol((char*) p);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4b4b80
int GetWindowWidth(HWND p_wnd)
{
	RECT rect;
	GetWindowRect(p_wnd, &rect);
	return rect.right - rect.left;
}

// FUNCTION: LEGORACERS2 0x4b4bb0
int GetWindowHeight(HWND p_wnd)
{
	RECT rect;
	GetWindowRect(p_wnd, &rect);
	return rect.bottom - rect.top;
}

// FUNCTION: LEGORACERS2 0x4b4be0
int GetWindowLeft(HWND p_wnd)
{
	RECT rect;
	GetWindowRect(p_wnd, &rect);
	return rect.left;
}

// FUNCTION: LEGORACERS2 0x4b4c00
int GetWindowTop(HWND p_wnd)
{
	RECT rect;
	GetWindowRect(p_wnd, &rect);
	return rect.top;
}
