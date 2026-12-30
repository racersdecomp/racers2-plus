#include "Engine/Core/Speed Conversion.h"
#include "gfx/Vr.h" // PLUS
#include "Engine/Render/Screen Shape.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Weather/Rain.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "Engine/Direct3D/D3D Buffers.h"
#include "Engine/Render/Renderer.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Overlay/HUD Widget.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/BGRA.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Game Objects/cReverbArea.h"
#include "Engine/Sound/PC Sound Engine.h"

#include <math.h>
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Core/Random.h"
#include "Engine/Render/Camera.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Render/Sub Frame.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 7 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06;
};

// Compiler-generated: the maths.h 2 pi initialiser (0x46b300 / 0x46b2f0, TWOPI at 0x571a10).



// FUNCTION: LEGORACERS2 0x46b310
void sRainSplash::Regenerate(float p_aspect)
{
	float x = (gRandom()->m_Float1.Next01()) * 0.01f;
	x += 0.015f;
	x *= ScreenShape::FromWidth(); // PLUS: widescreen
	// PORT: y drawn before x, as VC6 evaluates arguments (right to left)
	float posY = ((gRandom()->m_Float1.Next01()) - 0.1f) * 1.2f;
	float posX = ((gRandom()->m_Float1.Next01()) - 0.1f) * 1.2f;
	sPoint pos(posX, posY);
	m_pA->SetPosition(pos);

	{
		sPoint size(x, x * p_aspect);
		m_pA->SetSize(size);
	}

	m_pB->SetPosition(pos);
	m_pB->SetSize(sPoint(x, x * p_aspect));

	m_Life = FloatToInt((gRandom()->m_Float1.GetScaledRand(100.0f)) + 100.0f);
	m_Cur = 0;
	m_Age = 0;
	m_Target = 0;
}

// FUNCTION: LEGORACERS2 0x46b470
cWorldRain::cWorldRain(sInitRain* p_desc, cCamera* p_owner)
	: m_pDrops(0), m_pFlash(0), m_pLines(0), m_pQuads(0)
{
	m_numDrops = p_desc->m_numDrops;
	m_pOwner = p_owner;
}

