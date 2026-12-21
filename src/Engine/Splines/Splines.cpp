#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Splines/Splines.h"

#include <math.h>

#include "Game Code/Load World.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Core/Debug Handling.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Direct3D/D3D Buffers.h"
#include "Engine/Render/Texture UV.h"
#include "Engine/Splines/ControlPoints.h"

// match-only GUARD-PAD (rules D35, D37): 16 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15;
};

// Static initialisers of this unit: 0x4d0b40/0x4d0b50 (2 pi, from maths.h), 0x4d0b60/0x4d0b70 (the factory),
// 0x4d0bd0/0x4d0be0 (gMySpline), 0x4d0c00/0x4d0c10 (DefaultOrientation), 0x4d0c60/0x4d0c70 (the
// model name). The unit ends at 0x4d2c90 with the occlusion unit's 2 pi pair.

// The spline points as the constructor allocates them: new[] of an inline default constructor.
struct sSplinePointNew : public sSplinePoint {
	sSplinePointNew()
	{
		m_Pos = DefaultPosition;
		m_Up = DefaultNormal;
		m_Flags = 0;
	}
};

// GLOBAL: LEGORACERS2 0x67b7a8
cRegisterSpline RegisterSpline = cRegisterSpline("cSpline");

// GLOBAL: LEGORACERS2 0x54ab28
cObjectFactory* pRegisterSpline = &RegisterSpline;

// GLOBAL: LEGORACERS2 0x67b798
short cSpline::MaterialIndex; // material of the path model

// GLOBAL: LEGORACERS2 0x67b7c4
short cSpline::BitMapNum; // arrow texture

// The initialisers 0x4d0be0 / 0x4d0c10 / 0x4d0c70 follow the factory function.
// GLOBAL: LEGORACERS2 0x67b710
cCubicSpline gMySpline(3, 1.2f);

// GLOBAL: LEGORACERS2 0x67b700
Quaternion DefaultOrientation = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);

// GLOBAL: LEGORACERS2 0x67b7c8
sFileName DummyFilename = sFileName("Game Data\\Editor Only\\Control Point\\Models\\1 meter white diamond.MD2");

// FUNCTION: LEGORACERS2 0x4d0c80
cSpline::cSpline(sInitSpline* p_desc)
	: cObject(tGeneralM2, p_desc, 0), m_pPoints(0), m_Closed(p_desc->m_Closed),
	  m_Count(p_desc->m_Count), m_Tension(p_desc->m_Tension),
	  m_pModel(0)
{
	// members in the init list: the orig stores the vptr after them
	m_CacheLast = -1;
	m_CacheSegment = -1;
	int count = m_Count;

	m_pPoints = new sSplinePointNew[count];
	m_pBasis = new cCubicSpline(tSplineCardinal, m_Tension);
	for (int i = 0; i < m_Count; i++) {
		m_pPoints[i] = p_desc->m_Points[i];
	}

	CalculateSplineLength();
	if (cApplication::GetApp()->IsEditor()) {
		if (m_Count < 2) {
			Fatal("Not enough control points");
		}

		Vector zero;
		zero.x = 0;
		zero.y = 0;
		zero.z = 0;
		CreateRenderObject(DummyFilename, &zero, &DefaultOrientation, 1);
		cModel* model = new cModel;
		m_pModel = model;
		MakeModel(model);
		pRenderObject->pModel = m_pModel;
	}
}

// FUNCTION: LEGORACERS2 0x4d0e90
void cSpline::InitialiseObject()
{
	cObject::InitialiseObject();
	for (int i = 0; i < m_Count; i++) {
		m_pPoints[i] = ((sInitSpline*) pDesc)->m_Points[i];
	}

	CalculateSplineLength();
	m_CacheLast = -1;
	m_CacheSegment = -1;
}

// FUNCTION: LEGORACERS2 0x4ba270 FOLDED
void cSpline::ShutDownObject()
{
	cObject::ShutDownObject();
}

