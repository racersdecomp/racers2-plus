#include "Engine/Core/maths.h"

#include <math.h>


// 0x4a4c60 (jmp thunk) / 0x4a4c70: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x578cbc), from maths.h. Not annotated.

// GLOBAL: LEGORACERS2 0x578cc0
float g_sineTable[256];

// GLOBAL: LEGORACERS2 0x5790c0
int g_sineTableReady = 0;

// FUNCTION: LEGORACERS2 0x4a4c80
float Vector::Normalise()
{
	float len = sqrtf(x * x + y * y + z * z);
	if (len == 0.0f) {
		return 0.0f;
	}

	float inv = 1.0f / len;
	x = inv * x;
	y = inv * y;
	z = inv * z;
	return len;
}

// FUNCTION: LEGORACERS2 0x4a4ce0
void Vector::LinearInterpolation(const Vector& p_a, const Vector& p_b, float p_t)
{
	x = p_t * p_a.x;
	y = p_t * p_a.y;
	z = p_t * p_a.z;
	p_t = 1.0f - p_t;
	x = p_t * p_b.x + x;
	y = p_t * p_b.y + y;
	z = p_t * p_b.z + z;
}

// FUNCTION: LEGORACERS2 0x4a4d30
Matrix& Matrix::operator=(const Quaternion& p_rot)
{
	float xx = (p_rot.V.x * p_rot.V.x) * 2.0f;
	float yy = (p_rot.V.y * p_rot.V.y) * 2.0f;
	float zz = (p_rot.V.z * p_rot.V.z) * 2.0f;
	float w2 = p_rot.R * 2.0f;
	float wx = w2 * p_rot.V.x;
	float wy = w2 * p_rot.V.y;
	float wz = w2 * p_rot.V.z;
	float xy = (p_rot.V.x * p_rot.V.y) * 2.0f;
	float xz = (p_rot.V.x * p_rot.V.z) * 2.0f;
	float yz = (p_rot.V.y * p_rot.V.z) * 2.0f;

	m[0][0] = 1.0f - yy - zz;
	m[0][1] = xy - wz;
	m[0][2] = xz + wy;
	m[1][0] = xy + wz;
	m[1][1] = 1.0f - xx - zz;
	m[1][2] = yz - wx;
	m[2][0] = xz - wy;
	m[2][1] = yz + wx;
	m[2][2] = 1.0f - xx - yy;
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a4e00
Vector& Vector::operator*=(const Matrix& p_m)
{
	float tx = ((p_m.m[0][1] * y) + (p_m.m[0][2] * z)) + (p_m.m[0][0] * x); // PORT: grouped as the original
	float ty = ((p_m.m[1][1] * y) + (p_m.m[1][2] * z)) + (p_m.m[1][0] * x); // PORT: grouped as the original
	float tz = ((p_m.m[2][1] * y) + (p_m.m[2][2] * z)) + (p_m.m[2][0] * x); // PORT: grouped as the original
	z = tz;
	y = ty;
	x = tx;
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a4e50
Vector& Vector::TransposedMatMul(const Matrix& p_m)
{
	float tx = ((p_m.m[1][0] * y) + (p_m.m[2][0] * z)) + (p_m.m[0][0] * x); // PORT: grouped as the original
	float ty = ((p_m.m[1][1] * y) + (p_m.m[2][1] * z)) + (p_m.m[0][1] * x); // PORT: grouped as the original
	float tz = ((p_m.m[1][2] * y) + (p_m.m[2][2] * z)) + (p_m.m[0][2] * x); // PORT: grouped as the original
	z = tz;
	y = ty;
	x = tx;
	return *this;
}

#ifndef LR2_X87
// PORT: the original adds the products in x87 registers, whose exponent range is wider: a product too small for a normal
// float is rounded once, when the sum is stored. SSE rounds each to a denormal first, and left 1e-45 where the original
// has 0 (bossmars). Done here 2^64 higher, for sums this small only.
static float TinySum(float p_a0, float p_a1, float p_a2, float p_b0, float p_b1, float p_b2)
{
	float sum = p_a0 * (p_b0 * 0x1p64f);
	sum += p_a1 * (p_b1 * 0x1p64f);
	sum += p_a2 * (p_b2 * 0x1p64f);
	return sum * 0x1p-64f;
}
#endif

// FUNCTION: LEGORACERS2 0x4a4ea0
Matrix& Matrix::GetMatMul(const Matrix& p_a, const Matrix& p_b)
{
	for (int i = 0; i < 3; i++) {
		float a0 = p_a.m[i][0];
		float a1 = p_a.m[i][1];
		float a2 = p_a.m[i][2];
		for (int j = 0; j < 3; j++) {
			float sum = a0 * p_b.m[0][j];
			sum += a1 * p_b.m[1][j];
			sum += a2 * p_b.m[2][j];
#ifndef LR2_X87
			if (fabsf(sum) < 0x1p-100f) {
				sum = TinySum(a0, a1, a2, p_b.m[0][j], p_b.m[1][j], p_b.m[2][j]);
			}
#endif
			m[i][j] = sum;
		}
	}
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a4f00
Matrix& Matrix::GetMatMulTransposedFirst(const Matrix& p_a, const Matrix& p_b)
{
	for (int i = 0; i < 3; i++) {
		float a0 = p_a.m[0][i];
		float a1 = p_a.m[1][i];
		float a2 = p_a.m[2][i];
		for (int j = 0; j < 3; j++) {
			float sum = a0 * p_b.m[0][j];
			sum += a1 * p_b.m[1][j];
			sum += a2 * p_b.m[2][j];
			m[i][j] = sum;
		}
	}
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a4f60
Matrix& Matrix::RotAnglesToMatrix(const Vector& p_angles)
{
	ExtFloat sx = sinf(p_angles.x); // PORT: not rounded, as in the original
	float cx = F32(cosf(p_angles.x)); // PORT: rounded, as in the original
	ExtFloat sy = sinf(p_angles.y); // PORT: not rounded, as in the original
	float cy = F32(cosf(p_angles.y)); // PORT: rounded, as in the original
	float sz = F32(sinf(p_angles.z)); // PORT: rounded, as in the original
	float cz = F32(cosf(p_angles.z)); // PORT: rounded, as in the original
	float sysx = sy * sx;
	float sycx = sy * cx;

	m[0][0] = cz * cy;
	m[0][1] = -(sz * cy);
	m[0][2] = sy;
	m[1][0] = (sysx * cz) + (sz * cx);
	m[1][1] = (-sysx * sz) + (cz * cx);
	m[1][2] = -(cy * sx);
	m[2][0] = (-sycx * cz) + (sz * sx);
	m[2][1] = (sycx * sz) + (cz * sx);
	m[2][2] = cy * cx;
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5040
Matrix& Matrix::Transpose(const Matrix& p_m)
{
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			m[i][j] = p_m.m[j][i];
		}
	}
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5080
Matrix& Matrix::CreateSkewSymTransSquared(const Vector& p_v)
{
	float xx = p_v.x * p_v.x;
	float yy = p_v.y * p_v.y;
	float zz = p_v.z * p_v.z;
	float xy = -(p_v.y * p_v.x);
	float xz = -(p_v.z * p_v.x);
	float yz = -(p_v.z * p_v.y);

	m[0][0] = yy + zz;
	m[1][1] = xx + zz;
	m[2][2] = xx + yy;
	m[0][1] = m[1][0] = xy;
	m[0][2] = m[2][0] = xz;
	m[2][1] = m[1][2] = yz;
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5110
Matrix& Matrix::operator+=(const Matrix& p_m)
{
	for (int i = 0; i < 3; i++) {
		m[i][0] += p_m.m[i][0];
		m[i][1] += p_m.m[i][1];
		m[i][2] += p_m.m[i][2];
	}
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5150
Matrix& Matrix::Invert(Matrix& p_m)
{
	float det = p_m.Determinant();
	float inv = 0.0f;
	if (det != 0.0f) {
		inv = 1.0f / det;
	}

	int idx[5] = {0, 1, 2, 0, 1};
	for (int i = 0; i < 3; i++) {
		int a = idx[i + 1];
		int b = idx[i + 2];
		for (int j = 0; j < 3; j++) {
			int c = idx[j + 1];
			int d = idx[j + 2];
			m[j][i] = ((p_m.m[a][c] * p_m.m[b][d]) - (p_m.m[a][d] * p_m.m[b][c])) * inv;
		}
	}
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5250
float Matrix::Determinant()
{
	float det = ((m[1][1] * m[2][2]) - (m[1][2] * m[2][1])) * m[0][0];
	det += ((m[1][2] * m[2][0]) - (m[1][0] * m[2][2])) * m[0][1];
	det += ((m[1][0] * m[2][1]) - (m[1][1] * m[2][0])) * m[0][2];
	return det;
}

// FUNCTION: LEGORACERS2 0x4a5290
void Matrix::CreateReorientationMatrix(const Vector& p_a, const Vector& p_b)
{
	Quaternion q;
	q.CreateReorientationQuat(p_a, p_b);
	*this = q;
}

// FUNCTION: LEGORACERS2 0x4a52c0
Matrix& Matrix::TransposedDiagMatMul(const MatDiag& p_d, const Matrix& p_m)
{
	const float* v = p_d.Diag;
	for (int i = 0; i < 3; i++) {
		float s = v[i];
		m[i][0] = s * p_m.m[0][i];
		m[i][1] = s * p_m.m[1][i];
		m[i][2] = s * p_m.m[2][i];
	}
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5310
float Quaternion::Normalise()
{
	float len = sqrtf(((V.x * V.x) + (V.y * V.y) + (V.z * V.z)) + (R * R));
	if (len == 0.0f) {
		return 0.0f;
	}

	float inv = 1.0f / len;
	V.x = inv * V.x;
	V.y = inv * V.y;
	V.z = inv * V.z;
	R = inv * R;
	return len;
}

// FloatToInt: maths.h.

// FUNCTION: LEGORACERS2 0x4a5380
cCompressedQuat& cCompressedQuat::operator=(const Quaternion& p_quat)
{
	m_X = FloatToInt(p_quat.V.x * 511.0f);
	m_Y = FloatToInt(p_quat.V.y * 511.0f);
	m_Z = FloatToInt(p_quat.V.z * 511.0f);
	m_NegW = p_quat.R < 0.0f;
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5440
Quaternion& Quaternion::operator=(const cCompressedQuat& p_packed)
{
	V.x = p_packed.m_X * (1.0f / 511.0f);
	V.y = p_packed.m_Y * (1.0f / 511.0f);
	V.z = p_packed.m_Z * (1.0f / 511.0f);

	float w = 1.0f - (V.x * V.x + V.y * V.y + V.z * V.z);
	if (w <= 0.0f) {
		w = 0.0f;
	}
	else {
		w = sqrt(w);
		if (p_packed.m_NegW) {
			w = -w;
		}
	}
	R = w;
	Normalise();
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5500
Quaternion& Quaternion::operator*=(const Quaternion& p_other)
{
	Vector a = p_other.V;
	Vector b = V;
	a *= R;
	b *= p_other.R;
	R = (p_other.R * R) - (((V.y * p_other.V.y) + (V.z * p_other.V.z)) + (V.x * p_other.V.x)); // PORT: grouped as the original
	V.Cross(V, p_other.V);
	V += b; // PORT: b before a, as the original adds them
	V += a;
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a55f0
Quaternion& Quaternion::operator=(const Matrix& p_m)
{
	float trace = (p_m.Get(4) + p_m.Get(8)) + p_m.Get(0); // PORT: grouped as the original
	if (trace >= 0.0f) {
		float s = sqrtf(trace + 1.0f);
		R = s * 0.5f;
		s = 0.5f / s;
		V.x = (p_m.Get(7) - p_m.Get(5)) * s;
		V.y = (p_m.Get(2) - p_m.Get(6)) * s;
		V.z = (p_m.Get(3) - p_m.Get(1)) * s;
	}
	else {
		int i = 0;
		if (p_m.Get(4) > p_m.Get(0)) {
			i = 1;
		}
		if (p_m.Get(8) > p_m.Get(i * 4)) {
			i = 2;
		}

		switch (i) {
		case 0: {
			float s = sqrtf(p_m.Get(0) - (p_m.Get(4) + p_m.Get(8)) + 1.0f);
			V.x = s * 0.5f;
			s = 0.5f / s;
			V.y = (p_m.Get(3) + p_m.Get(1)) * s;
			V.z = (p_m.Get(6) + p_m.Get(2)) * s;
			R = (p_m.Get(7) - p_m.Get(5)) * s;
			break;
		}
		case 1: {
			float s = sqrtf(p_m.Get(4) - (p_m.Get(0) + p_m.Get(8)) + 1.0f);
			V.y = s * 0.5f;
			s = 0.5f / s;
			V.z = (p_m.Get(7) + p_m.Get(5)) * s;
			V.x = (p_m.Get(3) + p_m.Get(1)) * s;
			R = (p_m.Get(2) - p_m.Get(6)) * s;
			break;
		}
		case 2: {
			float s = sqrtf(p_m.Get(8) - (p_m.Get(0) + p_m.Get(4)) + 1.0f);
			V.z = s * 0.5f;
			s = 0.5f / s;
			V.x = (p_m.Get(6) + p_m.Get(2)) * s;
			V.y = (p_m.Get(7) + p_m.Get(5)) * s;
			R = (p_m.Get(3) - p_m.Get(1)) * s;
			break;
		}
		}
	}
	return *this;
}

// FUNCTION: LEGORACERS2 0x4a5780
void Quaternion::LinearInterpolatation(const Quaternion& p_a, const Quaternion& p_b, float p_t)
{
	Quaternion b = p_b;
	if (b.V.Dot(p_a.V) + (b.R * p_a.R) < 0.0f) { // PORT: grouped as the original
		b.V.x *= -1.0f;
		b.V.y *= -1.0f;
		b.V.z *= -1.0f;
		b.R *= -1.0f;
	}

	V.LinearInterpolation(p_a.V, b.V, p_t);
	R = p_t * p_a.R + (1.0f - p_t) * b.R;
	Normalise();
}

// FUNCTION: LEGORACERS2 0x4a5850
void Quaternion::CreateLineOfSightOri(const Vector& p_from, const Vector& p_to, const Vector& p_up, int p_flag)
{
	Vector dir = p_from;
	dir -= p_to;
	float len = dir.GetLengthSquared();
	len = sqrtf(len);
	if (len == 0.0f) {
		return;
	}

	Vector up = p_up;
	dir /= len;
	CreateDirectionOri(dir, up, p_flag);
}

// FUNCTION: LEGORACERS2 0x4a5910
void Quaternion::CreateDirectionOri(const Vector& p_dir, Vector& p_up, int p_flag)
{
	Vector side;
	float len;

	if (p_flag) {
		Vector up = p_up;
		p_up.Cross(p_dir, up);
		len = p_up.GetLength();
		if (len == 0.0f) {
			return;
		}
		p_up /= len;

		side.Cross(p_up, p_dir);
		len = side.GetLength();
		if (len == 0.0f) {
			return;
		}
		side.x = side.x * (len = 1.0f / len);
		side.y = side.y * len;
		side.z = side.z * len;
	}
	else {
		side.Cross(p_up, p_dir);
		len = side.GetLength();
		if (len == 0.0f) {
			return;
		}
		side.x = side.x * (len = 1.0f / len);
		side.y = side.y * len;
		side.z = side.z * len;

		p_up.Cross(p_dir, side);
		len = p_up.GetLength();
		if (len == 0.0f) {
			return;
		}
		p_up /= len;
	}

	Matrix m;
	m.SetColumn(0, side.x, side.y, side.z);
	m.SetColumn(1, p_up.x, p_up.y, p_up.z);
	m.SetColumn(2, p_dir.x, p_dir.y, p_dir.z);
	*this = m;
}

// FUNCTION: LEGORACERS2 0x4a5b90
void Quaternion::CreateReorientationQuat(const Vector& p_a, const Vector& p_b)
{
	Vector axis;
	float d = p_a.DotXZY(p_b); // PORT: grouped as the original
	float c2 = (d + 1.0f) * 0.5f;
	float c = sqrt(c2);
	float s = sqrt(1.0f - c2);

	if (d < -0.999f) {
		// a and b are opposite: any axis perpendicular to a will do
		axis.Cross(Vector(0.0f, 1.0f, 0.0f), p_a);
		if (axis.GetLengthSquared() < 0.001f) {
			axis.Cross(Vector(1.0f, 0.0f, 0.0f), p_a);
		}
	}
	else {
		axis.Cross(p_a, p_b);
	}

	if (s < 0.00001f) {
		axis = Vector(0.0f, 0.0f, 0.0f);
	}
	else {
		axis.Normalise();
	}

	R = c;
	V.x = axis.x * s;
	V.y = axis.y * s;
	V.z = axis.z * s;
}

// FUNCTION: LEGORACERS2 0x4a5d20
void RotVectorAroundAnAxis(Vector& p_v, const Vector& p_axis, float p_angle, unsigned int p_normalise)
{
	Vector axis = p_axis;
	if (p_normalise) {
		axis.Normalise();
	}

	float half = p_angle * 0.5f;
	ExtFloat s = sinf(half); // PORT: not rounded, as in the original
	axis.x = axis.x * s;
	axis.y = axis.y * s;
	axis.z = axis.z * s;
	Quaternion q;
	q.V = axis;
	q.R = F32(cosf(half)); // PORT: rounded, as in the original
	Matrix m;
	m = q;
	p_v *= m;
}

// FUNCTION: LEGORACERS2 0x4a5dc0
int Power2(int p_n)
{
	for (int i = 0; i < 32; i++) {
		if (p_n <= 1 << i) {
			return 1 << i;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4a5df0
int Power2Shift(int p_n)
{
	int i = 0;
	if (p_n) {
		while (!(p_n & 1)) {
			p_n >>= 1;
			i++;
		}
	}
	return i;
}

// FUNCTION: LEGORACERS2 0x4a5e10
void InitSineTable(float* p_table, int p_count)
{
	float inv = 1.0f / p_count;
	for (int i = 0; i < p_count; i++) {
		p_table[i] = sinf(i * g_pi * inv * 2.0f);
	}
}

extern "C" int __cdecl rand(void); // for the stand-ins

// STAND-IN, size fitted: PS2 Matrix::CreateSkewSymmetric is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (80 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
Matrix& Matrix::CreateSkewSymmetric(const Vector& p_v)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++;

	return *(Matrix*) 0;
}
