# CORE-MATH (MIT, see LICENSE)

Correctly rounded binary64 functions from <https://gitlab.inria.fr/core-math/core-math>, commit 940a911b8 (2026-12-21),
`src/binary64/{sin,cos,tan,atan,atan2,acos,pow}`: unchanged copies of the files used. Linked into the SSE2 build only;
`roundeven`, which mingw-w64 lacks, is `port/roundeven.c`. Why binary64 and not the float functions: PORTING.md.
