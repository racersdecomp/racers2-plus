#ifndef PLATFORM_WIN32_H
#define PLATFORM_WIN32_H

// The Windows-only part of the platform layer, for the code that still talks to Direct3D 8, DirectInput, DirectSound,
// MCI and GDI. Each function goes when its last caller has moved behind Platform.h.

namespace Platform
{

void* NativeWindow();   // HWND
void* NativeInstance(); // HINSTANCE

} // namespace Platform

#endif // PLATFORM_WIN32_H
