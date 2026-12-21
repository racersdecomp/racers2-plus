#include "Engine/Core/maths.h"
#include "Engine/Physics/Raytracing.h"

#include "Engine/Collision/scPartitionerStatic.h"
#include "Game Code/Game Objects/cFlare.h"

#include <math.h>

// Compilation unit 0x4f8450 - 0x4f8e00. 0x4f8450 (jmp thunk) / 0x4f8460: compiler-generated
// dynamic initialiser of this unit's copy of TWOPI, from maths.h. Not annotated.

// The cell walkers' dead zone for a direction component (loaded and negated, not folded).
// GLOBAL: LEGORACERS2 0x53715c
static const float k_gridEpsilon = 0.001f;

// Swaps two floats through their bit patterns (the original's xor swap on the integer registers). A macro, not an
// inline function: as an inline it is a charged (> 40 IL) site, and the original's budget cut before the last
// four Dot calls (dotrep1) needs it free.
#define SWAP_BITS(a, b) { *(int*) &(a) ^= *(int*) &(b); *(int*) &(b) ^= *(int*) &(a); *(int*) &(a) ^= *(int*) &(b); }

// Sweeps the segment p_start + t * p_dir, t in [0, p_t], against the triangle p_v0 p_v1 p_v2. On a hit
// the face normal goes to p_normal, the start to p_hit, which is advanced to the hit point, and p_t
// becomes the fraction of the original length at which it was hit.
// FUNCTION: LEGORACERS2 0x4f8470
int __cdecl RayTriangleIntersect(const Vector& p_start, const Vector& p_dir, const Vector& p_v0, const Vector& p_v1,
	const Vector& p_v2, float& p_t, Vector& p_normal, Vector& p_hit)
{
	// The edges are separate vectors (copy, then subtract in place), not an array: the original drops the dead
	// x / y stores of the third edge, which it can only do for a vector whose address never leaves the function.
	// The compiler packs all of them and the test axis into two vector slots.
	Vector edge0 = p_v1;
	edge0 -= p_v0;
	Vector edge1 = p_v2;
	edge1 -= p_v1;

	p_normal.Cross(edge0, edge1);
	// PORT: every Dot below is grouped as in the original
	float lo = p_start.DotXYZ(p_normal); // PORT: the dot orders of this function are the original's
	float hi = p_dir.DotXZY(p_normal);
	hi *= p_t;
	hi += lo;
	// s is the one distance that every slab test below works on.
	float s = p_v0.DotXYZ(p_normal);
	float plane = s;
	if (lo > hi) {
		SWAP_BITS(lo, hi);
	}

	if (s >= lo && s <= hi) {
		Vector axis;
		axis.Cross(p_dir, edge0);
		s = p_start.Dot(axis);
		lo = p_v0.DotXYZ(axis);
		hi = p_v2.DotXYZ(axis);
		if (lo > hi) {
			SWAP_BITS(lo, hi);
		}

		if (s >= lo && s <= hi) {
			axis.Cross(p_dir, edge1);
			s = p_start.Dot(axis);
			lo = p_v1.DotXYZ(axis);
			hi = p_v0.DotXYZ(axis);
			if (lo > hi) {
				SWAP_BITS(lo, hi);
			}

			if (s >= lo && s <= hi) {
				Vector edge2 = p_v0;
				edge2 -= p_v2;
				axis.Cross(p_dir, edge2);
				s = p_start.Dot(axis);
				lo = p_v2.Dot(axis);
				hi = p_v1.Dot(axis);
				if (lo > hi) {
					SWAP_BITS(lo, hi);
				}

				if (s >= lo && s <= hi) {
					float num = plane - p_start.Dot(p_normal);
					float den = p_dir.Dot(p_normal);
					if (AbsBits(den) >= 0.00001f) {
						float f = num / den;
						p_hit = p_start;
						p_hit.AddScaled(f, &p_dir);
						p_t = f / p_t;
						return 1;
					}
				}
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f88c0
Vector& Vector::AddScaled(float p_scale, const Vector* p_other)
{
	x += p_scale * p_other->x;
	y += p_scale * p_other->y;
	z += p_scale * p_other->z;
	return *this;
}

// FUNCTION: LEGORACERS2 0x4f88f0
int Rasterise(float p_x, float p_y, float p_dx, float p_dy, int p_w, int p_h, tGridCellCallback p_callback)
{
	if (Clip(&p_x, &p_y, &p_dx, &p_dy, (float) p_w, (float) p_h)) {
		float cellX = (float) FloatToInt(p_x - 0.5f) + 0.5f;
		float cellY = (float) FloatToInt(p_y - 0.5f) + 0.5f;
		while (1) {
			int x = FloatToInt(cellX - 0.5f);
			int y = FloatToInt(cellY - 0.5f);
			if (!p_callback(x, y)) {
				break;
			}

			float ty = 1000.0f;
			float tx = 1000.0f;
			float stepX = 0.0f;
			float stepY = 0.0f;
			float edge;
			if (p_dx < -k_gridEpsilon) {
				stepX = -0.5f;
				edge = cellX + stepX;
				tx = (edge - p_x) / p_dx;
			}
			else if (p_dx > k_gridEpsilon) {
				stepX = 0.5f;
				edge = cellX + stepX;
				tx = (edge - p_x) / p_dx;
			}

			if (p_dy < -k_gridEpsilon) {
				stepY = -0.5f;
				edge = cellY + stepY;
				ty = (edge - p_y) / p_dy;
			}
			else if (p_dy > k_gridEpsilon) {
				stepY = 0.5f;
				edge = cellY + stepY;
				ty = (edge - p_y) / p_dy;
			}

			if (ty < tx) {
				if (ty > 1.0f) {
					return 1;
				}

				cellY = stepY + stepY + cellY;
			}
			else {
				if (tx > 1.0f) {
					return 1;
				}

				cellX = stepX + stepX + cellX;
			}
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f8ab0
int Clip(float* p_x, float* p_y, float* p_dx, float* p_dy, float p_w, float p_h)
{
	float dx = *p_dx;
	if (AbsBits(dx) > 0.0001f || AbsBits(*p_dy) > 0.0001f) {
		float min0;
		float max0;
		float min1;
		float max1;
		if (ClipSpan(*p_x, dx, p_w, &min0, &max0) && ClipSpan(*p_y, *p_dy, p_h, &min1, &max1) &&
			min0 <= max1 && !(max0 < min1)) {
			float lo = min0 > min1 ? min0 : min1;
			float hi = max0 < max1 ? max0 : max1;
			*p_x = lo * *p_dx + *p_x;
			*p_y = lo * *p_dy + *p_y;
			*p_dx = (hi - lo) * *p_dx;
			*p_dy = (hi - lo) * *p_dy;
			return 1;
		}

		return 0;
	}

	if (*p_x < 0.0f) {
		return 0;
	}

	if (*p_x <= p_w) {
		if (*p_y < 0.0f) {
			return 0;
		}

		if (*p_y <= p_h) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f8c40
int ClipSpan(float p_pos, float p_dir, float p_size, float* p_min, float* p_max)
{
	float edge = p_size - 0.5f;
	if (p_dir > k_gridEpsilon) {
		if (p_pos <= p_size) {
			float t;
			if (!(p_pos < 0.5f)) {
				t = 0.0f;
			}
			else {
				t = (0.5f - p_pos) / p_dir;
			}

			*p_min = t;
			t = (edge - p_pos) / p_dir;
			*p_max = t;
			if (t > 1.0f) {
				*p_max = 1.0f;
				return 1;
			}

			return 1;
		}
	}
	else {
		if (-k_gridEpsilon > p_dir) {
			if (p_pos < 0.0f) {
				return 0;
			}
			float t = (0.5f - p_pos) / p_dir;
			*p_max = t;
			if (t > 1.0f) {
				*p_max = 1.0f;
			}

			if (p_pos <= edge) {
				t = 0.0f;
			}
			else {
				t = (edge - p_pos) / p_dir;
			}

			*p_min = t;
			return 1;
		}
		if (p_pos < 0.0f) {
			return 0;
		}

		if (p_pos <= p_size) {
			*p_min = 0.0f;
			*p_max = 1.0f;
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f8da0
void RasteriseWorldSegment(float p_x0, float p_z0, float p_x1, float p_z1, float p_originX, float p_originZ, float p_sizeX,
	float p_sizeZ, int p_cellsX, int p_cellsZ, int (*p_callback)(int, int))
{
	float scaleX = (float) p_cellsX / p_sizeX;
	float scaleZ = (float) p_cellsZ / p_sizeZ;
	Rasterise((p_x0 - p_originX) * scaleX, (p_z0 - p_originZ) * scaleZ, scaleX * p_x1, scaleZ * p_z1, p_cellsX,
		p_cellsZ, p_callback);
}
