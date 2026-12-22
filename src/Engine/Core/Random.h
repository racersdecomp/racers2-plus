#ifndef RANDOM_H
#define RANDOM_H

#include "Engine/Core/maths.h"

// Unit 0x4b9920 - 0x4b9a10: linear congruential random number generators (multiplier 0x19660d,
// increment 0x3c6ef35f), seeded from gpControlInterface->GetRealTimeInputFrame().

// SIZE 0x14
class cRandqfloat {
public:
	cRandqfloat();
	float rand(); // next value in [0, 1)

	// Next value in [1, 2): random mantissa bits under m_one's exponent.
	float FUN_inline_Next()
	{
		ran = a * ran + c;
		unsigned int bits = (ran & mask) | one;
		return *(float*) &bits;
	}

	// The same step with the seed and the multiplier read into locals first.
	float FUN_inline_NextL()
	{
		unsigned int seed = ran;
		unsigned int mul = a;
		ran = seed * mul + c;
		unsigned int bits = (ran & mask) | one;
		return *(float*) &bits;
	}

	// Next value in [0, 1) (the same step minus 1).
	float FUN_inline_Next01()
	{
		ran = a * ran + c;
		unsigned int bits = (ran & mask) | one;
		return *(float*) &bits - 1.0f;
	}

	// A value in [0, p_scale) (PS2 cRandqfloat::GetScaledRand(float), inline).
	float GetScaledRand(float p_scale) { return FUN_inline_Next01() * p_scale; }

	// A value in [p_lo, p_hi).
	float FUN_inline_Range(float p_lo, float p_hi) { return FUN_inline_Next01() * (p_hi - p_lo) + p_lo; }

	// A value in [-p_sub, p_mul - p_sub) through the out-of-line rand().
	float FUN_inline_ScaledSub(float p_mul, float p_sub) { return rand() * p_mul - p_sub; }

	// A value in [-p_scale, p_scale) over the inline step.
	float FUN_inline_SignedScale(float p_scale)
	{
		float r = FUN_inline_Next01() * p_scale;
		return 2.0f * r - p_scale;
	}

	unsigned int a;  // 0x00
	unsigned int c;  // 0x04
	unsigned int one;  // 0x08 bit pattern of 1.0f
	unsigned int mask; // 0x0c 0x7fffff
	unsigned int ran; // 0x10
};

// SIZE 0x0c
class cRandomInt {
public:
	cRandomInt();

	unsigned int FUN_inline_Next()
	{
		m_Seed = m_Mul * m_Seed + m_Add;
		return m_Seed;
	}

	unsigned int m_Mul;  // 0x00
	unsigned int m_Add;  // 0x04
	unsigned int m_Seed; // 0x08
};

// The shared generators, a function-local static of GetRandomWrapper. The constructor leaves the
// members at 0x40 - 0x48 alone.
// SIZE 0x4c
class cRandom {
public:
	static cRandom* GetRandomWrapper(); // 0x4b99b0 (our cRandom is PS2 cRandomWrapper)
	cRandom() {}
	~cRandom() {}

	// A value in [0, p_max) from the second float generator.
	float FUN_inline_Scaled(float p_max) { return m_Float1.rand() * p_max; }

	// A value in [p_lo, p_hi) from the second float generator.
	float FUN_inline_Range(float p_lo, float p_hi) { return (p_hi - p_lo) * m_Float1.rand() + p_lo; }

	// A value in [0, 1) from the cosmetic ("non-critical") float stream (PS2
	// cRandomWrapper::GetNonCriticalRandFloat()).
	float GetNonCriticalRandFloat()
	{
		return m_Float1.FUN_inline_Next01();
	}

	// The "critical" float stream m_float0 is gated by m_criticalEnabled: while it is 0 the draws below return their
	// floor without stepping the generator. No PS2 names; one member per distinct body.

	// A value in [0, 1), 0 while disabled.
	float FUN_inline_RandFloat()
	{
		if (m_CriticalEnabled == 0) {
			return 0.0f;
		}
		return m_Float0.FUN_inline_Next01();
	}