// SYNTHETIC: LEGORACERS2 0x4d0e70
// cSpline::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4d0ee0
cSpline::~cSpline()
{
	if (cApplication::GetApp()->IsEditor() && pRenderObject) {
		pRenderObject->ShutDown();
		DeleteRenderObject();
		gpRenderer->UnloadMaterial(MaterialIndex);
		gpRenderer->UnloadTexture(BitMapNum, 1);
	}

	operator delete(m_pBasis);
	operator delete(m_pPoints);
}


// FUNCTION: LEGORACERS2 0x4d0f60
void cSpline::GetPoint(Vector& p_out, int p_index, float p_t) const
{
	int next = GetNextIndex(p_index);

	if (m_pPoints[p_index].m_Flags & 1) {
		p_out = m_pPoints[next].m_Pos;
		p_out -= m_pPoints[p_index].m_Pos;
		p_out *= p_t;
		p_out += m_pPoints[p_index].m_Pos;
		return;
	}

	int prev;
	if (p_index > 0) {
		prev = p_index - 1;
	}
	else if (m_Closed != 0) {
		prev = m_Count - 1;
	}
	else {
		prev = 0;
	}

	int next2 = GetNextIndex(next);

	float* b = m_pBasis->m_M;
	float w0 = b[0];
	float w1 = b[4];
	float w2 = b[8];
	float w3 = b[12];
	if (p_t != 0.0f) {
		float t2 = p_t * p_t;
		float t3 = t2 * p_t;
		w0 = t3 * b[3] + t2 * b[2] + p_t * b[1] + w0;
		w1 = t3 * b[7] + t2 * b[6] + p_t * b[5] + w1;
		w2 = t3 * b[11] + t2 * b[10] + p_t * b[9] + w2;
		w3 = t3 * b[15] + t2 * b[14] + p_t * b[13] + w3;
	}

	p_out = m_pPoints[prev].m_Pos;
	p_out *= w0;
	p_out.AddScaled(m_pPoints[p_index].m_Pos, w1);
	p_out.AddScaled(m_pPoints[next].m_Pos, w2);
	p_out.AddScaled(m_pPoints[next2].m_Pos, w3);
}

// FUNCTION: LEGORACERS2 0x4d11c0
void cSpline::GetDirection(Vector& p_out, int p_index, float p_t) const
{
	int next = GetNextIndex(p_index);

	if (m_pPoints[p_index].m_Flags & 1) {
		p_out = m_pPoints[next].m_Pos;
		p_out -= m_pPoints[p_index].m_Pos;
		return;
	}

	int prev;
	if (p_index > 0) {
		prev = p_index - 1;
	}
	else if (m_Closed != 0) {
		prev = m_Count - 1;
	}
	else {
		prev = 0;
	}

	int next2 = GetNextIndex(next);

	float t2 = p_t * p_t;
	float w0 = t2 * m_pBasis->m_D[3] + p_t * m_pBasis->m_D[2] + m_pBasis->m_D[1];
	float w1 = t2 * m_pBasis->m_D[7] + p_t * m_pBasis->m_D[6] + m_pBasis->m_D[5];
	float w2 = t2 * m_pBasis->m_D[11] + p_t * m_pBasis->m_D[10] + m_pBasis->m_D[9];
	float w3 = t2 * m_pBasis->m_D[15] + p_t * m_pBasis->m_D[14] + m_pBasis->m_D[13];
	p_out = m_pPoints[prev].m_Pos;
	p_out *= w0;
	p_out.AddScaled(m_pPoints[p_index].m_Pos, w1);
	p_out.AddScaled(m_pPoints[next].m_Pos, w2);
	p_out.AddScaled(m_pPoints[next2].m_Pos, w3);
}

