#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Shooting Stars.h"

#include "Engine/Render/Camera.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Engine/Render/Overlay.h"
#include "Engine/Render/RGBA.h"

#include <math.h>


// A colour value of the material description, built as a temporary and copied as one block.

// Static initialisers: 0x479050 (2 pi, from maths.h), 0x479b50 (the factory).

// Defined further down, where the original has its initialiser 0x479b50: its name string follows the
// strings of the functions before it.

// GLOBAL: LEGORACERS2 0x5478f8
cObjectFactory* pRegisterShootingStars = &gRegisterShootingStars;

// FUNCTION: LEGORACERS2 0x479060
cShootingStars::cShootingStars(sInitShootingStars* p_desc) : cObject(tGeneral, p_desc, 0)
{
	m_Params = *p_desc;
	m_pMesh = 0;
	m_pStars = 0;
}

// FUNCTION: LEGORACERS2 0x479100
void cShootingStars::InitialiseObject()
{
	cMaterialProps material;
	int i;

	cObject::InitialiseObject();

	m_pStars = new sShootingStar[m_Params.m_Count];

	material.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Emissive = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Power = 0.0f;
	material.m_Transparency = 0.0f; // PORT: unset in the original; zero draws as it does
	material.m_TransparencyType = tAdditiveAlpha;
	m_Material = gpRenderer->LoadMaterial(material, 1);

	m_pMesh = new cRenderGroup;
	int numIndices = m_Params.m_Count * 6;
	int numVertices = m_Params.m_Count * 4;
	m_pMesh->FUN_inline_SetMaterial(m_Material);
	m_pMesh->FUN_inline_SetNumPrims(0);
	m_pMesh->FUN_inline_SetNumVertices(0);
	m_pMesh->FUN_inline_SetVertices(cRenderer::Instance()->CreateVertexBuffer(0xd, numVertices, 1, 1));
	m_pMesh->FUN_inline_SetIndices(cRenderer::Instance()->CreatePrimitiveBuffer(tTriangleListPrimitive, numIndices));

	// One layer: id 0, no texture.
	m_pMesh->FUN_inline_GetLayers()->FUN_inline_Reset(1);
	m_pMesh->FUN_inline_GetLayers()->FUN_inline_AddLayer(0, -1, 0, 0);
	m_pMesh->FUN_inline_SetFlag(0x20);
	m_pMesh->FUN_inline_SetFlag(0x40);

	cPrimitiveBuffer* ib = m_pMesh->FUN_inline_GetIndices();
	if (ib->Open(0, numIndices, 1) == 1) {
		unsigned short* indices = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemoryHigh(numIndices * 2, "Temp indices");
		int base = 0;
		unsigned short* p = indices;
		for (i = 0; i < m_Params.m_Count; i++) {
			*p++ = base;
			*p++ = base + 1;
			*p++ = base + 2;
			*p++ = base + 1;
			*p++ = base + 3;
			*p++ = base + 2;
			base += 4;
		}
		ib->FUN_inline_AddIndices(indices, numIndices);
		cMemorySystem::GetMemorySys()->FreeMemory(indices);
		ib->Close(1, 1);
	}

	m_Color = cBGRA(*(unsigned int*) &cRGBA(0, 0xb0, 0xff, 0));
	m_Dir = Vector(1.0f, 0.0f, 0.0f);
	m_Threshold = 1.0f - m_Params.m_Rate / ((float) (int) cAtomPhysics::PhysicsFPS * 0.25f);
	cRenderer::Instance()->FinaliseRenderGroup(*m_pMesh);
}

// FUNCTION: LEGORACERS2 0x4794d0
void cShootingStars::ShutDownObject()
{
	if (m_pMesh) {
		delete m_pMesh;
		m_pMesh = 0;
	}
	gpRenderer->UnloadMaterial(m_Material);
	if (m_pStars) {
		delete m_pStars;
		m_pStars = 0;
	}
	cObject::ShutDownObject();
}

// The drop of the sky dome at a distance (k * d^2). The named result is a rounding point: without it c2 folds
// `a + d*d*-k` into `fsubp` with +k.
static inline float StarDrop(float p_d)
{
	float drop = p_d * p_d * -8.138021e-06f;
	return drop;
}

