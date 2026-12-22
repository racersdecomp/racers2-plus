#ifndef WINDOW_H
#define WINDOW_H

#include <windows.h>

// Main window creation and command-line switches (0x4b4670 - 0x4b4ef0).

// Keeps the command line; lower-cases it in place.
int SetWinMainArgs(char* p_cmdLine);
// Opens the window at the display size; /windowx and /windowy position it.
int CreateMainWindow();
char* FindSubstringNoCase(char* p_str, const char* p_sub); // compares the first 0x100 bytes of each
int HasCommandLineSwitch(const char* p_switch);
// Copies the text after a switch, optionally quoted, into p_value; returns 0 if the switch is absent.
int GetCommandLineSwitchString(const char* p_switch, char* p_value, int p_size);
int GetCommandLineSwitchInt(const char* p_switch); // 0 if the switch is absent
int GetWindowWidth(HWND p_wnd);
int GetWindowHeight(HWND p_wnd);
int GetWindowLeft(HWND p_wnd);
int GetWindowTop(HWND p_wnd);

// Main window and application state (g_appState, 0x67a4a0), defined in WinMain.cpp. UNSURE-NAME
struct sAppState {
	sAppState()
	{
		m_Hwnd = 0;
		m_HInstance = 0;
		m_Active = 1;
		m_DestroyRequested = 0;
		m_Title[0] = 0;
	}

	HWND m_Hwnd;            // main window: Platform::NativeWindow(), for the code not yet behind the platform layer
	HWND m_View;            // the same window
	HINSTANCE m_HInstance; // application instance
	char m_Title[0x40]; // window title
	char* m_pCmdLine; // command line (lower-cased)
	int m_Active; // frames run only while set
	int m_DestroyRequested; // set by game code: the main loop closes the window
};

extern sAppState g_appState;

HWND GetMainWindowHandle(); // g_appState.m_hwnd

#endif // WINDOW_H
