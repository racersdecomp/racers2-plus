// Force-included first into every unit of the browser build (port/web/CMakeLists.txt): the C headers that mingw-w64's
// bring along and Emscripten's do not, and Microsoft's names for two macros.
#ifndef WEB_COMPAT_H
#define WEB_COMPAT_H

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h> // _exit

#if defined(__cplusplus) && defined(__EMSCRIPTEN__) // the Linux build has this header too
// The game's operator new is one heap of a fixed size. Everything is one program here, so without this the C++ of Emscripten's
// WebGPU library would use it too: its blocks stayed behind between the game's, the largest free piece shrank with every world,
// and the fifth return to the menu crashed. Under names of their own the game's are the game's only, and the library gets malloc.
void* operator new(size_t) __asm__("lr2_new");
void* operator new[](size_t) __asm__("lr2_new_array");
void operator delete(void*) noexcept __asm__("lr2_delete");
void operator delete[](void*) noexcept __asm__("lr2_delete_array");
#endif

#define __min(a, b) (((a) < (b)) ? (a) : (b))
#define __max(a, b) (((a) > (b)) ? (a) : (b))

#endif
