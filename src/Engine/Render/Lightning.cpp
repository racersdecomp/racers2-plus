#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Lightning.h"

#include "Engine/Splines/Bezier.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Memory.h"
#include "Engine/Core/Random.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Culling Planes.h"
#include <math.h>

// One compilation unit (0x4fc750 - 0x4fdd10): cLightning. It opens with the maths.h initialiser
// (0x4fc750 jmp -> 0x4fc760, maths.h's TWOPI copy at 0x6f9a50). 0x4fce50 is the
// empty atexit stub VC6 registers for the static control-point array in UpdateBezier, and
// 0x4fdcb0 (jmp) / 0x4fdcc0 is the static initialiser of gRegisterLightning.

struct sLightningTexture {
	int m_texture;
	float m_uv[4];
};

// A vector that is not (nearly) parallel to the direction, to build the side vector from.
inline void PickReferenceAxis(Vector& p_ref, const Vector& p_dir)
{
	p_ref = Vector(0.0f, 0.0f, 1.0f);
	float z = p_dir.z;
	if (AbsBits(z) > 0.9f) {
		p_ref = Vector(0.0f, 1.0f, 0.0f);
	}
}

// FUNCTION: LEGORACERS2 0x4fc770
void cLightningThread::Initialise(sInitLightning& p_desc, int p_material, int p_texture)
{
	m_pDesc = &p_desc;

	cRandom* random = cRandom::GetRandomWrapper();
	float twoPi = g_pi + g_pi;
	m_WavePhase = (random->m_Float1.FUN_inline_Next() - 1.0f) * twoPi;
	m_WavePhaseStep = g_pi * (1.0f / 60.0f); // PORT: times the reciprocal, as VC6 compiled the division

	random = cRandom::GetRandomWrapper();
	cRandqfloat& generator = random->m_Float1; // UNSURE-REF: reference local reproduces original order; author intent unverified
	float random01 = generator.FUN_inline_Next01();
	m_WavePointStep = ((random01 + random01 + 1.0f) * g_pi) / (float) m_pDesc->m_numPoints;

	cRenderer* renderer;
	int i;
	cRenderGroup* mesh = new cRenderGroup;
	m_pMesh = mesh;
	m_numVertices = m_pDesc->m_numPoints << 2;
	m_numPrims = m_pDesc->m_numPoints * 4 - 4;
	int indexCount = m_numPrims * 3;
	mesh->FUN_inline_SetMaterial(p_material);
	m_pMesh->FUN_inline_SetNumPrims(m_numPrims);
	m_pMesh->FUN_inline_SetNumVertices(m_numVertices);

	renderer = gpRenderer;
	m_pMesh->FUN_inline_SetVertices(renderer->CreateVertexBuffer(9, m_numVertices, 1, 1));
	renderer = gpRenderer;
	m_pMesh->FUN_inline_SetIndices(renderer->CreatePrimitiveBuffer(tTriangleListPrimitive, indexCount));
	m_pMesh->FUN_inline_SetFlag(0x20);
	m_pMesh->FUN_inline_GetLayers()->FUN_inline_Reset(1);
	m_pMesh->FUN_inline_GetLayers()->FUN_inline_AddLayer(0, p_texture, 0, 3);

	i = 0;
	cPrimitiveBuffer* indexBuffer = m_pMesh->FUN_inline_GetIndices();
	if (indexBuffer->Open(0, 0, 1) == 1) {
		unsigned short* indices = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemoryHigh(indexCount * 2, "Temp indices");
		unsigned short* index = indices;
		for (i = 0; i < (m_numPrims >> 2); i++) {
			short base = (short) (i * 4);
			*index++ = base;
			*index++ = (short) (base + 1);
			*index++ = (short) (base + 5);
			*index++ = base;
			*index++ = (short) (base + 5);
			*index++ = (short) (base + 4);
			*index++ = (short) (base + 3);
			*index++ = (short) (base + 2);
			*index++ = (short) (base + 6);
			*index++ = (short) (base + 3);
			*index++ = (short) (base + 6);
			*index++ = (short) (base + 7);
		}

		indexBuffer->FUN_inline_AddIndices(indices, indexCount);
		cMemorySystem::GetMemorySys()->FreeMemory(indices);
		indexBuffer->Close(1, 1);
	}

	i = 0;
	cVertexBuffer* vertices = m_pMesh->FUN_inline_GetVertices();
	if (vertices->Open(0, 0, 1, 0) == 1) {
		vertices->SetVertex(0);
		for (i = 0; i < (m_numVertices >> 2); i++) {
			cTextureUV uv0(0.0f, 0.0f);
			vertices->SetTextureCoord(0, uv0);
			vertices->SetNextVertex();
			cTextureUV uv1(1.0f, 0.0f);
			vertices->SetTextureCoord(0, uv1);
			vertices->SetNextVertex();
			cTextureUV uv2(0.0f, 1.0f);
			vertices->SetTextureCoord(0, uv2);
			vertices->SetNextVertex();
			cTextureUV uv3(1.0f, 1.0f);
			vertices->SetTextureCoord(0, uv3);
			vertices->SetNextVertex();
		}

		vertices->Close(1);
		i = 0;
	}

	renderer = gpRenderer;
	renderer->FinaliseRenderGroup(*m_pMesh);
	m_VerticesValid = i;
	m_FramesPerCurve = FloatToInt((float) (int) cAtomPhysics::PhysicsFPS * m_pDesc->m_unk0x60);
	m_NewerCurve = i;

	int n = 2;
	do {
		m_FramesLeft = i;
		UpdateBezier(1);
		n--;
	} while (n);
}

