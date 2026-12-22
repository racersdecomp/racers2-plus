#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Weapons/Weapon Shockwave.h"
#include "Engine/Objects/Object Flags.h"

#include "Game Code/Game Objects/cFlare.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Effects/Camera Shaker.h"

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 101 unused class-static declarations move 2 of 2 guards of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20, s_pad21, s_pad22, s_pad23, s_pad24, s_pad25, s_pad26, s_pad27, s_pad28, s_pad29,
		s_pad30, s_pad31, s_pad32, s_pad33, s_pad34, s_pad35, s_pad36, s_pad37, s_pad38, s_pad39,
		s_pad40, s_pad41, s_pad42, s_pad43, s_pad44, s_pad45, s_pad46, s_pad47, s_pad48, s_pad49,
		s_pad50, s_pad51, s_pad52, s_pad53, s_pad54, s_pad55, s_pad56, s_pad57, s_pad58, s_pad59,
		s_pad60, s_pad61, s_pad62, s_pad63, s_pad64, s_pad65, s_pad66, s_pad67, s_pad68, s_pad69,
		s_pad70, s_pad71, s_pad72, s_pad73, s_pad74, s_pad75, s_pad76, s_pad77, s_pad78, s_pad79,
		s_pad80, s_pad81, s_pad82, s_pad83, s_pad84, s_pad85, s_pad86, s_pad87, s_pad88, s_pad89,
		s_pad90, s_pad91, s_pad92, s_pad93, s_pad94, s_pad95, s_pad96, s_pad97, s_pad98, s_pad99,
		s_pad100;
};


// Unit 0x489a10 - 0x48b490: the shockwave weapon. The 2 pi initialiser is 0x489a10/0x489a20; every
// global initialiser below has its own jmp thunk (0x489a30, 0x489a50, ...). 0x48a150 - 0x48a1d0 are
// the atexit destructors of the statics in cWeaponShockwave::InitialiseObject. 0x4038d0 / 0x403920 (the empty slots of
// the effect vtables) are folded and not annotated.

// The shared 0x100-entry sine table the ring uses (lazily filled by InitSineTable), defined by
// stubs_u24.cpp until its owner is decompiled.

// GLOBAL: LEGORACERS2 0x533aac
const float cWeaponShockwave::m_ShockBuildTime = 3.0f;
// GLOBAL: LEGORACERS2 0x533ab0
const float cWeaponShockwave::m_ShockFireTime = 4.0f;
// GLOBAL: LEGORACERS2 0x533ab4
const int cWeaponShockwave::m_TotalShocks = 8;

// GLOBAL: LEGORACERS2 0x575cec
float cWeaponShockwave::m_NextShockTime = cWeaponShockwave::m_ShockFireTime * 0.0625f;

// FUNCTION: LEGORACERS2 0x489ae0
cWeaponShockwave::cWeaponShockwave(sInitLegoWeapon* p_desc) : cWeapon(p_desc)
{
	m_Kind = tWeaponShockwave;
}

