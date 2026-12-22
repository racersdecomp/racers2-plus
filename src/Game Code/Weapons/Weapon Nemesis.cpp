#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Weapons/Weapon Nemesis.h"

#include "Game Code/Game Objects/cFlare.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Collision/scInterface Implementation.h"

#include <math.h>
#include "Engine/Render/Sub Frame.h" // PLUS

// Unit 0x486aa0 - 0x4888a0: the tornado weapon. 0x486aa0 is the maths.h 2 pi initialiser (its jmp
// thunk is the last function of the previous unit). 0x486ab0 - 0x486b00 are the Game Statics.h
// initialisers (a name and two divisions), 0x486b30/0x486b40 and 0x486b60/0x486b70 are this unit's
// own initialisers below. 0x4875d0 - 0x487680 and 0x488860 - 0x488880 are the atexit destructors
// of the static sound descriptions / point tables of the functions below; 0x488890 is the
// compiler's this-adjusting thunk for slot 12 of the cMobilePhysics vtable (to 0x487e20).

// UNIT-COUNT-PAD: 97 static members; match-only. They only advance the unit's $S counter (rule D35), so that the guards
// of InitialiseObject 0x486c60 and Render 0x4882e0 sort into their original .bss places ($S84/93/98 -> $S182/191/196;
// cPS2SoundInterface::FirstTime gives one of the 98). The real declarations are unknown (tools/header_pads.tsv).
#define TORNADO_COUNT_PAD7(p) static int p##0, p##1, p##2, p##3, p##4, p##5, p##6
struct sTornadoCountPad {
	TORNADO_COUNT_PAD7(a); TORNADO_COUNT_PAD7(b); TORNADO_COUNT_PAD7(c); TORNADO_COUNT_PAD7(d); TORNADO_COUNT_PAD7(e);
	TORNADO_COUNT_PAD7(f); TORNADO_COUNT_PAD7(g); TORNADO_COUNT_PAD7(h); TORNADO_COUNT_PAD7(i); TORNADO_COUNT_PAD7(j);
	TORNADO_COUNT_PAD7(k); TORNADO_COUNT_PAD7(l); TORNADO_COUNT_PAD7(m); static int n0, n1, n2, n3, n4, n5;
};
#undef TORNADO_COUNT_PAD7

#include "Game Code/Game Objects/Game Statics.h"

#include "Engine/Objects/Object Flags.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Game Code/Effects/Car Smoke.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/AI/Berg AI.h"

// GLOBAL: LEGORACERS2 0x533830
const float cWeaponNemesis::m_EffectRadius = 30.0f;
// GLOBAL: LEGORACERS2 0x533834
const float cWeaponNemesis::m_GrowTime = 2.0f;
// GLOBAL: LEGORACERS2 0x533838
const float cWeaponNemesis::m_ReleaseTime = 6.0f;
// GLOBAL: LEGORACERS2 0x53383c
const float cWeaponNemesis::m_FadeTime = 3.0f;
// GLOBAL: LEGORACERS2 0x533840
const float cWeaponNemesis::m_WhorlMaxSizeAttached = 1.3f;
// GLOBAL: LEGORACERS2 0x533844
const float cWeaponNemesis::m_WhorlMaxSize = 0.4f;


// GLOBAL: LEGORACERS2 0x5753f8
float cWeaponNemesis::m_OneOverEffectRadius = 1.0f / cWeaponNemesis::m_EffectRadius;

// GLOBAL: LEGORACERS2 0x575260
float cWeaponNemesis::m_WhorlCircleAngle = (g_pi + g_pi) * 0.0625f;


// The force structure of kart slot 0x80: a kind, a magnitude and a direction.
struct sTorForce {
	int m_kind;    // 0x00
	float m_mag;   // 0x04
	Vector m_dir;  // 0x08
};

// FUNCTION: LEGORACERS2 0x486b90
cWeaponNemesis::cWeaponNemesis(sInitLegoWeapon* p_desc) : cWeapon(p_desc)
{
	m_Kind = tWeaponTornado;
}

