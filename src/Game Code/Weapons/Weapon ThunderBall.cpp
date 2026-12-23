#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Weapons/Weapon ThunderBall.h"
#include "Engine/Objects/Object Flags.h"

#include "Engine/Core/maths.h"
#include "Engine/Render/Culling Planes.h"
#include "Engine/Input/Input Device.h"
#include "Engine/Core/Memory.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Input/Control Generic.h"
#include "Engine/Render/Camera.h"
#include "Engine/Core/Random.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Render/Texture UV.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Objects/Plus Brick Walker.h" // PLUS

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 6 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05;
};

// Unit 0x48e470 - 0x48fd30: the "TB" weapon (see Weapon ThunderBall.h). The 2 pi initialiser is
// 0x48e470/0x48e480; the globals below each have their own jmp thunk and initialiser. 0x48ef60 -
// 0x48efb0 are the atexit destructors of the statics in InitialiseObject, 0x48fd20 is the compiler's
// this-adjusting thunk for the destructor in the cMobilePhysics vtable.

// Shared constant (0x530b9c, 1/16): not annotated, defined in stubs.cpp.

// GLOBAL: LEGORACERS2 0x533e64
const float cWeaponThunderBall::m_ThunderBuildTime = 4.5f;
// GLOBAL: LEGORACERS2 0x533e68
const float cWeaponThunderBall::m_ThunderFireTime = 0.0f;
// GLOBAL: LEGORACERS2 0x533e6c
const int cWeaponThunderBall::m_XComplexity = 16;
// GLOBAL: LEGORACERS2 0x533e70
const int cWeaponThunderBall::m_YComplexity = 16;
// GLOBAL: LEGORACERS2 0x533e74
const int cWeaponThunderBall::m_NumIndices = m_XComplexity * m_YComplexity * 6;
// GLOBAL: LEGORACERS2 0x533e78
const int cWeaponThunderBall::m_NumTriangles = m_XComplexity * m_YComplexity * 2;
// GLOBAL: LEGORACERS2 0x533e7c
const int cWeaponThunderBall::m_NumVectors = (m_XComplexity + 1) * (m_YComplexity + 1);
// GLOBAL: LEGORACERS2 0x533e80
const float cWeaponThunderBall::m_GV_UDelta = 1.0f / (m_XComplexity + 1);
// GLOBAL: LEGORACERS2 0x533e84
const float cWeaponThunderBall::m_GV_VDelta = 1.0f / (m_YComplexity + 1);
// 0x533f40 (0.98f) and 0x533f44 (0.03125f) are pooled literals; 0x533f44 shared with Object Rendering.cpp (0x4aa8e0): written as a literal

// Angle steps of the sphere's grid (a sixteenth of a turn / half turn).
// GLOBAL: LEGORACERS2 0x576f20
const float cWeaponThunderBall::m_GV_Delta = (g_pi * 2.0f) * 0.0625f;
// GLOBAL: LEGORACERS2 0x576a48
const float cWeaponThunderBall::m_GV_DeltaY = g_pi * 0.0625f;

// FUNCTION: LEGORACERS2 0x48e4f0
cWeaponThunderBall::cWeaponThunderBall(sInitLegoWeapon* p_desc) : cWeapon(p_desc)
{
}

// SYNTHETIC: LEGORACERS2 0x48e530
// cWeaponThunderBall::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x48e550 (the scalar deleting destructor 0x48e530 is generated)
cWeaponThunderBall::~cWeaponThunderBall()
{
}

// Temporaries of the set-up (built in place, copied as blocks).