// FUNCTION: LEGORACERS2 0x489b60
void cWeaponShockwave::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_Ring.Initialise();
		m_Texture = gpRenderer->LoadTexture("game data\\arctic\\textures\\snowflakes\\snowflake2.tga", tMapTypeBase, -1, 1, 1);
		m_Sparks.SetTexture(m_Texture);
		cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
		static String24 SFXName1("SWCharge"); // original: PS2 static names (ps2db Weapon Shockwave.cpp); the .bss order is a hash walk over them
		static String24 SFXName2("SWFire");
		static String24 SFXName3("SWRumble");
		static sFileName SFXFile1("Game Data\\sounds\\weapons\\swcharge.vag");
		static sFileName SFXFile2("Game Data\\sounds\\weapons\\swfire.vag");
		static sFileName SFXFile3("Game Data\\sounds\\weapons\\swrumble.vag");
		static sInitSoundEffect SFXCharge(SFXName1, SFXFile1, GetName());
		static sInitSoundEffect SFXFire(SFXName2, SFXFile2, GetName());
		static sInitSoundEffect SFXRumble(SFXName3, SFXFile3, GetName());
		sm->SfxAddSound(&SFXCharge, this, 0);
		sm->SfxAddSound(&SFXFire, this, 0);
		sm->SfxAddSound(&SFXRumble, this, 0);
		m_pChargeSound = sm->SfxGetSound(this, &SFXName1);
		m_pFireSound = sm->SfxGetSound(this, &SFXName2);
		m_pRumbleSound = sm->SfxGetSound(this, &SFXName3);
		m_pChargeSound->SetVol(1.0f, 1.0f);
		m_pChargeSound->SetPitch(1.0f);
		m_pChargeSound->SetFlags(0x140);
		m_pChargeSound->StopSound();
		m_pFireSound->SetVol(1.0f, 1.0f);
		m_pFireSound->SetPitch(1.0f);
		m_pFireSound->SetFlags(0x140);
		m_pFireSound->StopSound();
		m_pRumbleSound->SetVol(1.0f, 1.0f);
		m_pRumbleSound->SetPitch(1.0f);
		m_pRumbleSound->SetFlags(0x140);
		m_pRumbleSound->StopSound();
	}

	cWeapon::InitialiseObject();
	GetControl().SetRenderSleep(1);

	GetControl().SetUpdateSleep(1);

	m_ShockCount = 0;
}

// FUNCTION: LEGORACERS2 0x48a1e0
void cWeaponShockwave::ShutDownObject()
{
	cWeapon::ShutDownObject();
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	sm->SfxRemoveSound(m_pRumbleSound);
	sm->SfxRemoveSound(m_pFireSound);
	sm->SfxRemoveSound(m_pChargeSound);
	gpRenderer->UnloadTexture(m_Texture, 1);
	m_Ring.Shutdown();
	m_Sparks.Shutdown();
}

// Not annotated: this slot points at the stealth unit's identical forwarder 0x48e020.
// FUNCTION: LEGORACERS2 0x48e020 FOLDED
void cWeaponShockwave::ActivateWeapon(cLegoRacer* p_a)
{
	cWeapon::ActivateWeapon(p_a);
}

// FUNCTION: LEGORACERS2 0x48a260
void cWeaponShockwave::UseWeapon()
{
	m_State = tWeaponStateInUse;
	GetControl().SetRenderSleep(0);

	m_SubState = tShockwavePhaseStart;
	m_PhaseTimer = 0;
	m_ShockTimer = 0;
	m_ShockCount = 0;
	m_pChargeSound->StartSound();
}

// FUNCTION: LEGORACERS2 0x48a2b0
void cWeaponShockwave::DeactivateWeapon()
{
	GetControl().SetRenderSleep(1);

	cWeapon::DeactivateWeapon();
	m_Sparks.Shutdown();
}