// FUNCTION: LEGORACERS2 0x479540
int cShootingStars::UpdateObject(float p_time)
{
	cVertexBuffer* vb = m_pMesh->pVertexBuffer;
	int vertices = 0;
	sShootingStar* freeStar = 0;
	Vector out;
	Vector p;
	Vector side;

	// uv after the first call, i before star: the original stores them through the zero register.
	cTextureUV uv(0.0f, 0.0f);
	vb->SetDirectAccess(1);
	if (vb->Open(0, 0, 1, 0) == 1) {
		vb->SetVertex(0);
		int i = 0;
		sShootingStar* star = m_pStars;
		for (; i < m_Params.m_Count; i++, star++) {
			// original: PC listing 0x4795a2..0x4795ac tests the sign bit via mov/not/test 0x80000000 (codebase float sign-bit idiom)
			if (~*(unsigned int*) &star->m_Time & 0x80000000) {
				Vector dir = m_Dir;
				star->m_Time = cAtomPhysics::PhysicsDeltaMS + star->m_Time;
				if (star->m_Time < 250.0f) {
					star->m_End.x = dir.x * star->m_Speed + star->m_End.x;
					star->m_End.y = dir.y * star->m_Speed + star->m_End.y;
					star->m_End.z = dir.z * star->m_Speed + star->m_End.z;
				}
				if (star->m_Time >= 1250.0f) {
					star->m_Time = -1.0f;
				}
				else {
					m_Color.Alpha = (unsigned char) FloatToInt((star->m_Time < 250.0f ? 0.5f : (1250.0f - star->m_Time) * 0.0005f) * 255.0f);

					out = star->m_Pos;
					out *= -1.0f;
					p = star->m_End;
					p -= star->m_Pos;
					side.Cross(p, out);
					side.Normalise();
					side *= 5.0f;

					p = star->m_Pos;
					p.y = FSUM(StarDrop(p.x), StarDrop(p.z)) + p.y;
					p.x = p.x - side.x;
					p.y = p.y - side.y;
					p.z = p.z - side.z;
					vb->SetVector(p);
					vb->SetColour(m_Color);
					vb->SetTextureCoord(0, uv);
					vb->SetNextVertex();

					p = star->m_Pos;
					p.y = FSUM(StarDrop(p.x), StarDrop(p.z)) + p.y;
					p.x = side.x + p.x;
					p.y = side.y + p.y;
					p.z = side.z + p.z;
					vb->SetVector(p);
					vb->SetColour(m_Color);
					vb->SetTextureCoord(0, uv);
					vb->SetNextVertex();

					p = star->m_End;
					p.y = FSUM(StarDrop(p.x), StarDrop(p.z)) + p.y;
					p.x = p.x - side.x;
					p.y = p.y - side.y;
					p.z = p.z - side.z;
					vb->SetVector(p);
					vb->SetColour(m_Color);
					vb->SetTextureCoord(0, uv);
					vb->SetNextVertex();

					p = star->m_End;
					p.y = FSUM(StarDrop(p.x), StarDrop(p.z)) + p.y;
					p.x = side.x + p.x;
					p.y = side.y + p.y;
					p.z = side.z + p.z;
					vb->SetVector(p);
					vb->SetColour(m_Color);
					vb->SetTextureCoord(0, uv);
					vb->SetNextVertex();

					vertices += 4;
				}
			}
			else {
				freeStar = star;
			}
		}
		vb->Close(1);
	}
	vb->SetDirectAccess(0);

	if (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() > m_Threshold && freeStar) {
		float base = ((1.0f / (float) (int) cAtomPhysics::PhysicsFPS) * 1536.0f) * 4.0f;
		freeStar->m_Time = 0.0f;
		freeStar->m_Speed = cRandom::GetRandomWrapper()->FUN_inline_Range(base * 0.75f, base);
		float angle = RAND_SCALED(g_pi + g_pi);
		float dist = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() * 1536.0f + 3072.0f;
		freeStar->m_Pos.y = 1536.0f;
		freeStar->m_Pos.x = sinf(angle) * dist;
		freeStar->m_Pos.z = cosf(angle) * dist;
		freeStar->m_End = freeStar->m_Pos;
	}

	m_pMesh->NumVertices = (short) vertices;
	m_pMesh->NumFaces = (short) (vertices >> 1);
	return 0;
}

// FUNCTION: LEGORACERS2 0x479a90
void cShootingStars::Render()
{
	// The key comes from the queue read once; the submit goes through a second read of the renderer's
	// cache pointer through a local copy of gpRenderer (0x479a90: that keeps the original's two cache registers).
	cRenderCache* queue = cRenderer::Instance()->Caches[0];
	cRenderer* view = cRenderer::Instance();
	view->Caches[0]->Add(tGenericObject, 0, this, (queue->m_TableSize - 1) << queue->m_Shift);
}

// FUNCTION: LEGORACERS2 0x479ac0
void cShootingStars::RenderDirectly(void* p_unused)
{
	if ((unsigned short) m_pMesh->NumFaces > 0) {
		Vector pos;
		pos.z = 0.0f;
		pos.y = 0.0f;
		pos.x = 0.0f;
		Quaternion rot;
		rot.V = pos;
		rot.R = 1.0f;
		gpRenderer->SetWorldMatrix(&rot, &gpCurrentCamera->RenderPos);
		gpRenderer->ProcessAndRenderGeometry(*m_pMesh);
	}
}

// GLOBAL: LEGORACERS2 0x572710
cRegisterShootingStars gRegisterShootingStars = cRegisterShootingStars("cShootingStars");