// FUNCTION: LEGORACERS2 0x48e570
void cWeaponThunderBall::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		cMaterialProps material;
		m_Kind = tWeaponThunderBall;
		m_pMesh = new cRenderGroup;

		m_Pos = *GetPosition();
		m_Quat = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
		m_Angle = Vector(0.0f, 0.0f, 0.0f);
		m_AngleSpeed = Vector(0.0f, 0.05f, 0.025f);

		m_Tex1 = gpRenderer->LoadTexture("game data\\common\\weapons\\common\\textures\\bubble.tga", tMapTypeBase, -1, 1, 1);
		m_Tex2 = gpRenderer->LoadTexture("game data\\common\\skybox\\default sky box.tga", tMapTypeReflect, m_Tex1, 1, 1);

		// The material description: the two colours, flag 2 at 0x48, the rest cleared.
		m_Color0 = sColour(0.75f, 0.75f, 0.75f, 0.0f);
		m_Color1 = sColour(1.0f, 1.0f, 1.0f, 0.0f);
		material.m_Diffuse = m_Color0;
		material.m_Ambient = m_Color1;
		material.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		material.m_Emissive = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		material.m_Power = 0.0f;
		material.m_Transparency = 0.0f; // PORT: unset in the original; zero draws as it does
		material.m_TransparencyType = tAdditiveColour;
		m_Material = gpRenderer->LoadMaterial(material, 0);

		m_pMesh->SetMaterial(m_Material);
		m_pMesh->SetNumPrims(m_NumTriangles);
		m_pMesh->SetNumVertices(m_NumVectors);
		m_pMesh->SetVertices(cRenderer::Instance()->CreateVertexBuffer(0xb, m_NumVectors, 1, 1));
		m_pMesh->SetIndices(cRenderer::Instance()->CreatePrimitiveBuffer(tTriangleListPrimitive, m_NumIndices));

		m_pMesh->GetTextureBlends()->Reset(1);
		m_pMesh->GetTextureBlends()->AddLayer(0, m_Tex1, 0, 3);
		m_pMesh->GetTextureBlends()->AddLayer(9, m_Tex2, 1, 0);
		m_pMesh->SetEffectFlag(0x20);

		GenerateVertices(cObject::Radius, tThunderBallMeshBuild);

		cPrimitiveBuffer* ib = m_pMesh->GetIndices();
		if (ib->Open(0, m_NumIndices, 1) == 1) {
			unsigned short* idx = (unsigned short*) cMemorySystem::GetMemorySys()->GetMemoryHigh(0xc00, "Temp indices");
			int n = 0;
			for (int y = 0; y < m_YComplexity; y++) {
				int base = y * (m_XComplexity + 1);
				for (int x = 0; x < m_XComplexity; x++) {
					int nextX = x + 1;
					idx[n++] = (short) (x + base);
					idx[n++] = (short) (nextX + base + (m_XComplexity + 1));
					idx[n++] = (short) (nextX + base);
					idx[n++] = (short) (x + base);
					idx[n++] = (short) (x + base + (m_XComplexity + 1));
					idx[n++] = (short) (nextX + base + (m_XComplexity + 1));
				}
			}
			ib->AddIndices(idx, 0x600);
			cMemorySystem::GetMemorySys()->FreeMemory(idx);
			ib->Close(1, 1);
		}
		cRenderer::Instance()->FinaliseRenderGroup(*m_pMesh);

		cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
		String24 fireName("Fire");
		String24 dropName("Drop");
		String24 chargeName("Charge");
		static sFileName SFXFile1("Game Data\\sounds\\weapons\\tbfire.vag");
		static sFileName SFXFile2("Game Data\\sounds\\weapons\\tbdrop.vag");
		static sFileName SFXFile3("Game Data\\sounds\\weapons\\loops\\tbcharge.vag");
		static sInitSoundEffect SFXFire(fireName, SFXFile1, GetName());
		static sInitSoundEffect SFXDrop(dropName, SFXFile2, GetName());
		static sInitSoundEffect SFXCrackle(chargeName, SFXFile3, GetName());
		sm->SfxAddSound(&SFXFire, this, 0);
		sm->SfxAddSound(&SFXDrop, this, 0);
		sm->SfxAddSound(&SFXCrackle, this, 0);
		m_pFire = sm->SfxGetSound(this, &fireName);
		m_pFire->SetVol(1.0f, 1.0f);
		m_pFire->SetPitch(1.0f);
		m_pFire->SetFlags(0x1c0);
		m_pFire->StopSound();
		m_pDrop = sm->SfxGetSound(this, &dropName);
		m_pDrop->SetVol(1.0f, 1.0f);
		m_pDrop->SetPitch(1.0f);
		m_pDrop->SetFlags(0x1c0);
		m_pDrop->StopSound();
		m_pCharge = sm->SfxGetSound(this, &chargeName);
		m_pCharge->SetVol(1.0f, 1.0f);
		m_pCharge->SetPitch(1.0f);
		m_pCharge->SetFlags(0x5c0);
		m_pCharge->StopSound();
	}
	GetControl().SetRenderSleep(1);
	GetControl().SetUpdateSleep(1);
	cWeapon::InitialiseObject();
	GetControl().SetAIData(tAIDataObstacle);
}

