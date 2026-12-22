#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Engine/Core/maths.h"

#include "Game Code/Foyer/Bonus Vortex.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Game Control/Story Control.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Core/Random.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Physics/Rigid Physics.h" // UNSURE: nothing here uses it; its declarations give Render's static guard the original's .bss place

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// Unit 0x439380 - 0x43a0d0. Static initialisers (in this order): 0x439380/0x439390 (TWOPI, 0x56c348,
// from maths.h), 0x4393a0/0x4393b0, 0x4393d0/0x4393e0, 0x439400 - 0x439520 (the colours),
// 0x439520/0x439530, 0x439550/0x439560 (the factory). 0x43a0a0 / 0x43a0b0 / 0x43a0c0 are the
// empty destructors of three function-local statics in cBonusVortex::Render (0x439bd0).

// This unit's own constants (.rdata 0x530b90 - 0x530b98; loaded, not folded). 0x530b9c (0.0625) is shared and a literal. 0x530c54 (2.6),
// 0x530c58 (1/180) and 0x530c5c (1.2) are shared with other units and are left as literals.
// GLOBAL: LEGORACERS2 0x530b98
const float cBonusVortex::m_WhorlMaxSize = 1.0f;


// GLOBAL: LEGORACERS2 0x56cb70
cBGRA cBonusVortex::VortexColourUndetermined = cBGRA(0xa0, 0xa0, 0xff, 0x46);
// GLOBAL: LEGORACERS2 0x56c310
cBGRA cBonusVortex::VortexColourEasy = cBGRA(0xa0, 0xff, 0xa0, 0x46);
// GLOBAL: LEGORACERS2 0x56c33c
cBGRA cBonusVortex::VortexColourHard = cBGRA(0xff, 0xa0, 0xa0, 0x46);
// GLOBAL: LEGORACERS2 0x56c334
cBGRA cBonusVortex::VortexCircleColourUndetermined = cBGRA(0xff, 0xff, 0x00, 0x80);
// GLOBAL: LEGORACERS2 0x56cb20
cBGRA cBonusVortex::VortexCircleColourEasy = cBGRA(0xff, 0x00, 0xff, 0x80);
// GLOBAL: LEGORACERS2 0x56c344
cBGRA cBonusVortex::VortexCircleColourHard = cBGRA(0x00, 0xff, 0xff, 0x80);

// GLOBAL: LEGORACERS2 0x56c340
float cBonusVortex::m_WhorlCircleAngle = (g_pi + g_pi) * 0.0625f;

// GLOBAL: LEGORACERS2 0x56c318
cRegisterBonusVortex RegisterBonusVortex = cRegisterBonusVortex("cBonusVortex");

// GLOBAL: LEGORACERS2 0x541b78
cObjectFactory* pRegisterBonusVortex = &RegisterBonusVortex;

// FUNCTION: LEGORACERS2 0x4395b0
cBonusVortex::cBonusVortex(sInitBonusVortex* p_desc)
	: cGeneralStatic(9, p_desc), m_VortexIndex(p_desc->m_VortexIndex), m_BonusGame(-2), m_Active(0)
{
}

