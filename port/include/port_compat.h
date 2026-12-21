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

// The x87 instructions Visual C++ 6.0 inlines for these (/Oi). The CRT's versions differ in the last digit, and an fsin
// result used at once must keep its 64-bit precision: the values stay on the x87 stack, as in the original.
#include <math.h>
#define PORT_X87_1(name, type, code) \
	static __inline__ __attribute__((always_inline)) type port_##name(type x) \
	{ \
		type r; \
		__asm__(code : "=t"(r) : "0"(x)); \
		return r; \
	}
PORT_X87_1(sin, double, "fsin")
PORT_X87_1(sinf, float, "fsin")
PORT_X87_1(cos, double, "fcos")
PORT_X87_1(cosf, float, "fcos")
PORT_X87_1(tan, double, "fptan; fstp %%st(0)")
PORT_X87_1(tanf, float, "fptan; fstp %%st(0)")
PORT_X87_1(atan, double, "fld1; fpatan")
PORT_X87_1(atanf, float, "fld1; fpatan")
static __inline__ __attribute__((always_inline)) double port_atan2(double y, double x)
{
	double r;
	__asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)");
	return r;
}
// The value rounded to 32 bits, for a result the original stored in a float before using it (clang keeps 64 bits of it).
static __inline__ __attribute__((always_inline)) float F32(float x)
{
	__asm__("" : "+m"(x));
	return x;
}
// VC6's powf(x, y): its CRT's pow (0x51b2c2) with the caller's 24-bit precision, so the CRT's exact pow differs in the last
// digit. The result is used unrounded (hence double). Zero and negative x go another way there too.
static __inline__ double port_pow(double x, double y)
{
	double r;
	if (!(x > 0.0)) {
		return pow(x, y);
	}
	__asm__("fyl2x; fld %%st(0); frndint; fsubr %%st(0), %%st(1); fxch; fchs; f2xm1; fld1; faddp; fscale; fstp %%st(1)"
		: "=t"(r) : "0"(x), "u"(y) : "st(1)");
	return r;
}
#define powf(x, y) port_pow((double) (float) (x), (double) (float) (y))
#define sin(x) port_sin(x)
#define sinf(x) port_sinf(x)
#define cos(x) port_cos(x)
#define cosf(x) port_cosf(x)
#define tan(x) port_tan(x)
#define tanf(x) port_tanf(x)
#define atan(x) port_atan(x)
#define atanf(x) port_atanf(x)
#define atan2(y, x) port_atan2(y, x)

#endif
