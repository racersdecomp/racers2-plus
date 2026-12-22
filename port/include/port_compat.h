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

#include <math.h>

// log10 as the original computes it (fyl2x). The CRT's is another library's under Wine and gave another sound volume.
#include <math.h>
#if defined(__i386__)
static __inline__ __attribute__((always_inline)) double port_log10(double x)
{
	double r;
	__asm__("fldlg2; fxch; fyl2x" : "=t"(r) : "0"(x));
	return r;
}
#define log10(x) port_log10(x)
#endif

#ifdef LR2_X87
// The x87 build (CMake -DLR2_X87=ON), for the bit-exact comparison with the original.
// The x87 instructions Visual C++ 6.0 inlines for these (/Oi). The CRT's versions differ in the last digit, and an fsin
// result used at once must keep its 64-bit precision: the values stay on the x87 stack, as in the original.
typedef double ExtFloat; // a trig result kept unrounded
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
	__asm__("fyl2x; fld %%st(0); frndint; fsubr %%st(0), %%st(1); fxch; f2xm1; fld1; faddp; fscale; fstp %%st(1)"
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


#else

// The default build: strict SSE2. Every operation rounds to a float, as the original's x87 does at its 24-bit precision,
// except what an x87 transcendental returns: that keeps its extra bits until the first operation. ExtFloat stands for such
// a value: a correctly rounded double (CORE-MATH, third_party/core-math) that rounds after one operation.
#ifdef __cplusplus
extern "C" {
#endif
#include "port_crt53.h"
double cr_sin(double);
double cr_cos(double);
double cr_tan(double);
double cr_acos(double);
double cr_atan(double);
double cr_atan2(double, double);
double cr_pow(double, double);
#ifdef __cplusplus
}

struct ExtFloat {
	double v;
	operator float() const { return (float) v; }
};
#define PORT_EXT_OP(op) \
	inline float operator op(ExtFloat a, ExtFloat b) { return (float) (a.v op b.v); } \
	inline float operator op(ExtFloat a, float b) { return (float) (a.v op b); } \
	inline float operator op(float a, ExtFloat b) { return (float) (a op b.v); } \
	inline float operator op(ExtFloat a, double b) { return (float) (a.v op b); } \
	inline float operator op(double a, ExtFloat b) { return (float) (a op b.v); }
PORT_EXT_OP(+)
PORT_EXT_OP(-)
PORT_EXT_OP(*)
PORT_EXT_OP(/)
#undef PORT_EXT_OP
inline ExtFloat operator-(ExtFloat a)
{
	ExtFloat r = {-a.v};
	return r;
}
static inline ExtFloat port_ext(double v)
{
	ExtFloat r = {v};
	return r;
}
static inline float F32(float x)
{
	return x;
}
// The original's fsqrt obeys the 24-bit precision: the root of a double is a float too.
static inline float port_sqrt(double x)
{
	return (float) __builtin_sqrt(x);
}
#define sin(x) port_ext(cr_sin(x))
#define sinf(x) port_ext(cr_sin((float) (x)))
#define cos(x) port_ext(cr_cos(x))
#define cosf(x) port_ext(cr_cos((float) (x)))
#define tan(x) port_ext(cr_tan(x))
#define tanf(x) port_ext(cr_tan((float) (x)))
#define acos(x) port_ext(cr_acos(x))
#define atan(x) port_ext(cr_atan(x))
#define atanf(x) port_ext(cr_atan((float) (x)))
#define atan2(y, x) port_ext(cr_atan2(y, x))
// The original's powf (port_pow above), step by step at 24 bits: the exponent's fraction is rounded to a float, and so is
// the result (unlike a trig result). log2 need only be good far beyond a float here.
static inline float port_powf(float x, float y)
{
	if (!(x > 0.0f)) {
		return (float) cr_pow(x, y);
	}
	double v = y * port_log2((double) x);
	double n = __builtin_rint(v);
	float fraction = (float) (v - n);
	return (float) __builtin_ldexp((float) cr_pow(2.0, fraction), (int) n);
}
#define powf(x, y) port_powf((float) (x), (float) (y))
#define sqrt(x) port_sqrt(x)
#endif
#endif

#endif
