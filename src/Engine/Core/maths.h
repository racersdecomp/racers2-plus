#ifndef MATHS_H
#define MATHS_H

#include <math.h>

// F32(x) rounds an x87 result to 32 bits where the original stored it (port/include/port_compat.h).

// Engine vector / matrix / quaternion maths (0x4a4c60 - 0x4a5e10). The game does not use D3DX.

// Every unit that includes this header gets its own copy of these: the pi constant is emitted in
// each unit's .rdata (0x535360 here, 0x535370 in the unit at 0x4a5e60) and the 2 pi value has a
// dynamic initialiser in each unit (0x4a4c70 here, 0x4a5e70 in the next unit). reccmp pairs each unit's copy
// through tools/staticpairs.py (kind 'hdr'), so units need no names of their own (hl2).
const float g_pi = 3.1415927f;
const float TWOPI = g_pi * 2.0f;

// A float's absolute value: the sign bit masked off an unsigned copy of the bits (fabs compiles to the fabs
// instruction, the original masks a stored copy). The one shared copy for every unit (hst2 retired 16 file-local
// twins). No PS2 name (MW emits fabs.s).
// UNSURE-NAME (was FUN_inline_AbsBits)
// PORT: a * b as the original's x87 has it before it is stored: 24 bits, but the wide exponent, so a product below the
// smallest normal float (a value that keeps decaying) is rounded twice, here and by the store. For |a * b| < 1e19.
inline double MulX87(double p_a, float p_b)
{
	return (double) (float) (p_a * p_b * 0x1p64) * 0x1p-64;
}

inline float AbsBits(float p_x)
{
	unsigned int bits = *(unsigned int*) &p_x & 0x7fffffff;
	return *(float*) &bits;
}

class Matrix;
struct MatDiag;
struct cCompressedQuat;

// SIZE 0x0c
struct Vector {
	// PS2 multidef Vector::Vector() (empty inline). Arrays of Vector are built with the vector constructor
	// iterator (0x401020); the out-of-line copy is the shared empty constructor.
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	Vector() {}
	// PS2 multidef Vector::Vector(float,float,float). Called out of line from 74 places (copy at 0x404100,
	// emitted after CreateALegoBrick).
	// FUNCTION: LEGORACERS2 0x404100
	Vector(float p_x, float p_y, float p_z)
	{
		x = p_x;
		y = p_y;
		z = p_z;
	}
	// The one inline dot product (DOT-NESTED-SHARE, dotvis1/dotland1). Its out-of-line copy is emitted after its
	// first caller in hud.cpp; it is called where its nested share (GetLength -> GetLengthSquared -> Dot) or the
	// caller's remaining budget falls below its size. The bracket around the whole sum is the author's: the inlined
	// copies show it and the called ones do not.
	// FUNCTION: LEGORACERS2 0x431ef0
	float Dot(const Vector& p_other) const
	{
		return (((z * p_other.z) + (y * p_other.y)) + (x * p_other.x)); // PORT: grouped as VC6 compiled x + y + z
	}
	float Normalise();                                             // normalise, returns the old length
	float Magnitude() const; // length (out of line, double sqrt; sound unit). UNSURE-NAME
	void LinearInterpolation(const Vector& p_a, const Vector& p_b, float p_t); // this = a * t + b * (1 - t)
	Vector& operator*=(const Matrix& p_m);                        // this = m * this
	Vector& TransposedMatMul(const Matrix& p_m);                        // this = transpose(m) * this
	Vector& AddScaled(float p_scale, const Vector* p_other); // this += p_scale * *p_other (out of line, Raytracing.cpp). UNSURE-NAME

