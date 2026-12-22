#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Car Smoke.h"

#include "Game Code/Effects/Boulder Spitter.h"
#include "Game Code/Game Objects/cFlare.h" // gTheGameManager.m_pEffectsManager
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"

#include <math.h>

// Static initialisers: 0x4700f0/0x470100 (2 pi, from maths.h).


// FUNCTION: LEGORACERS2 0x470110
void cEffectCarSmoke::Initialise()
{
	m_Texture = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\smoke1.tga", tMapTypeBase, -1, 1, 1);
	m_Active = 0;
}

// FUNCTION: LEGORACERS2 0x470140
void cEffectCarSmoke::Shutdown()
{
	cParticle** slot = m_pParticles;
	for (int i = m_Active; i > 0; i--) {
		gParticleManager.FreeParticle(*slot);
		*slot = 0;
		slot++;
	}

	m_Active = 0;
	gpRenderer->UnloadTexture(m_Texture, 1);
}

// FUNCTION: LEGORACERS2 0x470190
int cEffectCarSmoke::Update()
{
	cEffectWind* camera = gTheGameManager.pEffectsManager->m_pFXWind;
	Vector oldPos = camera->GetOldWindVel();
	Vector newPos = camera->GetWindVel();

	cParticle** slot = m_pParticles;
	for (int i = 0; i < m_Active; i++) {
		cParticle* node = *slot;

		Vector d = node->GetVelocity();
		float grownA = node->FUN_inline_GetXSize() + 0.005f;
		float grownB = node->YSize + 0.005f;
		node->XSize = grownA;
		node->YSize = grownB;
		d -= oldPos;
		d += newPos;
		node->GetVelocity() = d;

		if (node->m_userInts[2] == tSmokePhaseDelayed) {
			node->UserFloats[0] = node->UserFloats[0] - cAtomPhysics::PhysicsDeltaTime;
			if (node->UserFloats[0] <= 0.0f) {
				node->m_userInts[2] = tSmokePhaseDying;
				node->UserFloats[0] = node->UserFloats[1];
			}
		}
		else if (node->m_userInts[2] == tSmokePhaseDying) {
			float t = node->UserFloats[0] - cAtomPhysics::PhysicsDeltaTime;
			node->UserFloats[0] = t;
			if (t <= 0.0f) {
				m_Active--;
				*slot = m_pParticles[m_Active];
				gParticleManager.FreeParticle(node);
				continue;
			}

			cBGRA c = node->GetColourStore();
			float scaled = (t / node->UserFloats[1]) * 255.0f;
			int a = FloatToInt(scaled); // PORT: was fistp
			unsigned int alpha = a;
			if (alpha & 0x80000000) {
				alpha = 0;
			}
			else if (alpha > 0xff) {
				alpha = 0xff;
			}

			c.Red = (c.Red * alpha) >> 8;
			c.Green = (c.Green * alpha) >> 8;
			c.Blue = (c.Blue * alpha) >> 8;
			c.Alpha = (c.Alpha * alpha) >> 8;
			node->Colour = c;
		}

		slot++;
		node->GetPosition().x = node->GetVelocity().x + node->GetPosition().x;
		node->GetPosition().y = node->GetVelocity().y + node->GetPosition().y;
		node->GetPosition().z = node->GetVelocity().z + node->GetPosition().z;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x470390
void cEffectCarSmoke::Render()
{
	if (m_Active != 0) {
		gpRenderer->Caches[0]->Add(tEffectRenderer, 0, this, 0);
	}
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cEffectCarSmoke::MakeSmokePuff is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (112 bytes, 10 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cEffectCarSmoke::MakeSmokePuff(Vector& p_pos, int p_count)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++;

	for (int i = 0; i < p_count; i++) {
		StartSmokeParticle(p_pos, 1.0f, 0x80ffffff);
	}
}

// FUNCTION: LEGORACERS2 0x4703b0
void cEffectCarSmoke::RenderDirectly(void* p_a)
{
	cParticle** slot = m_pParticles;

	gpRenderer->SetRenderPipeline(tParticleRendering);
	cParticle* first = *slot;
	gpRenderer->SetupParticleRendering(first->Texture.Page, first->Transparency, first->FUN_inline_GetXSize(), first->FUN_inline_GetMaxSize());

	for (int i = 0; i < m_Active; i++, slot++) {
		gpRenderer->RenderParticle(**slot);
	}

	gpRenderer->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x470430
int cEffectCarSmoke::StartSmokeParticle(Vector& p_pos, float p_life, unsigned int p_color)
{
	int count = m_Active;
	if (count == 0x100) {
		return 0;
	}

	cParticle* node = gParticleManager.GetParticle();
	if (node == 0) {
		return 0;
	}

	m_pParticles[m_Active] = node;
	m_Active++;

	cRandom* random = cRandom::GetRandomWrapper();
	// Two statements: in one expression c2 folds r * 0.5f + 0.5f into (r + 1) * 0.5f.
	float size = random->FUN_inline_Scaled(0.5f);
	size += 0.5f;
	node->Colour = cBGRA(p_color);
	node->ColourStore = cBGRA(p_color);
	node->Transparency = tAdditiveColour;
	node->GetPosition() = p_pos;
	node->XSize = size;
	node->YSize = size;
	node->MaxSize = 1.0f / 3.0f;

	node->Texture = cTextureRect(m_Texture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

	cEffectsManager* effects = gTheGameManager.pEffectsManager;
	Vector* offset = effects->m_pFXWind->GetGust(3.0f);
	Vector v = *offset;
	v.y = v.y + 0.01f;
	node->GetVelocity() = v;

	if (p_life == 0.0f) {
		node->UserFloats[0] = cRandom::GetRandomWrapper()->GetNonCriticalRandFloat() * 4.0f + 2.0f;
		node->UserFloats[1] = 3.0f;
	}
	else {
		node->UserFloats[1] = p_life;
		p_life *= 0.5f;
		float t = cRandom::GetRandomWrapper()->GetNonCriticalRandFloat() * p_life;
		node->UserFloats[0] = t + p_life;
	}

	node->m_userInts[2] = tSmokePhaseDying;
	return 1;
}

// FUNCTION: LEGORACERS2 0x470630
void cEffectCarSmoke::MakeSmokeCloud(Vector& p_center)
{
	float angle = 0.0f;
	float step = (g_pi + g_pi) * 0.015625f;
	for (int i = 0x40; i != 0; i--) {
		Vector pos = p_center;
		pos.x = sinf(angle) * 3.0f + pos.x;
		pos.z = cosf(angle) * 3.0f + pos.z;
		StartSmokeParticle(pos, 0.0f, 0x7f7f7f7f);
		angle = step + angle;
	}
}

// FUNCTION: LEGORACERS2 0x4706d0
int cEffectCarSmoke::MakeSmokeMask(Vector& p_pos, float p_life, unsigned int p_color)
{
	return StartSmokeParticle(p_pos, p_life, p_color);
}