// FUNCTION: LEGORACERS2 0x439680
void cBonusVortex::InitialiseObject()
{
	int i;
	if (!(GetControl().GetMemAlloced())) {
		char nameA[] = "game data\\common\\effects\\common\\textures\\tornado\\test01.tga";
		for (i = 0; i < 16; i++) {
			nameA[53] = (char) ((i + 1) / 10) + '0';
			nameA[54] = (char) ((i + 1) % 10) + '0';
			m_FunnelTex[i] = gpRenderer->LoadTexture(nameA, tMapTypeBase, -1, 1, 1);
		}

		char nameB[] = "game data\\common\\effects\\common\\textures\\tornado\\whisp01.tga";
		for (i = 0; i < 6; i++) {
			nameB[54] = (char) ((i + 1) / 10) + '0';
			nameB[55] = (char) ((i + 1) % 10) + '0';
			m_ConeTex[i] = gpRenderer->LoadTexture(nameB, tMapTypeBase, -1, 1, 1);
		}
	}

	cGeneralStatic::InitialiseObject();

	int r = ((cStoryManager*) gTheGameManager.pStoryManager)->IsBonusVortexActive(this);
	int active = r != -2;
	m_BonusGame = r;

	cBGRA colA;
	cBGRA colB;
	switch (r) {
	case 1:
		colB = cBonusVortex::VortexCircleColourHard;
		colA = cBonusVortex::VortexColourHard;
		break;
	case 0:
		colA = cBonusVortex::VortexColourEasy;
		colB = cBonusVortex::VortexCircleColourEasy;
		break;
	default:
		colA = cBonusVortex::VortexColourUndetermined;
		colB = cBonusVortex::VortexCircleColourUndetermined;
		break;
	}

	// The same colour with alpha 0 (the outer edge of the funnel).
	cBGRA colAClear = colA;
	colAClear.Alpha = 0;

	int ring;
	int n;
	for (ring = 0; ring < 5; ring++) {
		for (n = 0; n < 16; n++) {
			m_Funnel[ring * 16 + n].SetTextureRect(cTextureRect(m_FunnelTex[0], cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f)));
			m_Funnel[ring * 16 + n].m_Blend = 1;
			m_Funnel[ring * 16 + n].SetColour(colA);
		}
	}

	// The outermost ring fades out.
	for (i = 64; i < 80; i++) {
		m_Funnel[i].m_V[3].m_Colour = colAClear;
		m_Funnel[i].m_V[2].m_Colour = colAClear;
	}

	cBGRA clear;
	unsigned char zero = (unsigned char) FloatToInt(0.0f);
	clear.Red = clear.Green = clear.Blue = clear.Alpha = zero;

	for (ring = 0; ring < 5; ring++) {
		sOilQuad* q = &m_Cone[ring * 6];
		for (i = 0; i < 6; i++, q++) {
			cTextureRect rect(m_ConeTex[i], cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
			q->SetTextureRect(rect);
			q->m_Blend = 2;
			q->SetColour(colB);
			if (i == 0) {
				q->m_V[2].m_Colour = clear;
				q->m_V[0].m_Colour = clear;
			}
			else if (i == 5) {
				q->m_V[3].m_Colour = clear;
				q->m_V[1].m_Colour = clear;
			}
		}
	}

	m_Pos = *GetPosition();
	m_Pos.y -= 3.5f;
	m_Scale = m_WhorlMaxSize;
	m_Phase = 0.0f;
	m_Frame = 0;
	m_AngleA = 0.0f;
	m_AngleB = 0.0f;
	m_AngleC = 0.0f;

	for (i = 4; i >= 0; i--) {
		cRandom* rnd = cRandom::GetRandomWrapper();
		m_Whisp[i] = rnd->m_Float1.GetScaledRand(g_pi + g_pi);
	}

	SwitchVisOnOff(active);
	if (active != 0) {
		m_Active = 1;
	}
	else {
		m_Active = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4399d0
void cBonusVortex::ShutDownObject()
{
	cGeneralStatic::ShutDownObject();

	int* tex = &m_ConeTex[5];
	int i = 6;
	do {
		gpRenderer->UnloadTexture(*tex, 1);
		tex--;
		i--;
	} while (i != 0);

	tex = &m_FunnelTex[15];
	i = 16;
	do {
		gpRenderer->UnloadTexture(*tex, 1);
		tex--;
		i--;
	} while (i != 0);
}

// FUNCTION: LEGORACERS2 0x439a20
int cBonusVortex::UpdateObject(float p_time)
{
	if (m_Active) {
		SubFrame::Track(&m_AngleA, 1); // PLUS
		SubFrame::Track(&m_AngleB, 1); // PLUS
		SubFrame::Track(&m_AngleC, 1); // PLUS
		SubFrame::Track(m_Whisp, 5); // PLUS
		m_AngleB = p_time + p_time + m_AngleB;
		m_AngleA = p_time * 0.5f + m_AngleA;
		m_AngleC = p_time * 2.6f + m_AngleC;
		m_Phase = p_time * 60.0f + m_Phase;
		if (m_Phase > 1.0f) {
			m_Phase = m_Phase - 1.0f;
			m_Frame++;
			if (m_Frame >= 16) {
				m_Frame = 0;
			}
		}

		int i = 4;
		float* w = &m_Whisp[4];
		do {
			float sign;
			if (i & 1) {
				sign = 1.0f;
			}
			else {
				sign = -1.0f;
			}

			int k = i + 3;
			i--;
			*w = (float) k * sign * p_time + *w;
			w--;
		} while (i >= 0);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x439b10
int cBonusVortex::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	if (m_Active == 1) {
		cObject* other = p_contact->m_Objects[0]->pOwner;
		if (this == other) {
			other = p_contact->m_Objects[1]->pOwner;
		}

		other->ProcessMessage(LRMSG_HitBonusVortex, this);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x439b50 FOLDED
void cBonusVortex::SwitchVisOnOff(int p_param)
{
	unsigned int set = (p_param == 0);
	GetControl().SetPhysicsSleep(set);
	GetControl().SetRenderSleep(set);
	GetControl().SetUpdateSleep(set);
}


// FUNCTION: LEGORACERS2 0x439bd0
void cBonusVortex::Render()
{
	// The shape of these returns sets the block number in the statics' .bss keys (STATIC-BLOCK-NUMBER).
	if (!m_Active)
		return;
	if (pRenderObject != 0) {
		if (!IsVisible())
			return;
	}

	Vector centre = m_Pos;

	// The six points of the centre line, a ring of 16 points around each, and five cones of 7 (point, raised point) pairs.
	static Vector WhorlCentreLevels[6];
	static Vector WhorlPoints[6][16];
	static Vector CirclePoints[5][14];

	// The centre line: a spiral of six points rising with the scale.
	int i;
	for (i = 0; i < 6; i++) {
		float fi = (float) i;
		float r = (float) (i + 1) * 0.2f;
		float a = fi * 0.6f + m_AngleA;
		WhorlCentreLevels[i].x = cosf(a) * r;
		WhorlCentreLevels[i].z = sinf(a) * r;
		WhorlCentreLevels[i].y = fi * m_Scale * 0.8f;
		WhorlCentreLevels[i] += centre;
	}

	// Around each point a ring of 16 points; around the first five also a cone.
	float scale = m_Scale;
	for (i = 0; i < 6; i++) {
		Vector* c = &WhorlCentreLevels[i];
		float* w = &m_Whisp[i];
		float radius = scale * 1.5f;
		scale = scale * 1.2f;
		float aB = m_AngleB;
		float aC = m_AngleC;
		Vector* p = WhorlPoints[i];
		int n;
		for (n = 0; n < 16; n++) {
			p->x = cosf(aB) * radius + c->x;
			p->y = cosf(aC) * radius * 0.1f + c->y;
			p->z = sinf(aB) * radius + c->z;
			p++;
			aB = cBonusVortex::m_WhorlCircleAngle + aB;
			aC = aC + cBonusVortex::m_WhorlCircleAngle;
		}

		if (i != 5) {
			Vector* p = CirclePoints[i];
			float r2 = radius * 1.1f + 0.2f;
			float aW = *w;
			float aY = m_AngleC;
			float lift = r2 * 0.2f;
			float step = (g_pi * (1.0f / 180.0f)) * 15.0f;
			for (n = 0; n < 7; n++) {
				p->x = cosf(aW) * r2 * 1.1f + c->x;
				p->y = cosf(aY) * r2 * 0.1f + c->y;
				p->z = sinf(aW) * r2 * 1.1f + c->z;
				p++;
				*p = p[-1];
				p->y = lift + p->y;
				p++;
				aW = step + aW;
				aY = step + aY;
			}
		}
	}

	// The funnel: five bands of 16 quads between neighbouring rings.
	int r;
	for (r = 0; r < 5; r++) {
		sOilQuad* quad = &m_Funnel[r * 16];
		for (int j = 0; j < 16; j++, quad++) {
			int next = j + 1;
			if (next >= 16) {
				next = 0;
			}
			quad->m_V[0].m_Pos = WhorlPoints[r][j];
			quad->m_V[2].m_Pos = WhorlPoints[r + 1][j];
			quad->m_V[1].m_Pos = WhorlPoints[r][next];
			quad->m_V[3].m_Pos = WhorlPoints[r + 1][next];
			quad->m_Texture = m_FunnelTex[(m_Frame + r) % 16];
			cRenderer* renderer = gpRenderer;
			renderer->Caches[0]->Add(tPolygon, 0, quad, 100);
		}
	}

	// The whisps: five cones of six quads.
	for (r = 0; r < 5; r++) {
		Vector* p = CirclePoints[r];
		sOilQuad* quad = &m_Cone[r * 6];
		for (int j = 0; j < 6; j++) {
			quad->m_V[0].m_Pos = p[0];
			quad->m_V[1].m_Pos = p[2];
			quad->m_V[2].m_Pos = p[1];
			quad->m_V[3].m_Pos = p[3];
			cRenderer* renderer = gpRenderer;
			renderer->Caches[0]->Add(tPolygon, 0, quad, 100);
			quad++;
			p += 2;
		}
	}
}

// Shared pool constant 0x530b9c (0.0625f; Weapon ThunderBall.cpp loads it), not annotated.
