// Force-included into every game unit of the portable build (port/CMakeLists.txt): what Visual C++ 6.0's headers gave the
// game and mingw-w64's do not. Keep it small; prefer a "// PORT:" fix in the unit.
#ifndef PORT_COMPAT_H
#define PORT_COMPAT_H

#ifdef __cplusplus
// windef.h's max / min macros (mingw-w64 leaves them out in C++). <new> first: the C++ library must not see them.
#include <new>
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#endif

#endif
