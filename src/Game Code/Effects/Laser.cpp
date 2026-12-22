#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Laser.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Render/Renderer.h"

// Static initialisers: 0x478100 (2 pi, from maths.h), 0x478830 (g_laserUV), 0x478ba0 (the factory).

// FUNCTION: LEGORACERS2 0x478110
cLaserEffect::cLaserEffect(sInitLaser* p_desc)
	: cObject(tGeneral, p_desc, 0),
	  m_Start(p_desc->m_Start),
	  m_End(p_desc->m_End),
	  m_CurveType(p_desc->m_CurveType),
	  m_Color(p_desc->m_Rgba),
	  m_Count(p_desc->m_SegmentCount), m_TubeRadius(p_desc->m_TubeRadius), m_SpiralRadius(p_desc->m_SpiralRadius),
	  m_SpiralTurns(p_desc->m_SpiralTurns)
{
	m_Dir = m_End;
	m_Dir -= m_Start;
	m_Dir.Normalise();
	m_Curve.m_Type = p_desc->m_CurveType;
	m_Curve.m_Offset = p_desc->m_Offset;
	m_Curve.m_Amplitude = p_desc->m_Amplitude;
	m_Curve.m_Phase = p_desc->m_Phase;
	m_Curve.m_Frequency = p_desc->m_Frequency;
	if (p_desc->m_TailFraction != 0.0f) {
		m_TailAlphaStep = FloatToInt(255.0f / ((float) m_Count * p_desc->m_TailFraction));
	}
	else {
		m_TailAlphaStep = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x478270
// cLaserEffect::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x478290
cLaserEffect::~cLaserEffect()
{
}

// FUNCTION: LEGORACERS2 0x4782a0
void cLaserEffect::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_pBolts = new cQuadRing[m_Count];

		Vector delta = m_End;
		delta -= m_Start;
		float step = TWOPI * m_SpiralTurns / m_Count;

		Vector perp;
		PerpendicularVector(perp, m_Dir);

		int i = 0;
		float angle = 0.0f;
		float nextAngle;
		for (; i < m_Count; i++, angle = nextAngle) {
			float startFraction = (float) i / (float) m_Count;
			float endFraction = (float) (i + 1) / (float) m_Count;

			Vector centreA = delta;
			Vector offsetA = perp;
			centreA *= startFraction;
			centreA += m_Start;
			RotVectorAroundAnAxis(offsetA, m_Dir, angle, 0);
			offsetA *= m_SpiralRadius;
			centreA += offsetA;

			Vector centreB = delta;
			centreB *= endFraction;
			centreB += m_Start;
			Vector offsetB = perp;
			nextAngle = angle + step;
			RotVectorAroundAnAxis(offsetB, m_Dir, nextAngle, 0);
			offsetB *= m_SpiralRadius;
			centreB += offsetB;

			cVectorRing ringA;
			cVectorRing ringB;
			ringA.Build(centreA, m_Dir, m_TubeRadius);
			ringB.Build(centreB, m_Dir, m_TubeRadius);
			m_pBolts[i].Build(ringA, ringB, m_Color);
		}

		if (m_TailAlphaStep == 0) {
			m_pCurveObj = CreateWave(&m_Curve);
		}
		else {
			float half = (float) m_Count * 0.5f;
			m_Curve.m_Offset = half;
			m_Curve.m_Amplitude = half;
			m_pCurveObj = CreateWave(&m_Curve);
		}
	}

	cObject::InitialiseObject();
	m_Time = 0.0f;
}

// FUNCTION: LEGORACERS2 0x478620
void cLaserEffect::ShutDownObject()
{
	cObject::ShutDownObject();
	if (m_pCurveObj) {
		delete m_pCurveObj; // the virtual deleting destructor (slot 0)
	}
	delete m_pBolts;
}

