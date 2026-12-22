#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Cinematics/CinematicOperator.h"

#include "Engine/Core/maths.h"
#include "Game Code/Cinematics/CinematicCamera.h"
#include "Game Code/Front End/Secondaries.h"


// FUNCTION: LEGORACERS2 0x45db10
Vector* cCinematicSpline::GetPoint(float p_t)
{
	int unused;
	if (m_IsLastCPAttached != 0) {
		SetLastCPPosition();
	}
	sCineSpline* spline = m_pSpline;
	float sxl = spline->m_Length;
	spline->GetPointAtDistance(m_Point, sxl * p_t, unused);
	return &m_Point;
}

// FUNCTION: LEGORACERS2 0x45db50
void cCinematicSpline::SetLastCPPosition()
{
	int n = m_pSpline->m_Count;
	Matrix m = *m_pLastCPPhysics->GetRotationMat();
	Vector pos = *m_pLastCPPhysics->GetPosition();
	sCineSpline* spline = m_pSpline;
	int last = n - 1;
	pos.y += 2.0f;
	Vector dir;
	dir.Set(m.Get(2), m.Get(5), m.Get(8));
	float ox = dir.x * -7.0f;
	float oy = 2.0f - dir.y * 7.0f;
	float oz = dir.z * -7.0f;
	Vector off;
	off.Set(ox, oy, oz);
	pos += off;
	spline->m_pPoints[last].m_Pos = pos;
	spline->CalculateCurveLength(last - 1, 1.0f, 0, 1);
	spline->ReCalculateSplineLength();
}

// FUNCTION: LEGORACERS2 0x45dc40
void cCinematicSpline::SetSpline(cSpline* p_spline)
{
	sCineSpline* spline = p_spline;
	m_pSpline = spline;
	spline->CalculateSplineLength();
}

// FUNCTION: LEGORACERS2 0x45dc60
float cCinematicSpline::GetLength()
{
	return m_pSpline->m_Length;
}

// FUNCTION: LEGORACERS2 0x45dc70
void cCinematicSpline::GetPointAtDistance(Vector& p_out, float p_dist, int& p_cp)
{
	m_pSpline->GetPointAtDistance(p_out, p_dist, p_cp);
}

void ForceGameObjectLinking(); // for the stand-ins

