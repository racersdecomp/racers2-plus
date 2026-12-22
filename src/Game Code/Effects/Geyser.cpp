#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Geyser.h"

#include "Game Code/Game Objects/cFlare.h" // gTheGameManager.m_pEffectsManager
#include "Game Code/Effects/Dust Puffs.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Core/Random.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Core/Debug Handling.h"

#include <math.h>


// Static initialisers: 0x4774e0 (2 pi, from maths.h), 0x477500 (the factory).


// GLOBAL: LEGORACERS2 0x5726a8
cRegisterGeyser RegisterGeyser = cRegisterGeyser("cGeyser");

// GLOBAL: LEGORACERS2 0x5477e0
cObjectFactory* pRegisterGeyser = &RegisterGeyser;

// FUNCTION: LEGORACERS2 0x477550
cGeyserObject::cGeyserObject() : m_ParticleLife(4.0f)
{
}

// FUNCTION: LEGORACERS2 0x4775a0
void cGeyserObject::Initialise()
{
	int tex;
	cParticle** part = pParticles;

	m_Size = 0.0f;
	m_BuildCount = 0.0f;

	tex = gpRenderer->LoadTexture("game data\\common\\textures\\geyser01.tga", tMapTypeBase, -1, 1, 1);
	m_TextureIndex[0] = tex;
	m_GeyserTexture[0] = cTextureRect(tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

	tex = gpRenderer->LoadTexture("game data\\common\\textures\\geyser02.tga", tMapTypeBase, -1, 1, 1);
	m_TextureIndex[1] = tex;
	m_GeyserTexture[1] = cTextureRect(tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

	tex = gpRenderer->LoadTexture("game data\\common\\textures\\geyser03.tga", tMapTypeBase, -1, 1, 1);
	m_TextureIndex[2] = tex;
	m_GeyserTexture[2] = cTextureRect(tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

	tex = gpRenderer->LoadTexture("game data\\common\\textures\\geyser04.tga", tMapTypeBase, -1, 1, 1);
	m_TextureIndex[3] = tex;
	m_GeyserTexture[3] = cTextureRect(tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

	for (int i = 0; i < 0x80; i++) {
		part[i] = 0;
	}
	Status = tGeyserStateIdle;
	gParticleManager.RegisterRenderer(this);
}

// FUNCTION: LEGORACERS2 0x4777a0
void cGeyserObject::Shutdown()
{
	for (int i = 0; i < 0x80; i++) {
		gParticleManager.FreeParticle(pParticles[i]);
		pParticles[i] = 0;
	}
	gpRenderer->UnloadTexture(m_TextureIndex[3], 1);
	gpRenderer->UnloadTexture(m_TextureIndex[2], 1);
	gpRenderer->UnloadTexture(m_TextureIndex[1], 1);
	gpRenderer->UnloadTexture(m_TextureIndex[0], 1);
	gParticleManager.UnregisterRenderer(this);
}

// FUNCTION: LEGORACERS2 0x477830
int cGeyserObject::Update()
{
	// Counts the updates; selects the texture of a new particle.
	static int TextureIndex;

	cParticle** part = pParticles;
	float gust = cRandom::GetRandomWrapper()->FUN_inline_Scaled(0.3f) + 0.7f;
	int rnd = cRandom::GetRandomWrapper()->m_Int1.FUN_inline_Next() & 0x7f;
	Vector up(0.0f, m_BuildCount * m_Size, 0.0f);
	int spawned = 0;

	if (*part == 0) {
		return 0;
	}

	TextureIndex++;

	switch (Status) {
	case tGeyserStateDying:
		if (m_BuildCount > 0.0f) {
			m_BuildCount -= 0.005f;
		}
		else {
			Status = tGeyserStateIdle;
			m_BuildCount = 0.0f;
		}
		break;
	case tGeyserStateFull:
		EffectTime -= cMobilePhysics::DeltaTime;
		if (rnd > 0x78) {
			m_BuildCount = m_BuildCount > gust ? gust : m_BuildCount;
		}
		if (EffectTime <= 0.0f) {
			EffectTime = 30.0f;
			WaitingTime = 10.0f;
			Status = tGeyserStateDying;
			break;
		}
	case tGeyserStateRising:
		if (m_BuildCount < 1.0f) {
			m_BuildCount += 0.01f;
		}
		else {
			Status = tGeyserStateFull;
			m_BuildCount = 1.0f;
		}
		break;
	default:
		WaitingTime -= cMobilePhysics::DeltaTime;
		if (WaitingTime <= 0.0f) {
			Status = tGeyserStateRising;
		}
		break;
	}

	for (int i = 0; i < 0x80; i++, part++) {
		cParticle* p = *part;

		if (p->UserFloats[1] > 0.0f) {
			p->UserFloats[0] += cMobilePhysics::DeltaTime;
			if (p->UserFloats[0] < m_ParticleLife) {
				cBGRA c = p->Colour;
				if (c.Red > 0) {
					c.Red--;
				}
				if (c.Green > 0) {
					c.Green--;
				}
				if (c.Blue > 0) {
					c.Blue--;
				}
				p->SetColour(c);

				// UNSURE-REF: reference locals reproduce original order; author intent unverified
				Vector& vel = p->GetVelocity();
				Vector& pos = p->GetPosition();
				Vector oldPos = pos;
				pos += vel;
				Vector delta = pos;
				delta -= oldPos;
				p->GetPosition() = pos;
				float len = delta.GetLength();
				p->XSize = (4.0f - p->UserFloats[0]) * 0.2857143f;
				p->YSize = len * 3.0f;

				// The wind pushes the velocity.
				cEffectWind* wind = gTheGameManager.pEffectsManager->m_pFXWind;
				Vector oldWind = wind->GetOldWindVel();
				oldWind *= 30.0f;
				Vector newWind = wind->GetWindVel();
				newWind *= 30.0f;
				p->GetVelocity() -= oldWind;
				p->GetVelocity() += newWind;

				if (p->GetVelocity().y > 0.5f) {
					if ((cRandom::GetRandomWrapper()->m_Int1.FUN_inline_Next() & 0x7f) > 0x78) {
						float size = (cRandom::GetRandomWrapper()->m_Float1.GetScaledRand(0.5f)) + 0.5f;
						gTheGameManager.pEffectsManager->m_pDustPuffs->MakeDustParticle(p->GetPosition(), cBGRA(0x40, 0x40, 0x40, 0), size + 1.0f, size);
					}
				}

				if (p->GetVelocity().y < (Status != tGeyserStateDying ? p->UserFloats[4] : 1.0f) * 0.8f) {
					if (p->UserFloats[1] <= 1.0f) {
						p->UserFloats[1] += 0.05f;
					}
					float side = p->UserFloats[2];
					p->GetVelocity().x = side * p->UserFloats[1];
					p->GetVelocity().z = p->UserFloats[3] * p->UserFloats[1];
				}
				p->GetVelocity().y = p->GetVelocity().y - 0.0165f;
			}
			else {
				p->UserFloats[1] = 0.0f;
			}
		}
		else if (!spawned && Status != tGeyserStateIdle) {
			Vector pos = Pos;
			pos.y -= p->UserFloats[3];
			p->GetPosition() = pos;

			cBGRA c = p->GetColourStore();
			int blue = cRandom::GetRandomWrapper()->m_Int1.FUN_inline_Next() & 0x7f;
			c.Blue = blue + 0x80;
			p->SetColour(c);

			if ((i & 0xf) == 0) {
				float size = (cRandom::GetRandomWrapper()->m_Float1.GetScaledRand(0.5f)) + 0.5f;
				gTheGameManager.pEffectsManager->m_pDustPuffs->MakeDustParticle(pos, cBGRA(0x40, 0x40, 0x40, 0), size + 2.0f, size);
			}

			p->GetVelocity() = up;
			p->Texture = m_GeyserTexture[TextureIndex & 3];
			p->UserFloats[0] = 0.0f;
			p->UserFloats[1] = 0.1f;
			p->UserFloats[2] = cRandom::GetRandomWrapper()->GetNonCriticalRandFloat() * 0.2f - 0.1f;
			p->UserFloats[3] = cRandom::GetRandomWrapper()->GetNonCriticalRandFloat() * 0.2f - 0.1f;
			p->UserFloats[4] = m_BuildCount;
			spawned = 1;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x477e70
void cGeyserObject::GetParticles(const Vector& p_pos, cBGRA p_color, float p_strength)
{
	int i;

	Pos = p_pos;
	BaseColour = p_color;
	m_Size = p_strength;
	Status = tGeyserStateRising;
	m_BuildCount = 0.0f;
	EffectTime = 30.0f;
	WaitingTime = 10.0f;

	for (i = 0; i < 0x80; i++) {
		cParticle* node = gParticleManager.GetParticle();
		if (node == 0) {
			Fatal("Not enough Particals to generate the Geyser effect\r\n");
		}
		pParticles[i] = node;
		node->UserFloats[0] = 0.0f;
		node->UserFloats[1] = 0.0f;
		node->UserFloats[2] = 0.0f;
		node->UserFloats[3] = 0.0f;
		node->UserFloats[4] = 0.0f;
		node->Transparency = tAdditiveColour;
		node->MaxSize = 5.0f;
		// The colour passes through a value of its own (as a by-value setter would give): it is then not a
		// one-use temporary and takes no step of the scratch rotation.
		cBGRA color = BaseColour;
		node->ColourStore = color;
	}
}

// FUNCTION: LEGORACERS2 0x477f20
void cGeyserObject::Render()
{
	if (pParticles[0] != 0) {
		int distance = gpRenderer->GetZOrder(&Pos);
		cRenderer::Instance()->Caches[0]->Add(tEffectRenderer, 0, this, distance);
	}
}

// FUNCTION: LEGORACERS2 0x477f50
void cGeyserObject::RenderDirectly(void* p_a)
{
	int first = 0;

	if (pParticles[0] != 0) {
		cRenderer::Instance()->SetRenderPipeline(tParticleRendering);
		for (int i = 0; i < 0x80; i++) {
			cParticle* node = pParticles[i];
			if (node != 0 && node->UserFloats[1] > 0.0f) {
				if (!first) {
					cRenderer::Instance()->RenderParticleSetup(*node);
					first = 1;
				}
				else {
					cRenderer::Instance()->RenderParticle(*node);
				}
			}
		}
		cRenderer::Instance()->SetRenderPipeline(tUndoParticleRendering);
	}
}

// FUNCTION: LEGORACERS2 0x477fd0
cEffectGeyser::cEffectGeyser()
{
	for (int i = 0; i < 8; i++) {
		m_Geysers[i] = new cGeyserObject;
	}
}

// FUNCTION: LEGORACERS2 0x478010
cEffectGeyser::~cEffectGeyser()
{
	for (int i = 7; i >= 0; i--) {
		delete m_Geysers[i];
	}
}

// FUNCTION: LEGORACERS2 0x478030
void cEffectGeyser::Initialise()
{
	cGeyserObject** g = m_Geysers;
	m_CurrentGeyserIndex = 0;
	for (int i = 0; i < 8; i++) {
		g[i]->Initialise();
	}
}

// FUNCTION: LEGORACERS2 0x478050
void cEffectGeyser::Shutdown()
{
	for (int i = 7; i >= 0; i--) {
		m_Geysers[i]->Shutdown();
	}
}

// FUNCTION: LEGORACERS2 0x478070
int cEffectGeyser::Update()
{
	for (int i = 0; i < 8; i++) {
		m_Geysers[i]->Update();
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x478090
void cEffectGeyser::Render()
{
	for (int i = 0; i < 8; i++) {
		m_Geysers[i]->Render();
	}
}

// FUNCTION: LEGORACERS2 0x4780b0
void cEffectGeyser::MakeGeyser(const Vector* p_pos, const cBGRA* p_color, float p_strength)
{
	cGeyserObject* geyser;

	geyser = m_Geysers[m_CurrentGeyserIndex++];
	if (m_CurrentGeyserIndex == 8) {
		Fatal("Trying to allocate Too many Geysers\r\n");
	}
	geyser->GetParticles(*p_pos, *p_color, p_strength);
}