// FUNCTION: LEGORACERS2 0x46b4d0
void cWorldRain::Initialise()
{
	int i;
	cPrimitiveBuffer* ib;
	sOverlayProps desc;

	m_GustTimer = -300;
	m_Pos = Vector(0.0f, 0.0f, 0.0f);
	m_PrevPos = Vector(0.0f, 0.0f, 0.0f);
	m_Vel = Vector(0.0f, -0.3f, 0.0f);
	m_ThunderTimer = cAtomPhysics::PhysicsFPS * 7;
	m_Outside = 1;
	m_Intensity = 1.0f;
	m_Aspect = ((float) m_pOwner->WindowCoords.Width / (float) m_pOwner->WindowCoords.Height) * 1.3f;
	m_Detail = 1;
	m_LineMode = 1;
	m_Detail = gpRenderer->GetDetailLevel() > 6;

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pDrops = (Vector*) mm->GetMemory(m_numDrops * 0xc, "Rain drops");
	SetupRainDrops();

	cShadeProps materialDesc;
	materialDesc.m_Diffuse = cRGBA(0, 0, 0, 0);
	materialDesc.m_Ambient = cRGBA(0, 0, 0, 0);
	materialDesc.m_Specular = cRGBA(0, 0, 0, 0);
	materialDesc.m_Emissive = 0;
	materialDesc.m_Power = 0;
	materialDesc.m_Opacity = 0;
	materialDesc.m_Blend = tAdditiveColour;
	m_Material = gpRenderer->LoadMaterial(materialDesc, 0);
	m_TexScale = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\rain scale.tga", tMapTypeBase, -1, 1, 1);

	// The line mesh: one line (two vertices) per drop, in a vertex buffer with room for six
	// vertices per drop.
	m_pLines = new cRenderGroup;
	m_pLines->SetNumPrims(m_numDrops);
	m_pLines->SetNumVertices(m_numDrops * 2);
	m_pLines->SetVertices(gpRenderer->CreateVertexBuffer(9, m_numDrops * 6, 1, 1));
	m_pLines->SetMaterial(m_Material);
	m_pLines->SetEffectFlag(0x20);
	m_pLines->GetTextureBlends()->Reset(1);
	m_pLines->GetTextureBlends()->AddLayer(0, m_TexScale, 0, 0);

	cVertexBuffer* vb = m_pLines->GetVertices();
	if (vb->Open(0, 0, 1, 0) == 1) {
		vb->SetVertex(0);
		for (i = 0; i < m_numDrops; i++) {
			vb->SetVector(Vector(0.0f, 0.0f, 0.0f));
			vb->SetTextureCoord(0, cTextureUV(0.5f, 1.0f));
			vb->SetNextVertex();

			vb->SetVector(Vector(0.0f, 0.0f, 0.0f));
			vb->SetTextureCoord(0, cTextureUV(0.5f, 0.0f));
			vb->SetNextVertex();

			// The four corners of the drop's quad.
			vb->SetVector(Vector(0.0f, 0.0f, 0.0f));
			vb->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
			vb->SetNextVertex();

			vb->SetVector(Vector(0.0f, 0.0f, 0.0f));
			vb->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
			vb->SetNextVertex();

			vb->SetVector(Vector(0.0f, 0.0f, 0.0f));
			vb->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
			vb->SetNextVertex();

			vb->SetVector(Vector(0.0f, 0.0f, 0.0f));
			vb->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
			vb->SetNextVertex();
		}
		vb->Close(1);
	}

	if (m_LineMode == 1) {
		m_pLines->SetIndices(gpRenderer->CreatePrimitiveBuffer(tLineListPrimitive, m_numDrops * 2));
		ib = m_pLines->GetIndices();
		if (ib->Open(0, 0, 1) == 1) {
			unsigned short* index = ib->m_pVertexIndices;
			for (i = 0; i < m_numDrops; i++) {
				int base = i * 6;
				*index++ = base;
				*index++ = base + 1;
			}
			ib->Close(1, 1);
		}
	}

	gpRenderer->FinaliseRenderGroup(*m_pLines);

	if (m_Detail) {
		// The quad mesh shares the vertex buffer: four more vertices per drop.
		m_pQuads = new cRenderGroup;
		m_pQuads->SetNumPrims(m_numDrops * 4);
		m_pQuads->SetNumVertices(m_numDrops * 6);
		m_pQuads->SetVertices(vb);
		m_pQuads->SetIndices(gpRenderer->CreatePrimitiveBuffer(tTriangleListPrimitive, m_numDrops * 12));
		m_pQuads->SetMaterial(m_Material);
		m_pQuads->SetEffectFlag(0x20);
		m_pQuads->GetTextureBlends()->Reset(1);
		m_pQuads->GetTextureBlends()->AddLayer(0, m_TexScale, 0, 0);

		ib = m_pQuads->GetIndices();
		if (ib->Open(0, 0, 1) == 1) {
			unsigned short* index = ib->m_pVertexIndices;
			for (i = 0; i < m_numDrops; i++) {
				int base = i * 6;
				*index++ = base;
				*index++ = base + 1;
				*index++ = base + 2;
				*index++ = base;
				*index++ = base + 1;
				*index++ = base + 3;
				*index++ = base;
				*index++ = base + 1;
				*index++ = base + 4;
				*index++ = base;
				*index++ = base + 1;
				*index++ = base + 5;
			}
			ib->Close(1, 1);
		}
		gpRenderer->FinaliseRenderGroup(*m_pQuads);
	}

	m_TexDrop1 = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\raindrop1.tga", tMapTypeBase, -1, 1, 1);
	m_TexDrop2 = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\raindrop2.tga", tMapTypeBase, -1, 1, 1);

	// The splash sprites, hidden until a splash starts.
	desc.Colour = 0xffffffff;
	desc.OverlayFlags = 0;
	desc.OverlayCamera = tOverlayCameraWorldView;
	desc.Texture = cTextureRect(m_TexDrop1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
	desc.Angle = 0.0f;
	for (i = 0; i < 32; i++) {
		desc.Positions[0] = desc.Positions[1] = sPoint(0.0f, 0.0f);
		desc.Positions[1] += sPoint(0.05f, 0.05f); // VC6 folds x (0 + 0.05) and keeps the y add
		desc.Texture.Page = m_TexDrop2;
		desc.Transparency = tAdditiveColour;
		m_Splash[i].m_pA = gOverlayManager.GetOverlay(desc);
		m_Splash[i].m_pA->SetVisibility(0);

		desc.Texture.Page = m_TexDrop1;
		desc.Transparency = tSubtractiveColour;
		m_Splash[i].m_pB = gOverlayManager.GetOverlay(desc);
		m_Splash[i].m_pB->SetVisibility(0);
		m_Splash[i].m_Active = 0;
	}

	// The lightning flash covers the whole screen.
	desc.Colour = cBGRA(0xc0, 0xc0, 0xff, 0);
	desc.Texture.Page = -1;
	desc.OverlayCamera = tOverlayCameraWorldView;
	desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] = sPoint(1.0f, 1.0f);
	desc.Transparency = tSaturativeAlpha;
	m_pFlash = gOverlayManager.GetOverlay(desc);
	m_pFlash->SetVisibility(0);

	// Thunder sounds: names, files and descriptions built once.
	static String24 Strings[3] = { "Thunder1", "Thunder2", "Thunder3" };
	static sFileName Filenames[3] = { "Game Data\\sounds\\common\\weather\\thund_02.vag", "Game Data\\sounds\\common\\weather\\thund_03.vag",
		"Game Data\\sounds\\common\\weather\\thund_04.vag" };
	static sInitSoundEffect Thunder[3] = { sInitSoundEffect(Strings[0], Filenames[0], "NON C OBJECT"),
		sInitSoundEffect(Strings[1], Filenames[1], "NON C OBJECT"), sInitSoundEffect(Strings[2], Filenames[2], "NON C OBJECT") };

	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (i = 0; i < 3; i++) {
		sound->SfxAddSound(&Thunder[i], this, 0);
		cSoundVoice* voice = sound->SfxGetSound((cObject*) (void*) this, &Strings[i]);
		m_Sounds[i] = voice;
		voice->SetFlags(0x100);
	}
}

