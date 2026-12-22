#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Boulder Spitter.h"
#include "Game Code/Game Objects/cFlare.h" // gTheGameManager.m_pEffectsManager
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"

#include <math.h>

// Static initialisers: 0x46f720/0x46f730 (2 pi, from maths.h), 0x46fa50/0x46fa60 (the factory).

// Out-of-unit callees.
// 0x4b99b0 returns the random generator singleton (Random.h).


// Defined further down, where the original has its initialiser 0x46fa60: its name string follows the
// strings of the functions before it (D14).

// GLOBAL: LEGORACERS2 0x547358
cObjectFactory* pRegisterBoulderSpitter = &gRegisterBoulderSpitter;

// FUNCTION: LEGORACERS2 0x46f740
cBoulderSpitter::cBoulderSpitter(sInitBoulderSpitter* p_desc)
	: cObject(tGeneral, p_desc, 0), m_Desc2(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), "NoName", "")
{
	m_Desc2 = *p_desc;
}

// FUNCTION: LEGORACERS2 0x46f7d0
void cBoulderSpitter::InitialiseObject()
{
	if (!GetControl().GetMemAlloced()) {
		m_pModel = cModel::Read("game data\\common\\effects\\explosions\\models\\rock2.md2", 1, 0, 0);
		cRenderer* renderer = gpRenderer;
		if (renderer->GetDetailLevel() < 5) {
			sBoulderSpitterParams* params = &m_Desc2.m_Params;
			params->m_Rate = (5.0f / (float) renderer->GetDetailLevel()) * params->m_Rate;
		}
	}

	cObject::InitialiseObject();
	m_Timer = 0;
	m_Interval = 0;
}

// FUNCTION: LEGORACERS2 0x46f840
int cBoulderSpitter::UpdateObject(float p_time)
{
	sBoulderSpitterParams* params = &m_Desc2.m_Params;

	m_Timer = cAtomPhysics::PhysicsDeltaMS + m_Timer;
	if (m_Interval <= m_Timer) {
		if (cRandom::GetRandomWrapper()->m_CriticalEnabled != 0) {
			m_Timer = m_Timer - m_Interval;

			cRandom* r = cRandom::GetRandomWrapper();
			unsigned int v;
			if (r->m_CriticalEnabled == 0) {
				v = 0;
			}
			else {
				v = r->m_Int0.FUN_inline_Next();
			}

			if ((v & 3) == 0) {
				m_Interval = 500.0f;
			}
			else {
				r = cRandom::GetRandomWrapper();
				float f = params->m_Rate;
				if (r->m_CriticalEnabled == 0) {
					f = 0.0f;
				}
				else {
					f = r->m_Float0.GetScaledRand(f);
				}
				m_Interval = (params->m_Rate * 0.5f + f) * 1000.0f;
			}

			float angle = FUN_inline_ScaledRandFloat(g_pi + g_pi);

			float radius = FUN_inline_ScaledRandFloat(params->m_Radius);

			Vector pos = params->m_Center;
			pos.x = sinf(angle) * radius + pos.x;
			pos.z = cosf(angle) * radius + pos.z;
			gTheGameManager.pEffectsManager->m_pExplosionManager->InitiateVolanicBoulder(pos, params->m_Speed, params->m_Spread, m_pModel);
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x46fa20
void cBoulderSpitter::ShutDownObject()
{
	cObject::ShutDownObject();
	ModelTracker.DeleteModel(m_pModel);
	m_pModel = 0;
}

// GLOBAL: LEGORACERS2 0x571c40
cRegisterBoulderSpitter gRegisterBoulderSpitter = cRegisterBoulderSpitter("cBoulderSpitter");