// FUNCTION: LEGORACERS2 0x48efc0
void cWeaponThunderBall::ShutDownObject()
{
	cWeapon::ShutDownObject();
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	sm->SfxRemoveSound(m_pFire);
	sm->SfxRemoveSound(m_pDrop);
	sm->SfxRemoveSound(m_pCharge);
	gpRenderer->UnloadMaterial(m_Material);
	gpRenderer->UnloadTexture(m_Tex2, 1);
	gpRenderer->UnloadTexture(m_Tex1, 1);
	cRenderGroup* mesh = m_pMesh;
	if (mesh) {
		delete mesh;
		m_pMesh = 0;
	}
}

// FUNCTION: LEGORACERS2 0x48f060
void cWeaponThunderBall::ActivateWeapon(cLegoRacer* p_a)
{
	cWeapon::ActivateWeapon(p_a);
	m_Radius = 2.0f;
	m_BlastColor0 = cBGRA(0x80, 0x80, 0xff, 0x80);
	m_BlastColor1 = cBGRA(0x10, 0x10, 0xff, 0x80);
	m_WavePhase = 0;
	m_State = tThunderBallStateReady;
}

// FUNCTION: LEGORACERS2 0x48f0d0
void cWeaponThunderBall::UseWeapon()
{
	cLegoWeapon::m_State = tWeaponStateInUse;
	GetControl().SetRenderSleep(0);
	int i = 0;
	if (0 < gpRaceData->NumberOfRacers) {
		int* p = &m_Hit[0];
		do {
			*p = 0;
			i++;
			p++;
		} while (i < gpRaceData->NumberOfRacers);
	}
	m_Time = 0.0f;
	m_State = tThunderBallStateCharging;
	m_Phase = tThunderBallPhaseCharging;
	m_pCharge->StartSound();
	Vector* pos = ((cGeneralMobile*) m_pOwnerRacer->GetCurrentMobile())->GetPosition();
	m_Pos = *pos;
	m_RadiusSpeed = 1.2f;
	m_Fade = 0.0f;
}

// FUNCTION: LEGORACERS2 0x48f190
void cWeaponThunderBall::DeactivateWeapon()
{
	GetControl().SetRenderSleep(1);
	cWeapon::DeactivateWeapon();
	m_State = tThunderBallStateReady;
}