	// Inline helpers. Their exact shapes are what reproduces the original's FPU code (an inlined
	// call keeps its by-value float parameters on the FPU stack, and the cross product stores z
	// before x and y).
	// Definition order *=, +=, -=: the out-of-line copies are flushed after cReverbArea.cpp's 0x43cf40 in header
	// definition order (layout_rules C2), and the original has *= 0x43d1d0, += 0x43d200, -= 0x43d230 (vecin1).
	// FUNCTION: LEGORACERS2 0x43d1d0
	Vector& operator*=(float p_s)
	{
		x *= p_s;
		y *= p_s;
		z *= p_s;
		return *this;
	}
	// FUNCTION: LEGORACERS2 0x43d200
	Vector& operator+=(const Vector& p_other)
	{
		x += p_other.x;
		y += p_other.y;
		z += p_other.z;
		return *this;
	}
	// FUNCTION: LEGORACERS2 0x43d230
	Vector& operator-=(const Vector& p_other)
	{
		x -= p_other.x;
		y -= p_other.y;
		z -= p_other.z;
		return *this;
	}
	Vector& operator/=(const float& p_d) { return *this *= 1.0f / p_d; }
	// The difference by value. Not PS2-attested (expanded everywhere, so MW emitted no copy). The
	// result is built member-wise in a local and returned, so an expanded site keeps the three differences on the
	// FPU unrounded: this is the suspension's arithmetic and watercourse's central difference.
	Vector operator-(const Vector& p_other) const
	{
		Vector r;
		r.x = x - p_other.x;
		r.y = y - p_other.y;
		r.z = z - p_other.z;
		return r;
	}
	// this += p_v * p_s (the add-scaled triple); also animtrack's float-array accumulate and
	// bloodhound's p += d + d, which is AddScaled(d, 2.0f).
	void AddScaled(const Vector& p_v, float p_s)
	{
		x = p_s * p_v.x + x;
		y = p_s * p_v.y + y;
		z = p_s * p_v.z + z;
	}
	// this = p_v * p_s (scaled copy; was MbScaled / LinkScale / SkelScale, vec2). UNSURE-NAME
	void SetScaled(const Vector& p_v, float p_s)
	{
		x = p_s * p_v.x;
		y = p_s * p_v.y;
		z = p_s * p_v.z;
	}
	// |this - p_v|^2 (was GateDistSq / SdDistSq, vec2). UNSURE-NAME
	float DistanceSquared(const Vector& p_v) const
	{
		Vector d = *this;
		d -= p_v;
		return d.GetLengthSquared();
	}
	// Componentwise minimum / maximum (UNSURE-NAME; PS2 silent: MW expanded every site). Inline, not plain: the
	// original expands Min and calls the out-of-line copy for Max, so 0x43f1c0 / 0x43f200 are the out-of-line copies of these.
	// FUNCTION: LEGORACERS2 0x43f1c0
	void Min(const Vector& p_other)
	{
		if (x > p_other.x) {
			x = p_other.x;
		}
		if (y > p_other.y) {
			y = p_other.y;
		}
		if (z > p_other.z) {
			z = p_other.z;
		}
	}
	// FUNCTION: LEGORACERS2 0x43f200
	void Max(const Vector& p_other)
	{
		if (x < p_other.x) {
			x = p_other.x;
		}
		if (y < p_other.y) {
			y = p_other.y;
		}
		if (z < p_other.z) {
			z = p_other.z;
		}
	}
	// Equal to within 0.0001 on every axis. MW expanded every site, so PS2 names no copy; the differences against a
	// zero vector (0.0 - x on PS2, `fchs` here) and the two nested 1 / 0 results show the operator. UNSURE-NAME
	int operator==(const Vector& p_other) const
	{
		return AbsBits(p_other.x - x) <= 0.0001f && AbsBits(p_other.y - y) <= 0.0001f && AbsBits(p_other.z - z) <= 0.0001f;
	}
	// UNSURE-NAME
	int operator!=(const Vector& p_other) const
	{
		return AbsBits(p_other.x - x) > 0.0001f || AbsBits(p_other.y - y) > 0.0001f || AbsBits(p_other.z - z) > 0.0001f;
	}
	// UNSURE-NAME
	void Set(float p_x, float p_y, float p_z)
	{
		x = p_x;
		y = p_y;
		z = p_z;
	}
	// PORT: Dot in the two other groupings. VC6 regrouped the inlined sum per call site; the sites that need it name theirs.
	float DotXYZ(const Vector& p_other) const { return ((x * p_other.x) + (y * p_other.y)) + (z * p_other.z); }
	float DotXZY(const Vector& p_other) const { return ((x * p_other.x) + (z * p_other.z)) + (y * p_other.y); }
	// PS2 Vector::GetLengthSquared() const (inline). The sum is unparenthesised: VC6 /O2 groups the chain
	// differently per call site, which the old order-pinned twins (Zyx/Xyz/Xzy) stood in for.
	float GetLengthSquared() const { return Dot(*this); }
	// PS2 Vector::GetLength() const (inline). Through the CRT's inline float sqrtf and GetLengthSquared: the
	// by-value float parameter is what keeps y and z on the FPU as copies popped after the fsqrt (rule X18;
	// the old double-parameter length twins stood in for it). The term grouping is still the caller's.
	// FUNCTION: LEGORACERS2 0x4403a0 FOLDED
	float GetLength() const { return sqrtf(GetLengthSquared()); }
	// this = a x b, returning *this (its out-of-line copy is 0x4d5be0, emitted in Terrain Oclusion.cpp after
	// IsPolygonBackFacing and called by contactresponse / hulltriangle: `mov eax, ecx`, x and y computed first,
	// stored y, z, x). UNSURE-NAME
	// FUNCTION: LEGORACERS2 0x4d5be0
	Vector& Cross(const Vector& p_a, const Vector& p_b)
	{
		float crossX = (p_a.y * p_b.z) - (p_a.z * p_b.y);
		float crossY = (p_a.z * p_b.x) - (p_a.x * p_b.z);
		z = (p_a.x * p_b.y) - (p_a.y * p_b.x);
		x = crossX;
		y = crossY;
		return *this;
	}