// FUNCTION: LEGORACERS2 0x4d1390
void cSpline::GetNormal(Vector& p_out, int p_index, float p_t) const
{
	int next = GetNextIndex(p_index);

	if (m_pPoints[p_index].m_Flags & 1) {
		p_out = m_pPoints[next].m_Up;
		p_out -= m_pPoints[p_index].m_Up;
		p_out *= p_t;
		p_out += m_pPoints[p_index].m_Up;
		return;
	}

	int prev;
	if (p_index > 0) {
		prev = p_index - 1;
	}
	else if (m_Closed != 0) {
		prev = m_Count - 1;
	}
	else {
		prev = 0;
	}

	int next2 = GetNextIndex(next);

	float t2 = p_t;
	t2 *= p_t;
	float* b = m_pBasis->m_M;
	float t3 = t2;
	t3 *= p_t;
	float w0 = t3 * b[3] + t2 * b[2] + p_t * b[1] + b[0];
	float w1 = t3 * b[7] + t2 * b[6] + p_t * b[5] + b[4];
	float w2 = t3 * b[11] + t2 * b[10] + p_t * b[9] + b[8];
	float w3 = t3 * b[15] + t2 * b[14] + p_t * b[13] + b[12];
	p_out = m_pPoints[prev].m_Up;
	p_out *= w0;
	p_out.AddScaled(m_pPoints[p_index].m_Up, w1);
	p_out.AddScaled(m_pPoints[next].m_Up, w2);
	p_out.AddScaled(m_pPoints[next2].m_Up, w3);
}

// FUNCTION: LEGORACERS2 0x4d15e0
cCubicSpline::cCubicSpline(int p_type, float p_param)
	: m_Param(p_param), m_Type(p_type)
{
	CreateBasisMatrix();
}

// FUNCTION: LEGORACERS2 0x4d1610
void cCubicSpline::CreateBasisMatrix()
{
	switch (m_Type) {
	case tSplineBSpline:
		m_M[0] = 0.166667f;
		m_M[1] = -0.5f;
		m_M[2] = 0.5f;
		m_M[3] = -0.166667f;
		m_M[4] = 0.666667f;
		m_M[5] = 0.0f;
		m_M[6] = -1.0f;
		m_M[7] = 0.5f;
		m_M[8] = 0.166667f;
		m_M[9] = 0.5f;
		m_M[10] = 0.5f;
		m_M[11] = -0.5f;
		m_M[12] = 0.0f;
		m_M[13] = 0.0f;
		m_M[14] = 0.5f;
		m_M[15] = 0.166667f;
		break;
	case tSplineCatmullRom:
		m_M[0] = 0.0f;
		m_M[1] = -0.5f;
		m_M[2] = 1.0f;
		m_M[3] = -0.5f;
		m_M[4] = 1.0f;
		m_M[5] = 0.0f;
		m_M[6] = -2.5f;
		m_M[7] = 1.5f;
		m_M[8] = 0.0f;
		m_M[9] = 0.5f;
		m_M[10] = 2.0f;
		m_M[11] = -1.5f;
		m_M[12] = 0.0f;
		m_M[13] = 0.0f;
		m_M[14] = -0.5f;
		m_M[15] = 0.5f;
		break;
	case tSplineBezier:
		m_M[0] = 1.0f;
		m_M[1] = -3.0f;
		m_M[2] = 3.0f;
		m_M[3] = -1.0f;
		m_M[4] = 0.0f;
		m_M[5] = 3.0f;
		m_M[6] = -6.0f;
		m_M[7] = 3.0f;
		m_M[8] = 0.0f;
		m_M[9] = 0.0f;
		m_M[10] = 3.0f;
		m_M[11] = -3.0f;
		m_M[12] = 0.0f;
		m_M[13] = 0.0f;
		m_M[14] = 0.0f;
		m_M[15] = 1.0f;
		break;
	default: {
		float scale = m_Param;
		m_M[0] = 0.0f;
		m_M[1] = -1.0f / scale;
		m_M[2] = 2.0f / scale;
		m_M[3] = -1.0f / scale;
		m_M[4] = 1.0f;
		m_M[5] = 0.0f;
		m_M[6] = 1.0f / scale - 3.0f;
		m_M[7] = 2.0f - 1.0f / scale;
		m_M[8] = 0.0f;
		m_M[9] = 1.0f / scale;
		m_M[10] = 3.0f - 2.0f / scale;
		m_M[11] = 1.0f / scale - 2.0f;
		m_M[12] = 0.0f;
		m_M[13] = 0.0f;
		m_M[14] = -1.0f / scale;
		m_M[15] = 1.0f / scale;
		break;
	}
	}

	CreateFirstDerivative();
}