// FUNCTION: LEGORACERS2 0x48f1d0
int cWeaponThunderBall::UpdateObject(float p_time)
{
	SubFrame::Track(&m_Angle.x, 3, 1.0f); // PLUS
	int r = cWeapon::UpdateObject(p_time);
	int hit = 0;
	// The two input bytes as one word, first byte high (orig: xor ebx; mov bh,[eax]; mov bl,[eax+1]).
	unsigned char* in = (unsigned char*) m_pOwnerRacer->GetControlData(0);
	unsigned short buttons = (unsigned short) (in[0] << 8 | in[1]);

	// The owner's input device, if it is a human player's and has force feedback.
	cInputDevice* dev;
	if (m_pOwnerRacer->GetRacerControl() != 1) {
		dev = 0;
	}
	else {
		cController* rec = gpControlInterface->GetController(m_pOwnerRacer, 0, 0, 1);
		if (!rec) {
			dev = 0;
		}
		else {
			cInputDevice* d = rec->GetRealDevice();
			if (!d) {
				dev = 0;
			}
			else {
				dev = d->IsAForceFeedbackDevice() ? d : 0;
			}
		}
	}

	if (m_Phase == tThunderBallPhaseCharging && !(buttons & 8)) {
		float time = m_Time;
		if (time >= 1.0f) {
			m_pDrop->StartSound();
			m_Phase = tThunderBallPhaseReleased;
		}
		else {
			m_Phase = tThunderBallPhaseWaiting;
		}
	}
	m_Time = p_time + m_Time;
	m_Angle += m_AngleSpeed;

	switch (m_State) {
	case tThunderBallStateBlast:
		((cTBEffects*) gTheGameManager.pEffectsManager->m_pExplosionManager)->InitiateBlastRing(m_Pos, 1.0f, 15.0f, 2.65f, 0.0f, m_BlastColor0, m_BlastColor1, 0);
		if (dev) {
			dev->ApplyJolt(1.0f);
		}
		m_pFire->StartSound();
		m_pCharge->StopSound();
		if (m_Phase == tThunderBallPhaseCharging) {
			m_pOwnerRacer->HitRacerWithWeapon(6, 255.0f, 0);
		}
		cLegoWeapon::m_State = tWeaponStateReleased;
		m_State = tThunderBallStateFading;
		// fall through
	case tThunderBallStateFading:
		GenerateVertices(m_Radius, tThunderBallMeshSmooth);
		m_Radius = m_Radius + m_RadiusSpeed;
		m_RadiusSpeed *= 0.98f;
		if (m_Radius > 50.0f) {
			DeactivateWeapon();
		}
		m_Fade = 1.0f - m_Radius * (1.0f / 50.0f); // PORT: times the reciprocal, as VC6 compiled the division
		RadiusCollisionCheck(m_State, FloatToInt(m_Fade * 255.0f));
		return r;
	case tThunderBallStateCharging: {
		Vector vel;
		if (m_Phase != tThunderBallPhaseReleased) {
			// The cMobilePhysics part at +0x58 (no null check in the original).
			cGeneralMobile* car = (cGeneralMobile*) m_pOwnerRacer->GetCurrentMobile();
			vel = car->GetVel();
			m_Pos = *car->GetPosition();
			SetPosition(m_Pos);
			SetVelocity(vel);
			float v = (m_Time * 0.5f) / m_ThunderBuildTime;
			if (dev) {
				dev->ApplyConstantForce(0, v < 0.2f ? 0.2f : v);
			}
		}
		else {
			if (dev) {
				dev->RemoveConstantForce();
			}
			SetPosition(m_Pos);
			vel.x = 0.0f;
			vel.y = 0.0f;
			vel.z = 0.0f;
			SetVelocity(vel);
			hit = RadiusCollisionCheck(m_State, FloatToInt(m_Fade * 255.0f));
		}
		cSoundVoice* charge = m_pCharge;
		if (m_Time < 2.0f) {
			float f = m_Time * 0.25f + 0.5f;
			charge->SetVol(f, f);
		}
		else {
			charge->SetVol(1.0f, 1.0f);
		}
		cSoundVoice* charge2 = m_pCharge;
		if (m_Time < 4.0f) {
			charge2->SetPitch(m_Time * 0.125f + 0.5f);
			float t = m_Time * 0.125f;
			m_pFire->SetPitch(t + 0.5f);
		}
		else {
			charge2->SetPitch(1.0f);
			m_pFire->SetPitch(1.0f);
		}
		GenerateVertices(m_Radius, tThunderBallMeshWobble);
		if (m_Fade < 1.0f) {
			m_Fade = 1.0f / ((float) (int) cAtomPhysics::PhysicsFPS + (float) (int) cAtomPhysics::PhysicsFPS) + m_Fade;
		}
		if (m_Fade > 1.0f) {
			m_Fade = 1.0f;
		}
		m_Radius = m_Radius + 0.005f;
		if (m_Time >= m_ThunderBuildTime || hit) {
			if (dev) {
				dev->RemoveConstantForce();
			}
			m_State = tThunderBallStateBlast;
			m_Time = cWeaponThunderBall::m_ThunderBuildTime;
		}
		return r;
	}
	}
	return r;
}

// FUNCTION: LEGORACERS2 0x48f710
int cWeaponThunderBall::RadiusCollisionCheck(int p_state, int p_value)
{
	int result = 0;
	int count = gpRaceData->NumberOfRacers;
	for (int i = 0; i < count; i++) {
		cLegoRacer* other = (cLegoRacer*) gpRaceData->m_pRacer[i];
		if (other && other != (cLegoRacer*) m_pOwnerRacer) {
			Vector d = m_Pos;
			d -= *((cGeneralMobile*) other->GetCurrentMobile())->GetPosition();
			float len = sqrtf(d.GetLengthSquared());
			if (!(len > m_Radius) && m_Hit[i] == 0) {
				PlusBrickWalker::HitAt(m_Pos); // PLUS
				float amount = (float) p_value;
				m_Hit[i] = 1;
				if (p_state < 3) {
					other->HitRacerWithWeapon(6, amount + amount, 0);
				} else {
					other->HitRacerWithWeapon(6, amount, 0);
				}
				result = 1;
			}
		}
	}
	return result;
}