	float x; // 0x00
	float y; // 0x04
	float z; // 0x08
	void PlaneProjection(Vector& p_a, Vector& p_b, Vector& p_c, int p_axis); // PS2, unreferenced (no PC code)
};


// PS2 Quaternion has no base: a `Vector V` member at 0x0 and the scalar `R` at 0xc (ps2_types.md,
// structure lead 15). LinearInterpolatation calls Vector::LinearInterpolation on V and on its
// arguments, and operator*= copies the xyz parts as a unit.
// SIZE 0x10
// `class`: with it GetAttachedQ's static and its guard both take their .bss places in mobilebody.
class Quaternion {
public:
	// PS2 multidef: Quaternion(const Vector&, float) (Explosion Manager.cpp). The default ctor is
	// forced by it. The ctor is the author form (member copy, then R).
	Quaternion() {}
	// FUNCTION: LEGORACERS2 0x404120
	Quaternion(const Vector& p_v, float p_w) : V(p_v), R(p_w) {}
	// Component-wise sum (inline; cMobilePhysics::StandardUpdatePhysics adds its two rotation increments with it).
	// UNSURE-NAME
	Quaternion& Add(const Quaternion& p_other)
	{
		V.x = p_other.V.x + V.x;
		V.y = p_other.V.y + V.y;
		V.z = p_other.V.z + V.z;
		R = p_other.R + R;
		return *this;
	}
	// The scalars exactly, the vector parts to within Vector's tolerance. UNSURE-PAREN: without the brackets VC6
	// compares R as an integer, the original with the FPU. UNSURE-NAME
	int operator==(const Quaternion& p_other) const { return (R) == (p_other.R) && V == p_other.V; }
	float Normalise();                                                   // normalise, returns the old length
	Quaternion& operator=(const cCompressedQuat& p_packed);                       // unpack
	Quaternion& operator*=(const Quaternion& p_other);                              // multiply
	Quaternion& operator=(const Matrix& p_m);                    // from rotation matrix
	void LinearInterpolatation(const Quaternion& p_a, const Quaternion& p_b, float p_t);       // normalised lerp
	void CreateLineOfSightOri(const Vector& p_from, const Vector& p_to, const Vector& p_up, int p_flag);
	void CreateDirectionOri(const Vector& p_dir, Vector& p_up, int p_flag);
	void CreateReorientationQuat(const Vector& p_a, const Vector& p_b);                  // rotation from a to b

	// Scale scales all four parts (Vector's *= only x, y, z); SetConjugate
	// writes the conjugate of p_in (0x4a7130 passes *this: the two references are not known to be one object, so
	// the copy of R onto itself stays, as in the original). UNSURE-NAME
	void Scale(float p_s)
	{
		V.x *= p_s;
		V.y *= p_s;
		V.z *= p_s;
		R *= p_s;
	}
	Quaternion& SetConjugate(const Quaternion& p_in)
	{
		V.x = -p_in.V.x;
		V.y = -p_in.V.y;
		V.z = -p_in.V.z;
		R = p_in.R;
		return *this;
	}

	Vector V; // 0x00
	float R;  // 0x0c
};

// Quaternion packed into 32 bits: x, y, z as signed 10-bit fractions of 511, sign of w.
// SIZE 0x04
struct cCompressedQuat {
	cCompressedQuat& operator=(const Quaternion& p_quat); // pack

	int m_X : 10;
	int m_Y : 10;
	int m_Z : 10;
	int m_NegW : 2;
};

// Row-major 3x3 matrix; vectors are columns (v' = M v, see Vector::operator*=).
// SIZE 0x24
class Matrix {
public:
	Matrix() {}
	Matrix& operator=(const Quaternion& p_rot);                            // from quaternion
	Matrix& GetMatMul(const Matrix& p_a, const Matrix& p_b);  // this = a * b
	Matrix& GetMatMulTransposedFirst(const Matrix& p_a, const Matrix& p_b);  // this = transpose(a) * b
	Matrix& RotAnglesToMatrix(const Vector& p_angles);                         // from Euler angles (x, y, z)
	Matrix& Transpose(const Matrix& p_m);                          // this = transpose(m)
	Matrix& CreateSkewSymTransSquared(const Vector& p_v);                              // -[v]x^2 (point inertia)
	Matrix& operator+=(const Matrix& p_m);                          // this += m // PS2? Matrix::operator +=
	Matrix& Invert(Matrix& p_m);                          // this = inverse(m)
	float Determinant();                                             // determinant
	void CreateReorientationMatrix(const Vector& p_a, const Vector& p_b);                  // rotation from a to b
	Matrix& TransposedDiagMatMul(const MatDiag& p_d, const Matrix& p_m);    // diag(d) * transpose(m) (PS2 signature)