// FUNCTION: LEGORACERS2 0x4d17d0
void cCubicSpline::CreateFirstDerivative()
{
	for (int i = 0; i < 16; i += 4) {
		m_D[i] = 0.0f;
		m_D[i + 1] = m_M[i + 1];
		m_D[i + 2] = m_M[i + 2] + m_M[i + 2];
		m_D[i + 3] = m_M[i + 3] * 3.0f;
	}
}

// FUNCTION: LEGORACERS2 0x4d1800
void cSpline::UpdateNormal(Vector& p_tangent, Vector* p_up)
{
	Vector saved = *p_up;
	Vector c;
	c.Cross(p_tangent, *p_up);
	p_up->Cross(c, p_tangent);
	if (p_up->GetLengthSquared() != 0.0f) {
		p_up->Normalise();
	}
	else {
		*p_up = saved;
	}
}

// FUNCTION: LEGORACERS2 0x4d18c0
void LoadSplineMaterial(short* p_material, short* p_texture)
{
	cShadeProps desc;
	desc.m_Emissive = 1.0f;
	desc.m_Diffuse = cRGBA(0x2e, 0x2e, 0x2e, 0x2e);
	desc.m_Ambient = cRGBA(0xff, 0xff, 0xff, 0xff);
	desc.m_Specular = cRGBA(0xff, 0xff, 0xff, 0xff);
	desc.m_Power = 0.2f;
	desc.m_Opacity = 0.0f;
	desc.m_Blend = tNotTransparent;
	*p_material = gpRenderer->LoadMaterial(desc, 1);
	sFileName unused;
	*p_texture = gpRenderer->LoadTexture("Game Data\\Editor Only\\Common\\Textures\\Arrow.tga", tMapTypeBase, -1, 1, 1);
}

// FUNCTION: LEGORACERS2 0x4d1980
void cSpline::MakeSectionVertices(int& p_cursor, int p_index) const
{
	for (int i = 1; i <= 8; i++) {
		float t = (float) i * 0.125f;
		Vector pos;
		Vector up;
		Vector tangent;
		GetPoint(pos, p_index, t);
		GetNormal(up, p_index, t);
		GetDirection(tangent, p_index, t);
		UpdateNormal(tangent, &up);
		AddVerticesForCrossSection(p_cursor, pos, tangent, up);
	}
}

// FUNCTION: LEGORACERS2 0x4d1a20
float cSpline::CalculateSplineLength()
{
	float total = 0.0f;
	int count = m_Count;
	if (m_Closed == 0) {
		count--;
	}

	for (int i = 0; i < count; i++) {
		total = CalculateCurveLength(i, 1.0f, 0.0f, 1) + total;
	}

	m_Length = total;
	return total;
}

// FUNCTION: LEGORACERS2 0x4d1a70
float cSpline::ReCalculateSplineLength()
{
	float total = 0.0f;
	int count = m_Count;
	if (m_Closed == 0) {
		count--;
	}

	if (count > 0) {
		float* length = &m_pPoints[0].m_Length;
		do {
			total = total + *length;
			length += 8;
			count--;
		} while (count != 0);
	}

	return m_Length = total;
}

// STAND-IN: PS2 cCubicSpline::GetCurve is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Name and parameters are PS2's, the body is a reconstruction. Its place agrees with the order of PS2's list of
// unreferenced symbols; within that it is fitted to the ICF fold survivors, which is not evidence
// (layout rules section 12).
// Size evidence: none.
float cCubicSpline::GetCurve(int p_index, float p_t)
{
	return ((m_M[12 + p_index] * p_t + m_M[8 + p_index]) * p_t + m_M[4 + p_index]) * p_t + m_M[p_index];
}

