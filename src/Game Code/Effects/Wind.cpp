#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Engine/Core/Random.h"

// The wind of the effects manager (m_pFXWind): a position that drifts with a random gust velocity,
// re-rolled every m_interval seconds. The smoke and geyser particles move with it. Unit
// 0x47b210 - 0x47b4f0; no static initialisers.


// FUNCTION: LEGORACERS2 0x47b230
cEffectWind::cEffectWind()
{
	m_WindVel.x = 0;
	m_WindVel.y = 0;
	m_WindVel.z = 0;
	m_WindDelta.x = 0;
	m_WindDelta.y = 0;
	m_WindDelta.z = 0;
	m_Strength = 5.0f;
	m_Swirl = 0.5f;
	m_TimeBeforeChange = 0;
}

// A value in [0, p_scale) from the cosmetic stream (same value as cRandqfloat::GetScaledRand). The generator is the
// last argument, so the wrapper is fetched before the scale is read. UNSURE-NAME
inline float WindScaledRand(float p_scale, cRandqfloat* p_stream)
{
	return (p_stream->FUN_inline_Next01()) * p_scale;
}

// A value in [-p_scale, p_scale). UNSURE-NAME
inline float WindSignedRand(float p_scale)
{
	float r = 2.0f * WindScaledRand(p_scale, &cRandom::GetRandomWrapper()->m_Float1);
	return r - p_scale;
}

// FUNCTION: LEGORACERS2 0x47b260
void cEffectWind::Update()
{
	m_OldWindVel = m_WindVel;
	m_TimeBeforeChange = m_TimeBeforeChange - cAtomPhysics::PhysicsDeltaTime;
	if (m_TimeBeforeChange <= 0.0f) {
		float range = (0.01f * m_Strength) * cAtomPhysics::PhysicsDeltaTime;
		float gx = WindSignedRand(2.0f * range);
		float gy = WindSignedRand(range);
		float gz = WindSignedRand(2.0f * range);
		Vector gust(gx, gy, gz);
		m_WindDelta = gust;
		m_TimeBeforeChange = FUN_inline_NonCriticalScaled(m_Swirl) + 0.3f;
	}
	else {
		m_WindVel.x = m_WindDelta.x * 0.1f + m_WindVel.x;
		m_WindVel.y = m_WindDelta.y * 0.1f + m_WindVel.y;
		m_WindVel.z = m_WindDelta.z * 0.1f + m_WindVel.z;
	}
}

// FUNCTION: LEGORACERS2 0x47b400
Vector* cEffectWind::GetGust(float p_scale)
{
	float scale = p_scale * 0.003f;
	Vector v;
	float rx = (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01()) * scale;
	v.x = (rx + rx) - scale;
	float ry = (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01()) * scale;
	v.y = (ry + ry) - scale;
	float rz = (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01()) * scale;
	v.z = (rz + rz) - scale;
	m_Gust = v;
	return &m_Gust;
}