// FUNCTION: LEGORACERS2 0x46c360
int cWorldRain::Update()
{
	SubFrame::Track(&m_pDrops[0].x, m_numDrops * 3, 5.0f); // PLUS: not over the box's edge
	int spawn = 0;
	Vector delta;
	Vector hi = m_Pos;
	Vector lo = m_Pos;

	if (cOcclusionDeterminer::pOcclusionDeter != 0) {
		m_Outside = cOcclusionDeterminer::pOcclusionDeter->m_Hidden != 1;
	}

	if (m_Outside == 1) {
		m_Outside = gTheGameManager.pReverbAreaManager->IsOutsideAllAreas(m_pOwner);
	}
	if (m_Outside == 1) {
		if (m_Intensity < 1.0f) {
			m_Intensity = cAtomPhysics::Physics30FPSRatio * 0.008333334f + m_Intensity;
		}
		if (m_Intensity > 1.0f) {
			m_Intensity = 1.0f;
		}
	}
	else {
		if (m_Intensity > 0.0f) {
			m_Intensity = m_Intensity - cAtomPhysics::Physics30FPSRatio * 0.06666667f;
		}
		if (m_Intensity < 0.0f) {
			m_Intensity = 0.0f;
		}
	}

	hi += Vector(10.0f, 10.0f, 10.0f);
	lo -= Vector(10.0f, 10.0f, 10.0f);

	if (m_GustTimer == -300) {
		if (gRandom()->GetNonCriticalRandFloat() > 0.995f) {
			// UNSURE-FORM: the two draws are spelled differently because only that gives the original's operand order.
			// PORT: z drawn before x, as VC6 evaluates arguments (right to left)
			float gustZ = (((gRandom()->GetNonCriticalNext12() - 1.0f) - 0.5f) * 0.15f);
			float gustX = ((gRandom()->m_Float1.Next01()) - 0.5f) * 0.15f;
			m_Gust = Vector(gustX, -0.3f, gustZ);
			m_Gust -= m_Vel;
			m_GustTimer = 400;
			m_Gust *= 0.0025f;
		}
	}
	else {
		m_GustTimer--;
		if (m_GustTimer > 0) {
			m_Vel += m_Gust;
		}
	}

	// Keep the drops in the box around the camera and move them.
	int i;
	Vector* drop = m_pDrops;
	for (i = 0; i < m_numDrops; i++, drop++) {
		if (drop->x > hi.x) {
			drop->x = drop->x - 20.0f;
		}
		else if (drop->x < lo.x) {
			drop->x = drop->x + 20.0f;
		}
		if (drop->y > hi.y) {
			drop->y = drop->y - 20.0f;
		}
		else if (drop->y < lo.y) {
			drop->y = drop->y + 20.0f;
		}
		if (drop->z > hi.z) {
			drop->z = drop->z - 20.0f;
		}
		else if (drop->z < lo.z) {
			drop->z = drop->z + 20.0f;
		}
		drop->x += m_Vel.x;
		drop->y += m_Vel.y;
		drop->z += m_Vel.z;
	}

	if (m_pOwner != 0) {
		delta = *m_pOwner->GetPosition();
		delta -= m_PrevPos;
		m_PrevPos = *m_pOwner->GetPosition();
		m_Speed = delta.GetLength();
		Matrix m = *m_pOwner->GetRotationMat();

		Vector forward; // the owner's forward axis, column 2
		forward.x = m.Get(2);
		forward.y = m.Get(5);
		forward.z = m.Get(8);

		if (m_Speed > 0.005f) {
			if (delta.Dot(forward) > 0.0f) {
				float r = gRandom()->GetNonCriticalRandFloat();
				if (r > 1.0f - ((m_Speed < 1.0f ? m_Speed : 1.0f) * 0.5f)) {
					spawn = 1;
				}
			}
		}
		else if (m_Vel.Dot(forward) < 0.0f &&
				 gRandom()->GetNonCriticalRandFloat() > 0.95f) {
			spawn = 1;
		}
	}

	for (i = 0; i < 32; i++) {
		sRainSplash* s = &m_Splash[i];
		if (s->m_Active == 1) {
			if (s->m_Age++ >= 30) {
				s->m_Target = FloatToInt((gRandom()->GetNonCriticalNext12() - 1.0f) * 8.0f) + 2;
				m_Splash[i].m_Age = 0;
			}
			if (s->m_Cur < s->m_Target) {
				s->m_Cur++;
			}
			else if (s->m_Cur > s->m_Target) {
				s->m_Cur--;
			}

			cOverlay* a = s->m_pA;
			sPoint pos = a->GetPosition();
			sPoint move;
			move.m_Y = (float) s->m_Cur * 0.000125f;
			move.m_X = (pos.m_X - 0.5f) * (m_Speed * 0.012f);
			move.m_Y += (pos.m_Y + 1.0f) * (m_Speed * 0.005f);
			s->m_pA->MovePosition(move);
			s->m_pB->MovePosition(move);

			if (--s->m_Life <= 0) {
				m_Splash[i].m_Active = 0;
			}
		}
		else if (spawn == 1) {
			spawn = 0;
			if (m_Outside == 1) {
				if (ScreenShape::Resizes()) { // PLUS: the viewport has another shape than it had at the start
					m_Aspect = ((float) m_pOwner->WindowCoords.Width / (float) m_pOwner->WindowCoords.Height) * 1.3f;
				}
				s->Regenerate(m_Aspect);
				s->m_Active = 1;
			}
		}

		cBGRA color;
		unsigned char alpha = (unsigned char) s->m_Life;
		color.Alpha = alpha;
		color.Blue = alpha;
		color.Green = alpha;
		color.Red = alpha;
		s->m_pA->SetColour(color);
		s->m_pB->SetColour(color);
	}

	// Thunder.
	if (--m_ThunderTimer < -0x78 && m_Outside == 1) {
		m_ThunderTimer = FloatToInt(((gRandom()->GetNonCriticalNext12() - 1.0f) * (float) (int) cAtomPhysics::PhysicsFPS) * 30.0f);
	}

	if (m_ThunderTimer == 0) {
		m_Flashing = FloatToInt(gRandom()->GetNonCriticalRandFloat());
		m_Sounds[m_Flashing]->StartSound();
		if (m_Flashing == 1) {
			float r = gRandom()->GetNonCriticalNext12();
			if ((r - 1.0f) * 4.0f <= 2.5f) {
				m_Flashing = 0;
			}
		}
	}

	if (m_ThunderTimer == -0x78) {
		m_Sounds[2]->StartSound();
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x46cad0
void cWorldRain::Render()
{
	int i;
	if (m_pOwner != gpCurrentCamera) {
		for (i = 0; i < 32; i++) {
			m_Splash[i].m_pA->SetVisibility(0);
			m_Splash[i].m_pB->SetVisibility(0);
		}
	}
	else {
		for (i = 0; i < 32; i++) {
			// PLUS: none on the lens in a headset
			m_Splash[i].m_pA->SetVisibility(m_Splash[i].m_Active && !Vr::Wanted());
			m_Splash[i].m_pB->SetVisibility(m_Splash[i].m_Active && !Vr::Wanted());
		}
		cRenderer* view2 = cRenderer::Instance();
		view2->Caches[0]->Add(tEffectRenderer, 0, this, 1);
	}

	int t = m_ThunderTimer;
	if (0 < t || t <= -0x32 || m_Flashing != 1 || Vr::Wanted()) { // PLUS: nor a flash
		m_pFlash->SetVisibility(0);
		return;
	}

	int alpha = t * 4 + 200;
	if (alpha >= 0xff) {
		alpha = 0xff;
	}
	m_pFlash->SetAlpha(alpha);
	m_pFlash->SetVisibility(1);
}

// FUNCTION: LEGORACERS2 0x46cba0
void cWorldRain::RenderDirectly(void* p_a)
{
	Matrix* matrix = m_pOwner->GetRotationMat();
	Vector fwd;
	fwd.Set(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
	fwd.x *= 10.0f;
	fwd.y *= 10.0f;
	fwd.z *= 10.0f;

	Vector* camPos = m_pOwner->GetPosition();
	Vector cpos = *camPos;
	// UNSURE-SCOPE: side is declared in a block opened after camPos is read; it is address-taken below, and in the
	// outer block the copy from camPos would be ordered as if the two could overlap.
	{
		Vector side = *camPos;
		if (!Vr::Wanted()) { // PLUS: VR: the head looks anywhere, so the box is about it
			side += fwd;
		}

		Vector* pos = &m_Pos;
		Vector d = *pos;
		*pos = side;
		d -= side;
		if (d.GetLength() > 5.0f) {
			SetupRainDrops();
		}

		if (m_Intensity <= 0.0f) {
			return;
		}

		int drawn = 0;
		cActiveLights lights;
		cMaterial* material = gpRenderer->GetMaterial(m_Material);

		sColour color(0.75f, 0.75f, 1.0f, 1.0f);
		Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
		Vector zero(0.0f, 0.0f, 0.0f);
		gpRenderer->SetWorldMatrix(&identity, &zero);

		lights.LightMask = 0;
		gpRenderer->SetupLights(&Vector(0.0f, 0.0f, 0.0f), 0.0f, 0, lights);

		// Horizontal direction from the point ahead to the camera.
		side = cpos;
		side -= *pos;
		if (Vr::Wanted()) {
			side = Vector(-fwd.x, 0.0f, -fwd.z); // PLUS: the streaks lean as they would about a point ahead
		}
		side.y = 0.0f;
		if (side.x * side.x + side.z * side.z == 0.0f) {
			side = Vector(1.0f, 0.0f, 1.0f);
		}
		if (gTheGameManager.pSecondaryManager->m_pCheatDetector->m_CheatsActivated & (1 << tLegoCheatTopDown)) {
			side = Vector(0.0f, -1.0f, 0.0f);
		}
		side.Normalise();

		float s = m_Speed < 0.5f ? m_Speed : 0.5f;
		d.y = 0.0f;
		side *= s;
		Vector vel = m_Vel;
		vel *= 1.5f;
		side += vel;
		Vector dir = side;
		dir *= 0.8f;

		cVertexBuffer* vb = m_pLines->GetVertices();
		vb->SetDirectAccess(1);
		if (vb->Open(0, 0, 1, 1) == 1) {
			char* out = vb->GetVertexOffset(0) + vb->GetVectorOffset();
			int stride = vb->GetVertexSize();
			Vector* drop = m_pDrops;
			for (int i = 0; i < m_numDrops; i++, drop++) {
				d.x = drop->x - cpos.x;
				d.z = drop->z - cpos.z;
				if (d.y * d.y + (d.x * d.x + d.z * d.z) >= 2.25f) {
					Vector* v = (Vector*) out;
					*v = *drop;
					out += stride;

					v = (Vector*) out;
					v->x = side.x + drop->x;
					v->y = side.y + drop->y;
					v->z = side.z + drop->z;
					out += stride;

					if (m_Detail) {
						Vector p;
						Vector q;
						p.y = q.y = dir.y + drop->y;
						float x = dir.x + drop->x;
						p.x = x;
						float z = dir.z + drop->z;

						p.z = z - 0.015f;
						v = (Vector*) out;
						*v = p;
						out += stride;

						q.x = x - 0.015f;
						q.z = z;
						v = (Vector*) out;
						*v = q;
						out += stride;

						p.z += 0.03f;
						v = (Vector*) out;
						*v = p;
						out += stride;

						q.x += 0.03f;
						v = (Vector*) out;
						*v = q;
						out += stride;
					}
					else {
						out += stride * 4;
					}
					drawn++;
				}
			}
			vb->Close(1);
		}
		vb->SetDirectAccess(0);

		m_pLines->SetNumPrims(drawn);
		m_pLines->SetNumVertices(drawn * 6);
		if (drawn > 0) {
			if (m_LineMode) {
				float f = m_Intensity;
				if (m_Detail) {
					f *= 0.125f;
				}
				else {
					f *= 0.25f;
				}
				sColour c = color;
				c *= f;
				material->m_Emissive = c;
				gpRenderer->ProcessAndRenderGeometry(*m_pLines);
			}

			if (m_Detail) {
				m_pQuads->SetNumPrims(drawn * 4);
				m_pQuads->SetNumVertices(drawn * 6);
				float f = m_Intensity;
				if (m_LineMode) {
					f *= 0.125f;
				}
				else {
					f *= 0.25f;
				}
				sColour c = color;
				c *= f;
				material->m_Emissive = c;
				gpRenderer->ProcessAndRenderGeometry(*m_pQuads);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x46d2d0
void cWorldRain::Shutdown()
{
	int i;
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sound->SfxRemoveAllFromObj((cObject*) (void*) this);

	m_pFlash->Free();
	for (i = 0; i < 32; i++) {
		m_Splash[i].m_pA->Free();
		m_Splash[i].m_pB->Free();
	}

	gpRenderer->UnloadTexture(m_TexDrop2, 1);
	gpRenderer->UnloadTexture(m_TexDrop1, 1);

	if (m_pQuads != 0) {
		m_pQuads->SetVertices(0);
		if (m_pQuads != 0) {
			delete m_pQuads;
		}
		m_pQuads = 0;
	}

	if (m_pLines != 0) {
		delete m_pLines;
		m_pLines = 0;
	}

	gpRenderer->UnloadTexture(m_TexScale, 1);
	gpRenderer->UnloadMaterial(m_Material);

	if (m_pDrops != 0) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_pDrops);
	}
}


// FUNCTION: LEGORACERS2 0x46d3c0
void cWorldRain::SetupRainDrops()
{
	int i;
	if (cOcclusionDeterminer::pOcclusionDeter != 0) {
		m_Outside = cOcclusionDeterminer::pOcclusionDeter->m_Hidden != 1;
	}
	if (m_Outside == 1) {
		cReverbAreaManager* areas = gTheGameManager.pReverbAreaManager;
		cCamera* owner = m_pOwner;
		m_Outside = areas->IsOutsideAllAreas(owner);
	}

	m_Intensity = (m_Outside == 0) ? 0.0f : 1.0f;

	Vector* drop = m_pDrops;
	for (i = 0; i < m_numDrops; i++, drop++) {
		// PORT: z drawn first, as VC6 evaluates arguments (right to left)
		float offsetZ = (gRandom()->m_Float1.Next01() - 0.5f) * 20.0f;
		float offsetY = (gRandom()->m_Float1.Next01() - 0.5f) * 20.0f;
		float offsetX = (gRandom()->m_Float1.Next01() - 0.5f) * 20.0f;
		Vector offset(offsetX, offsetY, offsetZ);
		*drop = m_Pos;
		*drop += offset;
	}
}

// FUNCTION: LEGORACERS2 0x46d540
cWorldRainManager::cWorldRainManager(sInitRain* p_desc)
	: cObject(tGeneral, p_desc, 0), m_Count(0)
{
	m_Desc = *p_desc;
}

// FUNCTION: LEGORACERS2 0x46d5d0
void cWorldRainManager::InitialiseObject()
{
	int i;
	int detail = gpRenderer->GetDetailLevel();
	float scale = 1.0f;
	cObjectList* list = cObjectList::GetpObjList();
	cObject::InitialiseObject();

	m_Count = list->GetNumWorldCameras();
	if (m_Count > 4) {
		m_Count = 4;
	}

	if (m_Count != 0) {
		int perCamera = m_Desc.m_numDrops / m_Count;
		m_Desc.m_numDrops = perCamera;
		if (detail <= 6) {
			scale = 1.0f - (float) (6 - detail) * 0.15f;
		}
		else if (detail >= 8) {
			scale = (float) (detail - 8) * 0.2f + 1.0f;
		}
		m_Desc.m_numDrops = FloatToInt((float) perCamera * scale);

		for (i = 0; i < m_Count; i++) {
			cWorldRain* rain = new cWorldRain(&m_Desc, list->GetWorldCamera(i));
			m_Rain[i] = rain;
			rain->Initialise();
		}
	}
}

// FUNCTION: LEGORACERS2 0x46d6f0 FOLDED
int cWorldRainManager::UpdateObject(float p_time)
{
	cLocalView view; // PLUS
	int i;
	for (i = 0; i < m_Count; i++) {
		m_Rain[i]->Update();
	}
	return 0;
}

// 0x46ead0 is shared with the snow's identical slot 12 and is not in this unit.
// FUNCTION: LEGORACERS2 0x46ead0 FOLDED
void cWorldRainManager::Render()
{
	int i;
	for (i = 0; i < m_Count; i++) {
		m_Rain[i]->Render();
	}
}

// FUNCTION: LEGORACERS2 0x46d730
void cWorldRainManager::ShutDownObject()
{
	int i;
	for (i = m_Count - 1; i >= 0; i--) {
		m_Rain[i]->Shutdown();
		if (m_Rain[i] != 0) {
			delete m_Rain[i];
		}
	}
	cObject::ShutDownObject();
}

// 0x46d770 / 0x46d780: compiler-generated static initialiser of the factory below.
// GLOBAL: LEGORACERS2 0x5719f0
cRegisterWorldRain gRegisterWorldRain = cRegisterWorldRain("cWorldRain");

// GLOBAL: LEGORACERS2 0x546fc4
cObjectFactory* pRegisterWorldRain = &gRegisterWorldRain;
