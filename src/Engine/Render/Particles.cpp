#include "Engine/Render/Particles.h"
#include "Engine/Core/Engine Linking.h"
#include "Engine/Render/Models.h" // cRenderer (gpRenderer)
#include "Engine/Render/Sub Frame.h" // PLUS
#include "Engine/Render/Limits.h" // PLUS

// Unit 0x4bd250 - 0x4bd5cc. Compiler-generated: the maths.h 2 pi initialiser (0x4bd250/0x4bd260,
// TWOPI at 0x67a3c4) and gParticleManager's constructor / atexit thunks (0x4bd270, 0x4bd280,
// 0x4bd2c0, 0x4bd2d0).

// GLOBAL: LEGORACERS2 0x67a318
cParticleManager gParticleManager;

// STAND-IN: dead pointer of PS2 Particles.cpp (name from the link map); 0x67a3c8, nothing refers to it.
cParticleManager* pPartMan = 0;

// FUNCTION: LEGORACERS2 0x4bd2e0
void cParticleManager::InitialiseObject()
{
	cParticleLink* prev = 0;

	cObject::InitialiseObject();

	m_pPool = new cParticleLink[4000];
	m_pUsed = 0;
	m_pFree = m_pPool;

	cParticleLink* node = m_pPool;
	for (int i = 0; i < 4000; i++) {
		node->m_pPrev = prev;
		prev = node;
		node->m_pNext = node + 1;
		node++;
	}

	m_pPool[4000 - 1].m_pNext = 0;
}

// FUNCTION: LEGORACERS2 0x4bd380
void cParticleManager::ShutDownObject()
{
	if (m_pPool) {
		delete[] m_pPool;
		m_pPool = 0;
	}

	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4bd3b0
int cParticleManager::GetObjectSize()
{
	return sizeof(*this);
}

// FUNCTION: LEGORACERS2 0x4bd3c0
int cParticleManager::UpdateObject(float p_time)
{
	cEffectRenderer** p = m_Clients;
	for (int i = 0; i < m_Count; i++, p++) {
		(*p)->Update();
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4bd3f0
void cParticleManager::Render()
{
	cRenderer* renderer = gpRenderer;
	renderer->SetRenderPipeline(tGenericRendering);
	renderer->LastRenderPipeState = tGenericRendering;
	renderer->pLastRenderObject = 0;
	cRenderCache*& r2 = renderer->Caches[1]; // UNSURE-REF: reference local reproduces original order; author intent unverified
	r2->Render();
	if (renderer->LastRenderPipeState) {
		renderer->SetRenderPipeline(tUndoLastPipelineState);
	}

	gpRenderer->SetRenderPipeline(tParticleRendering);

	cEffectRenderer** p = m_Clients;
	for (int i = 0; i < m_Count; i++, p++) {
		(*p)->Render();
	}

	gpRenderer->SetRenderPipeline(tUndoParticleRendering);
}

// FUNCTION: LEGORACERS2 0x4bd480
void cParticleManager::RegisterRenderer(cEffectRenderer* p_client)
{
	if (!Limits::Room(Limits::eTable_ParticleClients, m_Count, sizeof(m_Clients) / sizeof(m_Clients[0]))) { // PLUS: the original does not check
		return;
	}

	m_Clients[m_Count] = p_client;
	m_Count++;
}

// FUNCTION: LEGORACERS2 0x4bd4a0
void cParticleManager::UnregisterRenderer(cEffectRenderer* p_client)
{
	for (int i = 0; i < m_Count; i++) {
		if (m_Clients[i] == p_client) {
			m_Count--;
			for (; i < m_Count; i++) {
				m_Clients[i] = m_Clients[i + 1];
			}
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4bd4f0
cParticle* cParticleManager::GetParticle()
{
	cParticleLink* node = m_pFree;
	if (node == 0) {
		return 0;
	}

	m_pFree = node->m_pNext;
	node->m_pNext = m_pUsed;
	node->m_pPrev = 0;
	if (m_pUsed) {
		m_pUsed->m_pPrev = node;
	}
	m_pUsed = node;
	SubFrame::Fresh(node); // PLUS

	node->Colour = cBGRA(0xffffffff);
	node->ColourStore = cBGRA(0xffffffff);
	node->XSize = 1.0f;
	node->YSize = 1.0f;
	node->MaxSize = 1.0f;
	Vector zero(0.0f, 0.0f, 0.0f);
	node->Transparency = tNotTransparent;
	node->ZBias = 0;
	node->Angle = 0;
	node->GetVelocity() = zero;
	return node;
}

// FUNCTION: LEGORACERS2 0x4bd590
void cParticleManager::FreeParticle(cParticle* p_node)
{
	if (p_node) {
		cParticleLink* link = static_cast<cParticleLink*>(p_node);
		cParticleLink* next = link->m_pNext;
		cParticleLink* prev = link->m_pPrev;
		if (next) {
			next->m_pPrev = prev;
		}
		if (prev) {
			prev->m_pNext = next;
		}
		else {
			m_pUsed = next;
		}
		link->m_pNext = m_pFree;
		link->m_pPrev = 0;
		m_pFree = link;
	}
}
