#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Dust Puffs.h"

#include "Engine/Core/Debug Handling.h"
#include "Engine/Core/maths.h"

#include <string.h>

// Compiler-generated: the maths.h 2 pi initialiser (0x4706f0/0x470700, TWOPI at 0x571c94).

// The original path of this file, as its assertions embed it (see LR2_ASSERT_AT in stubs.h).
#define DUSTPUFFS_FILE "C:\\Dev\\Lego Racers 2\\Game Code\\Effects\\Dust Puffs.cpp"

// FUNCTION: LEGORACERS2 0x470710
cEffectDustPuffs::cEffectDustPuffs() : m_Bottom(0), m_Top(0), m_Texture(-1)
{
}

// FUNCTION: LEGORACERS2 0x470740
void cEffectDustPuffs::Initialise()
{
	for (int i = 0; i < 0x200; i++) {
		m_pParticles[i] = 0;
	}

	// Original line 47 of Dust Puffs.cpp.
	LR2_ASSERT_AT(47, DUSTPUFFS_FILE, !IsInitialised(), "Object Already Initialised");

	m_Texture = cRenderer::Instance()->LoadTexture("game data\\common\\textures\\Smoke\\smoke001.tga", tMapTypeBase, -1, 1, 1);
	m_Bottom = 0;
	m_Top = 0;
	gParticleManager.RegisterRenderer(this);
}

// FUNCTION: LEGORACERS2 0x4707b0
int cEffectDustPuffs::IsInitialised() const
{
	return m_Texture != -1;
}

// FUNCTION: LEGORACERS2 0x4707c0
void cEffectDustPuffs::FreeAllParticles()
{
	for (unsigned int i = 0; i < 0x200; i++) {
		m_Bottom = i;
		if (ParticleIsValid(m_pParticles[i])) {
			FreeParticle(i);
		}
		m_pParticles[i] = 0;
	}

	m_Bottom = 0;
	m_Top = 0;
}

// FUNCTION: LEGORACERS2 0x470810
void cEffectDustPuffs::Shutdown()
{
	FreeAllParticles();
	gParticleManager.UnregisterRenderer(this);
	cRenderer::Instance()->UnloadTexture(m_Texture, 1);
	m_Texture = -1;
}

// FUNCTION: LEGORACERS2 0x470850
int cEffectDustPuffs::Update()
{
	unsigned int end = GetLiveEnd();
	for (unsigned int i = m_Bottom; i < end; i++) {
		cParticle* node = m_pParticles[i & 0x1ff];
		if (!UpdateParticle(node)) {
			FreeParticle(i & 0x1ff);
		}
	}

	return 1;
}

// The fade rates are function-local statics with dynamic (guarded) initialisers whose values the
// optimiser folds, which an inline call in the initialiser reproduces.
inline float Reciprocal(float p_x)
{
	return 1.0f / p_x;
}

// FUNCTION: LEGORACERS2 0x4708c0
int cEffectDustPuffs::UpdateParticle(cParticle* p_node)
{
	if (!ParticleIsValid(p_node)) {
		return 0;
	}

	// PS2 names; both const there (.rodata). 0x571c98 and 0x571c90, guard 0x571c8c.
	static const float FadeUpReciprocal = Reciprocal(5.0f);
	static const float LifeTimeReciprocal = Reciprocal(10.0f);

	int age = p_node->m_userInts[0];
	if (age >= 15) {
		return 0;
	}

	float fade;
	if (age < 5) {
		fade = age * FadeUpReciprocal;
	}
	else {
		fade = 1.0f - (age - 5) * LifeTimeReciprocal;
	}

	cBGRA color = p_node->GetColourStore();
	color *= fade;
	p_node->Colour = color;
	p_node->m_userInts[0]++;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4709e0
void cEffectDustPuffs::Render()
{
	cRenderer::Instance()->Caches[0]->Add(tEffectRenderer, 0, this, 0);
}

// FUNCTION: LEGORACERS2 0x470a00
void cEffectDustPuffs::RenderDirectly(void* p_a)
{
	cRenderer::Instance()->SetRenderPipeline(tParticleRendering);

	unsigned int end = GetLiveEnd();
	unsigned int i = m_Bottom;

	for (; i < end; i++) {
		cParticle* node = m_pParticles[i & 0x1ff];
		if (ParticleIsValid(node)) {
			cRenderer::Instance()->SetupParticleRendering(node->Texture.Page, node->Transparency, node->GetXSize(), node->GetMaxSize());
			break;
		}
	}

	for (i = m_Bottom; i < end; i++) {
		cParticle* node = m_pParticles[i & 0x1ff];
		if (ParticleIsValid(node)) {
			cRenderer::Instance()->RenderParticle(*node);
		}
	}

	cRenderer::Instance()->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x470ad0
void cEffectDustPuffs::MakeDustParticle(const Vector& p_pos, const cBGRA& p_color, float p_size, float p_unused)
{
	if (cRenderer::Instance()->GetDetailLevel() > 3) {
		cParticle* node = GetFreeParticle();
		if (node) {
			node->SetColour(p_color);
			node->SetColourStore(p_color);
			node->SetSize(p_size, p_size);
			node->MaxSize = 0.25f;
			node->GetPosition() = p_pos;
			node->m_userInts[0] = 0;
			node->Transparency = tAdditiveColour;
			node->Texture = cTextureRect(m_Texture, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
		}
	}
}

// FUNCTION: LEGORACERS2 0x470ba0
int cEffectDustPuffs::ParticleIsValid(cParticle* p_node) const
{
	return p_node != 0;
}

// FUNCTION: LEGORACERS2 0x470bb0
int cEffectDustPuffs::FreeParticle(unsigned int p_index)
{
	if (!ParticleIsValid(m_pParticles[p_index])) {
		return 0;
	}

	gParticleManager.FreeParticle(m_pParticles[p_index]);
	m_pParticles[p_index] = 0;
	m_Bottom++;
	return 1;
}

// FUNCTION: LEGORACERS2 0x470c00
cParticle* cEffectDustPuffs::GetFreeParticle()
{
	cParticle* node = gParticleManager.GetParticle();
	if (!node) {
		return 0;
	}

	if (m_Top >= 0xffffffff) {
		FreeAllParticles();
	}

	unsigned int index = m_Top++ & 0x1ff;
	if (ParticleIsValid(m_pParticles[index])) {
		FreeParticle(index);
	}

	m_pParticles[index] = node;
	return node;
}
