#include "Engine/Core/Speed Conversion.h"
#include "gfx/Vr.h" // PLUS
#include "Engine/Render/Screen Shape.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "Game Code/Weather/Snow.h"
#include "Engine/Core/Math Macros.h"

#include "Engine/Core/Memory.h"
#include "Engine/Render/Models.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Core/Random.h"
#include "Game Code/Game Objects/cReverbArea.h"

#include <math.h>
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Engine/Render/Camera.h"

// Compiler-generated: the maths.h 2 pi initialiser (0x46d7d0 / 0x46d7e0, TWOPI at 0x571b98).




// A flake colour: one intensity byte as alpha and grey (the original stores the alpha byte first, PS2 too).
inline cBGRA FlakeColour(unsigned char p_value)
{
	cBGRA colour;
	colour.Alpha = p_value;
	colour.Red = colour.Green = colour.Blue = p_value;
	return colour;
}


// FUNCTION: LEGORACERS2 0x46d7f0
float sSnowSlot::GetRandomPos()
{
	float r = cRandom::GetRandomWrapper()->m_Float1.Next01();
	return (r - 0.1f) * 1.2f;
}

// FUNCTION: LEGORACERS2 0x46d830
cWorldSnow::cWorldSnow(sInitSnow* p_desc, cCamera* p_owner) : m_ppFlakes(0), m_numFlakes(0)
{
	m_numFlakes = p_desc->m_numFlakes & ~1;
	m_Mode = p_desc->m_Mode;
	m_pOwner = p_owner;
}

// FUNCTION: LEGORACERS2 0x46d880
void sSnowSlot::Regenerate(float p_aspect)
{
	float rnd = cRandom::GetRandomWrapper()->m_Float1.Next12();
	float size = (rnd - 1.0f) * 0.03f + 0.05f;
	float y = GetRandomPos();
	float x = GetRandomPos();
	m_pSprite->SetPosition(sPoint(x, y));
	size *= ScreenShape::FromWidth(); // PLUS: widescreen
	m_pSprite->SetSize(sPoint(size, size * p_aspect));

	m_pSprite->SetAngle(NonCriticalScaled(g_pi + g_pi));

	m_Life = FloatToInt(cRandom::GetRandomWrapper()->m_Float1.Range(150.0f, 250.0f));
	float r = cRandom::GetRandomWrapper()->m_Float1.Next01();
	m_Cur = 0;
	m_Age = 0;
	m_Target = 0;
	m_Spin = (r + r) - 1.0f;
}

// FUNCTION: LEGORACERS2 0x46d9e0
float cWorldSnow::GetRandomPos()
{
	float r = cRandom::GetRandomWrapper()->m_Float1.Next01();
	return (r - 0.5f) * 50.0f;
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cWorldSnow::SetupParticle is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cWorldSnow::SetupParticle(cParticle*)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking();
	fill++;
}

