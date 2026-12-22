#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Engine/Terrain/Waterfalls.h"
#include "Engine/Core/Math Macros.h"

#include "Engine/Render/Camera.h"
#include "Engine/Core/Memory.h"
#include "Engine/Render/Textures.h"
#include "Engine/Terrain/Water.h"
#include "Engine/Core/Random.h"
#include "Engine/Render/Render Object.h"

#include <math.h>


// Compilation unit 0x4ce3a0 - 0x4d0b40. 0x4ce3a0 (jmp thunk) / 0x4ce3b0: compiler-generated dynamic
// initialiser of this unit's copy of TWOPI, from maths.h (0x67b6f4). Not annotated.
// 0x4cfe00 (jmp thunk) / 0x4cfe10 is the static initialiser of gRegisterWaterFall and 0x4d0ae0 /
// 0x4d0af0 that of gRegisterSteamPoint.

// The shared sine table the original builds on first use (g_sineTable 0x578cc0, guard 0x5790c0; maths.cpp).

// FUNCTION: LEGORACERS2 0x4ce3c0
cWaterFall::cWaterFall(sInitWaterFall* p_desc) : cObject(tGeneral, p_desc, 0)
{
	m_Desc = *p_desc;
	m_pTarget = 0;
	m_pTarget2 = 0;
	m_ScrollU = 0.0f;
	m_ScrollV = 0.0f;
	m_Color.FUN_inline_SetRGBA(m_Desc.m_Color);
	m_Color.Alpha = 0xff;
	m_Centre = Vector(0.0f, 0.0f, 0.0f);
	m_Radius = 0.0f;
	m_numSplash = 0;
	m_numDrops = 0;
	m_numSpray = 0;
	m_numPoints = 0;
}

// FUNCTION: LEGORACERS2 0x4ce500
void cWaterFall::InitialiseObject()
{
	cObject::InitialiseObject();
	m_TexSmoke = cRenderer::Instance()->LoadTexture("game data\\common\\effects\\common\\textures\\smoke1.tga", tMapTypeBase, -1, 1, 1);
	m_TexDrop = cRenderer::Instance()->LoadTexture(
		"game data\\common\\effects\\common\\textures\\waterfall_effects\\water_droplet.tga", tMapTypeBase, -1, 1, 1
	);

	int i;
	for (i = 0; i < 0x20; i++) {
		m_Spray[i] = 0;
	}

	for (i = 0; i < 0x20; i++) {
		m_Drops[i] = 0;
	}

	for (i = 0; i < 0x40; i++) {
		m_Splash[i] = 0;
	}

	if (m_Desc.m_Source.Name[0] != '\0') {
		m_pTarget = cObject::GetcObject(m_Desc.m_Source, 1, 0);
	}
	else {
		m_pTarget = 0;
	}

	if (m_Desc.m_Second.Name[0] != '\0') {
		m_pTarget2 = cObject::GetcObject(m_Desc.m_Second, 1, 0);
	}
	else {
		m_pTarget2 = 0;
	}

	FindWaterfallEdges(m_Desc.m_Mode);
	m_IsEditor = cApplication::GetApp()->IsEditor();
}

// FUNCTION: LEGORACERS2 0x4ce5f0
void cWaterFall::ShutDownObject()
{
	FreeParticles();
	m_numSplash = 0;
	m_numDrops = 0;
	m_numSpray = 0;
	cRenderer::Instance()->UnloadTexture(m_TexDrop, 1);
	cRenderer::Instance()->UnloadTexture(m_TexSmoke, 1);
	cObject::ShutDownObject();
}

// Frees every particle.
// FUNCTION: LEGORACERS2 0x4ce640
void cWaterFall::FreeParticles()
{
	cParticle** particle = m_Spray;
	int n = 0x20;
	do {
		gParticleManager.FreeParticle(*particle);
		*particle = 0;
		particle++;
		n--;
	} while (n != 0);

	particle = m_Drops;
	n = 0x20;
	do {
		gParticleManager.FreeParticle(*particle);
		*particle = 0;
		particle++;
		n--;
	} while (n != 0);

	particle = m_Splash;
	n = 0x40;
	do {
		gParticleManager.FreeParticle(*particle);
		*particle = 0;
		particle++;
		n--;
	} while (n != 0);
}