// FUNCTION: LEGORACERS2 0x486c60
void cWeaponNemesis::InitialiseObject()
{
	int i;
	if (!(GetControl().GetMemAlloced())) {
		char funnel[] = "game data\\common\\effects\\common\\textures\\tornado\\test01.tga";
		for (i = 0; i < 16; i++) {
			funnel[53] = (char) ((i + 1) / 10) + '0';
			funnel[54] = (char) ((i + 1) % 10) + '0';
			m_WhorlTextures[i] = gpRenderer->LoadTexture(funnel, tMapTypeBase, -1, 1, 1);
		}
		char whisp[] = "game data\\common\\effects\\common\\textures\\tornado\\whisp01.tga";
		for (i = 0; i < 6; i++) {
			whisp[54] = (char) ((i + 1) / 10) + '0';
			whisp[55] = (char) ((i + 1) % 10) + '0';
			m_WhispTextures[i] = gpRenderer->LoadTexture(whisp, tMapTypeBase, -1, 1, 1);
		}
		cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
		static String24 SFXName1("Grow");
		static String24 SFXName2("Loop");
		static String24 SFXName3("Fade");
		static String24 SFXName4("Drop");
		static sFileName SFXFile1("Game Data\\sounds\\weapons\\ncharge.vag");
		static sFileName SFXFile2("Game Data\\sounds\\common\\looped\\cavewind.vag");
		static sFileName SFXFile3("Game Data\\sounds\\weapons\\ndissap.vag");
		static sFileName SFXFile4("Game Data\\sounds\\weapons\\ndrop.vag");
		static sInitSoundEffect SFXGrow(SFXName1, SFXFile1, GetName());
		static sInitSoundEffect SFXLoop(SFXName2, SFXFile2, GetName());
		static sInitSoundEffect SFXFade(SFXName3, SFXFile3, GetName());
		static sInitSoundEffect SFXDrop(SFXName4, SFXFile4, GetName());
		sm->SfxAddSound(&SFXGrow, this, 0);
		sm->SfxAddSound(&SFXLoop, this, 0);
		sm->SfxAddSound(&SFXFade, this, 0);
		sm->SfxAddSound(&SFXDrop, this, 0);
		m_pGrowSound = sm->SfxGetSound(this, &SFXName1);
		m_pLoopSound = sm->SfxGetSound(this, &SFXName2);
		m_pFadeSound = sm->SfxGetSound(this, &SFXName3);
		m_pDropSound = sm->SfxGetSound(this, &SFXName4);
		m_pGrowSound->SetVol(1.0f, 1.0f);
		m_pGrowSound->SetPitch(1.0f);
		m_pGrowSound->SetFlags(0x1c0);
		m_pGrowSound->StopSound();
		m_pLoopSound->SetVol(1.0f, 1.0f);
		m_pLoopSound->SetPitch(1.0f);
		m_pLoopSound->SetFlags(0x5c0);
		m_pLoopSound->StopSound();
		m_pFadeSound->SetVol(1.0f, 1.0f);
		m_pFadeSound->SetPitch(1.0f);
		m_pFadeSound->SetFlags(0x1c0);
		m_pFadeSound->StopSound();
		m_pDropSound->SetVol(1.0f, 1.0f);
		m_pDropSound->SetPitch(1.0f);
		m_pDropSound->SetFlags(0x1c0);
		m_pDropSound->StopSound();
	}
	cWeapon::InitialiseObject();
	GetControl().SetRenderSleep(1);
	GetControl().SetUpdateSleep(1);
	GetControl().SetPhysicsSleep(1);
	cBGRA funnelCol(0xff, 0x90, 0x30, 0xff);
	unsigned char zero = (unsigned char) FloatToInt(0.0f);
	cBGRA clear;
	clear.Alpha = zero;
	clear.Blue = zero;
	clear.Green = zero;
	clear.Red = zero;
	int j;
	for (i = 0; i < 7; i++) {
		for (j = 0; j < 16; j++) {
			sTornadoQuad* q = &m_WhorlQuads[i * 16 + j];
			q->SetTextureRect(cTextureRect(m_WhorlTextures[0], cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f)));
			q->m_Blend = 2;
			q->SetColour(funnelCol);
		}
	}
	for (i = 0; i < 16; i++) {
		sTornadoQuad* last = &m_WhorlQuads[96 + i];
		last->m_V[2].m_Col = clear;
		last->m_V[3].m_Col = clear;
	}
	cBGRA whispCol(0x70, 0x70, 0xff, 0xff);
	sTornadoQuad* row = m_WhispQuads;
	for (i = 0; i < 7; i++) {
		sTornadoQuad* w = row;
		for (j = 0; j < 6; j++, w++) {
			w->SetTextureRect(cTextureRect(m_WhispTextures[j], cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f)));
			w->m_Blend = 2;
			w->SetColour(whispCol);
			if (j == 0) {
				w->m_V[0].m_Col = clear;
				w->m_V[2].m_Col = clear;
			}
			else if (j == 5) {
				w->m_V[1].m_Col = clear;
				w->m_V[3].m_Col = clear;
			}
		}
		row += 6;
	}
	GetControl().SetAIData(tAIDataWeapon);
}

