#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Weapons/Weapon Oilslick.h"
#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Car.h"

#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Game Objects/cFlare.h" // FloatToInt
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Terrain/Terrain.h"

// Unit 0x4888a0-0x489060. It starts with the maths.h initialiser and further dynamic initialisers.

// GLOBAL: LEGORACERS2 0x533910
const float cWeaponOilslick::m_MaxOilTime = 20.0f;

// GLOBAL: LEGORACERS2 0x533914
const float cWeaponOilslick::m_FadeDownTime = 10.0f;

// GLOBAL: LEGORACERS2 0x533918
const float cWeaponOilslick::m_SplatSize = 3.5f;

// GLOBAL: LEGORACERS2 0x5758d8
float cWeaponOilslick::m_SplatSizeSQ = cWeaponOilslick::m_SplatSize * cWeaponOilslick::m_SplatSize;


// FUNCTION: LEGORACERS2 0x488970
cWeaponOilslick::cWeaponOilslick(sInitLegoWeapon* p_desc)
	: cLegoWeapon(p_desc)
{
	m_Kind = tWeaponOilSlick;
}

// FUNCTION: LEGORACERS2 0x4889f0
void cWeaponOilslick::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_Texture = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\oilslick.tga", tMapTypeBase, -1, 1, 1);
	}

	cLegoWeapon::InitialiseObject();
	cBGRA col;
	col.Red = col.Green = col.Blue = col.Alpha = FloatToInt(255.0f);
	sOilQuad& q = m_Quad; // UNSURE-REF: reference local reproduces original order; author intent unverified
	q.m_Texture = m_Texture;
	q.m_V[1].m_Uv[0].m_X = 1.0f;
	q.m_V[3].m_Uv[0].m_X = 1.0f;
	q.m_V[2].m_Uv[0].m_Y = 1.0f;
	q.m_V[3].m_Uv[0].m_Y = 1.0f;
	q.m_V[0].m_Uv[0].m_X = 0;
	q.m_V[2].m_Uv[0].m_X = 0;
	q.m_V[0].m_Uv[0].m_Y = 0;
	q.m_V[1].m_Uv[0].m_Y = 0;
	q.m_Blend = 5;
	q.m_V[0].m_Colour = col;
	q.m_V[1].m_Colour = col;
	q.m_V[2].m_Colour = col;
	q.m_V[3].m_Colour = col;

	GetControl().SetRenderSleep(1);

	GetControl().SetUpdateSleep(1);

	GetControl().SetPhysicsSleep(1);
}

// Same code as cWeaponIcespikes::ShutDownObject, which the original's vtable shares.
// FUNCTION: LEGORACERS2 0x485f90 FOLDED
void cWeaponOilslick::ShutDownObject()
{
	cLegoWeapon::ShutDownObject();
	gpRenderer->UnloadTexture(m_Texture, 1);
}

// FUNCTION: LEGORACERS2 0x488b00 FOLDED
void cWeaponOilslick::ActivateWeapon(cLegoRacer* p_a)
{
	cLegoWeapon::ActivateWeapon(p_a);
	m_State = tWeaponStateReady;
}

// FUNCTION: LEGORACERS2 0x488b20
void cWeaponOilslick::UseWeapon()
{
	m_State = tWeaponStateReleased;
	m_SubState = tOilSlickDropping;
	GetControl().SetUpdateSleep(0);

	GetControl().SetRenderSleep(0);

	if (!DropASplat()) {
		DeactivateWeapon();
	}
}

// FUNCTION: LEGORACERS2 0x488b70
void cWeaponOilslick::DeactivateWeapon()
{
	cLegoWeapon::DeactivateWeapon();
	GetControl().SetUpdateSleep(1);

	GetControl().SetRenderSleep(1);
}

