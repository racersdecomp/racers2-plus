#ifndef PLATFORM_WIN32_H
#define PLATFORM_WIN32_H

// The Windows-only part of the platform layer, for the code that still talks to Direct3D 8, DirectInput, DirectSound,
// MCI and GDI. Each function goes when its last caller has moved behind Platform.h.

namespace Platform
{

void* NativeWindow();   // HWND
void* NativeInstance(); // HINSTANCE

// Sees the window's posted messages before SDL does (MM_MCINOTIFY); returns 0 to swallow one.
void SetNativeMessageHook(int (*p_hook)(unsigned int p_msg, unsigned int p_wParam, long p_lParam));

} // namespace Platform

#endif // PLATFORM_WIN32_H