// FUNCTION: LEGORACERS2 0x4ce6c0
int cWaterFall::UpdateObject(float p_time)
{
	cObject* oldTarget = m_pTarget;
	if (!oldTarget || m_IsEditor != 0) {
		if (m_Desc.m_Source.Name[0] != '\0') {
			m_pTarget = cObject::GetcObject(m_Desc.m_Source, 1, 0);
		}
		else {
			m_pTarget = 0;
		}
	}

	if (!m_pTarget2 || m_IsEditor != 0) {
		if (m_Desc.m_Second.Name[0] != '\0') {
			m_pTarget2 = cObject::GetcObject(m_Desc.m_Second, 1, 0);
		}
		else {
			m_pTarget2 = 0;
		}
	}

	if (oldTarget != m_pTarget) {
		FreeParticles();
		FindWaterfallEdges(m_Desc.m_Mode);
	}

	if (m_pTarget) {
		UpdateModel();
		UpdateWaterSplashes();
		CreateWaterSplashes();
		UpdateWaterDrops();
		CreateWaterDrops();
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4ce7a0
void cWaterFall::FindWaterfallEdges(int p_unused)
{
	if (m_pTarget) {
		cModel* model = m_pTarget->pRenderObject->pModel;
		if (!model) {
			m_pTarget = 0;
			return;
		}

		Vector max;
		Vector dir;
		Vector min;
		int bestIndex = 0;
		cVertexBuffer* vertices = model->pDetailLevels->pRenderGroups->pVertexBuffer;
		Matrix matrix;
		matrix = m_pTarget->pRenderObject->Rot;
		float bestLength = 0.0f;
		cObject* target = m_pTarget;
		Vector offset = target->pRenderObject->Pos;
		int count = vertices->GetNumVertices();
		m_numPoints = 0;
		m_minY = 2147483648.0f;

		int i; // one counter shared by the group loop and the point loops below
		int m;
		for (i = 0; i < model->NumDetailLevels; i++) {
			sModelGroup* group = &model->pDetailLevels[i];
			for (m = 0; m < group->NumRenderGroups; m++) {
				cRenderGroup* mesh = &group->pRenderGroups[m];
				mesh->Effects.m_Effects.NoCulling = 1;
			}
		}

		if (vertices->Open(0, 0, 1, 0) == 1) {
			sWaterFallPoint* points = m_Points;
			for (i = 0; i < count; i++) {
				float y = vertices->GetVector(i)->y;
				if (y < m_minY) {
					m_minY = y;
				}
			}

			for (i = 0; i < count; i++) {
				if (m_numPoints < 0x10) {
					if (AbsBits(m_minY - vertices->GetVector(i)->y) < 0.05f) {
						int j;
						for (j = 0; j < m_numPoints; j++) {
							if (points[j].m_Pos == *vertices->GetVector(i)) {
								break;
							}
						}

						if (j == m_numPoints) {
							points[m_numPoints].m_Pos = *vertices->GetVector(i);
							dir = *vertices->GetNormal(i);
							dir.y = 0.0f;
							if (dir.z * dir.z + dir.x * dir.x > 0.01f) {
								dir.Normalise();
							}
							else {
								dir = Vector(0.0f, 1.0f, 0.0f);
							}

							points[m_numPoints].m_Dir = dir;
							m_numPoints++;
						}
					}
				}
			}

			// The point farthest from the origin goes first.
			for (i = 0; i < m_numPoints; i++) {
				float d = points[i].m_Pos.DotXZY(points[i].m_Pos); // PORT: grouped as the original
				if (bestLength < d) {
					bestLength = d;
					bestIndex = i;
				}
			}

			sWaterFallPoint temp = points[0];
			points[0] = points[bestIndex];
			points[bestIndex] = temp;

			// Then every point is followed by the nearest of the remaining ones.
			for (i = 0; i < m_numPoints - 1; i++) {
				bestIndex = 0;
				bestLength = 2147483648.0f;
				for (int j = i + 1; j < m_numPoints; j++) {
					Vector prev = points[i].m_Pos;
					prev -= points[j].m_Pos;
					float d = ((prev.x * prev.x) + prev.y * prev.y) + prev.z * prev.z;
					if (bestLength > d) {
						bestLength = d;
						bestIndex = j;
					}
				}

				temp = points[i + 1];
				points[i + 1] = points[bestIndex];
				points[bestIndex] = temp;
			}

			m_Length = 0.0f;
			min.Set(2147483648.0f, 2147483648.0f, 2147483648.0f);
			max.Set(-2147483648.0f, -2147483648.0f, -2147483648.0f);
			for (i = 0; i < m_numPoints; i++) {
				points[i].m_Pos *= matrix;
				points[i].m_Dir *= matrix;
				points[i].m_Pos += offset;
				points[i].m_Dist = 0.0f;
				if (0 < i) {
					Vector p = points[i].m_Pos;
					p -= points[i - 1].m_Pos;
					points[i].m_Dist = p.GetLength();
					m_Length = points[i].m_Dist + m_Length;
				}

				min.Min(points[i].m_Pos);
				max.Max(points[i].m_Pos);
			}

			m_Length = m_Length * 0.999f;
			max -= min;
			max *= 0.5f;
			Vector ext = max;
			m_Centre = min;
			ext += Vector(2.0f, 4.0f, 2.0f);
			// PORT: summed x, z, y as the original (the radius differed by one bit)
			m_Radius = sqrtf(ext.x * ext.x + ext.z * ext.z + ext.y * ext.y);
			m_Centre += max;
			vertices->Close(0);
		}

		float length = FMAX(FMIN(m_Length, 50.0f), 10.0f);
		float intensity = FMAX(FMIN(m_Desc.m_Intensity, 1.0f), 0.0f);
		length = (intensity * length) * (1.0f / 50.0f); // PORT: times the reciprocal, as VC6 compiled the division
		m_numSpray = FloatToInt(length * 32.0f) & 0xfffffffe;
		m_numDrops = FloatToInt(length * 32.0f);
		m_numSplash = FloatToInt(length * 64.0f);
	}
}

// Adds a scroll step to an accumulated offset and keeps the offset within +-8.
static inline void WfWrap(float& p_total, float& p_step)
{
	float limit = 8.0f;
	float sum = p_step + p_total;
	p_total = sum;
	if (AbsBits(sum) > 8.0f) {
		if (sum < 0.0f) {
			limit = -8.0f;
		}

		p_total = sum - limit;
		p_step = p_step - limit;
	}
}

// Scrolls the texture coordinates of the model of the target.
// FUNCTION: LEGORACERS2 0x4cef80
void cWaterFall::UpdateModel()
{
	sModelGroup* group = m_pTarget->pRenderObject->pModel->FUN_inline_FindGroup(1);
	cRenderGroup* meshes = group ? group->pRenderGroups : 0;
	cVertexBuffer* vertices = meshes->pVertexBuffer;
	float deltaU;
	float deltaV;
	int offset;
	switch (m_Desc.m_Mode) {
	case tWaterFallScrollU:
		deltaU = m_Desc.m_Scroll[0];
		deltaV = m_Desc.m_Scroll[1];
		offset = vertices->GetTextureCoordsOffset();
		break;
	case tWaterFallScrollV:
		deltaU = m_Desc.m_Scroll[0];
		deltaV = m_Desc.m_Scroll[1];
		offset = vertices->GetTextureCoordsOffset() + 4;
		break;
	case tWaterFallScrollReverseU:
		deltaU = -m_Desc.m_Scroll[0];
		deltaV = -m_Desc.m_Scroll[1];
		offset = vertices->GetTextureCoordsOffset();
		break;
	case tWaterFallScrollReverseV:
		deltaU = -m_Desc.m_Scroll[0];
		deltaV = -m_Desc.m_Scroll[1];
		offset = vertices->GetTextureCoordsOffset() + 4;
		break;
	}

	WfWrap(m_ScrollU, deltaU);
	WfWrap(m_ScrollV, deltaV);

	if (vertices->Open(0, 0, 1, 0) == 1) {
		float* data = (float*) (vertices->GetVertexOffset(0) + offset);
		int stride = vertices->GetVertexSize();
		if (vertices->GetNumTextureCoords() > 1) {
			int n = vertices->GetNumVertices();
			for (int i = 0; i < n; i++) {
				data[0] = data[0] + deltaU;
				data[2] = data[2] + deltaV;
				data = (float*) ((char*) data + stride);
			}
		}
		else {
			int n = vertices->GetNumVertices();
			for (int i = 0; i < n; i++) {
				data[0] = data[0] + deltaU;
				data = (float*) ((char*) data + stride);
			}
		}

		vertices->Close(1);
	}
}

// Finds the segment of the path at the given distance from its start and the fraction along it.
// FUNCTION: LEGORACERS2 0x4cf1f0
void cWaterFall::GetEdgePosition(float p_distance, int& p_segment, float& p_fraction)
{
	if (p_distance < 0.0f) {
		p_distance = 0.0f;
	}

	if (p_distance > m_Length) {
		p_distance = m_Length;
	}

	float acc = 0.0f;
	int i = 1;
	for (; i < m_numPoints; i++) {
		acc = acc + m_Points[i].m_Dist;
		if (acc >= p_distance) {
			p_segment = i - 1;
			float start = acc - m_Points[i].m_Dist;
			p_fraction = (p_distance - start) / (acc - start);
			return;
		}
	}

	p_segment = 0;
	p_fraction = 0.0f;
}

// Creates the particles that are missing: spray and droplets along the top edge of the fall.
// FUNCTION: LEGORACERS2 0x4cf2b0
void cWaterFall::CreateWaterSplashes()
{
	int segment;
	float fraction;
	int i;
	cParticle** slot;
	float position;
	float step;
	cParticle* node;
	Vector pos;
	float rate;

	position = 0.0f;
	i = 0;
	slot = m_Spray;
	step = m_Length / (float) (m_numSpray >> 1);
	for (; i < m_numSpray; i++, slot++) {
		if (*slot == 0) {
			node = gParticleManager.GetParticle();
			*slot = node;
			if (node) {
				GetEdgePosition(position, segment, fraction);
				pos = m_Points[segment + 1].m_Pos;
				pos -= m_Points[segment].m_Pos;
				pos *= fraction;
				pos += m_Points[segment].m_Pos;
				node->Texture = cTextureRect(m_TexSmoke, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
				node->GetPosition() = pos;
				node->SetColour(0);
				node->m_userInts[0] = 0;
				rate = (1000.0f / cAtomPhysics::PhysicsDeltaMS) * 0.001f;
				cRandom* rnd = cRandom::GetRandomWrapper();
				float random = rnd->m_Float1.rand();
				node->m_userInts[1] = FloatToInt((((random * rate) * 0.5f) + rate) * 65536.0f);
				float rise;
				if (i & 1) {
					rnd = cRandom::GetRandomWrapper();
					random = rnd->m_Float1.rand();
					rise = FADD(FMUL(random, 2.0f), 1.0f) * 0.04f;
				}
				else {
					rise = 0.0f;
				}
				node->UserFloats[2] = rise;
				node->UserFloats[2] = rise * m_Desc.m_Scale;
			}
		}
		if (i & 1) {
			position = step + position;
		}
	}

	position = 0.0f;
	i = 0;
	slot = m_Drops;
	step = m_Length / (float) m_numDrops;
	for (; i < m_numDrops; i++, slot++, position = step + position) {
		if (*slot == 0) {
			cParticle* node = gParticleManager.GetParticle();
			*slot = node;
			if (node) {
				GetEdgePosition(position, segment, fraction);
				pos = m_Points[segment + 1].m_Pos;
				pos -= m_Points[segment].m_Pos;
				pos *= fraction;
				pos += m_Points[segment].m_Pos;
				node->Texture = cTextureRect(m_TexSmoke, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
				node->GetPosition() = pos;
				node->SetColour(m_Color);
				cRandom* rnd = cRandom::GetRandomWrapper();
				cRandqfloat* gen = &rnd->m_Float1;
				float value = (gen->FUN_inline_Next() - 1.0f) * 65536.0f;
				node->m_userInts[0] = FloatToInt(value);
				rate = (1000.0f / cAtomPhysics::PhysicsDeltaMS) * 0.0025f;
				rnd = cRandom::GetRandomWrapper();
				float spin = ((((rnd->m_Float1.FUN_inline_Next() - 1.0f) * rate) + rate) * 65536.0f) * (256.0f / (g_pi + g_pi));
				node->m_userInts[1] = FloatToInt(spin);
				rnd = cRandom::GetRandomWrapper();
				float r2 = rnd->m_Float1.FUN_inline_Next();
				float size = (r2 - 1.0f) + (r2 - 1.0f) + 3.5f;
				node->UserFloats[2] = size;
			}
		}
	}
}

// Ages the spray and droplets: fades and grows them, lifts the spray.
// FUNCTION: LEGORACERS2 0x4cf740
void cWaterFall::UpdateWaterSplashes()
{
	cBGRA color;
	int i;
	cParticle** slot;
	for (i = 0, slot = m_Spray; i < m_numSpray; i++, slot++) {
		cParticle* node = *slot;
		if (node) {
			node->m_userInts[0] += node->m_userInts[1];
			int age = node->m_userInts[0];
			color = m_Color;
			if (age < 0x8000) {
				color.FUN_inline_Scale((age * 0x1fe) >> 16);
			}
			else if (age < 0x18000) {
			}
			else if (age < 0x28000) {
				color.FUN_inline_Scale(((0x28000 - age) * 0xff) >> 16);
			}
			else {
				gParticleManager.FreeParticle(node);
				*slot = 0;
				continue;
			}

			node->Colour = color;
			float size = ((float) (((age >> 1) + 0x10000) * 3) * 1.52587890625e-05f) * m_Desc.m_Scale;
			node->XSize = size;
			node->YSize = size;
			node->GetPosition().y = node->UserFloats[2] + node->GetPosition().y;
		}
	}

	for (i = 0, slot = m_Drops; i < m_numDrops; i++, slot++) {
		cParticle* node = *slot;
		if (node) {
			node->m_userInts[0] += node->m_userInts[1];
			// the phase shares the colour's slot in the original (one function-scope variable)
			*(int*) &color = node->m_userInts[0];
			int index = (*(int*) &color >> 16) & 0xff;
			float size = (SineLookup(index) + node->UserFloats[2]) * m_Desc.m_Scale;
			node->XSize = size;
			node->YSize = size;
		}
	}
}


// Creates the splash particles that are missing.
// FUNCTION: LEGORACERS2 0x4cf900
void cWaterFall::CreateWaterDrops()
{
	int i = 0;
	float segments = (float) (m_numPoints - 2);
	float scale = (m_Desc.m_Scale * 0.5f) + 0.5f;
	cParticle** slot = m_Splash;
	if (0 < m_numSplash) {
		do {
			if (*slot == 0) {
				cParticle* node = gParticleManager.GetParticle();
				*slot = node;
				if (node) {
					cRandom* rnd = cRandom::GetRandomWrapper();
					float f = rnd->m_Float1.rand() * segments;
					int segment = FloatToInt(f);
					rnd = cRandom::GetRandomWrapper();
					float r = rnd->m_Float1.rand();
					Vector pos = m_Points[segment + 1].m_Pos;
					pos -= m_Points[segment].m_Pos;
					pos *= r;
					pos += m_Points[segment].m_Pos;
					Vector vel;
					rnd = cRandom::GetRandomWrapper();
					r = rnd->m_Float1.rand();
					float jx = r * 0.05f;
					vel.x = (jx - 0.025f) + m_Points[segment].m_Dir.x * 0.15f;
					rnd = cRandom::GetRandomWrapper();
					r = rnd->m_Float1.rand();
					vel.y = r * 0.25f + 0.2f;
					rnd = cRandom::GetRandomWrapper();
					cRandqfloat* rf = &rnd->m_Float1;
					r = rf->FUN_inline_Next01();
					float jz = r * 0.05f;
					vel.z = (jz - 0.025f) + m_Points[segment].m_Dir.z * 0.15f;
					vel *= scale;
					node->Texture = cTextureRect(m_TexDrop, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
					node->GetPosition() = pos;
					node->GetVelocity() = vel;
					node->SetColour(m_Color);
					node->MaxSize = 0.005f;
					node->XSize = 0.1f;
					node->YSize = 0.1f;
					node->UserFloats[3] = pos.y;
				}
			}

			i++;
			slot++;
		} while (i < m_numSplash);
	}
}

// Moves the splash particles and frees the ones that have fallen back to where they started.
// FUNCTION: LEGORACERS2 0x4cfb80
void cWaterFall::UpdateWaterDrops()
{
	int i = 0;
	cParticle** slot = m_Splash;
	if (0 < m_numSplash) {
		do {
			cParticle* node = *slot;
			if (node) {
				if (node->GetPosition().y < node->UserFloats[3]) {
					gParticleManager.FreeParticle(node);
					*slot = 0;
				}
				else {
					node->GetPosition().x = node->GetPosition().x + node->GetVelocity().x;
					node->GetPosition().y = node->GetVelocity().y + node->GetPosition().y;
					node->GetPosition().z = node->GetVelocity().z + node->GetPosition().z;
					node->GetVelocity().y = node->GetVelocity().y - 0.02f;
				}
			}

			i++;
			slot++;
		} while (i < m_numSplash);
	}
}

// FUNCTION: LEGORACERS2 0x4cfc00
void cWaterFall::Render()
{
	if (m_pTarget) {
		float distance = gpCurrentCamera->GetZOrder(&m_Centre);
		if (distance + m_Radius > 0.1f) {
			if (!gpCurrentCamera->TransCullingPlanes.IsSphereInside(&m_Centre, m_Radius)) {
				return;
			}

			cObject* second = m_pTarget2;
			int detail = 1;
			cRenderObject* instance = m_pTarget->pRenderObject;
			if (instance) {
				detail = gpRenderer->GetZOrder(&instance->Pos) - 2;
			}

			if (second) {
				int limit = ((cWaterSheet*) second)->GetZOrder();
				if (detail > limit - 1) {
					detail = limit - 1;
				}
			}

			if (detail < 0) {
				detail = 0;
			}

			cRenderer* renderer = gpRenderer;
			renderer->Caches[0]->Add(tGenericObject, 0, this, detail);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4cfcf0
void cWaterFall::RenderDirectly(void* p_a)
{
	gpRenderer->SetRenderPipeline(tParticleRendering);
	gpRenderer->SetupParticleRendering(m_TexSmoke, tAdditiveColour, 1.0f, 1.0f);

	int i;
	cParticle** particle = m_Drops;
	for (i = 0; i < m_numDrops; i++, particle++) {
		if (*particle) {
			gpRenderer->RenderParticle(**particle);
		}
	}

	particle = m_Spray;
	for (i = 0; i < m_numSpray; i++, particle++) {
		if (*particle) {
			gpRenderer->RenderParticle(**particle);
		}
	}

	gpRenderer->SetupParticleRendering(m_TexDrop, tAdditiveColour, 1.0f, 1.0f);
	particle = m_Splash;
	for (i = 0; i < m_numSplash; i++, particle++) {
		if (*particle) {
			gpRenderer->RenderParticle(**particle);
		}
	}

	gpRenderer->SetRenderPipeline(tUndoParticleRendering);
}

// VTABLE: LEGORACERS2 0x536958
class cRegisterWaterFall : public cObjectFactory {
public:
	cRegisterWaterFall(const char* p_name) : cObjectFactory(p_name) {}
	// FUNCTION: LEGORACERS2 0x4cfe30
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cWaterFall((sInitWaterFall*) p_desc); }
};

// GLOBAL: LEGORACERS2 0x67b6d8
cRegisterWaterFall gRegisterWaterFall = cRegisterWaterFall("cWaterFall");

// GLOBAL: LEGORACERS2 0x54aaa0
cObjectFactory* pRegisterWaterFall = &gRegisterWaterFall;

// FUNCTION: LEGORACERS2 0x4cfe60
cSteamPoint::cSteamPoint(sInitSteamPoint* p_desc) : cObject(tGeneral, p_desc, 0)
{
	m_Desc = *p_desc;
	m_Color.FUN_inline_SetRGBA(m_Desc.m_Color);
	m_Color.Alpha = 0xff;

	m_Color2 = m_Color;
	m_Color2 *= m_Desc.m_Opacity;

	m_numParticles = FloatToInt(m_Desc.m_unk0x68 * 16.0f);
	m_Rate = m_Desc.m_Height / ((float) (int) cAtomPhysics::PhysicsFPS * m_Desc.m_Lifetime);

	m_FadeInEnd = FloatToInt((m_Desc.m_Lifetime * 0.2f) * 256.0f);
	m_FadeOutStart = m_FadeInEnd + FloatToInt((m_Desc.m_Lifetime * 0.4f) * 256.0f);
	m_FadeOutEnd = m_FadeOutStart + FloatToInt((m_Desc.m_Lifetime * 0.4f) * 256.0f);
	m_FadeInScale = FloatToInt((((1.0f / (m_Desc.m_Lifetime * 0.2f)) * 255.0f) * m_Desc.m_Opacity) * 256.0f);
	m_FadeOutScale = FloatToInt((((1.0f / (m_Desc.m_Lifetime * 0.4f)) * 255.0f) * m_Desc.m_Opacity) * 256.0f);

	m_Velocity = Vector(0.0f, 0.0f, 0.0f);
	m_Velocity2 = Vector(0.0f, 0.0f, 0.0f);
	float half = m_Desc.m_Height * 0.5f;
	m_Centre = m_Desc.m_Pos;
	Vector edge = m_Desc.m_Pos;
	m_Centre.y = half + m_Centre.y;
	edge.x = (m_Desc.m_SizeGrowth * m_Rate + ((edge.x + m_Desc.m_EmitRadius) + m_Desc.m_BaseSize)) * 1.25f;
	edge -= m_Centre;
	float len = sqrtf(edge.GetLengthSquared());
	m_Radius = len;

	if (m_Desc.m_Speed != 0.0f) {
		if (!(m_Desc.m_Rot == Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f))) {
			Matrix matrix;
			matrix = m_Desc.m_Rot;
			// The emission direction is the rotation's z axis (column 2).
			m_Velocity.Set(matrix.m[0][2], matrix.m[1][2], matrix.m[2][2]);
			m_Velocity *= m_Desc.m_Speed;
			m_Velocity2 = m_Velocity;
		}
	}

	m_pAttached = 0;
}

// FUNCTION: LEGORACERS2 0x4d02e0
void cSteamPoint::InitialiseObject()
{
	cObject::InitialiseObject();
	m_Texture = cRenderer::Instance()->LoadTexture("game data\\common\\effects\\common\\textures\\smoke1.tga", tMapTypeBase, -1, 1, 1);
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_ppParticles = (cParticle**) mm->GetMemory(m_numParticles * sizeof(cParticle*), /* PORT */ "Steam point particles");
	int i = 0;
	cParticle** particle = m_ppParticles;
	for (; i < m_numParticles; i++, particle++) {
		*particle = 0;
	}

	String24 empty("");
	if (!(m_Desc.m_Target == empty)) {
		cObject* object = cObject::GetcObject(m_Desc.m_Target, 1, 0);
		m_pAttached = object->pPhysicsObject;
	}

	unsigned int asleep = m_Desc.m_StartAsleep != 0;
	cObjectControl& flags = GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	flags.SetRenderSleep(asleep);

	asleep = m_Desc.m_StartAsleep != 0;
	flags.SetUpdateSleep(asleep);
}

// FUNCTION: LEGORACERS2 0x4d0400
void cSteamPoint::ShutDownObject()
{
	int i = 0;
	cParticle** particle = m_ppParticles;
	if (0 < m_numParticles) {
		do {
			gParticleManager.FreeParticle(*particle);
			*particle = 0;
			i++;
			particle++;
		} while (i < m_numParticles);
	}

	m_numParticles = 0;
	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_ppParticles);
	m_ppParticles = 0;
	cRenderer::Instance()->UnloadTexture(m_Texture, 1);
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4d0480
int cSteamPoint::UpdateObject(float p_time)
{
	unsigned int moving;
	if (m_Desc.m_Speed == 0.0f) {
		moving = 0;
	}
	else {
		moving = 1;
	}
	if (m_pAttached) {
		UpdatePosAndOri();
	}

	int i = 0;
	cParticle** slot = m_ppParticles;
	if (0 < m_numParticles) {
		do {
			cParticle** current = slot;
			if (*slot == 0) {
				cParticle* node = gParticleManager.GetParticle();
				*current = node;
				if (node) {
					Vector pos = m_Desc.m_Pos;
					cRandom* random = cRandom::GetRandomWrapper();
					float twoPi = g_pi + g_pi;
					float angle = (random->m_Float1.rand() * twoPi);
					cRandom* random2 = cRandom::GetRandomWrapper();
					float radius = m_Desc.m_EmitRadius;
					float distance = (random2->m_Float1.rand() * radius);
					node->Texture = cTextureRect(m_Texture, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
					pos.x = (sinf(angle) * distance) + pos.x;
					pos.z = (cosf(angle) * distance) + pos.z;
					node->GetPosition() = pos;
					node->GetVelocity() = m_Velocity;
					node->SetColour(0);
					float rate = (1000.0f / cAtomPhysics::PhysicsDeltaMS) * 0.001f;
					cRandqfloat* rng2 = &cRandom::GetRandomWrapper()->m_Float1;
					node->UserFloats[1] = (((rng2->FUN_inline_Next() - 1.0f) * rate) * 0.25f) + rate;
					node->UserFloats[0] = 0.0f;
					cRandom* random3 = cRandom::GetRandomWrapper();
					float half = m_Rate * 0.5f;
					float r2 = random3->m_Float1.FUN_inline_Next() - 1.0f;
					node->UserFloats[2] = m_Rate * 0.75f + r2 * half;
					node->UserFloats[1] = ((((distance / m_Desc.m_EmitRadius) * 0.5f) + 0.5f) * node->UserFloats[1]);
					current = slot;
				}
			}

			cParticle* node = *slot;
			if (node) {
				float age = node->UserFloats[1] + node->UserFloats[0];
				node->UserFloats[0] = age;
				float size = age * m_Desc.m_SizeGrowth + m_Desc.m_BaseSize;
				int index = FloatToInt(age * 256.0f);
				cBGRA color;
				if (index < m_FadeInEnd) {
					color = m_Color;
					color.FUN_inline_Scale((m_FadeInScale * index) >> 16);
				}
				else if (index < m_FadeOutStart) {
					color = m_Color2;
				}
				else if (index < m_FadeOutEnd) {
					color = m_Color;
					color.FUN_inline_Scale(((m_FadeOutEnd - index) * m_FadeOutScale) >> 16);
				}

				if (!(*(unsigned int*) &size & 0x80000000) && index < m_FadeOutEnd) {
					if (moving == 1) {
						node->GetPosition().x = node->GetPosition().x + node->GetVelocity().x;
						node->GetPosition().y = node->GetVelocity().y + node->GetPosition().y;
						node->GetPosition().z = node->GetVelocity().z + node->GetPosition().z;
					}

					node->Colour = color;
					node->XSize = size;
					node->YSize = size;
					int spin = FloatToInt((m_Desc.m_Spin * node->UserFloats[0]) * (256.0f / (g_pi + g_pi)));
					node->Angle = spin & 0xff;
					node->GetPosition().y = node->UserFloats[2] + node->GetPosition().y;
				}
				else {
					gParticleManager.FreeParticle(node);
					*slot = 0;
				}
			}

			i++;
			slot = slot + 1;
		} while (i < m_numParticles);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4d0890
void cSteamPoint::Render()
{
	if (gpCurrentCamera->GetZOrder(&m_Centre) + m_Radius > 0.1f) {
		if (!gpCurrentCamera->TransCullingPlanes.IsSphereInside(&m_Centre, m_Radius)) {
			return;
		}

		int detail = gpRenderer->GetZOrder(&m_Desc.m_Pos);
		cRenderer* renderer = gpRenderer;
		renderer->Caches[0]->Add(tGenericObject, 0, this, detail);
	}
}

// FUNCTION: LEGORACERS2 0x4d0940
void cSteamPoint::RenderDirectly(void* p_a)
{
	gpRenderer->SetRenderPipeline(tParticleRendering);
	gpRenderer->SetupParticleRendering(m_Texture, tAdditiveColour, 1.0f, 1.0f);
	cParticle** particle = m_ppParticles;
	int i = 0;
	if (0 < m_numParticles) {
		do {
			if (*particle) {
				gpRenderer->RenderParticle(**particle);
			}

			i++;
			particle++;
		} while (i < m_numParticles);
	}

	gpRenderer->SetRenderPipeline(tUndoParticleRendering);
}

// Attaches the point to the physics part of another object, at an offset.
// FUNCTION: LEGORACERS2 0x4d09d0
void cSteamPoint::AttachToObject(cMobilePhysics* p_object, Vector& p_offset)
{
	m_pAttached = p_object;
	m_Desc.m_Offset = p_offset;
}

// Moves the point and its velocity with the attached object.
// FUNCTION: LEGORACERS2 0x4d0a00
void cSteamPoint::UpdatePosAndOri()
{
	Vector* pos = &m_Desc.m_Pos;
	Quaternion* rot = m_pAttached->GetQuaternion();
	*pos = m_Desc.m_Offset;
	Matrix matrix;
	matrix = *rot;
	*pos *= matrix;
	Vector* attachedPos = m_pAttached->GetPosition();
	pos->x = attachedPos->x + pos->x;
	pos->y = attachedPos->y + pos->y;
	pos->z = attachedPos->z + pos->z;
	m_Centre = *pos;
	Vector* velocity = &m_Velocity;
	*velocity = m_Velocity2;
	matrix = *rot;
	*velocity *= matrix;
	*velocity *= m_Desc.m_Speed;
}

// VTABLE: LEGORACERS2 0x5369bc
class cRegisterSteamPoint : public cObjectFactory {
public:
	cRegisterSteamPoint(const char* p_name) : cObjectFactory(p_name) {}
	// FUNCTION: LEGORACERS2 0x4d0b10
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cSteamPoint((sInitSteamPoint*) p_desc); }
};

// GLOBAL: LEGORACERS2 0x67b6b8
cRegisterSteamPoint gRegisterSteamPoint = cRegisterSteamPoint("cSteamPoint");

// PS2 pRegisterSteamPoint; nothing reads it
// GLOBAL: LEGORACERS2 0x54aaa4
cObjectFactory* pRegisterSteamPoint = &gRegisterSteamPoint;

