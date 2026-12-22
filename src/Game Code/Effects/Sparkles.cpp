#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Sparkles.h"
#include "Engine/Render/Renderer.h"

// Static initialiser: 0x47a9d0 (2 pi, from maths.h).

// FUNCTION: LEGORACERS2 0x47a9e0
void cEffectSparkles::Initialise()
{
	m_Texture = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\star.tga", tMapTypeBase, -1, 1, 1);
	m_Active = 0;
}

// FUNCTION: LEGORACERS2 0x47aa10
void cEffectSparkles::Shutdown()
{
	cParticle** node = m_pParticles;
	for (int i = m_Active; i > 0; i--, node++) {
		gParticleManager.FreeParticle(*node);
	}
	m_Active = 0;
	gpRenderer->UnloadTexture(m_Texture, 1);
}

// FUNCTION: LEGORACERS2 0x47aa60
int cEffectSparkles::Update()
{
	int i = 0;
	cParticle** slot = m_pParticles;
	if (m_Active > 0) {
		do {
			cParticle* node = *slot;
			float age = cAtomPhysics::PhysicsDeltaTime + node->UserFloats[0];
			node->UserFloats[0] = age;
			if (age > 0.5f) {
				m_Active--;
				*slot = m_pParticles[m_Active];
				gParticleManager.FreeParticle(node);
			}
			else {
				float intensity;
				if (age < 0.1f) {
					intensity = age * 10.0f;
				}
				else {
					intensity = (0.4f - (age - 0.1f)) * 2.5f;
				}
				cBGRA colour(0xfffae01e);
				unsigned int alpha = FloatToInt(intensity * 255.0f);
				if ((alpha & 0x80000000) != 0) {
					alpha = 0;
				}
				else if (alpha > 0xff) {
					alpha = 0xff;
				}
				colour.Red = (unsigned char) ((colour.Red * alpha) >> 8);
				colour.Green = (unsigned char) ((colour.Green * alpha) >> 8);
				colour.Blue = (unsigned char) ((colour.Blue * alpha) >> 8);
				colour.Alpha = (unsigned char) ((colour.Alpha * alpha) >> 8);
				node->Colour = colour;
				Vector& pos = node->GetPosition(); // UNSURE-REF: reference local reproduces original order; author intent unverified
				pos.x = pos.x + node->GetVelocity().x;
				pos.y = node->GetVelocity().y + pos.y;
				pos.z = node->GetVelocity().z + pos.z;
				slot++;
			}
			i++;
		} while (i < m_Active);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x47aba0
void cEffectSparkles::Render()
{
	if (m_Active > 0) {
		gpRenderer->Caches[0]->Add(tEffectRenderer, 0, this, 0);
	}
}

// FUNCTION: LEGORACERS2 0x47abc0
void cEffectSparkles::RenderDirectly(void*)
{
	cParticle** slot = m_pParticles;
	gpRenderer->SetRenderPipeline(tParticleRendering);
	cParticle* node = *slot;
	gpRenderer->SetupParticleRendering(node->Texture.Page, node->Transparency, node->GetXSize(), node->GetMaxSize());
	for (int i = m_Active; i > 0; i--, slot++) {
		gpRenderer->RenderParticle(**slot);
	}
	gpRenderer->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x47ac40
void cEffectSparkles::StartSparkle(Vector& p_pos)
{
	if (gpRenderer->GetDetailLevel() > 3 && m_Active != 500) {
		cParticle* node = gParticleManager.GetParticle();
		if (node) {
			m_pParticles[m_Active] = node;
			m_Active++;
			node->Colour = cBGRA(0xfffae01e);
			node->Transparency = tAdditiveColour;
			node->GetPosition() = p_pos;
			node->MaxSize = 0.1f;
			node->GetVelocity() = Vector(0.0f, 0.01f, 0.0f);
			node->XSize = 0.2f;
			node->YSize = 0.2f;
			cTextureUV uv0(0.0f, 1.0f);
			cTextureUV uv1(1.0f, 0.0f);
			cTextureRect tex;
			tex.Page = m_Texture;
			tex.Uv[0] = uv0;
			tex.Uv[1] = uv1;
			node->Texture = tex;
			node->UserFloats[0] = 0.0f;
		}
	}
}