// FUNCTION: LEGORACERS2 0x48a2f0
int cWeaponShockwave::UpdateObject(float p_time)
{
	SubFrame::Track(m_RingRadius, 6, 5.0f); // PLUS
	int r = cWeapon::UpdateObject(p_time);
	if (m_State >= tWeaponStateInUse) {
		Vector pos = m_pOwnerRacer->GetCurrentMobile()->pRenderObject->Pos;
		int i;

		switch (m_SubState) {
		case tShockwavePhaseStart:
			for (i = 0; i < 6; i++) {
				m_RingRadius[i] = (float) i * 10.0f + 80.0f;
				m_RingNoisePhase[i] = 0;
			}

			m_RingSpeed = 0.75f;
			m_Sparks.Initialise(p_time, m_ShockBuildTime);
			m_Sparks.Update(0.0f, m_ShockBuildTime);
			m_SubState = tShockwavePhaseBuild;
			break;
		case tShockwavePhaseBuild: {
			m_PhaseTimer = p_time + m_PhaseTimer;
			for (i = 0; i < 6; i++) {
				m_RingNoisePhase[i] += (i & 1) ? 1 : -1;
				if (m_ShockBuildTime * 0.7f > m_PhaseTimer) {
					m_RingRadius[i] = m_RingRadius[i] - m_RingSpeed;
					if (m_RingRadius[i] < 5.0f) {
						m_RingRadius[i] = m_RingRadius[i] + 60.0f;
					}
				} else if (m_RingRadius[i] > 5.0f) {
					m_RingRadius[i] = m_RingRadius[i] - m_RingSpeed;
				}
			}

			m_RingSpeed *= 1.01f;
			m_Sparks.Update(m_PhaseTimer, m_ShockBuildTime);
			if (m_PhaseTimer >= m_ShockBuildTime) {
				m_SubState = tShockwavePhaseFire;
				m_PhaseTimer = 0;
				gTheGameManager.pEffectsManager->m_pCameraShaker->StartGlobalShake(m_ShockFireTime, 10.0f, 0);
				cRenderObject* model = m_pOwnerRacer->GetCurrentMobile()->pRenderObject;
				// Explosion Manager.cpp types the 5th argument int (0x3c23d70a = 0.01f) and the last one int (a position).
				cBGRA orange(0xffff4000);
				cBGRA yellow(0xffffff00);
				Vector up;
				up.x = 0;
				up.y = 1.0f;
				up.z = 0;
				gTheGameManager.pEffectsManager->m_pExplosionManager->InitiateBlastRing(up, 2.5f, 15.0f, 3.0f, 0.01f, yellow, orange, &model->Pos);
				cBGRA spark(0xffffff00);
				gTheGameManager.pEffectsManager->m_pExplosionManager->InitiateScreenFlash(spark, &pos, 2.0f, 500.0f);
				m_Sparks.Shutdown();
				m_pFireSound->StartSound();
				break;
			}

			break;
		}
		case tShockwavePhaseFire: {
			for (i = 0; i < 6; i++) {
				m_RingNoisePhase[i] += (i & 1) ? 1 : -1;
				if (m_RingRadius[i] > 5.0f) {
					m_RingRadius[i] = m_RingRadius[i] - m_RingSpeed;
				}
			}

			m_RingSpeed *= 1.01f;
			if (m_ShockCount < m_TotalShocks) {
				if (m_ShockCount == 2) {
					m_pRumbleSound->StartSound();
				}

				m_ShockTimer = p_time + m_ShockTimer;
				if (m_ShockTimer >= m_NextShockTime) {
					ShockThemCars();
					m_ShockTimer = m_ShockTimer - m_NextShockTime;
				}
			}

			m_PhaseTimer = p_time + m_PhaseTimer;
			if (m_PhaseTimer >= m_ShockFireTime) {
				DeactivateWeapon();
				break;
			}

			break;
		}
		}

		return 1;
	}

	return r;
}

// FUNCTION: LEGORACERS2 0x48a650
void cWeaponShockwave::Render()
{
	if (m_State == tWeaponStateInUse && m_SubState != tShockwavePhaseStart) {
		Vector raw = m_pOwnerRacer->GetCurrentMobile()->pRenderObject->Pos;
		Vector top = raw;
		top.y = raw.y + 1.0f;

		for (int i = 0; i < 6; i++) {
			float scale = FMUL(FADD(FMUL(FMUL(m_RingRadius[i], 0.0125f), 0.5f), 0.5f), 30.0f);
			m_Ring.Render(m_RingRadius[i], scale, CalculateRingColour(m_RingRadius[i]), m_RingNoisePhase[i], top);
		}

		m_Sparks.Render(raw);
	}
}

// FUNCTION: LEGORACERS2 0x48a730
void cWeaponShockwave::ShockThemCars()
{
	int count = gpRaceData->NumberOfRacers;
	if (count > 0) {
		for (int i = 0; i < count; i++) {
			cLegoRacer* kart = gpRaceData->m_pRacer[i];
			if (kart != m_pOwnerRacer) {
				kart->HitRacerWithWeapon(m_Kind, 0.0f, 0);
			}
		}
	}

	m_ShockCount++;
}