// FUNCTION: LEGORACERS2 0x4fcba0
void cLightningThread::UpdateBezier(int p_init)
{
	if (m_FramesLeft == 0) {
		float t = 0.0f;
		int last = m_pDesc->m_numPoints - 1;
		float span = (float) last;
		float step = 1.0f / span;
		float period = (float) m_FramesPerCurve;
		float invPeriod = 1.0f / period;
		static Vector ControlPoints[8];
		float extent = m_pDesc->m_ControlExtent;
		float half = extent * 0.5f;
		for (int point = 0; point < 8; point++) {
			ControlPoints[point].x = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() * extent - half;
			ControlPoints[point].y = 0.0f;
			ControlPoints[point].z = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() * extent - half;
		}

		m_NewerCurve ^= 1;
		Vector* newer = (Vector*) ((char*) this + m_NewerCurve * 0x180);
		Vector* older = (Vector*) ((char*) this + (m_NewerCurve ^ 1) * 0x180);
		if (p_init == 1) {
			int i = 0;
			if (0 < m_pDesc->m_numPoints) {
				do {
					GetBezierPoint(ControlPoints, 8, t, *older);
					t += step;
					i++;
					older++;
				} while (i < m_pDesc->m_numPoints);
			}

			older = (Vector*) ((char*) this + (m_NewerCurve ^ 1) * 0x180);
			t = 0.0f;
		}

		for (int i = 0; i < m_pDesc->m_numPoints; i++, newer++, older++) {
			GetBezierPoint(ControlPoints, 8, t, *newer);
			m_Offsets[i] = *older;
			m_OffsetSteps[i].x = (newer->x - older->x) * invPeriod;
			m_OffsetSteps[i].y = 0.0f;
			m_OffsetSteps[i].z = (newer->z - older->z) * invPeriod;
			t += step;
		}

		m_FramesLeft = m_FramesPerCurve;
	}
	else {
		for (int i = 0; i < m_pDesc->m_numPoints; i++) {
			m_Offsets[i] += m_OffsetSteps[i];
		}

		m_FramesLeft--;
	}
}

