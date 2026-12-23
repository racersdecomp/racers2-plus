#ifndef PLUS_MATHS_H
#define PLUS_MATHS_H

// PLUS: what the brick walkers and Berg turn and place things with. Only + - * / sqrtf, sinf and cosf on floats: every build
// must come to the same bits (netplay).

#include "Engine/Core/maths.h"

#include <math.h>

namespace PlusMaths
{
inline float Clamp(float p_value, float p_min, float p_max)
{
	return p_value < p_min ? p_min : p_value > p_max ? p_max : p_value;
}

inline float Towards(float p_from, float p_to, float p_part)
{
	return p_from + (p_to - p_from) * (p_part < 1.0f ? p_part : 1.0f);
}

inline void Turn(Vector& p_v, const Quaternion& p_q)
{
	Matrix m;
	m = p_q;
	p_v *= m;
}

inline Vector Mix(const Vector& p_a, const Vector& p_b, float p_t)
{
	Vector v = p_a;
	v *= 1.0f - p_t;
	v.AddScaled(p_b, p_t);
	return v;
}

// p_v without what it has along p_axis (a unit vector), of length 1; p_else if nothing is left.
inline Vector Across(const Vector& p_v, const Vector& p_axis, const Vector& p_else)
{
	Vector v = p_v;
	v.AddScaled(p_axis, -p_v.Dot(p_axis));
	float length = v.GetLength();
	if (length < 0.0001f) {
		return p_else;
	}
	v *= 1.0f / length;
	return v;
}

inline Quaternion Axes(const Vector& p_x, const Vector& p_y) // both of length 1 and square to each other
{
	Vector z;
	z.Cross(p_x, p_y);
	Matrix m;
	m.SetColumn(0, p_x);
	m.SetColumn(1, p_y);
	m.SetColumn(2, z);
	Quaternion q;
	q = m;
	return q;
}

inline Quaternion Upright(const Vector& p_up, const Vector& p_ahead)
{
	Vector side;
	side.Cross(p_up, Across(p_ahead, p_up, Vector(0.0f, 0.0f, 1.0f)));
	return Axes(side, p_up);
}
} // namespace PlusMaths

#endif // PLUS_MATHS_H