// FUNCTION: LEGORACERS2 0x488bb0
int cWeaponOilslick::UpdateObject(float p_dt)
{
	int result = cLegoWeapon::UpdateObject(p_dt);
	if (m_State >= tWeaponStateReleased) {
		switch (m_SubState) {
		case tOilSlickOnGround:
			p_dt = p_dt + m_Timer;
			m_Timer = p_dt;
			if (p_dt > cWeaponOilslick::m_MaxOilTime - cWeaponOilslick::m_FadeDownTime) {
				cBGRA col;
				float fade = 1.0f - (1.0f / cWeaponOilslick::m_MaxOilTime) * (p_dt - cWeaponOilslick::m_FadeDownTime);
				col.Red = col.Green = col.Blue = col.Alpha = FloatToInt(fade * 255.0f);
				m_Quad.SetColour(col);
				if (m_Timer >= cWeaponOilslick::m_MaxOilTime) {
					DeactivateWeapon();
				}
			}
			break;
		default:
			m_Timer = 0;
			m_SubState = tOilSlickOnGround;
		}

		int count = gpRaceData->NumberOfRacers;
		if (count > 0) {
			int i;
			for (i = 0; i < count; i++) {
				cLegoRacer* kart = gpRaceData->m_pRacer[i];
				cLegoRacer* owner = (cLegoRacer*) m_pOwnerRacer;
				if (kart->m_Mode == tRacerModeDriving && kart != owner) {
					cGeneralMobile* mobile = (cGeneralMobile*) kart->GetCurrentMobile();
					Vector p = *mobile->GetPosition();
					p -= m_Centre;
					float distSq = p.DotXYZ(p); // PORT: grouped as the original
					if (distSq <= cWeaponOilslick::m_SplatSizeSQ && kart->m_GripLoss < 1.0f) {
						kart->m_GripLoss = 1.0f;
					}
				}
			}
		}

		result = 1;
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x488d60
void cWeaponOilslick::Render()
{
	if (m_State == tWeaponStateReleased && m_SubState != tOilSlickDropping) {
		gpRenderer->Caches[0]->Add(tPolygon, 0, &m_Quad, 100);
	}
}

// FUNCTION: LEGORACERS2 0x488d90
int cWeaponOilslick::DropASplat()
{
	Vector n;
	Vector hit;
	Vector from = *m_pOwnerRacer->GetPosition();
	hit = from;
	// PLUS: in a tour the player's slick lies on whatever the car stands on
	if (!Tour::GroundUnder((cLegoRacer*) m_pOwnerRacer, hit, n)) {
		if (m_pOwnerRacer->m_RacerType != tRacerTypeNormal && m_pOwnerRacer->m_RacerType != tRacerTypeDinoBoss) {
			return 0;
		}

		if (!(((cLegoNormalRacer*) m_pOwnerRacer)->m_pCar->m_CarFlags & 8)) {
			return 0;
		}

		cTerrain2* terrain = gpRaceData->m_pBaseTerrain;
		if (!terrain) {
			return 0;
		}

		terrain->GetSupportPoint(from, hit, n);
	}

	m_Centre = n;
	m_Centre *= 0.1f;
	m_Centre += hit;
	m_GroundNormal = n;
	Vector w(0.0f, 0.0f, 1.0f);
	if (n.y == 0.0f) {
		w.y = 1.0f;
		w.z = 0.0f;
	}

	Vector u;
	u.Cross(w, n);
	w.Cross(n, u);
	w *= cWeaponOilslick::m_SplatSize;
	u *= cWeaponOilslick::m_SplatSize;
	m_Quad.m_V[3].m_Pos = w;
	w *= -1.0f;
	m_Quad.m_V[0].m_Pos = w;
	m_Quad.m_V[2].m_Pos = u;
	u *= -1.0f;
	m_Quad.m_V[1].m_Pos = u;

	for (int i = 0; i < 4; i++) {
		m_Quad.m_V[i].m_Pos += m_Centre;
	}

	return 1;
}