// FUNCTION: LEGORACERS2 0x487690
void cWeaponNemesis::ShutDownObject()
{
	cWeapon::ShutDownObject();
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	sm->SfxRemoveSound(m_pGrowSound);
	sm->SfxRemoveSound(m_pLoopSound);
	sm->SfxRemoveSound(m_pFadeSound);
	sm->SfxRemoveSound(m_pDropSound);
	for (int i = 5; i >= 0; i--) {
		gpRenderer->UnloadTexture(m_WhispTextures[i], 1);
	}
	for (int j = 15; j >= 0; j--) {
		gpRenderer->UnloadTexture(m_WhorlTextures[j], 1);
	}
}

// FUNCTION: LEGORACERS2 0x48e020 FOLDED
void cWeaponNemesis::ActivateWeapon(cLegoRacer* p_a)
{
	cWeapon::ActivateWeapon(p_a);
}

// FUNCTION: LEGORACERS2 0x487730
void cWeaponNemesis::UseWeapon()
{
	m_State = tWeaponStateInUse;
	GetControl().SetRenderSleep(0);
	GetControl().SetPhysicsSleep(0);
	m_SubState = tTornadoLaunch;
	m_PhaseTime = 0.0f;
	m_Centre = *m_pOwnerRacer->GetPosition();
	m_WhorlSize = 0.0f;
	m_SwayAngle = 0.0f;
	m_RingAngle = 0.0f;
	m_Centre.y = m_Centre.y + 2.0f;
	m_BobAngle = 0.0f;
	m_FrameTime = 0.0f;
	m_Frame = 0;
	m_WhorlSizeRate = cWeaponNemesis::m_WhorlMaxSize / m_GrowTime;
	float* w = &m_WhispAngles[6];
	int n = 7;
	do {
		cRandom* rnd = cRandom::GetRandomWrapper();
		float scale = g_pi + g_pi;
		if (rnd->m_CriticalEnabled == 0) {
			scale = 0.0f;
		}
		else {
			cRandqfloat* gen = &rnd->m_Float0;
			scale = (gen->Next01()) * scale;
		}
		*w = scale;
		w--;
		n--;
	} while (n != 0);
	m_AttachFlags = 1;
	m_pGrowSound->StartSound();
	m_pLoopSound->StartSound();
}

// FUNCTION: LEGORACERS2 0x487860
void cWeaponNemesis::DeactivateWeapon()
{
	GetControl().SetRenderSleep(1);
	GetControl().SetPhysicsSleep(1);
	cWeapon::DeactivateWeapon();
	m_pLoopSound->StopSound();
}

