#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Effects/Flame Trail.h"
#include "Engine/Core/Math Macros.h"

#include "Game Code/Game Objects/cFlare.h"
#include "Engine/Core/maths.h"

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// Compiler-generated: the maths.h 2 pi initialiser (0x475bb0/0x475bc0, TWOPI at 0x572690) and
// the initialisers of the four globals below (0x475bd0.., 0x475c00.., 0x475c30.., 0x475c60..).

// GLOBAL: LEGORACERS2 0x532f14
const float cEffectFlameTrails::m_MaxSectionTime = 3.0f;

// GLOBAL: LEGORACERS2 0x532f18
const float cEffectFlameTrails::m_MaxSectionLength = 3.0f;

// GLOBAL: LEGORACERS2 0x572688
float cEffectFlameTrails::m_InitialFade = m_MaxSectionTime - m_MaxSectionTime * 0.05f;

// GLOBAL: LEGORACERS2 0x57268c
float cEffectFlameTrails::m_TerminalFade = m_MaxSectionTime * 0.3f;

// GLOBAL: LEGORACERS2 0x572698
float cEffectFlameTrails::m_InvMaxSectionLength = 1.0f / m_MaxSectionLength;

// GLOBAL: LEGORACERS2 0x572694
float cEffectFlameTrails::m_MaxSectionLengthSQ = m_MaxSectionLength * m_MaxSectionLength;

// FUNCTION: LEGORACERS2 0x475c90
cEffectFlameTrails::cEffectFlameTrails() : m_Active(0), pRenderGroup(0)
{
}

// The unit's own constants (0x532f1c - 0x532f3c, between the two 3.0 values and the vtable).
// GLOBAL: LEGORACERS2 0x532f1c
const float cEffectFlameTrails::m_MaxLinkedLengthSQ = 25.0f;

// GLOBAL: LEGORACERS2 0x532f20
const float cEffectFlameTrails::m_FrameRate = 0.1f;

// GLOBAL: LEGORACERS2 0x532f24
const float cEffectFlameTrails::m_MaxSectionHeight = 0.75f;

// GLOBAL: LEGORACERS2 0x532f28
const float cEffectFlameTrails::m_Grow = 0.8f;

// GLOBAL: LEGORACERS2 0x532f2c
const float cEffectFlameTrails::m_Hold = 0.5f;

// GLOBAL: LEGORACERS2 0x532f30
const float cEffectFlameTrails::m_SegWidth = 0.4f;

// GLOBAL: LEGORACERS2 0x532f34
const float sFlameTrail::TextureScalar = 0.25f;

// GLOBAL: LEGORACERS2 0x532f38
const float sFlameTrail::IntensityScalar1 = 0.05f;

// GLOBAL: LEGORACERS2 0x532f3c
const float sFlameTrail::IntensityScalar2 = 0.2f;


// A colour value of the material description, built as a temporary and copied as one block.

// Builds the mesh (15 triangle pairs of index data, 48 vertices), the material and the textures.
// FUNCTION: LEGORACERS2 0x475ce0
void cEffectFlameTrails::Initialise()
{
	int i = 0;
	cMaterialProps material;
	char name[] = "game data\\common\\textures\\rageflame_01.tga";
	material.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Emissive = sColour(1.0f, 1.0f, 1.0f, 1.0f);
	material.m_Power = 0.0f;
	material.m_Transparency = 0.0f;
	material.m_TransparencyType = tSaturativeColour;
	m_Material = gpRenderer->LoadMaterial(material, 0);
	for (; i < 8; i++) {
		name[37] = (char) ('1' + i);
		m_Tex[i] = gpRenderer->LoadTexture(name, tMapTypeBase, -1, 1, 1);
	}

	// The mesh is filled through the cRenderGroup / layer-list inline members; each inline call site after the
	// `new` matters for how the layer array is constructed.
	pRenderGroup = new cRenderGroup;
	pRenderGroup->SetNumVertices(0x30);
	pRenderGroup->SetNumPrims(0x3c);
	pRenderGroup->SetMaterial(m_Material);
	pRenderGroup->SetEffectFlag(0x20);
	pRenderGroup->SetEffectFlag(0x40);
	pRenderGroup->GetTextureBlends()->Reset(1);
	pRenderGroup->GetTextureBlends()->AddLayer(0, m_Tex[0], 0, 3);

	pRenderGroup->pVertexBuffer = gpRenderer->CreateVertexBuffer(0xd, 0x30, 1, 1);
	pRenderGroup->pPrimitiveBuffer = gpRenderer->CreatePrimitiveBuffer(tTriangleListPrimitive, 0xb4);
	if (pRenderGroup->pPrimitiveBuffer->Open(0, 0, 1) == 1) {
		int base = 0;
		unsigned short* index = pRenderGroup->GetIndices()->m_pVertexIndices;
		for (i = 0; i < 15; i++, base += 3) {
			*index++ = base;
			*index++ = base + 2;
			*index++ = base + 5;
			*index++ = base;
			*index++ = base + 5;
			*index++ = base + 3;
			*index++ = base;
			*index++ = base + 1;
			*index++ = base + 4;
			*index++ = base;
			*index++ = base + 4;
			*index++ = base + 3;
		}

		pRenderGroup->pPrimitiveBuffer->Close(1, 1);
	}

	gpRenderer->FinaliseRenderGroup(*pRenderGroup);
	Reset();
}