	// A value in [p_min, p_max), p_min while disabled.
	float FUN_inline_RandRange(float p_min, float p_max)
	{
		if (m_CriticalEnabled == 0) {
			return p_min;
		}
		return m_Float0.GetScaledRand(p_max - p_min) + p_min;
	}

	// A value in [0, 1) from the cosmetic stream through the out-of-line rand().
	float FUN_inline_Rand() { return m_Float1.rand(); }

	// A value in [1, 2) from the cosmetic stream, stepped through a named generator pointer.
	float FUN_inline_RandNext()
	{
		cRandqfloat* r = &m_Float1;
		return r->FUN_inline_Next();
	}

	// A random 3-vector with each component in [0, p_scale) from the cosmetic stream.
	void FUN_inline_RandVec(Vector& p_v, float p_scale)
	{
		float y = GetRandomWrapper()->FUN_inline_Scaled(p_scale);
		float x = GetRandomWrapper()->FUN_inline_Scaled(p_scale);
		p_v.Set(x, y, FUN_inline_Scaled(p_scale));
	}

	// A value in [-p_sub, p_mul - p_sub), 0 while disabled.
	float FUN_inline_RandSigned(float p_mul, float p_sub)
	{
		if (m_CriticalEnabled == 0) {
			return 0.0f;
		}
		float v = m_Float0.FUN_inline_Next();
		return (v - 1.0f) * p_mul - p_sub;
	}

	cRandqfloat m_Float0; // 0x00
	cRandqfloat m_Float1; // 0x14
	cRandomInt m_Int0;     // 0x28
	cRandomInt m_Int1;     // 0x34
	int m_CriticalFloatSeed; // 0x40 UNSURE-NAME
	int m_CriticalIntSeed;   // 0x44 UNSURE-NAME
	int m_CriticalEnabled;   // 0x48 UNSURE-NAME
};


// The shared wrapper (PS2 gRandom()).
inline cRandom* gRandom()
{
	return cRandom::GetRandomWrapper();
}

// Free draws on the critical stream, 0 while it is disabled. The wrapper is a defaulted LAST argument so that
// VC6, which evaluates arguments right to left, fetches it before it reads the scale.

// A value in [0, p_scale), stepping the generator inline.
inline float FUN_inline_ScaledRandFloat(float p_scale, cRandom* p_random = gRandom())
{
	if (p_random->m_CriticalEnabled == 0) {
		return 0.0f;
	}
	return p_random->m_Float0.FUN_inline_Next01() * p_scale;
}

// A value in [0, p_scale) through the out-of-line rand().
inline float FUN_inline_ScaledRandFloatCall(float p_scale, cRandom* p_random = gRandom())
{
	if (p_random->m_CriticalEnabled == 0) {
		return 0.0f;
	}
	return p_random->m_Float0.rand() * p_scale;
}

// A value in [-p_scale, p_scale), stepping the generator inline.
inline float FUN_inline_SignedRandFloat(float p_scale, cRandom* p_random = gRandom())
{
	if (p_random->m_CriticalEnabled == 0) {
		return 0.0f;
	}
	cRandqfloat& generator = p_random->m_Float0; // UNSURE-REF
	return 2.0f * generator.GetScaledRand(p_scale) - p_scale;
}

// The same through the out-of-line rand().
inline float FUN_inline_SignedRandFloatCall(float p_scale, cRandom* p_random = gRandom())
{
	if (p_random->m_CriticalEnabled == 0) {
		return 0.0f;
	}
	float v = p_random->m_Float0.rand() * p_scale;
	return (v + v) - p_scale;
}

// A value in [p_lo, p_hi) from the cosmetic stream, the wrapper fetched before the bounds are read.
inline float FUN_inline_NonCriticalRange(float p_lo, float p_hi, cRandom* p_random = gRandom())
{
	return p_random->m_Float1.FUN_inline_Range(p_lo, p_hi);
}

// A value in [0, p_max) from the cosmetic stream, the wrapper fetched first. A computed scale is evaluated after
// the wrapper call because it is a by-value parameter.
inline float FUN_inline_NonCriticalScaled(float p_max, cRandom* p_random = gRandom())
{
	return p_random->GetNonCriticalRandFloat() * p_max;
}


#endif // RANDOM_H
