# CORE-MATH (MIT, see LICENSE)

Correctly rounded binary64 functions from <https://gitlab.inria.fr/core-math/core-math>, commit 940a911b8 (2026-12-21),
`src/binary64/{sin,cos,tan,atan,atan2,acos,pow}`: copies of the files used, unchanged but for three `// LR2:` casts (an
unsigned 64-bit integer to double rounds to the x87's precision on 32-bit x86, which the game sets to 24 bits). Linked into the SSE2 build only;
`roundeven`, which mingw-w64 lacks, is `port/roundeven.c`. Why binary64 and not the float functions: PORTING.md.