// FUNCTION: LEGORACERS2 0x475fe0
void cEffectFlameTrails::Shutdown()
{
	cRenderGroup* mesh = pRenderGroup;
	if (mesh) {
		delete mesh;
		pRenderGroup = 0;
	}

	for (int i = 7; i >= 0; i--) {
		gpRenderer->UnloadTexture(m_Tex[i], 1);
	}

	gpRenderer->UnloadMaterial(m_Material);
}

// FUNCTION: LEGORACERS2 0x476040
void cEffectFlameTrails::Reset()
{
	m_Active = 0;
	TextureFrame = 0;
	int step = FloatToInt((cAtomPhysics::PhysicsDeltaMS * 0.0125f) * 65536.0f);
	TextureFrameMax = 0x80000;
	TextureFrameDelta = step;
	UpdateIntensities = 0;
}

// PLUS: where the points are before a tick changes them.
void cEffectFlameTrails::TrackTrails()
{
	for (int i = 0; i < m_Active; i++) {
		for (int k = 0; k < m_Trails[i].m_Count; k++) {
			SubFrame::Track(&m_Trails[i].m_Points[k].m_Pos.x, 8, 4.0f); // the whole point
		}
	}
}

// FUNCTION: LEGORACERS2 0x476090
int cEffectFlameTrails::Update()
{
	TrackTrails(); // PLUS
	float dt = cAtomPhysics::PhysicsDeltaTime;
	TextureFrame += TextureFrameDelta;
	if (TextureFrame >= TextureFrameMax) {
		TextureFrame -= TextureFrameMax;
	}

	int tex = m_Tex[TextureFrame >> 16];
	pRenderGroup->GetTextureBlends()->Blends[0].TextureIndex = (short) tex;
	int i = 0;
	sFlameTrail* trail = m_Trails;
	if (m_Active > 0) {
		do {
			unsigned int alive = 0;
			int n = 0;
			for (; n < trail->m_Count; n++) {
				float* life = &trail->m_Points[n].m_Life;
				*life = *life - dt;
				if (*(unsigned int*) life & 0x80000000) {
					*(unsigned int*) life = 0;
				}

				alive |= *(unsigned int*) life;
			}

			if (alive == 0) {
				if (m_Active > 1) {
					int j = 0;
					sFlameTrail* last = &m_Trails[m_Active - 1];
					if (m_Active > 0) {
						sFlameTrail** nq = &m_Trails[0].m_pPrev;
						sFlameTrail* other = m_Trails;
						do {
							if (other != trail) {
								if (nq[0] == trail) {
									nq[0] = 0;
								} else if (nq[0] == last) {
									nq[0] = trail;
								}

								if (nq[1] == trail) {
									nq[1] = 0;
								} else if (nq[1] == last) {
									nq[1] = trail;
								}
							}

							j++;
							other++;
							nq += sizeof(sFlameTrail) / sizeof(*nq);
						} while (j < m_Active);
					}

					*trail = *last;
				}

				i--;
				m_Active--;
				trail--;
			}

			i++;
			trail++;
		} while (i < m_Active);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4761e0
void cEffectFlameTrails::Render()
{
	if (m_Active > 0) {
		cRenderCache* sub = gpRenderer->Caches[0];
		int mask = ((sub->m_TableSize - 1) << sub->m_Shift) - 1;
		cRenderer* renderer = gpRenderer;
		renderer->Caches[0]->Add(tEffectRenderer, 0, this, mask);
	}
}

// Fills the mesh from the trails: each trail point becomes three vertices (the point and the two
// sides of the flame) with an alpha that fades with the point's life.
// FUNCTION: LEGORACERS2 0x476220
void cEffectFlameTrails::RenderDirectly(void* p_a)
{
	cVertexBuffer* vb = pRenderGroup->pVertexBuffer;
	cActiveLights lights;
	cTextureUV uvA;
	cTextureUV uvB;
	Vector side;
	uvA.U = 0.0f;
	uvA.V = 0.0f;
	uvB.U = 0.0f;
	uvB.V = 0.9f;
	int i;
	if (UpdateIntensities == 1) {
		sFlameTrail* trail;
		UpdateIntensities = 0;
		for (i = 0, trail = m_Trails; i < m_Active; i++, trail++) {
			if (trail->m_pNext == 0) {
				float total = 0.0f;
				for (sFlameTrail* t = trail; t; t = t->m_pPrev) {
					for (int k = t->m_Count - 1; k > 0; k--) {
						total = sFlameTrail::IntensityScalar2 * t->m_Points[k].m_Dist + total;
					}

					t->m_EndIntensity = total;
				}
			}
		}
	}

	lights.LightMask = 0;
	gpRenderer->SetupLights(&Vector(0.0f, 0.0f, 0.0f), 0, 0, lights);
	cRenderer* renderer = gpRenderer;
	renderer->SetNoWorldMatrix();
	sFlameTrail* trail = m_Trails;
	for (i = 0; i < m_Active; i++, trail++) {
		if (trail->m_Count < 2) {
			continue;
		}

		if (vb->Open(0, trail->m_Count * 3, 1, 1) != 1) {
			continue;
		}

		float a = trail->m_StartIntensity;
		float b = trail->m_EndIntensity;
		float u = trail->m_U;
		uvB.U = u;
		uvA.U = u;
		float size = (float) trail->m_TrailSize * cEffectFlameTrails::m_MaxSectionHeight;
		vb->SetVertex(0);
		sRageFlamePoint* point = trail->m_Points;
		for (int k = trail->m_Count - 1; k >= 0; k--) {
			// Both arms start with 1.0f: the original loads it once before the branch.
			float fade = (point->m_Life < cEffectFlameTrails::m_TerminalFade) ? (1.0f / cEffectFlameTrails::m_TerminalFade) * point->m_Life : 1.0f;

			float alphaF = fade * FMIN(FMIN(a, b), 1.0f);
			float height = FMIN(FMIN(a, FMAX(b, 0.5f)), 1.0f) * size;
			cBGRA colour;
			*(unsigned int*) &colour = 0xffffffff;
			colour *= alphaF;

			Vector dir = point->m_Dir;
			vb->SetVector(point->m_Pos);
			vb->SetColour(colour);
			vb->SetTextureCoord(0, uvA);
			vb->SetNextVertex();

			float ilm = dir.x;
			side.x = ilm + point->m_Pos.x;
			side.y = height + point->m_Pos.y;
			side.z = dir.z + point->m_Pos.z;
			vb->SetVector(side);
			vb->SetColour(colour);
			vb->SetTextureCoord(0, uvB);
			vb->SetNextVertex();

			side.x = point->m_Pos.x - dir.x;
			side.z = point->m_Pos.z - dir.z;
			vb->SetVector(side);
			vb->SetColour(colour);
			vb->SetTextureCoord(0, uvB);
			vb->SetNextVertex();

			point++;
			uvA.U = sFlameTrail::TextureScalar * point->m_Dist + uvA.U;
			uvB.U = uvA.U;
			if (k > 0) {
				a = sFlameTrail::IntensityScalar1 * point->m_Dist + a;
				b = b - sFlameTrail::IntensityScalar2 * point->m_Dist;
			}
		}

		vb->Close(1);
		pRenderGroup->NumVertices = (short) (trail->m_Count * 3);
		pRenderGroup->NumFaces = (short) ((trail->m_Count + 0x3fff) << 2);
		renderer = gpRenderer;
		renderer->ProcessAndRenderGeometry(*pRenderGroup);
	}
}

// Adds a point to the trail of an owner (or starts one): the owner passes its pointer as an id.
// FUNCTION: LEGORACERS2 0x4766c0
void cEffectFlameTrails::DropTrail(Vector& p_pos, Vector& p_dir, cAtomPhysics* p_owner, int p_flag)
{
	TrackTrails(); // PLUS
	int i = 0;
	UpdateIntensities = 1;
	sFlameTrail* trail = m_Trails;
	for (; i < m_Active; i++, trail++) {
		if (trail->m_Status == eFTS_Open && trail->m_Id == (intptr_t) p_owner) {
			Vector delta = p_pos;
			short count = trail->m_Count;
			delta -= trail->m_Points[count - 1].m_Pos;
			if (delta.GetLengthSquared() > cEffectFlameTrails::m_MaxLinkedLengthSQ) {
				trail->m_Status = eFTS_Complete;
				break;
			}

			if (count == 0x10) {
				trail->m_Status = eFTS_Complete;
				StartANewTrail(p_pos, p_dir, p_owner, p_flag, trail);
				return;
			}

			ExtendTrail(p_pos, p_dir, p_flag, trail);
			return;
		}
	}

	StartANewTrail(p_pos, p_dir, p_owner, p_flag, 0);
}


// Starts a new trail, continuing prev if there is one.
// FUNCTION: LEGORACERS2 0x4767c0
void cEffectFlameTrails::StartANewTrail(Vector& p_pos, Vector& p_dir, cAtomPhysics* p_owner, int p_flag, sFlameTrail* p_prev)
{
	if (m_Active == 0x20) {
		return;
	}

	sFlameTrail* trail = &m_Trails[m_Active];
	m_Active++;
	sRageFlamePoint* point = trail->m_Points;
	trail->m_Status = eFTS_Open;
	trail->m_TrailSize = (p_flag != 1) + 1;
	trail->m_Id = (intptr_t) p_owner; // PORT
	trail->m_U = 0.0f;
	trail->m_StartIntensity = 0.0f;
	trail->m_EndIntensity = 0.0f;
	trail->m_pPrev = p_prev;
	trail->m_pNext = 0;
	if (p_prev) {
		point = &trail->m_Points[1];
		trail->m_U = p_prev->m_U;
		trail->m_StartIntensity = p_prev->m_StartIntensity;
		p_prev->m_pNext = trail;
		for (int k = 1; k < p_prev->m_Count; k++) {
			trail->m_U = sFlameTrail::TextureScalar * p_prev->m_Points[k].m_Dist + trail->m_U;
			trail->m_StartIntensity = sFlameTrail::IntensityScalar1 * p_prev->m_Points[k].m_Dist + trail->m_StartIntensity;
		}

		trail->m_U = (float) fmod(trail->m_U, 1.0);
	}

	point->m_Pos = p_pos;
	point->m_Life = cEffectFlameTrails::m_MaxSectionTime;
	if (p_flag != 0) {
		point->m_Life *= 0.5f;
	}

	if (p_prev) {
		trail->m_Count = 2;
		sRageFlamePoint* last = &p_prev->m_Points[p_prev->m_Count - 1];
		trail->m_Points[0] = *last;
		Vector delta = p_pos;
		delta -= last->m_Pos;
		if (IsFlameVertical(delta) == 1) {
			m_Active--;
			return;
		}

		// UNSURE: the named z (read before the length, used in the scale below) keeps the inline length's y/z
		// load order.
		float z = delta.z;
		float len = delta.GetLength();
		if (len > cEffectFlameTrails::m_MaxSectionLength) {
			// The scale is assigned inside its first use; a separate operator*= changes the x87 code.
			float scale;
			delta.x *= (scale = cEffectFlameTrails::m_MaxSectionLength / len);
			delta.y *= scale;
			delta.z = z * scale;
			delta += last->m_Pos;
			point->m_Pos = delta;
			point->m_Dist = cEffectFlameTrails::m_MaxSectionLength;
			UpdateFlamePoint(p_dir, trail);
			DropTrail(p_pos, p_dir, p_owner, p_flag);
			return;
		}

		point->m_Dist = len;
		UpdateFlamePoint(p_dir, trail);
		return;
	}

	trail->m_Count = 1;
	point->m_Dist = 0.0f;
}

// Appends a point to an existing trail, or replaces its last one when it is close.
// FUNCTION: LEGORACERS2 0x476a90
void cEffectFlameTrails::ExtendTrail(Vector& p_pos, Vector& p_dir, int p_flag, sFlameTrail* p_trail)
{
	short count = p_trail->m_Count;
	sRageFlamePoint* second = &p_trail->m_Points[count - 2];
	Vector delta;
	if (count > 1) {
		delta = p_pos;
		delta -= second->m_Pos;
		float len = delta.GetLength();
		if (len > 0.01f && len < cEffectFlameTrails::m_MaxSectionLength) {
			second++;
			if (IsFlameVertical(delta) != 0) {
				return;
			}

			second->m_Pos = p_pos;
			second->m_Dist = len;
			second->m_Life = cEffectFlameTrails::m_MaxSectionTime;
			if (p_flag != 0) {
				second->m_Life *= 0.5f;
			}

			UpdateFlamePoint(p_dir, p_trail);
			return;
		}
	}

	sRageFlamePoint* next = &p_trail->m_Points[count];
	delta = p_pos;
	delta -= next[-1].m_Pos;
	if (IsFlameVertical(delta) == 1) {
		return;
	}

	SubFrame::TrackFrom(&next->m_Pos.x, &next[-1].m_Pos.x, 8, 4.0f); // PLUS: the new point grows out of the last one
	next->m_Pos = p_pos;
	next->m_Life = cEffectFlameTrails::m_MaxSectionTime;
	if (p_flag != 0) {
		next->m_Life *= 0.5f;
	}

	float len = delta.GetLength();
	if (len >= 0.01f) {
		p_trail->m_Count++;
		if (len > cEffectFlameTrails::m_MaxSectionLength) {
			delta *= cEffectFlameTrails::m_MaxSectionLength / len;
			delta += next[-1].m_Pos;
			next->m_Pos = delta;
			next->m_Dist = cEffectFlameTrails::m_MaxSectionLength;
			UpdateFlamePoint(p_dir, p_trail);
			DropTrail(p_pos, p_dir, (cAtomPhysics*) p_trail->m_Id, p_flag);
			return;
		}

		next->m_Dist = len;
		UpdateFlamePoint(p_dir, p_trail);
	}
}



// Whether a direction is steep: its normalised vertical part (the dot product with the up axis) is
// above 0.75. The original keeps all three scaled components stored, as a dot product reads them.
// FUNCTION: LEGORACERS2 0x476d40
int cEffectFlameTrails::IsFlameVertical(Vector p_dir)
{
	float lenSq = p_dir.GetLengthSquared();
	if (lenSq > 0.0001f) {
		float inv = 1.0f / sqrtf(lenSq);
		p_dir *= inv;
		if (AbsBits(p_dir.Dot(Vector(0.0f, 1.0f, 0.0f))) > 0.75f) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x476dd0
void cEffectFlameTrails::UpdateFlamePoint(Vector& p_dir, sFlameTrail* p_trail)
{
	sRageFlamePoint* point = &p_trail->m_Points[p_trail->m_Count - 1];
	Vector delta = point->m_Pos;
	delta -= point[-1].m_Pos;
	if (point->m_Dist > 0.01f) {
		float inv = 1.0f / point->m_Dist;
		delta *= inv;
		Vector* dir = &point->m_Dir;
		dir->Cross(delta, Vector(0.0f, 1.0f, 0.0f));
		point->m_Dir.y = 0.0f;
		*dir *= dir->GetLength() * cEffectFlameTrails::m_SegWidth;
		if (p_trail->m_Count == 2) {
			point[-1].m_Dir = *dir;
		}
	}
	else {
		delta.x = 0.0f;
		delta.y = 0.0f;
		delta.z = 0.0f;
		point->m_Dir = delta;
	}
}