	// UNSURE-NAME (Get / SetColumn / SetElement / GetColumn: were FUN_inline_)
	float Get(int p_index) const { return (&m[0][0])[p_index]; }

	void SetColumn(int p_col, float p_x, float p_y, float p_z)
	{
		m[0][p_col] = p_x;
		m[1][p_col] = p_y;
		m[2][p_col] = p_z;
	}
	// One element from a by-value float (rep1: the column copy from a Vector goes element by element through the
	// FPU, fld/fstp per element, in lightning's original; the by-value float overload above loads all three first).
	void SetElement(int p_row, int p_col, float p_v) { m[p_row][p_col] = p_v; }
	void SetColumn(int p_col, const Vector& p_v)
	{
		SetElement(0, p_col, p_v.x);
		SetElement(1, p_col, p_v.y);
		SetElement(2, p_col, p_v.z);
	}
	Vector GetColumn(int p_col) const { return Vector(m[0][p_col], m[1][p_col], m[2][p_col]); }

	// Column p_col written into p_v, one element at a time (the by-value Get copies each through the FPU). UNSURE-NAME
	void Column(int p_col, Vector& p_v) const
	{
		p_v.x = Get(p_col);
		p_v.y = Get(3 + p_col);
		p_v.z = Get(6 + p_col);
	}
	float m[3][3]; // 0x00
	Matrix& CreateSkewSymmetric(const Vector& p_v); // PS2, unreferenced (no PC code)
};

// A diagonal 3x3 matrix (PS2 MatDiag, Matrix's sibling: ps2_types.md MatDiag size 0xc). Used by the
// mobile physics descriptions and Matrix::TransposedDiagMatMul; the constructor is inline.
// SIZE 0xc
struct MatDiag {
	MatDiag() {}
	MatDiag(float p_x, float p_y, float p_z)
	{
		Diag[0] = p_x;
		Diag[1] = p_y;
		Diag[2] = p_z;
	}

	// UNSURE-NAME (cMobilePhysics scales its body-frame inverse inertia with it; PS2 stores the three
	// copied elements, then the three scaled ones, as Vector *= does)
	MatDiag& operator*=(float p_s)
	{
		Diag[0] *= p_s;
		Diag[1] *= p_s;
		Diag[2] *= p_s;
		return *this;
	}

	float Diag[3]; // 0x00 PS2 Diag
};

void RotVectorAroundAnAxis(Vector& p_v, const Vector& p_axis, float p_angle, unsigned int p_normalise);
int Power2(int p_n);
int Power2Shift(int p_n);
void InitSineTable(float* p_table, int p_count);

// The shared 256-entry sine table (bss 0x578cc0, directly after this unit's TWOPI at 0x578cbc)
// and its ready flag (0x5790c0, directly after the table). Several units fill it lazily inline:
// `if (!g_sineTableReady) { InitSineTable(g_sineTable, 256); g_sineTableReady = 1; }` and then read
// g_sineTable[i] (i = a byte). Defined in maths.cpp.
extern float g_sineTable[256];
extern int g_sineTableReady;

// One table entry, filling the table on first use (inline; open in shockwave, watercourse, lightning,
// displayrender, goldenbrick and waterfall).
inline float SineLookup(int p_index)
{
	if (!g_sineTableReady) {
		InitSineTable(g_sineTable, 0x100);
		g_sineTableReady = 1;
	}
	return g_sineTable[p_index];
}

// Converts with the FPU's current rounding mode (the original's hand-written fistp). PS2: FloatToInt(float), a multidef header inline (emitted in Snow.cpp, 11 callers
// in 8 files); the one shared copy for every unit (hst1 retired 11 file-local twins).
// PS2 SquareRoot(float): a free header inline (instantiated in Lego Wheel.cpp, Lego Racer.cpp ...).
inline float SquareRoot(float p_f)
{
	return sqrtf(p_f);
}

inline int FloatToInt(float p_f)
{
	return (int) __builtin_lrintf(F32(p_f)); // PORT: was fistp; F32: fistp read a float from memory
}

#endif // MATHS_H
