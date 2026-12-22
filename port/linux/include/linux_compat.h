// Force-included first into every game unit of the Linux build (port/linux/CMakeLists.txt), like web_compat.h.
#ifndef LINUX_COMPAT_H
#define LINUX_COMPAT_H

#include "port/web/include/web_compat.h"

#ifdef __cplusplus
// The C++ library's headers before port_compat.h's max and min macros (libstdc++ does not guard itself against them).
#include <algorithm>
#include <map>
#include <vector>
#include <math.h>
#endif

#define __int64 long long

// The game's random numbers are Microsoft's sequence (port/linux/linux_compat.cpp). Under other names: a program's own
// `rand` would also be taken by the graphics driver and the sound libraries that are loaded into the process.
#ifdef __cplusplus
extern "C" {
#endif
int ms_rand(void);
void ms_srand(unsigned int p_seed);
#ifdef __cplusplus
}
#endif
#define rand ms_rand
#define srand ms_srand

#endif