// FUNCTION: LEGORACERS2 0x4878b0
int cWeaponNemesis::UpdateObject(float p_time)
{
	SubFrame::Track(&m_WhorlSize, 1); // PLUS
	SubFrame::Track(&m_SwayAngle, 1, 1.0f); // PLUS
	SubFrame::Track(&m_RingAngle, 1, 1.0f); // PLUS
	SubFrame::Track(&m_BobAngle, 1, 1.0f); // PLUS
	SubFrame::Track(m_WhispAngles, 7, 1.0f); // PLUS
	int result = cWeapon::UpdateObject(p_time);
	if (m_State >= tWeaponStateInUse) {
		m_RingAngle = p_time + p_time + m_RingAngle;
		m_SwayAngle = p_time + m_SwayAngle;
		m_BobAngle = p_time * 2.6f + m_BobAngle;
		m_FrameTime = p_time * 15.0f + m_FrameTime;
		if (m_FrameTime > 1.0f) {
			m_FrameTime = m_FrameTime - 1.0f;
			m_Frame++;
			if (m_Frame > 15) {
				m_Frame = 0;
			}
		}
		if (m_AttachFlags & 1) {
			cGeneralMobile* kart = (cGeneralMobile*) m_pOwnerRacer->GetCurrentMobile();
			Vector base = *kart->GetPosition();
			Vector off;
			off.Set(0.0f, 0.0f, -3.0f);
			Matrix mat;
			mat = *m_pOwnerRacer->GetOrientation();
			off *= mat;
			base += off;
			m_Centre = base;
		}
		int n = 6;
		float* w = &m_WhispAngles[6];
		do {
			int v = n + 6;
			n--;
			*w = (float) v * p_time * 1.1f + *w;
			w--;
		} while (n >= 0);
		switch (m_SubState) {
		case tTornadoLoop:
			m_PhaseTime = p_time + m_PhaseTime;
			if (m_PhaseTime > m_ReleaseTime) {
				sTorForce force;
				force.m_kind = 1;
				force.m_mag = 15.0f;
				force.m_dir = Vector(0.0f, 0.0f, 0.0f);
				m_pOwnerRacer->HitRacerWithWeapon(m_Kind, 0, &force);
				m_SubState = tTornadoFade;
				m_PhaseTime = 0.0f;
				m_WhorlSizeRate = m_WhorlSize / m_FadeTime;
			}
			if (!(m_pOwnerRacer->GetControlData(0)->m_Buttons[1] & 8)) {
				m_SubState = tTornadoDrop;
				m_AttachFlags &= ~1;
				m_pDropSound->StartSound();
			}
			break;
		case tTornadoDrop:
			m_PhaseTime = p_time + m_PhaseTime;
			if (m_WhorlSize < cWeaponNemesis::m_WhorlMaxSizeAttached) {
				m_WhorlSize = p_time * m_WhorlSizeRate + m_WhorlSize;
				if (m_WhorlSize > cWeaponNemesis::m_WhorlMaxSizeAttached) {
					m_WhorlSize = cWeaponNemesis::m_WhorlMaxSizeAttached;
				}
			}
			if (m_PhaseTime > m_ReleaseTime) {
				m_SubState = tTornadoFade;
				m_PhaseTime = 0.0f;
				m_WhorlSizeRate = m_WhorlSize / m_FadeTime;
			}
			break;
		case tTornadoFade:
			if (m_PhaseTime == 0.0f) {
				m_pFadeSound->StartSound();
			}
			m_PhaseTime = p_time + m_PhaseTime;
			m_WhorlSize = m_WhorlSize - p_time * m_WhorlSizeRate;
			if (m_PhaseTime > m_FadeTime) {
				DeactivateWeapon();
			}
			break;
		default:
			m_SubState = tTornadoGrow;
		case tTornadoGrow:
			m_PhaseTime = p_time + m_PhaseTime;
			m_WhorlSize = p_time * m_WhorlSizeRate + m_WhorlSize;
			if (m_PhaseTime > m_GrowTime) {
				m_SubState = tTornadoLoop;
				m_PhaseTime = 0.0f;
			}
		}
		float ratio = m_WhorlSize / cWeaponNemesis::m_WhorlMaxSizeAttached;
		p_time = (ratio + 1.0f) * 0.5f;
		m_pLoopSound->SetPitch(ratio * 1.5f + 0.5f);
		m_pLoopSound->SetVol(p_time, p_time);
		Vector pos = m_Centre;
		float s = m_WhorlSize * 0.5f;
		pos.x = cRandom::GetRandomWrapper()->GetCriticalRandRange(-s, s) + pos.x;
		cRandom* rnd = cRandom::GetRandomWrapper();
		pos.y = rnd->GetCriticalRandRange(0.0f, m_WhorlSize * 1.5f) + pos.y;
		pos.z = cRandom::GetRandomWrapper()->GetCriticalRandRange(-s, s) + pos.z;
		gTheGameManager.pEffectsManager->m_pFXCarSmoke->MakeSmokeMask(pos, m_WhorlSize * 1.5f, 0xffff9030);
		SetPosition(m_Centre);
		return 1;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x487e20
int cWeaponNemesis::PreparePhysics()
{
	// Unbraced, like the early returns in Render: the block number is part of pPhysObs's .bss key (STATIC-BLOCK-NUMBER).
	if (m_State < tWeaponStateInUse)
		return StandardPreparePhysics();
	// The collision query's result buffer (PS2 pPhysObs, a local static): the first entry is the capacity, the
	// results replace it.
	static cAtomPhysics* pPhysObs[0x80];
	float range = cWeaponNemesis::m_EffectRadius;
	*(int*) pPhysObs = 0x80;
	float range2 = range * range;
	int i;
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		sTorForce force;
		cLegoRacer* racer = (cLegoRacer*) gpRaceData->m_pRacer[i];
		if (racer != (cLegoRacer*) m_pOwnerRacer) {
			cGeneralMobile* kart = (cGeneralMobile*) racer->GetCurrentMobile();
			Vector d = *kart->GetPosition();
			d -= m_Centre;
			float dist2 = d.DotXYZ(d); // PORT: grouped as the original
			if (dist2 <= range2) {
				float& stun = racer->m_GripLoss; // UNSURE-REF: reference local reproduces original order; author intent unverified
				stun = stun + 0.05f;
				if (stun > 1.0f) {
					stun = 1.0f;
				}
				float mag = (cWeaponNemesis::m_EffectRadius - sqrtf(dist2)) * cWeaponNemesis::m_OneOverEffectRadius;
				float tx = d.z;
				d.y = 0.0f;
				d.z = -d.x;
				d.x = tx;
				d.Normalise();
				force.m_kind = 0;
				force.m_mag = mag * 0.8f;
				force.m_dir.x = d.x;
				force.m_dir.y = d.y;
				force.m_dir.z = d.z;
				racer->HitRacerWithWeapon(m_Kind, 0, &force);
			}
		}
	}
	Vector* centre = &m_Centre;
	int count = pCollisionSystem->GetClosestMobiles(*centre, cWeaponNemesis::m_EffectRadius, pPhysObs);
	cAtomPhysics** entry = pPhysObs;
	if (count > 0) {
		int left = count;
		do {
			cAtomPhysics* item = *entry;
			Vector p = *item->GetPosition();
			p -= *centre;
			float distSq = p.GetLengthSquared();
			if (distSq <= range2) {
				cGeneralMobile* other = (cGeneralMobile*) item->pOwner;
				int type = other->GetPhysicsGroup();
				if ((type < 0x400 || (type & 0x7f) == 2) && type != tPhysicsGroupWheel) {
					other = (cGeneralMobile*) item->pOwner;
					Vector v = *other->GetPosition();
					v -= *centre;
					float len = v.GetLength();
					float f = (cWeaponNemesis::m_EffectRadius - len) * cWeaponNemesis::m_OneOverEffectRadius;
					float t = f + f;
					f = f - 0.3f;
					if (f < 0.0f) {
						f = 0.0f;
					}
					if (t > 1.0f) {
						if (t > 1.5f) {
							t = 1.0f - (t - 1.0f);
						}
						else {
							t = 1.0f;
						}
					}
					if (t < 0.0f) {
						t = 0.0f;
					}
					v.y = 0.0f;
					v /= len;
					v /= cMobilePhysics::DeltaTime;
					Vector w = v;
					v *= t;
					v *= -10.0f;
					float wz = w.z;
					w.z = -w.x;
					w.x = wz;
					w *= f;
					w *= 2.0f;
					v += w;
					cObject* body = other->pOwner;
					if (body->GetControl().EditorSleepAll | body->GetControl().GetPhysicsSleep()) {
						other->pOwner->GetControl().SetPhysicsSleep(0);
					}
					v *= 0.2f;
					float y = Mass;
					v.y = -(y * cMobilePhysics::AccelDueToGravity);
					other->GetForce() += v;
				}
			}
			entry++;
			left--;
		} while (left != 0);
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4882e0
void cWeaponNemesis::Render()
{
	// Two unbraced early returns: they set the block number in the funnel statics' .bss keys (STATIC-BLOCK-NUMBER).
	if (m_State != tWeaponStateInUse)
		return;
	if (m_SubState == tTornadoLaunch)
		return;
	Vector pos;
	if (m_AttachFlags & 1) {
		cGeneralMobile* kart = (cGeneralMobile*) m_pOwnerRacer->GetCurrentMobile();
		Vector base = kart->pRenderObject->Pos;
		Vector off;
		off.Set(0.0f, 0.0f, -3.0f);
		Matrix mat;
		const Quaternion& rot = *m_pOwnerRacer->GetOrientation();
		mat = rot;
		off *= mat;
		base += off;
		pos = base;
	}
	else {
		pos = *GetPosition();
	}
	// Point tables of the funnel (the empty atexit stubs 0x488860 - 0x488880: STATIC-ATEXIT).
	static Vector WhorlCentreLevels[8];
	static Vector WhorlPoints[8][16];
	static Vector CirclePoints[7][14];
	float ratio = m_WhorlSize / cWeaponNemesis::m_WhorlMaxSize;
	if (ratio > 1.0f) {
		ratio = 1.0f;
	}
	int k;
	int j;
	for (j = 0; j < 8; j++) {
		float kf = (float) j;
		float scale = (float) (j + 1) * ratio * 0.2f;
		float ang = kf * 0.6f + m_SwayAngle;
		WhorlCentreLevels[j].x = cosf(ang) * scale;
		WhorlCentreLevels[j].z = sinf(ang) * scale;
		WhorlCentreLevels[j].y = kf * m_WhorlSize * 0.8f;
		WhorlCentreLevels[j] += pos;
	}
	float size = m_WhorlSize;
	for (k = 0; k < 8; k++) {
		Vector* c = &WhorlCentreLevels[k];
		float* whisp = &m_WhispAngles[k];
		float radius = size * 0.3f;
		size = size * 1.5f;
		float a1 = m_RingAngle;
		float a2 = m_BobAngle;
		Vector* w = WhorlPoints[k];
		for (j = 0; j < 16; j++, w++) {
			w->x = cosf(a1) * radius + c->x;
			w->y = cosf(a2) * radius * 0.1f + c->y;
			w->z = sinf(a1) * radius + c->z;
			a1 = cWeaponNemesis::m_WhorlCircleAngle + a1;
			a2 = a2 + cWeaponNemesis::m_WhorlCircleAngle;
		}
		if (k != 7) {
			float rad = radius * 1.1f + 0.2f;
			Vector* v = CirclePoints[k];
			float b1 = *whisp;
			float b2 = m_BobAngle;
			float lift = rad * 0.2f;
			float step = g_pi * 0.0055555557f;
			step = step * 15.0f;
			for (j = 0; j < 7; j++) {
				v->x = cosf(b1) * rad * 1.1f + c->x;
				v->y = cosf(b2) * rad * 0.1f + c->y;
				v->z = sinf(b1) * rad * 1.1f + c->z;
				v++;
				*v = v[-1];
				v->y += lift;
				v++;
				b1 = step + b1;
				b2 = step + b2;
			}
		}
	}
	for (k = 0; k < 7; k++) {
		sTornadoQuad* quad = &m_WhorlQuads[k * 16];
		for (j = 0; j < 16; j++, quad++) {
			int next = j + 1;
			if (next >= 16) {
				next = 0;
			}
			quad->m_V[0].m_Pos = WhorlPoints[k][j];
			quad->m_V[2].m_Pos = WhorlPoints[k + 1][j];
			quad->m_V[1].m_Pos = WhorlPoints[k][next];
			quad->m_V[3].m_Pos = WhorlPoints[k + 1][next];
			quad->m_Texture = m_WhorlTextures[(m_Frame + j) % 16];
			cRenderer* view = cRenderer::Instance();
			view->Caches[0]->Add(tPolygon, 0, quad, 100);
		}
	}
	for (k = 0; k < 7; k++) {
		Vector* b = CirclePoints[k];
		sTornadoQuad* quad = &m_WhispQuads[k * 6];
		for (j = 0; j < 6; j++, quad++, b += 2) {
			quad->m_V[0].m_Pos = b[0];
			quad->m_V[1].m_Pos = b[2];
			quad->m_V[2].m_Pos = b[1];
			quad->m_V[3].m_Pos = b[3];
			cRenderer* view = cRenderer::Instance();
			view->Caches[0]->Add(tPolygon, 0, quad, 100);
		}
	}
}
