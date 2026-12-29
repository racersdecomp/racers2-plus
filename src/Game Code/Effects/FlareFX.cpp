#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/FlareFX.h"

#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Camera.h" // PLUS
#include "gfx/Vr.h"

// Compiler-generated: the maths.h 2 pi initialiser (0x476f10/0x476f20).

// FUNCTION: LEGORACERS2 0x476f30
void cEffectFlares::Initialise()
{
	int i;
	for (i = 0; i < 3; i++) {
		LoadFlareTexture((FlareEnum) i, 1);
	}

	m_Active = 0;
	m_Checking = 0;

	sFlareContainer* entry;
	for (i = 0, entry = m_Flares; i < 0x100; i++, entry++) {
		entry->m_pNode = 0;
		entry->m_pAttach = 0;
	}
}

// FUNCTION: LEGORACERS2 0x476f70
void cEffectFlares::Shutdown()
{
	int i;
	for (i = 0; i < 0x100; i++) {
		gParticleManager.FreeParticle(m_Flares[i].m_pNode);
		m_Flares[i].m_pNode = 0;
	}

	m_Active = 0;

	for (i = 2; i >= 0; i--) {
		LoadFlareTexture((FlareEnum) i, 0);
	}
}

// FUNCTION: LEGORACERS2 0x476fc0
int cEffectFlares::Update()
{
	sFlareContainer* entry = m_Flares;
	for (int i = 0; i < m_Active; entry++) {
		if (entry->m_pNode) {
			i++;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x476ff0
void cEffectFlares::Render()
{
	if (m_Active) {
		sFlareContainer* entry = m_Flares;
		cRenderer::Instance()->CalculateMatrices();

		for (int i = 0; i != m_Active; entry++) {
			cParticle* node = entry->m_pNode;
			if (node) {
				if (entry->m_pAttach) {
					PositionFlareAtParent(entry);
				}

				Vector screen;
				cRenderer::Instance()->TransformAndProject(&node->GetPosition(), &screen.x);
				float angle = (screen.x + screen.y) * g_pi * 0.5f;
				if (Vr::Wanted()) {
					// PLUS: a head turns, and where the car's camera sees a flare says nothing: by where it lies from it instead
					const Vector* eye = gpCurrentCamera->GetPosition();
					const float x = node->GetPosition().x - eye->x, z = node->GetPosition().z - eye->z;
					const float spread = fabsf(x) + fabsf(z);
					angle = spread > 0.001f ? (x + z) / spread * g_pi * 0.5f : 0.0f;
				}
				node->Angle = FloatToInt(angle * (256.0f / (g_pi * 2.0f))) & 0xff;
				cRenderer* view = cRenderer::Instance();
				int depth = view->GetZOrder(&node->GetPosition());
				cRenderer* view2 = cRenderer::Instance();
				view2->Caches[0]->Add(tParticle, 0, node, depth);
				i++;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4770d0
void cEffectFlares::LoadFlareTexture(FlareEnum p_index, int p_load)
{
	if (p_load) {
		switch (p_index) {
		case tFlareBH:
			m_Texture[0] = cRenderer::Instance()->LoadTexture("game data\\common\\textures\\bh_flare.tga", tMapTypeBase, -1, 1, 1);
			break;
		case tFlareLight:
			m_Texture[1] = cRenderer::Instance()->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\flares\\light_flare.tga", tMapTypeBase, -1, 1, 1);
			break;
		case tFlareFloaty:
			m_Texture[2] = cRenderer::Instance()->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\flares\\floaty_flare.tga", tMapTypeBase, -1, 1, 1);
			break;
		}
	}
	else {
		cRenderer::Instance()->UnloadTexture(m_Texture[p_index], 1);
	}
}

// FUNCTION: LEGORACERS2 0x477170
int cEffectFlares::StartFlare(sInitFlare& p_desc)
{
	sFlareContainer* entry = m_Flares;
	int i;
	for (i = 0; i < 0x100; i++) {
		if (!entry[i].m_pNode) {
			break;
		}
	}

	if (i == 0x100) {
		return -1;
	}

	cParticle* node = gParticleManager.GetParticle();
	if (!node) {
		return -1;
	}

	m_Active++;
	entry = &m_Flares[i];
	entry->m_pNode = node;
	entry->m_pAttach = p_desc.m_pAttach;

	if (m_Texture[p_desc.m_Texture] == -1) {
		LoadFlareTexture((FlareEnum) p_desc.m_Texture, 1);
	}

	node->SetColour(p_desc.m_Color);
	entry->m_Color = p_desc.m_Color;
	node->Transparency = tAdditiveColour;
	node->SetSize(p_desc.m_Size, p_desc.m_Size); // orig: fld size; fld size; fstp 0x38; fstp 0x3c
	node->MaxSize = 1.0f;
	node->Texture = cTextureRect(m_Texture[p_desc.m_Texture], cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));

	Vector zero(0.0f, 0.0f, 0.0f);
	node->GetVelocity() = zero;

	if (p_desc.m_pAttach) {
		entry->m_Offset = p_desc.m_Pos;
		PositionFlareAtParent(entry);
	}
	else {
		node->GetPosition() = p_desc.m_Pos;
	}

	cRandqfloat* rf = &cRandom::GetRandomWrapper()->m_Float1;
	node->UserFloats[0] = rf->GetScaledRand(0.5f);
	node->UserFloats[1] = 0.5f;
	node->m_userInts[2] = i;
	return i;
}

// FUNCTION: LEGORACERS2 0x477350
void cEffectFlares::StopFlare(int p_handle)
{
	if (p_handle >= 0 && p_handle < 0x100) {
		gParticleManager.FreeParticle(m_Flares[p_handle].m_pNode);
		m_Flares[p_handle].m_pNode = 0;
		m_Active--;
	}
}

// FUNCTION: LEGORACERS2 0x4773a0
void cEffectFlares::SetBrightness(int p_handle, float p_alpha)
{
	cBGRA color = m_Flares[p_handle].m_Color;
	color *= p_alpha;
	m_Flares[p_handle].m_pNode->Colour = color;
}

// FUNCTION: LEGORACERS2 0x477440
void cEffectFlares::PositionFlareAtParent(sFlareContainer* p_entry)
{
	Vector pos = p_entry->m_Offset;
	Matrix matrix;
	matrix = *(&p_entry->m_pAttach->pRenderObject->Rot);
	pos *= matrix;

	cParticle* node = p_entry->m_pNode;
	cRenderObject* placement = p_entry->m_pAttach->pRenderObject;
	pos += placement->Pos;
	node->GetPosition() = pos;
}
