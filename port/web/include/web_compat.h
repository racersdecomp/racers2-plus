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

#define __min(a, b) (((a) < (b)) ? (a) : (b))
#define __max(a, b) (((a) > (b)) ? (a) : (b))

#endif