// FUNCTION: LEGORACERS2 0x4d1aa0
float cSpline::CalculateCurveLength(int p_index, float p_t, float p_t0, int p_store)
{
	if (p_t == 0.0f) {
		if (p_store != 0) {
			m_pPoints[p_index].m_Length = 0.0f;
		}

		return 0.0f;
	}

	if (p_index != m_CacheSegment) {
		m_CacheLast = -1;
	}

	m_CacheSegment = p_index;
	sSplinePoint* point = &m_pPoints[p_index];
	Vector delta; // UNSURE-INIT
	delta = point->m_Pos;
	int next = GetNextIndex(p_index);

	if (next == p_index) {
		if (p_store != 0) {
			m_pPoints[p_index].m_Length = 0.0f;
		}

		return 0.0f;
	}

	Vector end; // UNSURE-INIT
	end = m_pPoints[next].m_Pos;
	// flag bit of a point whose segment to the next is straight
	const unsigned k_linearFlag = 1;
	if (point->m_Flags & k_linearFlag) {
		Vector dir = end;
		dir -= delta;
		dir *= p_t;
		float length = sqrtf(dir.DotXZY(dir)); // PORT: grouped as the original
		if (p_store != 0) {
			m_pPoints[p_index].m_Length = length;
		}

		return length;
	}

	// A curve: summed in steps, the steps of the last query are cached.
	// number of steps per unit of curve parameter
	const int k_numSteps = 16;
	const float k_step = 1.0f / (float)k_numSteps; // the static below is initialised at run time from this constant
	static float Stepper = k_step;
	float total = 0.0f;
	float s = p_t0;
	Vector pos; // UNSURE-INIT
	pos = delta;
	int i = 0;
	int inRange = 1;
	if (p_t0 < p_t) {
		do {
			s = Stepper + s;
			if (s > p_t) {
				inRange = 0;
				s = p_t;
			}

			if (i <= m_CacheLast && inRange) {
				pos = m_Cache[i];
				total = total + m_CacheLen[i];
			}
			else {
				Vector cur;
				GetPoint(cur, p_index, s);
				Vector diff = cur;
				diff -= pos;
				float seg = sqrtf(diff.DotXZY(diff)); // PORT: grouped as the original
				pos = cur;
				total = seg + total;
				if (inRange) {
					m_Cache[i] = cur;
					m_CacheLen[i] = seg;
					m_CacheLast = i;
				}
			}

			i++;
		} while (s < p_t);
	}

	if (p_store != 0) {
		m_pPoints[p_index].m_Length = total;
	}

	return total;
}

// FUNCTION: LEGORACERS2 0x4d1d90
float cSpline::GetPointAtDistance(Vector& p_out, float p_distance, int& p_index)
{
	if (p_distance > m_Length) {
		if (m_Closed) {
			p_distance -= m_Length;
		}
		else {
			p_distance = m_Length;
		}
	}
	else if (p_distance < 0.0f) {
		if (m_Closed) {
			p_distance += m_Length;
		}
		else {
			p_distance = 0.0f;
		}
	}

	int count = m_Count;
	float acc = 0;
	int index = 0;
	if (m_Closed == 0) {
		count--;
	}

	// p_distance is wrapped or clamped in place; only the search loop sets the found segment\'s start.
	float start;
	while (acc <= p_distance) {
		start = acc;
		acc += m_pPoints[index].m_Length;
		index++;
		if (index == count) {
			break;
		}
	}

	float dist = p_distance - start;
	index--;
	float invLength = 1.0f / m_pPoints[index].m_Length;
	float t = invLength * dist;
	float got = dist;
	float error = 0.0f;
	float high = dist + 0.01f;
	float previous;
	float older;
	for (int iteration = 0; iteration < 6; iteration++) {
		previous = error;
		error = dist - got;
		float next;
		if (iteration < 2) {
			older = t;
			next = error * invLength + t;
			t = next;
		}
		else {
			if (error == previous) {
				next = (older + t) * 0.5f;
			}
			else {
				float ratio = error / previous;
				next = (t - ratio * older) / (1.0f - ratio);
			}

			older = t;
			t = next;
		}

		if (t < 0.0f) {
			t = 0.0f;
		}
		else if (t > 1.0f) {
			t = 1.0f;
		}

		got = CalculateCurveLength(index, t, 0.0f, 0);
		if (got <= high && got >= dist - 0.01f) {
			break;
		}
	}

	GetPoint(p_out, index, t);
	p_index = index;
	return t;
}