// FUNCTION: LEGORACERS2 0x46da20
void cWorldSnow::Initialise()
{
	int i;
	sOverlayProps desc;

	m_Pos = Vector(0.0f, 0.0f, 0.0f);
	m_PrevPos = Vector(0.0f, 0.0f, 0.0f);
	m_GustTimer = -300;
	m_Mode = 0;
	m_Outside = 1;
	m_Intensity = 1.0f;
	m_Vel = Vector(0.0f, -0.1f, 0.0f);
	m_Aspect = (float) m_pOwner->WindowCoords.Width / (float) m_pOwner->WindowCoords.Height;

	m_Tex1 = cRenderer::Instance()->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake1.tga", tMapTypeBase, -1, 1, 1);
	m_Tex2 = cRenderer::Instance()->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", tMapTypeBase, -1, 1, 1);

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_ppFlakes = (cParticle**) mm->GetMemory(m_numFlakes * sizeof(cParticle*), /* PORT */ "Snow particles");

	// Take the flakes from the pool; an odd number is trimmed so that both halves are equal.
	int got;
	for (got = 0; got < m_numFlakes; got++) {
		cParticle* node = gParticleManager.GetParticle();
		if (node == 0) {
			break;
		}
		m_ppFlakes[got] = node;
	}
	if (got & 1) {
		got--;
		gParticleManager.FreeParticle(m_ppFlakes[got]);
	}
	m_numFlakes = got;
	SetupParticles();

	// The lens sprites, hidden until a flake lands.
	desc.Colour = 0xffffffff;
	desc.OverlayFlags = 0;
	desc.Transparency = tAdditiveColour;
	desc.OverlayCamera = tOverlayCameraWorldView;
	desc.Texture = cTextureRect(m_Tex1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
	for (i = 0; i < 15; i++) {
		desc.Positions[0] = desc.Positions[1] = sPoint(0.0f, 0.0f);
		desc.Positions[1] += sPoint(0.05f, 0.05f); // VC6 folds x (0 + 0.05) and keeps the y add
		desc.Angle = 0.0f;
		m_Slots[i].m_pSprite = gOverlayManager.GetOverlay(desc);
		m_Slots[i].m_pSprite->SetVisibility(0);
		m_Slots[i].m_Active = 0;
	}
}


// UNSURE-NAME file-local helper.
static inline void SetSpriteSpin(cOverlay* p_sprite, float p_spin) // HELPER-FIT
{
	p_sprite->SetAngle(p_spin);
}

// FUNCTION: LEGORACERS2 0x46dcd0
int cWorldSnow::Update()
{
	int i;
	int spawn = 0;
	Vector hi = m_Pos;
	Vector lo = m_Pos;
	Vector oldVel = m_Vel;

	if (cOcclusionDeterminer::pOcclusionDeter != 0) {
		m_Outside = cOcclusionDeterminer::pOcclusionDeter->m_Hidden != 1;
	}

	int fade = 0;
	if (m_Outside != 1) {
		fade = 1;
	}
	else {
		m_Outside = gTheGameManager.pReverbAreaManager->IsOutsideAllAreas(m_pOwner);
		if (m_Outside != 1) {
			fade = 1;
		}
		else {
			m_Intensity = cAtomPhysics::Physics30FPSRatio * 0.008333334f + m_Intensity;
			if (m_Intensity > 1.0f) {
				m_Intensity = 1.0f;
			}
		}
	}

	if (fade) {
		m_Intensity = m_Intensity - cAtomPhysics::Physics30FPSRatio * 0.06666667f;
		if (m_Intensity < 0.0f) {
			m_Intensity = 0.0f;
		}
	}

	cBGRA color = FlakeColour((unsigned char) FloatToInt(m_Intensity * 255.0f));

	hi.x += 25.0f;
	hi.y += 25.0f;
	hi.z += 25.0f;
	lo.x -= 25.0f;
	lo.y -= 25.0f;
	lo.z -= 25.0f;

	if (m_GustTimer == -300) {
		if (cRandom::GetRandomWrapper()->GetNonCriticalRand() > 0.995f) {
			if (m_Mode == 1) {
				// PORT: drawn x, then z, as in the original (the generator for z is fetched before x's draw)
				float gustX = ((cRandom::GetRandomWrapper()->GetNonCriticalRand()) - 0.5f) * 0.2f;
				float gustZ = ((cRandom::GetRandomWrapper()->GetNonCriticalRand()) - 0.5f) * 0.2f;
				m_Gust = Vector(gustX, -0.15f, gustZ);
			}
			else {
				// PORT: drawn x, then z, as in the original (the generator for z is fetched before x's draw)
				float gustX = ((cRandom::GetRandomWrapper()->GetNonCriticalRand()) - 0.5f) * 0.2f;
				float gustZ = ((cRandom::GetRandomWrapper()->GetNonCriticalRand()) - 0.5f) * 0.2f;
				m_Gust = Vector(gustX, -0.1f, gustZ);
			}
			m_Gust -= m_Vel;
			m_GustTimer = 200;
			m_Gust *= 0.005f;
		}
	}
	else {
		m_GustTimer--;
		if (0 < m_GustTimer) {
			m_Vel += m_Gust;
		}
	}

	// Keep the flakes in the box around the camera and move them.
	if (m_Intensity > 0.0f) {
		cParticle** flake = m_ppFlakes;
		for (i = 0; i < m_numFlakes; i++, flake++) {
			// (*flake)-> at every use (the original reloads the pointer after each store); the velocity
			// update goes through a local because the original does not reload between -= and +=.
			if ((*flake)->GetPosition().x > hi.x) {
				(*flake)->GetPosition().x = (*flake)->GetPosition().x - 50.0f;
			}
			else if ((*flake)->GetPosition().x < lo.x) {
				(*flake)->GetPosition().x = (*flake)->GetPosition().x + 50.0f;
			}
			if ((*flake)->GetPosition().y > hi.y) {
				(*flake)->GetPosition().y = (*flake)->GetPosition().y - 50.0f;
			}
			else if ((*flake)->GetPosition().y < lo.y) {
				(*flake)->GetPosition().y = (*flake)->GetPosition().y + 50.0f;
			}
			if ((*flake)->GetPosition().z > hi.z) {
				(*flake)->GetPosition().z = (*flake)->GetPosition().z - 50.0f;
			}
			else if ((*flake)->GetPosition().z < lo.z) {
				(*flake)->GetPosition().z = (*flake)->GetPosition().z + 50.0f;
			}

			// Replace the old wind in the flake's velocity with the new one, then move it.
			cParticle* node = *flake;
			node->GetVelocity() -= oldVel;
			node->GetVelocity() += m_Vel;
			Vector& vel = (*flake)->GetVelocity(); // UNSURE-REF: reference local reproduces original order; author intent unverified
			(*flake)->GetPosition() += vel;
			(*flake)->Colour = color;
			if (Vr::Wanted()) {
				// PLUS: VR: fading out with distance, so that the box's faces and corners do not show
				Vector off = (*flake)->GetPosition();
				off -= m_Pos;
				const float kept = fminf(fmaxf((25.0f - off.GetLength()) * 0.1f, 0.0f), 1.0f);
				(*flake)->Colour = FlakeColour((unsigned char) FloatToInt(m_Intensity * kept * 255.0f));
			}
		}
	}

	if (m_pOwner != 0) {
		Vector delta = *m_pOwner->GetPosition();
		delta -= m_PrevPos;
		m_PrevPos = *m_pOwner->GetPosition();
		float dx = delta.x;
		float dy = delta.y;
		float dz = delta.z;
		float speed = sqrtf(delta.DotXYZ(delta)); // PORT: grouped as the original
		Matrix m = *m_pOwner->GetRotationMat();
		Vector fwd = m.GetColumn(2);

		if (speed > 0.005f) {
			if ((dy * fwd.y + dz * fwd.z) + dx * fwd.x > 0.0f) {
				float r = cRandom::GetRandomWrapper()->m_Float1.Next01();
				if (r > 1.0f - HALF(FMIN(speed, 1.0f))) { // UNSURE-FORM: the clamp and the halving as the shared macros
					spawn = 1;
				}
			}
		}
		else if ((fwd.z * m_Vel.z + fwd.y * m_Vel.y) + fwd.x * m_Vel.x < 0.0f) {
			if (cRandom::GetRandomWrapper()->m_Float1.Next01() > 0.95f) {
				spawn = 1;
			}
		}
	}

slots:
	for (i = 0; i < 15; i++) {
		sSnowSlot* s = &m_Slots[i];
		if (s->m_Active == 1) {
			int age = s->m_Age;
			s->m_Age = age + 1;
			if (age >= 0x1e) {
				float v = (cRandom::GetRandomWrapper()->m_Float1.Next01()) * 0.8f;
				s->m_Target = FloatToInt(v) + 2;
				m_Slots[i].m_Age = 0;
			}
			if (s->m_Cur < s->m_Target) {
				s->m_Cur++;
			}
			else if (s->m_Cur > s->m_Target) {
				s->m_Cur--;
			}

			sPoint move(0.0f, (float) s->m_Cur * 0.000125f);
			s->m_pSprite->MovePosition(move);
			SetSpriteSpin(s->m_pSprite, (0.00390625f * (float) s->m_Cur) * s->m_Spin + s->m_pSprite->GetAngle());

			s->m_Life--;
			if (s->m_Life <= 0) {
				s->m_Active = 0;
			}
		}
		else if (spawn == 1) {
			spawn = 0;
			if (m_Outside == 1) {
				if (ScreenShape::Resizes()) { // PLUS: the viewport has another shape than it had at the start
					m_Aspect = ((float) m_pOwner->WindowCoords.Width / (float) m_pOwner->WindowCoords.Height);
				}
				s->Regenerate(m_Aspect);
				s->m_Active = 1;
			}
		}

		int life = s->m_Life; // the grey of the fade (the original loads the int once)
		s->m_pSprite->SetColour(cBGRA(life, life, life, life));
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x46e340
void cWorldSnow::Render()
{
	int i;
	if (m_pOwner != gpCurrentCamera) {
		for (i = 0; i < 15; i++) {
			m_Slots[i].m_pSprite->SetVisibility(0);
		}
	}
	else {
		for (i = 0; i < 15; i++) {
			// PLUS: none on the lens in a headset
			m_Slots[i].m_pSprite->SetVisibility(m_Slots[i].m_Active && !Vr::Wanted());
		}
		cRenderer* view2 = cRenderer::Instance();
		view2->Caches[0]->Add(tEffectRenderer, 0, this, 1);
	}
}

// FUNCTION: LEGORACERS2 0x46e3a0
void cWorldSnow::RenderDirectly(void* p_a)
{
	if (0 < m_numFlakes) {
		int i;
		Matrix* matrix = m_pOwner->GetRotationMat();
		Vector ahead(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
		ahead *= Vr::Wanted() ? 0.0f : 25.0f; // PLUS: VR: the head looks anywhere, so the box is about it
		Vector center = *m_pOwner->GetPosition();
		center += ahead;
		Vector moved = m_Pos;
		m_Pos = center;
		moved -= center;
		if (moved.GetLength() > 12.5f) {
			SetupParticles();
		}

		if (m_Intensity > 0.0f) {
			Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
			gpRenderer->SetWorldMatrix(&identity, &Vector(0.0f, 0.0f, 0.0f));

			cParticle** flake = m_ppFlakes;
			cRenderer::Instance()->SetRenderPipeline(tParticleRendering);
			for (i = 0; i < 2; i++) {
				int tex;
				if (i == 0) {
					tex = m_Tex1;
				}
				else {
					tex = m_Tex2;
				}
				cParticle** end = flake + (m_numFlakes >> 1);
				cParticle* first = *m_ppFlakes;
				cRenderer::Instance()->SetupParticleRendering(tex, first->Transparency, first->GetXSize(), first->GetMaxSize());
				for (; flake < end; flake++) {
					cRenderer::Instance()->RenderParticle(**flake);
				}
			}
			cRenderer::Instance()->SetRenderPipeline(tUndoParticleRendering);
		}
	}
}

// FUNCTION: LEGORACERS2 0x46e5c0
void cWorldSnow::Shutdown()
{
	int i;
	for (i = 0; i < 15; i++) {
		m_Slots[i].m_pSprite->Free();
	}

	cParticle** flake = m_ppFlakes;
	for (i = 0; i < m_numFlakes; i++, flake++) {
		gParticleManager.FreeParticle(*flake);
	}
	m_numFlakes = 0;

	if (m_ppFlakes != 0) {
		cMemorySystem* mm = cMemorySystem::GetMemorySys();
		mm->FreeMemory(m_ppFlakes);
	}
	m_ppFlakes = 0;

	cRenderer::Instance()->UnloadTexture(m_Tex2, 1);
	cRenderer::Instance()->UnloadTexture(m_Tex1, 1);
}

// FUNCTION: LEGORACERS2 0x46e650
void cWorldSnow::GetRandomVelocity(Vector* p_out)
{
	if (m_Mode == 1) {
		*p_out = Vector(0.0f, -0.1f, 0.0f);
		return;
	}
	float z = (cRandom::GetRandomWrapper()->m_Float1.Next01() - 0.5f) * 0.1f;
	float y = (cRandom::GetRandomWrapper()->m_Float1.Next01() - 0.5f) * 0.05f - 0.1f;
	float x = (cRandom::GetRandomWrapper()->m_Float1.Next01() - 0.5f) * 0.1f;
	*p_out = Vector(x, y, z);
}

// FUNCTION: LEGORACERS2 0x46e770
void cWorldSnow::SetupParticles()
{
	int pass;
	cBGRA color = FlakeColour((unsigned char) FloatToInt(m_Intensity * 255.0f));

	if (cOcclusionDeterminer::pOcclusionDeter != 0) {
		m_Outside = cOcclusionDeterminer::pOcclusionDeter->m_Hidden != 1;
	}
	if (m_Outside == 1) {
		m_Outside = gTheGameManager.pReverbAreaManager->IsOutsideAllAreas(m_pOwner);
	}
	m_Intensity = m_Outside == 0 ? 0.0f : 1.0f;

	cParticle** flake = m_ppFlakes;
	for (pass = 0; pass < 2; pass++) {
		int tex;
		if (pass == 0) {
			tex = m_Tex1;
		}
		else {
			tex = m_Tex2;
		}
		int i = 0;
		if ((m_numFlakes & ~1) > 0) {
			do {
				GetRandomVelocity(&(*flake)->GetVelocity());
				(*flake)->Colour = color;
				(*flake)->Transparency = tAdditiveColour;
				float z = GetRandomPos();
				float y = GetRandomPos();
				float x = GetRandomPos();
				(*flake)->GetPosition() = m_Pos;
				(*flake)->SetSize(0.5f, 0.5f);
				(*flake)->MaxSize = 0.04f;
				(*flake)->GetPosition() += Vector(x, y, z);
				(*flake)->Texture = cTextureRect(tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
				flake++;
				i++;
			} while (i < (m_numFlakes >> 1));
		}
	}
}

// FUNCTION: LEGORACERS2 0x46e920
cWorldSnowManager::cWorldSnowManager(sInitSnow* p_desc)
	: cObject(tGeneral, p_desc, 0), m_Count(0)
{
	m_Desc = *p_desc;
}

// FUNCTION: LEGORACERS2 0x46e9b0
void cWorldSnowManager::InitialiseObject()
{
	int i;
	int detail = cRenderer::Instance()->GetDetailLevel();
	float scale = 1.0f;
	cObjectList* list = cObjectList::GetpObjList();
	cObject::InitialiseObject();

	m_Count = list->GetNumWorldCameras();
	if (m_Count > 4) {
		m_Count = 4;
	}

	if (m_Count != 0) {
		int perCamera = m_Desc.m_numFlakes / m_Count;
		m_Desc.m_numFlakes = perCamera;
		if (detail <= 6) {
			scale = 1.0f - (float) (6 - detail) * 0.15f;
		}
		else if (detail >= 8) {
			scale = (float) (detail - 8) * 0.2f + 1.0f;
		}
		m_Desc.m_numFlakes = FloatToInt((float) perCamera * scale);

		for (i = 0; i < m_Count; i++) {
			cWorldSnow* snow = new cWorldSnow(&m_Desc, list->GetWorldCamera(i));
			m_Snow[i] = snow;
			snow->Initialise();
		}
	}
}

// Slot 6 is 0x46d6f0 in the rain unit (the same code serves both classes).
// FUNCTION: LEGORACERS2 0x46d6f0 FOLDED
int cWorldSnowManager::UpdateObject(float p_time)
{
	cLocalView view; // PLUS
	int i;
	for (i = 0; i < m_Count; i++) {
		m_Snow[i]->Update();
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x46ead0 FOLDED
void cWorldSnowManager::Render()
{
	int i;
	for (i = 0; i < m_Count; i++) {
		m_Snow[i]->Render();
	}
}

// FUNCTION: LEGORACERS2 0x46eb00
void cWorldSnowManager::ShutDownObject()
{
	int i;
	for (i = m_Count - 1; i >= 0; i--) {
		m_Snow[i]->Shutdown();
		if (m_Snow[i] != 0) {
			delete m_Snow[i];
		}
	}
	cObject::ShutDownObject();
}

// 0x46eb40 / 0x46eb50: compiler-generated static initialiser of the factory below.
// GLOBAL: LEGORACERS2 0x571ba0
cRegisterWorldSnow gRegisterWorldSnow = cRegisterWorldSnow("cWorldSnow");

// GLOBAL: LEGORACERS2 0x54714c
cObjectFactory* pRegisterWorldSnow = &gRegisterWorldSnow;