// FUNCTION: LEGORACERS2 0x478650
int cLaserEffect::UpdateObject(float p_time)
{
	p_time = p_time + m_Time;
	m_Time = p_time;
	int intensity = FloatToInt(m_pCurveObj->Evaluate(p_time));
	if (m_TailAlphaStep == 0) {
		if (intensity < 0) {
			intensity = 0;
		}
		else if (intensity > 255) {
			intensity = 255;
		}
		cQuadRing* bolt = m_pBolts;
		for (int i = 0; i < m_Count; i++, bolt++) {
			bolt->SetAlpha(intensity);
		}
	}
	else {
		if (intensity < 0) {
			intensity = 0;
		}
		else if (intensity > m_Count - 1) {
			intensity = m_Count - 1;
		}
		int alpha = 255;
		int n = m_Count - 1;
		while (n--) {
			intensity--;
			if (intensity < 0) {
				intensity = m_Count - 1;
			}
			m_pBolts[intensity].SetAlpha(alpha);
			alpha -= m_TailAlphaStep;
			if (alpha < 15) {
				alpha = 15;
			}
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x478770
void cLaserEffect::Render()
{
	cQuadRing* bolt = m_pBolts;
	for (int i = 0; i < m_Count; i++, bolt++) {
		bolt->Render();
	}
}

// FUNCTION: LEGORACERS2 0x4787b0
void cQuadRing::SetAlpha(unsigned char p_alpha)
{
	for (int i = 0; i < 8; i++) {
		m_Quads[i].m_Verts[0].m_Color.Alpha = p_alpha;
		m_Quads[i].m_Verts[1].m_Color.Alpha = p_alpha;
		m_Quads[i].m_Verts[2].m_Color.Alpha = p_alpha;
		m_Quads[i].m_Verts[3].m_Color.Alpha = p_alpha;
	}
	m_Alpha = p_alpha;
}

// FUNCTION: LEGORACERS2 0x4787e0
void cQuadRing::Render()
{
	cPolygon* quad = m_Quads;
	for (int i = 0; i < 8; i++, quad++) {
		int handle = gpRenderer->GetZOrder(&quad->m_Verts[0].m_Pos);
		gpRenderer->Caches[0]->Add(tPolygon, 0, quad, handle);
	}
}

// The texture rectangle every laser quad uses: no texture, the whole image (cTextureRect, Overlay.h).
// GLOBAL: LEGORACERS2 0x5726e8
cTextureRect rect = cTextureRect(-1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

// FUNCTION: LEGORACERS2 0x478890
void cQuadRing::Build(const cVectorRing& p_ringA, const cVectorRing& p_ringB, const cBGRA& p_color)
{
	cPolygon* quad = m_Quads;
	for (int i = 0; i < 8; i++, quad++) {
		int j = i - 1;
		if (i == 0) {
			j = 7;
		}
		quad->m_Verts[0].m_Pos = p_ringA.m_Pts[i];
		quad->m_Verts[1].m_Pos = p_ringB.m_Pts[i];
		quad->m_Verts[2].m_Pos = p_ringA.m_Pts[j];
		quad->m_Verts[3].m_Pos = p_ringB.m_Pts[j];
		cBGRA color = p_color;
		quad->m_Verts[0].m_Color = color;
		quad->m_Verts[1].m_Color = color;
		quad->m_Verts[2].m_Color = color;
		quad->m_Verts[3].m_Color = color;
		quad->m_Verts[0].m_Color.Alpha = 0xff;
		quad->m_Verts[1].m_Color.Alpha = 0xff;
		quad->m_Verts[2].m_Color.Alpha = 0xff;
		quad->m_Verts[3].m_Color.Alpha = 0xff;
		quad->m_Texture = rect.Page;
		quad->m_Verts[0].m_Uv[0].m_X = rect.Uv[0].U;
		quad->m_Verts[1].m_Uv[0].m_X = rect.Uv[1].U;
		quad->m_Verts[2].m_Uv[0].m_X = rect.Uv[0].U;
		quad->m_Verts[3].m_Uv[0].m_X = rect.Uv[1].U;
		quad->m_Verts[0].m_Uv[0].m_Y = rect.Uv[0].V;
		quad->m_Verts[1].m_Uv[0].m_Y = rect.Uv[0].V;
		quad->m_Verts[2].m_Uv[0].m_Y = rect.Uv[1].V;
		quad->m_Verts[3].m_Uv[0].m_Y = rect.Uv[1].V;
		quad->m_Blend = 1;
	}
}

// FUNCTION: LEGORACERS2 0x4789b0
void cVectorRing::Build(const Vector& p_centre, const Vector& p_axis, float p_radius)
{
	float step = TWOPI * 0.125f;
	Vector start;
	PerpendicularVector(start, p_axis);
	Vector* point = m_Pts;
	for (int i = 0; i < 8; i++, point++) {
		float* pointZ = &point->z;
		*point = start;
		RotVectorAroundAnAxis(*point, p_axis, (float) i * step, 0);
		point->x = p_radius * point->x;
		pointZ[-1] = p_radius * pointZ[-1];
		pointZ[0] = p_radius * pointZ[0];
		point->x = point->x + p_centre.x;
		float y = pointZ[-1];
		pointZ[-1] = y + p_centre.y;
		pointZ[0] = p_centre.z + pointZ[0];
	}
}

static inline float LaserLenSq(float p_x, float p_y, float p_z)
{
	float r = p_z * p_z;
	r += p_y * p_y;
	r += p_x * p_x;
	return r;
}

// FUNCTION: LEGORACERS2 0x478a70
void PerpendicularVector(Vector& p_out, const Vector& p_axis)
{
	Vector unit;
	unit.x = 0.0f;
	unit.y = 0.0f;
	unit.z = 0.0f;
	float* pick = &unit.x;
	float smallest = p_axis.x;
	if (p_axis.y < smallest) {
		smallest = p_axis.y;
		pick = &unit.y;
	}
	if (p_axis.z < smallest) {
		pick = &unit.z;
	}
	*pick = 1.0f;
	float inv = 1.0f / LaserLenSq(p_axis.x, p_axis.y, p_axis.z);
	float dot = unit.y * p_axis.y;
	dot += unit.z * p_axis.z;
	dot += unit.x * p_axis.x;
	float scale = dot * inv * inv;
	Vector along;
	along.x = scale * p_axis.x;
	along.y = scale * p_axis.y;
	along.z = scale * p_axis.z;
	p_out = unit;
	p_out -= along;
	p_out.Normalise();
}

// FUNCTION: LEGORACERS2 0x478b60
cObject* cRegisterLaser::MakeGameObj(int p_unused, void* p_desc)
{
	return new cLaserEffect((sInitLaser*) p_desc);
}

// GLOBAL: LEGORACERS2 0x5726c8
cRegisterLaser theLaserRegistration = cRegisterLaser("cLaser");

// GLOBAL: LEGORACERS2 0x5478ec
cObjectFactory* pRegisterLaser = &theLaserRegistration;