// A colour scaled by the fade: the original copies the colour into a temporary, scales it in
// place and copies it out as a block.
// FUNCTION: LEGORACERS2 0x48f850
void cWeaponThunderBall::GenerateVertices(float p_radius, int p_mode)
{
	int i;
	cVertexBuffer* vb = m_pMesh->pVertexBuffer;
	m_pParams = (float*) gpRenderer->GetMaterial(m_Material);
	sColour c = m_Color0;
	c *= m_Fade;
	((sColour*) m_pParams)[0] = c;
	c = m_Color1;
	c *= m_Fade;
	((sColour*) m_pParams)[1] = c;

	if (vb->Open(0, m_NumVectors, 1, 0) != 1) {
		return;
	}
	vb->SetVertex(0);
	if (p_mode == tThunderBallMeshBuild) {
		// A unit sphere of 17 x 17 vertices, with the normals and the texture coordinates.
		float v = 0.0f;
		i = 0;
		do {
			float u = 0.0f;
			float ring = sinf((float) i * m_GV_DeltaY) * p_radius;
			float fi = (float) i;
			int j = 0;
			do {
				Vector pos;
				pos.x = sinf((float) j * m_GV_Delta) * ring;
				pos.y = -(cosf(m_GV_DeltaY * fi) * p_radius);
				pos.z = -(cosf((float) j * m_GV_Delta) * ring);
				vb->SetVector(pos);
				pos.Normalise();
				vb->SetNormal(pos);
				cTextureUV uv;
				uv.U = u;
				uv.V = v;
				vb->SetTextureCoord(0, uv);
				vb->SetNextVertex();
				u = m_GV_UDelta + u;
				j++;
			} while (j <= m_XComplexity);
			v = m_GV_VDelta + v;
			i++;
		} while (i <= m_YComplexity);
	} else {
		// Wobble: every vertex is moved along its normal by an amount from a table of 8 steps
		// rotated by the wave phase.
		float shrink = p_radius * 0.0625f;
		float step = shrink * 0.03125f;
		int phase = m_WavePhase;
		i = 0;
		do {
			int pos0;
			int first;
			phase &= 0xf;
			if (i == 0x10) {
				pos0 = m_WavePhase;
			} else {
				pos0 = phase;
				first = 0;
			}
			if (i == 0x10 || i == 0) {
				first = 1;
			}
			int col = 0;
			do {
				int k;
				if (col == 0x10 || first) {
					k = pos0;
				} else {
					k = phase;
				}
				if (k >= 8) {
					k = 0x10 - k;
				}
				Vector* normal = vb->GetNormal();
				Vector pos = *normal;
				float scale;
				if (p_mode == tThunderBallMeshSmooth) {
					scale = p_radius;
				} else {
					scale = (float) k * step + (p_radius - shrink);
				}
				pos.x = pos.x * scale;
				pos.y = pos.y * scale;
				pos.z = pos.z * scale;
				vb->SetVector(pos);
				vb->SetNextVertex();
				phase++;
				phase &= 0xf;
				col++;
			} while (col <= m_XComplexity);
			phase += cRandom::GetRandomWrapper()->m_Int1.Next() & 7;
			i++;
		} while (i <= m_YComplexity);
		m_WavePhase++;
		if (m_WavePhase > 0x10) {
			m_WavePhase = 0;
		}
	}
	vb->Close(1);
}

// FUNCTION: LEGORACERS2 0x48fbf0
void cWeaponThunderBall::Render()
{
	if (gpCurrentCamera->TransCullingPlanes.IsSphereInside(&m_Pos, m_Radius)) {
		int n = gpRenderer->GetZOrder(&m_Pos) - 10;
		if (n < 0) {
			n = 0;
		}
		gpRenderer->Caches[0]->Add(tGenericObject, 0, this, n);
	}
}

// FUNCTION: LEGORACERS2 0x48fc80
void cWeaponThunderBall::RenderDirectly(void* p_a)
{
	Matrix rot;
	rot.RotAnglesToMatrix(m_Angle);
	Vector pos;
	if (m_Phase == tThunderBallPhaseReleased || m_State >= tThunderBallStateBlast) {
		pos = m_Pos;
	} else {
		pos = m_pOwnerRacer->GetCurrentMobile()->pRenderObject->Pos;
	}
	cRenderer::Instance()->SetWorldMatrix(&rot, &pos);
	cRenderer::Instance()->ProcessAndRenderGeometry(*m_pMesh);
}