// p_out = p_a x p_b. UNSURE-NAME
static inline void BoltCross(Vector& p_out, const Vector& p_a, const Vector& p_b) // HELPER-FIT
{
	p_out.z = (p_a.x * p_b.y) - (p_a.y * p_b.x);
	p_out.x = (p_a.y * p_b.z) - (p_a.z * p_b.y);
	p_out.y = (p_a.z * p_b.x) - (p_a.x * p_b.z);
}

// FUNCTION: LEGORACERS2 0x4fce60
int cLightningThread::Update()
{
	float half = m_pDesc->m_Scatter * 0.5f;
	UpdateBezier(0);

	sInitLightning* desc = m_pDesc;
	Vector step = desc->m_End;
	step -= desc->m_Start;
	Vector dir = step;
	step *= 1.0f / (float) desc->m_numPoints;
	dir.Normalise();

	desc = m_pDesc;
	Vector pos = desc->m_Start;
	m_Points[0] = desc->m_Start;
	m_Points[desc->m_numPoints - 1] = desc->m_End;

	int i = 1;
	if (1 < m_pDesc->m_numPoints - 1) {
		do {
			pos += step;
			// One r / w pair of locals is reused for the three components.
			cRandom* r;
			float w;
			{
				r = cRandom::GetRandomWrapper();
				w = m_pDesc->m_Scatter;
				m_Points[i].x = ((r->m_Float1.FUN_inline_Next() - 1.0f) * w + pos.x) - half;
			}
			{
				r = cRandom::GetRandomWrapper();
				w = m_pDesc->m_Scatter;
				m_Points[i].y = ((r->m_Float1.FUN_inline_Next() - 1.0f) * w + pos.y) - half;
			}
			{
				r = cRandom::GetRandomWrapper();
				w = m_pDesc->m_Scatter;
				m_Points[i].z = ((r->m_Float1.FUN_inline_Next() - 1.0f) * w + pos.z) - half;
			}
			i++;
		} while (i < m_pDesc->m_numPoints - 1);
	}

	Vector ref;
	PickReferenceAxis(ref, dir);

	BoltCross(m_Side, ref, dir);
	m_Side.Normalise();
	m_Up.Cross(m_Side, dir);
	m_Up.Normalise();

	m_Basis.SetColumn(0, m_Side);
	m_Basis.SetColumn(1, dir);
	m_Basis.SetColumn(2, m_Up);

	Vector offset;
	int phaseIndex = 0;
	int n = m_pDesc->m_numPoints;
	int phaseStep = 0x800000 / (n - 1);
	half = m_WavePhase;		// `half` is reused for the wave phase
	Vector base;
	base.x = m_pDesc->m_WaveAmplitude;
	base.y = 0.0f;
	base.z = 0.0f;
	i = 0;
	if (0 < n) {
		do {
			float wave = sinf(half) * SineLookup(phaseIndex >> 16);
			phaseIndex += phaseStep;
			half += m_WavePointStep;
			// The wave's offset of the point; keep the multiply and the add written per component.
			offset.x = (base.x + m_Offsets[i].x) * wave;
			offset.y = (base.y + m_Offsets[i].y) * wave;
			offset.z = (base.z + m_Offsets[i].z) * wave;
			offset *= m_Basis;
			Vector& pt = m_Points[i]; // UNSURE-REF: reference local reproduces original order; author intent unverified
			pt.x += offset.x;
			pt.y += offset.y;
			pt.z += offset.z;
			i++;
		} while (i < m_pDesc->m_numPoints);
	}

	desc = m_pDesc;
	m_WavePhase = m_WavePhaseStep + m_WavePhase;
	m_Center = desc->m_End;
	m_Center -= desc->m_Start;
	m_Center *= 0.5f;
	desc = m_pDesc;
	// Keep FMAX: the length is evaluated twice.
	float radius = FMAX(sqrtf(m_Center.DotXYZ(m_Center)), /* PORT: grouped as the original */ desc->m_Scatter * 0.5f + desc->m_ControlExtent + desc->m_WaveAmplitude);

	m_Radius = desc->m_FlareSize + desc->m_FlareSize + radius;
	m_Center += desc->m_Start;
	m_VerticesValid = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4fd400
void cLightningThread::UpdateVertexBuffer()
{
	if (m_VerticesValid == 0) {
		cVertexBuffer* vertices = m_pMesh->pVertexBuffer;
		m_Side *= m_pDesc->m_unk0x54;
		m_Up *= m_pDesc->m_unk0x54;
		if (vertices->Open(0, 0, 1, 0) == 1) {
			char* out = vertices->GetVertexOffset(0) + vertices->GetVectorOffset();
			int stride = vertices->GetVertexSize();
			int n = m_pDesc->m_numPoints;
			Vector* point = m_Points;
			if (0 < n) {
				do {
					*(float*) out = point->x + m_Side.x;
					*(float*) (out + 4) = m_Side.y + point->y;
					*(float*) (out + 8) = point->z + m_Side.z;
					out += stride;
					*(float*) out = point->x - m_Side.x;
					*(float*) (out + 4) = point->y - m_Side.y;
					*(float*) (out + 8) = point->z - m_Side.z;
					out += stride;
					*(float*) out = point->x + m_Up.x;
					*(float*) (out + 4) = m_Up.y + point->y;
					*(float*) (out + 8) = point->z + m_Up.z;
					out += stride;
					*(float*) out = point->x - m_Up.x;
					*(float*) (out + 4) = point->y - m_Up.y;
					*(float*) (out + 8) = point->z - m_Up.z;
					out += stride;
					point++;
					n--;
				} while (n != 0);
			}

			vertices->Close(1);
		}

		m_VerticesValid = 1;
	}
}

// FUNCTION: LEGORACERS2 0x4fd580
void cLightningThread::Render()
{
	if (gpCurrentCamera->TransCullingPlanes.IsSphereInside(&m_Center, m_Radius)) {
		UpdateVertexBuffer();
		cRenderer* renderer = gpRenderer;
		renderer->ProcessAndRenderGeometry(*m_pMesh);
	}
}

// FUNCTION: LEGORACERS2 0x4fd600
void cLightningThread::Shutdown()
{
	cRenderGroup* mesh = m_pMesh;
	if (mesh) {
		delete mesh;
		m_pMesh = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4fd630
cLightning::cLightning(sInitLightning* p_desc) : cObject(tGeneral, p_desc, 0)
{
	m_Desc = *p_desc;
}

// FUNCTION: LEGORACERS2 0x4fd730
void cLightning::InitialiseObject()
{
	int i;
	cMaterialProps material;

	cObject::InitialiseObject();

	material.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Emissive = sColour(1.0f, 1.0f, 1.0f, 1.0f);
	material.m_Power = 0.0f;
	material.m_Transparency = 0.0f;
	material.m_TransparencyType = tSaturativeColour;
	m_Visible = 1;
	m_Material = gpRenderer->LoadMaterial(material, 0);
	m_BoltTexture = gpRenderer
					  ->LoadTexture("game data\\common\\textures\\lightning.tga", tMapTypeBase, -1, 1, 1);
	m_FlareTexture = gpRenderer
					  ->LoadTexture("game data\\common\\effects\\common\\textures\\flares\\big_flare.tga", tMapTypeBase, -1, 1, 1);

	Vector delta = m_Desc.m_End;
	delta -= m_Desc.m_Start;
	if (delta.GetLengthSquared() < 0.001f) {
		m_Desc.m_End = m_Desc.m_Start;
		m_Desc.m_End += Vector(1.0f, 0.0f, 0.0f); // start and end coincide: give the bolt length 1
	}

	for (i = 0; i < 2; i++) {
		m_Flares[i] = gParticleManager.GetParticle();
		if (m_Flares[i]) {
			if (i == 0) {
				m_Flares[i]->GetPosition() = m_Desc.m_Start;
			}
			else {
				m_Flares[i]->GetPosition() = m_Desc.m_End;
			}
			m_Flares[i]->Texture = cTextureRect(m_FlareTexture, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
			m_Flares[i]->FUN_inline_SetSize(m_Desc.m_FlareSize, m_Desc.m_FlareSize);
			m_Flares[i]->Transparency = tSaturativeColour;
			m_Flares[i]->ZBias = -0.01f;
		}
	}

	for (i = 0; i < m_Desc.m_numBolts; i++) {
		m_Threads[i].Initialise(m_Desc, m_Material, m_BoltTexture);
	}

	UpdateObject(0.0f);
}

// FUNCTION: LEGORACERS2 0x4fda30
int cLightning::UpdateObject(float p_time)
{
	float scale = (cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() * m_Desc.m_FlareSize) + m_Desc.m_FlareSize;
	int i;
	for (i = 0; i < m_Desc.m_numBolts; i++) {
		m_Threads[i].Update();
	}

	for (i = 0; i < 2; i++) {
		if (m_Flares[i]) {
			m_Flares[i]->FUN_inline_SetSize(scale, scale);
		}
	}

	if (m_Desc.m_unk0x68 != 1.0f && cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Next01() < m_Desc.m_unk0x68) {
		m_Visible ^= 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4fdb20
void cLightning::Render()
{
	if (m_Visible) {
		if (m_Flares[0]) {
			cRenderer* renderer = gpRenderer;
			int dist = gpRenderer->GetZOrder(&m_Desc.m_Start);
			renderer = gpRenderer;
			renderer->Caches[0]->Add(tGenericObject, 0, this, dist);
		}

		// A second, separate test of the same flare: keep it un-nested.
		if (m_Flares[0]) {
			cRenderer* renderer = gpRenderer;
			int dist = gpRenderer->GetZOrder(&m_Desc.m_Start);
			renderer = gpRenderer;
			renderer->Caches[0]->Add(tParticle, 0, m_Flares[0], dist);
		}

		if (m_Flares[1]) {
			cRenderer* renderer = gpRenderer;
			int dist = gpRenderer->GetZOrder(&m_Desc.m_End);
			renderer = gpRenderer;
			renderer->Caches[0]->Add(tParticle, 0, m_Flares[1], dist);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4fdbd0
void cLightning::RenderDirectly(void* p_a)
{
	cRenderer* renderer = gpRenderer;
	renderer->SetNoWorldMatrix();
	int i = 0;
	if (0 < m_Desc.m_numBolts) {
		do {
			m_Threads[i].Render();
			i++;
		} while (i < m_Desc.m_numBolts);
	}
}

// FUNCTION: LEGORACERS2 0x4fdc10
void cLightning::ShutDownObject()
{
	for (int i = m_Desc.m_numBolts - 1; i >= 0; i--) {
		m_Threads[i].Shutdown();
	}

	if (m_Flares[1]) {
		gParticleManager.FreeParticle(m_Flares[1]);
	}

	if (m_Flares[0]) {
		gParticleManager.FreeParticle(m_Flares[0]);
	}

	cRenderer* renderer = gpRenderer;
	renderer->UnloadTexture(m_FlareTexture, 1);
	renderer = gpRenderer;
	renderer->UnloadTexture(m_BoltTexture, 1);
	renderer = gpRenderer;
	renderer->UnloadMaterial(m_Material);
	cObject::ShutDownObject();
}

// GLOBAL: LEGORACERS2 0x6f99d0
cRegisterLightning gRegisterLightning = cRegisterLightning("cLightning");

// GLOBAL: LEGORACERS2 0x54b974
cObjectFactory* pRegisterLightning = &gRegisterLightning;