// STAND-IN: PS2 cCubicSpline::CalcLenIntegral is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Name and parameters are PS2's, the body is a reconstruction. Its place agrees with the order of PS2's list of
// unreferenced symbols; within that it is fitted to the ICF fold survivors, which is not evidence
// (layout rules section 12).
// Size evidence: none.
float cCubicSpline::CalcLenIntegral(float p_a, float p_b, float p_c, float p_d)
{
	return ((p_a * p_d / 3.0f + p_b * 0.5f) * p_d + p_c) * p_d;
}

// FUNCTION: LEGORACERS2 0x4d1f70
void cSpline::MakeInitialVertices(int* p_cursor)
{
	Vector pos;
	Vector tangent;
	GetPoint(pos, 0, 0.0f);
	GetDirection(tangent, 0, 0.0f);
	AddVerticesForCrossSection(*p_cursor, pos, tangent, m_pPoints[0].m_Up);
}

// Vertex writers of the eight-vertex quad pair (AddVerticesForCrossSection); every value goes through one Vector there.
// FUNCTION: LEGORACERS2 0x4d1fc0
void cSpline::AddVerticesForCrossSection(int& p_cursor, const Vector& p_pos, const Vector& p_tangent, const Vector& p_up) const
{
	Vector t; // one scratch vector for every position, negated normal and uv pair 
	Vector side;
		side.Cross(p_tangent, p_up);
	if (side.GetLengthSquared() == 0.0f) {
		side = Vector(0.0f, 1.0f, 0.0f);
	}
	else {
		side.Normalise();
	}
	side *= 0.5f;

	cSourceVertexBuffer source(0xb, 8, 2, 4);

	// Eight vertices: the top side on the left, then the right (position, normal, texture coordinates).
	t.Set(side.x + p_pos.x, side.y + p_pos.y, side.z + p_pos.z);
	source.SetVector(0, t);
	source.SetNormal(0, p_up);
	t.x = 0.0f;
	t.y = 1.0f;
	source.SetTextureCoord(0, *(const sPoint*) &t);
	t.Set(side.x + p_pos.x, side.y + p_pos.y, side.z + p_pos.z);
	source.SetVector(1, t);
	t.Set(-p_up.x, -p_up.y, -p_up.z);
	source.SetNormal(1, t);
	t.x = 0.89f;
	t.y = 0.88f;
	source.SetTextureCoord(1, *(const sPoint*) &t);
	t.Set(side.x + p_pos.x, side.y + p_pos.y, side.z + p_pos.z);
	source.SetVector(2, t);
	source.SetNormal(2, p_up);
	t.x = 0.0f;
	t.y = 0.0f;
	source.SetTextureCoord(2, *(const sPoint*) &t);
	t.Set(side.x + p_pos.x, side.y + p_pos.y, side.z + p_pos.z);
	source.SetVector(3, t);
	t.Set(-p_up.x, -p_up.y, -p_up.z);
	source.SetNormal(3, t);
	t.x = 0.88f;
	t.y = 0.88f;
	source.SetTextureCoord(3, *(const sPoint*) &t);
	t.Set(p_pos.x - side.x, p_pos.y - side.y, p_pos.z - side.z);
	source.SetVector(4, t);
	source.SetNormal(4, p_up);
	t.x = 1.0f;
	t.y = 1.0f;
	source.SetTextureCoord(4, *(const sPoint*) &t);
	t.Set(p_pos.x - side.x, p_pos.y - side.y, p_pos.z - side.z);
	source.SetVector(5, t);
	t.Set(-p_up.x, -p_up.y, -p_up.z);
	source.SetNormal(5, t);
	t.x = 0.89f;
	t.y = 0.89f;
	source.SetTextureCoord(5, *(const sPoint*) &t);
	t.Set(p_pos.x - side.x, p_pos.y - side.y, p_pos.z - side.z);
	source.SetVector(6, t);
	source.SetNormal(6, p_up);
	t.x = 1.0f;
	t.y = 0.0f;
	source.SetTextureCoord(6, *(const sPoint*) &t);
	t.Set(p_pos.x - side.x, p_pos.y - side.y, p_pos.z - side.z);
	source.SetVector(7, t);
	t.Set(-p_up.x, -p_up.y, -p_up.z);
	source.SetNormal(7, t);
	t.x = 0.88f;
	t.y = 0.89f;
	source.SetTextureCoord(7, *(const sPoint*) &t);

	(m_pModel->pDetailLevels->pRenderGroups[0].pVertexBuffer)->AddVertices(source, p_cursor);
	p_cursor = p_cursor + 8;
}