// A colour value of the material description, built as a temporary and copied as one block.

// FUNCTION: LEGORACERS2 0x48a7a0
void cShockwaveRing::Initialise()
{
	cMaterialProps mat;
	mat.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	mat.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	mat.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	mat.m_Emissive = sColour(1.0f, 1.0f, 1.0f, 1.0f);
	mat.m_Power = 0.0f;
	mat.m_Transparency = 0.0f;
	mat.m_TransparencyType = tSaturativeColour;

	m_Count = 0;
	m_Material = gpRenderer->LoadMaterial(mat, 0);
	m_Tex = gpRenderer->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\shockwave\\shock0001.tga", tMapTypeBase, -1, 1, 1);
	m_pMesh = new cRenderGroup();
	m_pMesh->SetNumVertices(99);
	m_pMesh->SetNumPrims(0x80);
	m_pMesh->SetMaterial(m_Material);
	m_pMesh->SetEffectFlag(0x20);
	m_pMesh->GetTextureBlends()->Reset(1);
	m_pMesh->GetTextureBlends()->AddLayer(0, m_Tex, 0, 3);

	m_pMesh->SetVertices(cRenderer::Instance()->CreateVertexBuffer(9, 0x63, 1, 1));
	m_pMesh->SetIndices(cRenderer::Instance()->CreatePrimitiveBuffer(tTriangleListPrimitive, 0x180));
	FillRingVertexBuffer(m_pMesh->GetVertices(), 1.0f, 1.0f, 0, 0);
	if (m_pMesh->GetIndices()->Open(0, 0, 1) == 1) {
		int base = 0;
		unsigned short* out = m_pMesh->GetIndices()->m_pVertexIndices;
		for (int quad = 0x20; quad != 0; quad--) {
			for (int n = 2; n != 0; n--) {
				*out++ = base;
				*out++ = base + 1;
				*out++ = base + 3;
				*out++ = base + 1;
				*out++ = base + 4;
				*out++ = base + 3;
				base++;
			}

			base++;
		}

		m_pMesh->GetIndices()->Close(1, 1);
	}

	cRenderer::Instance()->FinaliseRenderGroup(*m_pMesh);
}

// FUNCTION: LEGORACERS2 0x48aa00
int cShockwaveRing::Update()
{
	m_Count = 0;
	return 1;
}

// Rotation from a vector part and w (0x48aa10 copies the vector temporary as a whole).

// FUNCTION: LEGORACERS2 0x48aa10
void cShockwaveRing::RenderDirectly(void* p_a)
{
	sShockRingEntry* entry = (sShockRingEntry*) p_a;
	cActiveLights lights;
	lights.LightMask = 0;
	m_Count = 0;
	FillRingVertexBuffer(m_pMesh->GetVertices(), entry->m_Radius, entry->m_Height, 1, entry->m_NoisePhase);
	float level = entry->m_HalfSize;
	gpRenderer->GetMaterial(m_Material)->m_Emissive = sColour(level, level, 0.0f, level);

	gpRenderer->SetWorldMatrix(&Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), &entry->m_Position);
	gpRenderer->SetupLights(&Vector(0.0f, 0.0f, 0.0f), 0.0f, 0, lights);
	gpRenderer->ProcessAndRenderGeometry(*m_pMesh);
}

// FUNCTION: LEGORACERS2 0x48ab40
void cShockwaveRing::Shutdown()
{
	cRenderGroup* mesh = m_pMesh;
	if (mesh) {
		mesh->~cRenderGroup();
		operator delete(mesh);
	}

	gpRenderer->UnloadTexture(m_Tex, 1);
	gpRenderer->UnloadMaterial(m_Material);
}

