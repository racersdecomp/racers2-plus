#ifndef WINMAIN_H
#define WINMAIN_H

#include <windows.h>


// Unit 0x4c2fc0 - 0x4c3440: GameMain (the original's WinMain; declared in platform/Platform.h) and the main-window state.

// Main window state sAppState (0x67a4a0): Window Setup.h. Defined in WinMain.cpp.

int ShutDownApp(); // UNSURE-NAME
void OnMCINotify(WPARAM p_wParam, LPARAM p_lParam); // MM_MCINOTIFY. UNSURE-NAME

#endif // WINMAIN_H