// 10000.0f, the radius of the generated models (defined in AI System.cpp); loaded, not folded, in the original.

// FUNCTION: LEGORACERS2 0x4d2670
void cSpline::MakeModel(cModel* p_model)
{
	if (m_Count < 2) {
		return;
	}

	LoadSplineMaterial(&MaterialIndex, &BitMapNum);
	p_model->ModelID = 0x314c444d;
	p_model->SetNumGroups(1);
	p_model->GetGroups()->NumRenderGroups = 2;
	p_model->GetGroups()->pRenderGroups = new cRenderGroup[2];

	p_model->GetGroups()->GetRenderGroups()[0].FUN_inline_SetMaterial(MaterialIndex);
	p_model->GetGroups()->GetRenderGroups()[0].FUN_inline_GetLayers()->FUN_inline_Reset(1);
	p_model->GetGroups()->GetRenderGroups()[0].FUN_inline_GetLayers()->FUN_inline_AddLayer(0, BitMapNum, 0, 3);

	int segments = m_Closed != 0 ? m_Count : m_Count - 1;

	// A shift here and `* 8` below: the original computes the product twice from `segments` (kept in memory).
	int quads = segments << 3;
	p_model->GetGroups()->GetRenderGroups()[0].FUN_inline_SetNumPrims(quads * 4);
	p_model->GetGroups()->GetRenderGroups()[0].FUN_inline_SetNumVertices(quads * 8);
	if (m_Closed == 0) {
		p_model->GetGroups()->GetRenderGroups()[0].NumVertices += 8;
	}

	cRenderGroup* mesh = p_model->GetGroups()->GetRenderGroups();
	mesh->FUN_inline_SetVertices(gpRenderer->CreateVertexBuffer(0xb, mesh->FUN_inline_GetNumVertices(), 1, 1));
	unsigned short k; // one counter for the three index / vertex loops
	int cursor = 0;
	if (m_Closed == 0) {
		MakeInitialVertices(&cursor);
	}

	int i;
	for (i = 0; i < m_Count - 1; i++) {
		MakeSectionVertices(cursor, i);
	}

	if (m_Closed != 0) {
		MakeSectionVertices(cursor, m_Count - 1);
	}

	mesh = p_model->GetGroups()->GetRenderGroups();
	int numIndices = mesh->GetNumIndices(tTriangleListPrimitive);
	mesh->FUN_inline_SetIndices(gpRenderer->CreatePrimitiveBuffer(tTriangleListPrimitive, numIndices));
	if (p_model->GetGroups()->GetRenderGroups()[0].OpenIndices(p_model->GetGroups()->GetRenderGroups()[0].GetNumIndices(tTriangleListPrimitive), 1) == 1) {
		int total = segments * 8;
		if (m_Closed != 0) {
			total--;
		}

		k = 0;
		unsigned short idx[12];
		for (k = 0; k < total; k++) {
			idx[0] = k * 8 + 2;
			idx[1] = k * 8 + 8;
			idx[2] = k * 8 + 6;
			idx[3] = k * 8 + 6;
			idx[4] = k * 8 + 8;
			idx[5] = k * 8 + 12;
			idx[6] = k * 8 + 3;
			idx[7] = k * 8 + 7;
			idx[8] = k * 8 + 9;
			idx[9] = k * 8 + 9;
			idx[10] = k * 8 + 7;
			idx[11] = k * 8 + 13;
			p_model->GetGroups()->GetRenderGroups()[0].FUN_inline_GetIndices()->FUN_inline_AddIndices(idx, sizeof(idx) / 2);
		}

		if (m_Closed != 0) {
			short e = (short) k;
			idx[0] = e * 8 + 2;
			idx[1] = 0;
			idx[2] = e * 8 + 6;
			idx[3] = e * 8 + 6;
			idx[4] = 0;
			idx[5] = 4;
			idx[6] = e * 8 + 3;
			idx[7] = e * 8 + 7;
			idx[8] = 1;
			idx[9] = 1;
			idx[10] = e * 8 + 7;
			idx[11] = 5;
			p_model->GetGroups()->GetRenderGroups()[0].FUN_inline_GetIndices()->FUN_inline_AddIndices(idx, sizeof(idx) / 2);
		}

		p_model->GetGroups()->GetRenderGroups()[0].pPrimitiveBuffer->Close(1, 1);
	}

	// Mesh 1: a line from every control point to the point plus its up vector.
	mesh = &p_model->GetGroups()->GetRenderGroups()[1];
	mesh->FUN_inline_SetMaterial(MaterialIndex);
	mesh->FUN_inline_GetLayers()->FUN_inline_Reset(1);
	mesh->FUN_inline_GetLayers()->FUN_inline_AddLayer(0, -1, 0, 3);
	mesh->FUN_inline_SetNumPrims(m_Count);
	mesh->FUN_inline_SetNumVertices(m_Count * 2);
	cVertexBuffer* vertices = gpRenderer->CreateVertexBuffer(0xb, mesh->FUN_inline_GetNumVertices(), 1, 0);
	mesh->pVertexBuffer = vertices;
	if (vertices->Open(0, 0, 1, 0) == 1) {
		(mesh->FUN_inline_GetVertices())->SetVertex(0);
		for (k = 0; k < m_Count; k++) {
			(mesh->FUN_inline_GetVertices())->SetVector(m_pPoints[k].m_Pos);
			Vector normal(0.0f, 0.0f, 1.0f);
			(mesh->FUN_inline_GetVertices())->SetNormal(normal);
			cTextureUV uv;
			uv.U = 0.0f;
			uv.V = 0.0f;
			(mesh->FUN_inline_GetVertices())->SetTextureCoord(0, uv);
			(mesh->FUN_inline_GetVertices())->SetNextVertex();
			Vector end(m_pPoints[k].m_Up.x + m_pPoints[k].m_Pos.x, m_pPoints[k].m_Up.y + m_pPoints[k].m_Pos.y, m_pPoints[k].m_Up.z + m_pPoints[k].m_Pos.z);
			(mesh->FUN_inline_GetVertices())->SetVector(end);
			Vector normal2(0.0f, 0.0f, 1.0f);
			(mesh->FUN_inline_GetVertices())->SetNormal(normal2);
			cTextureUV uv2;
			uv2.U = 0.0f;
			uv2.V = 0.0f;
			(mesh->FUN_inline_GetVertices())->SetTextureCoord(0, uv2);
			(mesh->FUN_inline_GetVertices())->SetNextVertex();
		}

		(mesh->FUN_inline_GetVertices())->Close(1);
	}

	cPrimitiveBuffer* lines = gpRenderer->CreatePrimitiveBuffer(tLineListPrimitive, mesh->GetNumIndices(tLineListPrimitive));
	mesh->pPrimitiveBuffer = lines;
	if (lines->Open(0, 0, 1) == 1) {
		for (k = 0; k < m_Count; k++) {
			unsigned short pair[2];
			pair[0] = k * 2;
			pair[1] = k * 2 + 1;
			mesh->FUN_inline_GetIndices()->FUN_inline_AddIndices(pair, sizeof(pair) / 2);
		}

		mesh->pPrimitiveBuffer->Close(1, 1);
	}

	p_model->FUN_inline_SetRadius(cModel::MAX_RADIUS);
}