// Builds the ring's strip of 33 columns of 3 vertices, each column displaced by the noise table.
// FUNCTION: LEGORACERS2 0x48ab80
void cShockwaveRing::FillRingVertexBuffer(cVertexBuffer* p_vb, float p_radius, float p_height, int p_lockFlags, int p_angle)
{
	float half = p_height * 0.5f;
	p_height = half;
	float step = -((half + half) * 0.5f);
	p_angle &= 0xff;
	p_vb->SetDirectAccess(p_lockFlags);
	if (p_vb->Open(0, 0, 1, 0) == 1) {
		p_vb->SetVertex(0);
		cTextureUV uv;
		uv.U = 0.0f;
		for (int i = 0x21; i != 0; i--) {
			Vector pos;
			pos.x = SineLookup(p_angle) * p_radius;
			int j = p_angle + 0x40;
			if (j > 0xff) {
				j -= 0x100;
			}

			pos.z = SineLookup(j) * p_radius;
			uv.V = 0.0f;
			float y = p_height;
			for (int layer = 3; layer != 0; layer--) {
				pos.y = y;
				p_vb->SetVector(pos);
				p_vb->SetTextureCoord(0, uv);
				p_vb->SetNextVertex();
				y += step;
				uv.V += 0.5f;
			}

			uv.U += 0.25f;
			p_angle = (p_angle + 8) & 0xff;
		}

		p_vb->Close(1);
	}

	p_vb->SetDirectAccess(0);
}

// FUNCTION: LEGORACERS2 0x48ad00
void cShockwaveRing::Render(float p_radius, float p_height, float p_size, int p_angle, const Vector& p_pos)
{
	float size = p_size * 0.5f;
	sShockRingEntry* entry = &m_Entries[m_Count];
	if (size == 0.0f || m_Count >= 6) {
		return;
	}

	entry->m_Radius = p_radius;
	entry->m_HalfSize = size;
	entry->m_NoisePhase = p_angle;
	entry->m_Position = p_pos;
	entry->m_Height = p_height;
	int depth = gpRenderer->GetZOrder(&p_pos);
	gpRenderer->Caches[0]->Add(tEffectRenderer, entry, this, depth);
	m_Count++;
}

// FUNCTION: LEGORACERS2 0x48ada0
float cWeaponShockwave::CalculateRingColour(float p_dist)
{
	if (p_dist > 80.0f) {
		return 0.0f;
	}

	if (p_dist < 5.0f) {
		return 0.0f;
	}

	if (p_dist > 20.0f) {
		return 1.0f - (p_dist - 20.0f) * (1.0f / 60.0f); // PORT: times the reciprocal, as VC6 compiled the division
	}

	return 1.0f - (20.0f - p_dist) * (1.0f / 15.0f); // PORT: times the reciprocal, as VC6 compiled the division
}

// p_v *= p_s with the scale read through a reference (reloaded after every store).
static inline void ShockScale(Vector& p_v, const float& p_s)
{
	p_v.x *= p_s;
	p_v.y *= p_s;
	p_v.z *= p_s;
}

