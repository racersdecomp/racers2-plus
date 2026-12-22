// PORT: C library math that the port's floating point depends on, called at 53-bit x87 precision. The game sets the x87 to 24
// bits, and Wine's fma and log2 then round to it: sin, atan, powf and the rest came out a last bit off. Also for CORE-MATH
// (-include in port/CMakeLists.txt), which has no FMA instruction on the 32-bit target and calls fma.
#ifndef PORT_CRT53_H
#define PORT_CRT53_H
#include <math.h>
#if defined(__i386__)
#define PORT_AT_53_BITS(call)                                                         \
	unsigned short old, wide;                                                         \
	double r;                                                                         \
	__asm__ __volatile__("fnstcw %0" : "=m"(old));                                    \
	wide = (unsigned short) ((old & ~0x300) | 0x200);                                 \
	__asm__ __volatile__("fldcw %0" : : "m"(wide));                                   \
	r = call;                                                                         \
	__asm__ __volatile__("fldcw %0" : : "m"(old));                                    \
	return r
// Through volatile pointers: the compiler takes these functions for pure and moved a direct call out of the precision
// switch.
static __inline__ double port_fma(double x, double y, double z)
{
	double (*volatile f)(double, double, double) = fma;
	PORT_AT_53_BITS(f(x, y, z));
}
static __inline__ double port_log2(double x)
{
	double (*volatile f)(double) = log2;
	PORT_AT_53_BITS(f(x));
}
#define __builtin_fma(x, y, z) port_fma((x), (y), (z))
#else
#define port_log2(x) __builtin_log2(x)
#endif
#endif