// FUNCTION: LEGORACERS2 0x48ae20
void cShockwaveParticles::Initialise(float p_a, float p_b)
{
	cTextureRect tex(m_Tex, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
	Shutdown();
	m_Count = 0;
	Vector v(0.0f, 0.0f, 0.0f);
	m_Position = v;
	v.Set(0.0f, 0.01f, 0.0f);
	m_Rotation = v;
	m_SpinRate = 0.005f;

	for (int i = 0; i < 0xfa; i++) {
		cParticle* node = gParticleManager.GetParticle();
		if (!node) {
			return;
		}

		float a = gRandom()->Scaled(g_pi + g_pi);
		float b = gRandom()->Scaled(g_pi + g_pi);
		float speed = gRandom()->Scaled(5.0f) + 1e+01f;
		v.x = FMUL(sinf(b), sinf(a)) * speed;
		v.y = -(cosf(b) * speed);
		v.z = FMUL(sinf(b), cosf(a)) * speed;
		*(Vector*) node->UserFloats = v;
		node->SetColour(0xffff8000);
		node->SetSize(0.25f, 0.25f);
		node->Transparency = tSaturativeColour;
		node->Texture = tex;

		Vector unit;
		unit = v;
		unit.Normalise();
		unit *= 3.0f;
		v -= unit;
		float k = 1.0f / (p_b / p_a);
		ShockScale(v, k);
		node->GetVelocity() = v;
		m_Nodes[m_Count] = node;
		m_Count++;
	}
}

// FUNCTION: LEGORACERS2 0x48b0d0
int cShockwaveParticles::Update(float p_time, float p_total)
{
	if (m_Count > 0) {
		cBGRA colors[4];
		colors[0] = cBGRA(0xffff3000);
		colors[1] = cBGRA(0xffff4000);
		colors[2] = cBGRA(0xffff5000);
		colors[3] = cBGRA(0xffff6000);

		float rise = p_total * 0.25f;
		float fall = p_total * 0.9f;
		float fade;
		if (p_time < rise) {
			fade = p_time / rise;
		} else if (p_time < fall) {
			fade = 1.0f;
		} else {
			fade = (p_total - p_time) / (p_total - fall);
		}

		for (int corner = 0; corner < 4; corner++) {
			colors[corner] *= fade;
		}

		m_Rotation.y = m_Rotation.y + m_SpinRate;
		m_SpinRate = m_SpinRate + 0.0025f;
		Matrix rot;
		rot.RotAnglesToMatrix(m_Rotation);
		Vector axisX;
		axisX.Set(rot.m[0][0], rot.m[1][0], rot.m[2][0]);
		Vector axisZ;
		axisZ.Set(rot.m[0][2], rot.m[1][2], rot.m[2][2]);

		cParticle** nodes = m_Nodes;
		for (int i = 0; i < m_Count; i++) {
			cParticle* node = nodes[i];
			Vector* rel = (Vector*) node->UserFloats;
			*rel -= node->GetVelocity();
			node->GetPosition().x = axisX.y * rel->y + (axisX.x * rel->x + rel->z * axisX.z);
			node->GetPosition().y = rel->y;
			node->GetPosition().z = axisZ.y * rel->y + (axisZ.x * rel->x + (axisZ.z * rel->z));
			nodes[i]->Colour = colors[i & 3];
		}

		m_PositionDelta = Vector(0.0f, 0.0f, 0.0f);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x48b2e0
void cShockwaveParticles::Render(Vector& p_pos)
{
	m_Position = p_pos;
	int z = gpRenderer->GetZOrder(&m_Position);
	cRenderer* view = gpRenderer;
	view->Caches[0]->Add(tEffectRenderer, 0, this, z);
}

// FUNCTION: LEGORACERS2 0x48b330
void cShockwaveParticles::RenderDirectly(void* p_a)
{
	Vector delta = m_Position;
	cParticle** node = m_Nodes;
	delta -= m_PositionDelta;
	// PLUS: the tick leaves the particles round the origin and each drawing moves them by the way since the last one; that sum is
	// wrong from a tick's third drawing on (over 60 frames a second), so here they go back after each.
	if (SubFrame::On()) {
		delta = m_Position;
	}
	if (m_Count > 0) {
		gpRenderer->SetRenderPipeline(tParticleRendering);
		gpRenderer->SetupParticleRendering(m_Tex, (*node)->Transparency, (*node)->GetXSize(), (*node)->GetMaxSize());
		for (int i = 0; i < m_Count; i++, node++) {
			Vector at = (*node)->Position; // PLUS
			(*node)->Position += delta;
			gpRenderer->RenderParticle(**node);
			if (SubFrame::On()) {
				(*node)->Position = at; // PLUS
			}
		}

		gpRenderer->SetRenderPipeline(tUndoParticleRendering);
	}

	m_PositionDelta = delta;
}

// FUNCTION: LEGORACERS2 0x48b440
void cShockwaveParticles::Shutdown()
{
	for (int i = 0; i < m_Count; i++) {
		gParticleManager.FreeParticle(m_Nodes[i]);
		m_Nodes[i] = 0;
	}

	m_Count = 0;
}
