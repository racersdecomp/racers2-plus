#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Weapons/Weapon Bloodhound.h"
#include "Engine/Core/Math Macros.h"

#include "Engine/Collision/scPartitionerStatic.h"
#include "Game Code/Game Objects/cFlare.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Game Control/Race Start.h"
#include "Engine/Core/Description Init.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Game Code/AI/Berg AI.h"
#include "Engine/Core/Random.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Game Objects/Plus Brick Walker.h" // PLUS
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Objects/CheckPoint.h"

#include <math.h>

// match-only GUARD-PAD (rules D35, D37): 2 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01;
};

// Unit 0x4815b0 - 0x483540: the bloodhound weapon. The 2 pi initialiser is 0x4815a0/0x4815b0 (maths.h);
// 0x4815c0/0x4815d0 and 0x4815e0 - 0x481630 are the statics of Game Statics.h (a name and two
// divisions); every global initialiser below has its own jmp thunk. 0x4820a0 - 0x4820f0 are the
// atexit destructors of the static sound descriptions in InitialiseObject. 0x483510 and 0x483520 are
// the compiler's this-adjusting thunks for slots 11 and 12 of the cMobilePhysics vtable.

// GLOBAL: LEGORACERS2 0x53356c
const float cWeaponBloodhound::m_LaunchTime = 1.2f; // PS2 name
// GLOBAL: LEGORACERS2 0x533570
const float cWeaponBloodhound::m_LaunchStartVel = 4.5f;
// GLOBAL: LEGORACERS2 0x533574
const float cWeaponBloodhound::m_MaxEngineFlare = 1.0f;
// GLOBAL: LEGORACERS2 0x533578
const float cWeaponBloodhound::m_MaxFlyTime = 45.0f;
// GLOBAL: LEGORACERS2 0x53357c
const float cWeaponBloodhound::m_MaxSpeed = 90.0f;
// GLOBAL: LEGORACERS2 0x533580
const float cWeaponBloodhound::m_MinSpeed = 10.0f;
// GLOBAL: LEGORACERS2 0x533584
const float cWeaponBloodhound::m_AccelVal = 15.0f;
// GLOBAL: LEGORACERS2 0x533588
const float cWeaponBloodhound::m_StrikeRangeSQ = 2500.0f;
// GLOBAL: LEGORACERS2 0x53358c
const float cWeaponBloodhound::m_MinFlyTime = 2.0f;

// GLOBAL: LEGORACERS2 0x573228
const float cWeaponBloodhound::m_LaunchVelStep = -(cWeaponBloodhound::m_LaunchStartVel / cWeaponBloodhound::m_LaunchTime);

// GLOBAL: LEGORACERS2 0x573790
const float cWeaponBloodhound::m_FlareStartTime = cWeaponBloodhound::m_LaunchTime - 1.0f;

// The exhaust's offset from the missile.
// GLOBAL: LEGORACERS2 0x5736f8
const Vector cWeaponBloodhound::m_FlareOffset = Vector(0.0f, 0.3f, -2.2f);

// The exhaust's colour: a constructed object (the initialiser at 0x481740 stores it).
// GLOBAL: LEGORACERS2 0x5737b4
sBhStaticColour cWeaponBloodhound::m_EngineColour = sBhStaticColour(0xfff88328);

// Description of the weapon object ("Weapon slizer": the name was copied from the slizer disk's).
// GLOBAL: LEGORACERS2 0x573580
sInitLegoWeapon DefaultLWBloodhoundInit = sInitLegoWeapon(sInitGeneralMobile(sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
	sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
		0.5f, 0.5f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
	sFileName("game data\\common\\weapons\\bloodhound\\models\\bloodhound_weapon.md2"), 0), "Weapon slizer");

// Cosine and sine of the two turn limits (4 and 8 degrees), set by the constructor.
// GLOBAL: LEGORACERS2 0x5737b8
float cWeaponBloodhound::m_BestAngleDot = 0.0f;
// GLOBAL: LEGORACERS2 0x5737bc
float cWeaponBloodhound::m_BestAngleRemainder = 0.0f;
// GLOBAL: LEGORACERS2 0x5737c0
float cWeaponBloodhound::m_FastAngleDot = 0.0f;
// GLOBAL: LEGORACERS2 0x5737c4
float cWeaponBloodhound::m_FastAngleRemainder = 0.0f;

// FUNCTION: LEGORACERS2 0x481910
cWeaponBloodhound::cWeaponBloodhound(sInitLegoWeapon* p_desc) : cWeapon(p_desc)
{
	m_Kind = tWeaponBloodhound;
	float radian = g_pi * 0.0055555557f;
	// PORT: the root's product is the unrounded cosine times the stored float, as in the original
	ExtFloat best = cosf(radian * 4.0f);
	cWeaponBloodhound::m_BestAngleDot = best;
	cWeaponBloodhound::m_BestAngleRemainder = sqrtf(1.0f - best * cWeaponBloodhound::m_BestAngleDot);
	ExtFloat fast = cosf(radian * 8.0f);
	cWeaponBloodhound::m_FastAngleDot = fast;
	cWeaponBloodhound::m_FastAngleRemainder = sqrtf(1.0f - fast * cWeaponBloodhound::m_FastAngleDot);
}

// FUNCTION: LEGORACERS2 0x4819f0
void cWeaponBloodhound::InitialiseObject()
{
	int i;
	int fresh = 0;
	if (!(GetControl().GetMemAlloced())) {
		fresh = 1;
		char texture[] = "game data\\common\\textures\\bh_engburst_01.tga";
		for (i = 0; i < 3; i++) {
			texture[39] = (char) ('1' + i);
			m_ExhaustTextures[i] = gpRenderer->LoadTexture(texture, tMapTypeBase, -1, 1, 1);
		}
		cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
		String24 launchName("Launch");
		String24 flyName("FlyLoop");
		String24 explodeName("Explode");
		static sFileName SFXFile1("Game Data\\sounds\\weapons\\csfire.vag");
		static sFileName SFXFile2("Game Data\\sounds\\weapons\\loops\\bhfirelp.vag");
		static sFileName SFXFile3("Game Data\\sounds\\weapons\\bhhit.vag");
		static sInitSoundEffect SFXLaunch(launchName, SFXFile1, GetName());
		static sInitSoundEffect SFXFire(flyName, SFXFile2, GetName());
		static sInitSoundEffect SFXExplode(explodeName, SFXFile3, GetName());
		sm->SfxAddSound(&SFXLaunch, this, 0);
		sm->SfxAddSound(&SFXFire, this, 0);
		sm->SfxAddSound(&SFXExplode, this, 0);
		m_pLaunchSound = sm->SfxGetSound(this, &launchName);
		m_pLaunchSound->SetVol(1.0f, 1.0f);
		m_pLaunchSound->SetPitch(1.0f);
		m_pLaunchSound->SetFlags(0x1c0);
		m_pLaunchSound->StopSound();
		m_pFlySound = sm->SfxGetSound(this, &flyName);
		m_pFlySound->SetVol(1.0f, 1.0f);
		m_pFlySound->SetPitch(1.0f);
		m_pFlySound->SetFlags(0x5c0);
		m_pFlySound->StopSound();
		m_pExplodeSound = sm->SfxGetSound(this, &explodeName);
		m_pExplodeSound->SetVol(1.0f, 1.0f);
		m_pExplodeSound->SetPitch(1.0f);
		m_pExplodeSound->SetFlags(0x1c0);
		m_pExplodeSound->StopSound();
	}
	cWeapon::InitialiseObject();
	if (fresh == 1) {
		pRenderObject->SetShadowable(1, 0, 0);
		cModel* model = pRenderObject->pModel;
		model->pShadowFaceInfo->SetDimensions(*model->pBoundingBox, 1.3f, 1.3f);
	}
	GetControl().SetRenderSleep(1);
	GetControl().SetUpdateSleep(1);
	GetControl().SetPhysicsSleep(1);
	float angle = 0.0f;
	float step = (g_pi + g_pi) * 0.125f;
	for (i = 0; i < 8; i++) {
		float cosA = cosf(angle) * 0.28f;
		m_RingOffsetsCopy[i] = cosA;
		m_RingOffsets[i] = cosA;
		angle += step;
	}
	unsigned char byte = (unsigned char) FloatToInt(255.0f);
	cBGRA colour;
	colour.Alpha = byte;
	colour.Blue = byte;
	colour.Green = byte;
	colour.Red = byte;
	sPoint uv0(0.0f, 1.0f);
	sPoint uv1(1.0f, 1.0f);
	sPoint uv2(1.0f, 0.0f);
	for (i = 0; i < 8; i++) {
		sBhQuad* quad = &m_ExhaustQuads[i];
		quad->m_V[0].m_Uv = uv0;
		quad->m_V[1].m_Uv = uv1;
		quad->m_V[2].m_Uv = uv2;
		quad->m_Blend = 2;
		quad->m_V[0].m_Col = colour;
		quad->m_V[1].m_Col = colour;
		quad->m_V[2].m_Col = colour;
	}
}

// FUNCTION: LEGORACERS2 0x482100
void cWeaponBloodhound::ShutDownObject()
{
	pRenderObject->SetShadowable(0, 0, 1);
	cWeapon::ShutDownObject();
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	sm->SfxRemoveSound(m_pExplodeSound);
	sm->SfxRemoveSound(m_pFlySound);
	sm->SfxRemoveSound(m_pLaunchSound);
	for (int i = 2; i >= 0; i--) {
		gpRenderer->UnloadTexture(m_ExhaustTextures[i], 1);
	}
}

// FUNCTION: LEGORACERS2 0x482180
void cWeaponBloodhound::ActivateWeapon(cLegoRacer* p_a)
{
	cWeapon::ActivateWeapon(p_a);
	PhysicsGroup = m_pOwnerRacer->m_PhysicsGroup;
	m_pTarget = 0;
	m_SubState = tBloodhoundLaunch;
	CheckForTargettingChange(1);
	m_Flare = -1;
}

// FUNCTION: LEGORACERS2 0x4821d0
void cWeaponBloodhound::UseWeapon()
{
	cLegoWeapon::UseWeapon();
	m_State = tWeaponStateReleased;
	GetControl().SetRenderSleep(0);
	GetControl().SetPhysicsSleep(0);
	m_StateTime = 0;
	m_LaunchVel = 0;
	m_EngineLevel = 0;
	m_EngineFlicker = 0;
	m_NewTextures = 0;
	cGeneralMobile* kart = (cGeneralMobile*) m_pOwnerRacer->GetCurrentMobile();
	Vel = kart->GetVel();
	Matrix* matrix = kart->GetRotationMat();
	m_Up.x = matrix->Get(1);
	m_Up.y = matrix->Get(4);
	m_Up.z = matrix->Get(7);
	m_FlySpeed = sqrtf(Vel.DotXYZ(Vel)); // PORT: grouped as the original
	SetOrientation(*kart->GetQuaternion());
	m_matrix = Rot;
	SetPosition(*m_pOwnerRacer->GetPosition());
	{
		cEffectFlares* list = gTheGameManager.pEffectsManager->m_pFXFlares;
		sInitFlare flare;
		flare.m_pAttach = this;
		flare.m_Pos = cWeaponBloodhound::m_FlareOffset;
		int handle = list->StartFlare(flare);
		m_Flare = handle;
		if (handle != -1) {
			list->SetBrightness(handle, 0.0f);
		}
	}
	m_pLaunchSound->StartSound();
	m_pFlySound->StartSound();
	m_pFlySound->SetVol(1.0f, 1.0f);
}

// FUNCTION: LEGORACERS2 0x482380
void cWeaponBloodhound::DeactivateWeapon()
{
	GetControl().SetRenderSleep(1);
	GetControl().SetPhysicsSleep(1);
	m_pFlySound->StopSound();
	if (m_Flare != -1) {
		gTheGameManager.pEffectsManager->m_pFXFlares->StopFlare(m_Flare);
		m_Flare = -1;
	}
	m_pTarget = 0;
	cWeapon::DeactivateWeapon();
}

// FUNCTION: LEGORACERS2 0x482400
int cWeaponBloodhound::UpdateObject(float p_time)
{
	if (m_pTarget && m_pTarget->HasLeftRace()) { // PLUS
		m_pTarget = 0;
	}
	int base = cWeapon::UpdateObject(p_time);
	if (m_State < tWeaponStateReleased) {
		cObject* old = m_pTarget;
		CheckForTargettingChange(0);
		if (base == 0 && m_pTarget == old) {
			return 0;
		}
		return 1;
	}
	switch (m_SubState) {
	case tBloodhoundLaunch: {
		Vector pos = *m_pOwnerRacer->GetCurrentMobile()->GetPosition();
		Quaternion rot = *m_pOwnerRacer->GetCurrentMobile()->GetQuaternion();
		pos.x = pos.x + m_Up.x;
		pos.y = pos.y + m_Up.y;
		pos.z = pos.z + m_Up.z;
		SetPosition(pos);
		SetOrientation(rot);
		m_matrix = Rot;
		m_LaunchVel = cWeaponBloodhound::m_LaunchStartVel;
		cAIObject* entity = gTheGameManager.pRaceManager->m_pAiSupervisor->GetAIObject(m_pOwnerRacer->GetCurrentMobile());
		m_pTrackSection = entity->m_pSection;
		m_TrackQuad = entity->m_Quad;
		m_SubState = tBloodhoundClimb;
	}
	case tBloodhoundClimb:
		if (m_StateTime > cWeaponBloodhound::m_FlareStartTime) {
			m_EngineLevel = p_time + m_EngineLevel;
			if (m_EngineLevel > cWeaponBloodhound::m_MaxEngineFlare) {
				m_EngineLevel = cWeaponBloodhound::m_MaxEngineFlare;
			}
		}
		{
			float level = m_EngineLevel;
			m_pFlySound->SetVol(level, level);
		}
		if (!(m_LaunchVel > 0.0f)) {
			m_LaunchVel = 0;
		} else {
			m_LaunchVel = cWeaponBloodhound::m_LaunchVelStep * p_time + m_LaunchVel;
		}
		SetOrientation(*m_pOwnerRacer->GetCurrentMobile()->GetQuaternion());
		m_matrix = Rot;
		m_StateTime = p_time + m_StateTime;
		if (m_StateTime > m_LaunchTime) {
			cWeapon::WakeWeaponCollision();
			Vector zero;
			zero.x = 0;
			zero.y = 0;
			zero.z = 0;
			Vel = zero;
			m_LaunchVel = 0;
			m_StateTime = 0;
			m_SubState = tBloodhoundSeek;
		}
		break;
	case tBloodhoundSeek: {
		int closeEnough = TrackTarget();
		if (m_StateTime > cWeaponBloodhound::m_MinFlyTime && closeEnough) {
			m_SubState = tBloodhoundApproach;
		}
		m_StateTime = p_time + m_StateTime;
		if (m_StateTime > cWeaponBloodhound::m_MaxFlyTime) {
			m_SubState = tBloodhoundExplode;
		}
		break;
	}
	case tBloodhoundApproach:
		if (AttackTarget()) {
			m_SubState = tBloodhoundExplode;
		}
		m_StateTime = p_time + m_StateTime;
		if (m_StateTime > cWeaponBloodhound::m_MaxFlyTime) {
			m_SubState = tBloodhoundExplode;
		}
		break;
	case tBloodhoundExplode:
		((cBhEffects*) gTheGameManager.pEffectsManager->m_pExplosionManager)->Initiate(&Pos, 1.5f, 3);
		m_pExplodeSound->StartSound();
		DeactivateWeapon();
	}
	cRandom* rnd = cRandom::GetRandomWrapper();
	float rand = rnd->m_Float1.Next12();
	m_NewTextures = 1;
	m_EngineFlicker = (((rand - 1.0f) * 0.3f) + 0.7f) * m_EngineLevel;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4827c0
void cWeaponBloodhound::CheckForTargettingChange(int p_direction)
{
	if (m_pTarget == 0) {
		p_direction = 1;
	} else if (p_direction == 0 && gpRaceData->NumberOfRacers <= 2) {
		return;
	}
	unsigned int flags = m_pOwnerRacer->GetEdgeControlData(0)->EdgeButtons;
	if (p_direction == 0 && (flags & 0x80) == 0) {
		if ((flags & 0x100) == 0) {
			return;
		}
		p_direction = 1;
	} else {
		p_direction = -1;
	}
	int index;
	if (m_pTarget != 0) {
		index = m_pTarget->m_pRaceProgress->GetRacePosition();
	} else {
		index = m_pOwnerRacer->m_pRaceProgress->GetRacePosition();
	}
	sRaceData* state = gpRaceData;
	int remaining = state->NumberOfRacers;
	int steps = remaining;
	do {
		index += p_direction;
		if (index < 1) {
			index = state->NumberOfRacers;
		} else if (index > state->NumberOfRacers) {
			index = 1;
		}
		steps--;
		for (int i = 0; i < state->NumberOfRacers; i++) {
			cLegoRacer* racer = state->m_pRacer[i];
			if (racer->m_pRaceProgress->GetRacePosition() == index) {
				if (racer != m_pOwnerRacer && racer->m_Mode == 1) {
					if (racer->IsStealthy() == 0) {
						m_pTarget = racer;
						return;
					}
					state = gpRaceData;
				}
				remaining--;
				break;
			}
		}
	} while (remaining >= 0 && steps >= 0);
}

// FUNCTION: LEGORACERS2 0x4828f0
int cWeaponBloodhound::PreparePhysics()
{
	if (m_SubState < tBloodhoundSeek) {
		F = Vector(0.0f, 0.0f, 0.0f);
		return 0;
	}
	float drag = cMobilePhysics::PhysicsDampingConst;
	T.x = drag * L.x;
	T.y = drag * L.y;
	T.z = drag * L.z;
	drag = cMobilePhysics::PhysicsDampingConst;
	F.x = drag * P.x;
	F.y = drag * P.y;
	F.z = drag * P.z;
	return 0;
}

// FUNCTION: LEGORACERS2 0x4829a0
int cWeaponBloodhound::UpdatePhysics()
{
	if (m_State >= tWeaponStateReleased) {
		switch (m_SubState) {
		case tBloodhoundClimb:
			float step = m_LaunchVel;
			cGeneralMobile* kart = (cGeneralMobile*) m_pOwnerRacer->GetCurrentMobile();
			Vector* pos = &Vel;
			*pos = kart->GetVel();
			pos->x += step * m_Up.x;
			pos->y += step * m_Up.y;
			pos->z += step * m_Up.z;
			F = Vector(0.0f, 0.0f, 0.0f);
			T = Vector(0.0f, 0.0f, 0.0f);
			L = Vector(0.0f, 0.0f, 0.0f);
			w = Vector(0.0f, 0.0f, 0.0f);
			break;
		}
	}
	return cGeneralMobile::UpdatePhysics();
}

// FUNCTION: LEGORACERS2 0x482b00
void cWeaponBloodhound::Render()
{
	if (m_State >= tWeaponStateReleased && m_SubState > tBloodhoundLaunch) {
		cObject::Render();
		cRenderObject* placement = pRenderObject;
		Vector pos = placement->Pos;
		Quaternion rot = placement->Rot;
		cBGRA colour = cWeaponBloodhound::m_EngineColour.m_C;
		colour *= m_EngineFlicker;
		if (m_Flare != -1) {
			gTheGameManager.pEffectsManager->m_pFXFlares->SetBrightness(m_Flare, m_EngineFlicker);
		}

		if (m_EngineLevel > 0.0f) {
			int i;
			sBhQuad* quad = m_ExhaustQuads;
			sBhQuad* prev = &m_ExhaustQuads[7];
			float* table = &m_RingOffsets[2];
			for (i = 0; i < 8; i++, table++, quad++) {
				Vector top;
				top.y = table[0];
				top.x = table[-2];
				top.y = cWeaponBloodhound::m_FlareOffset.y + top.y;
				top.z = cWeaponBloodhound::m_FlareOffset.z;
				Vector base = top;
				base.x = 0.0f;
				base.y = cWeaponBloodhound::m_FlareOffset.y;
				base.z -= m_EngineFlicker * 3.0f;
				{
					Matrix rotA;
					rotA = rot;
					top *= rotA;
				}
				{
					Matrix rotB;
					rotB = rot;
					base *= rotB;
				}
				top += pos;
				quad->m_V[0].m_Col = colour;
				quad->m_V[1].m_Col = colour;
				quad->m_V[2].m_Col = colour;
				quad->m_V[0].m_Pos = top;
				base += pos;
				quad->m_V[2].m_Pos = base;
				prev->m_V[1].m_Pos = top;
				if (m_NewTextures != 0) {
					cRandom* rnd = cRandom::GetRandomWrapper();
					float rand = rnd->m_Float1.Next12();
					float scaledR = (rand - 1.0f) * 3.0f;
					int pick = FloatToInt(scaledR);
					if (pick > 2) {
						pick = 0;
					}

					quad->m_Texture = m_ExhaustTextures[pick];
				}

				prev = quad;
			}

			for (i = 0; i < 8; i++) {
				cRenderer* view = cRenderer::Instance();
				view->Caches[0]->Add(tPolygon, 0, &m_ExhaustQuads[i], 100);
			}
		}

		m_NewTextures = 0;
	}
}

// Copies column p_col of a matrix into a vector (UNSURE-NAME). The index is a const reference: the read can
// then alias an escaped local, which orders the caller's position copy before it.
inline void CopyColumn(const Matrix& p_matrix, const int& p_col, Vector& p_out)
{
	p_out.x = p_matrix.Get(p_col);
	p_out.y = p_matrix.Get(p_col + 3);
	p_out.z = p_matrix.Get(p_col + 6);
}

// FUNCTION: LEGORACERS2 0x482de0
int cWeaponBloodhound::TrackTarget()
{
	cAISupervisor* ai = gTheGameManager.pRaceManager->m_pAiSupervisor;
	cGeneralMobile* target = 0;
	if (m_pTarget != 0) {
		if (m_pTarget->m_RacerFlags & 0x80) {
			m_pTarget = 0;
		}
		else {
			target = (cGeneralMobile*) m_pTarget->GetCurrentMobile();
		}
	}

	Vector pos = *GetPosition();
	Vector dir;
	CopyColumn(m_matrix, 2, dir);
	ai->FindNextPoint(&m_pTrackSection, &m_TrackQuad, pos, dir, 1, 0, target);
	sAIQuadRec* node = &m_pTrackSection->m_Quads[m_TrackQuad];
	Vector aim = node->m_Pos;
	dir = node->m_Dir;
	Vector cross;
	cross.Cross(m_Up, dir);
	cross.Normalise();
	m_Up.Cross(dir, cross);
	m_Up.Normalise();
	aim.AddScaled(m_Up, 2.0f);
	aim.AddScaled(dir, 2.0f);
	FlyTowardsPoint(aim, 0);
	if (target != 0) {
		Vector d = *((cGeneralMobile*) target)->GetPosition();
		d -= *GetPosition();
		float distSq = d.GetLengthSquared();
		if (distSq < cWeaponBloodhound::m_StrikeRangeSQ) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x483030
int cWeaponBloodhound::AttackTarget()
{
	if (m_pTarget == 0) {
		return 1;
	}
	Vector aim = *((cGeneralMobile*) m_pTarget->GetCurrentMobile())->GetPosition();
	aim.y = aim.y + 1.5f;
	FlyTowardsPoint(aim, 1);
	Vector toAim = aim;
	toAim -= Pos;
	float distSq = toAim.GetLengthSquared();
	if (distSq < 3.0f) {
		m_SubState = tBloodhoundExplode;
		PlusBrickWalker::HitAt(Pos); // PLUS
		m_pTarget->ProcessMessage(LRMSG_HitByBloodhound, this);
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x483110
void cWeaponBloodhound::FlyTowardsPoint(Vector& p_target, int p_mode)
{
	float* matrix = (float*) GetRotationMat();
	Vector fwd;
	fwd.Set(matrix[2], matrix[5], matrix[8]);
	m_LastFlyTarget = p_target;
	Vector dir = p_target;
	Vector* mine = GetPosition();
	dir -= *mine;
	dir.Normalise();
	float dot = dir.Dot(fwd);
	float cosLimit;
	float sinLimit;
	if (p_mode != 0) {
		cosLimit = cWeaponBloodhound::m_FastAngleDot;
		sinLimit = cWeaponBloodhound::m_FastAngleRemainder;
	} else {
		cosLimit = cWeaponBloodhound::m_BestAngleDot;
		sinLimit = cWeaponBloodhound::m_BestAngleRemainder;
	}
	if (dot < cosLimit) {
		// Turn limit: rotate the heading towards the target by the limit angle only.
		Vector side;
		side.Cross(fwd, dir);
		side.Normalise();
		Vector bend;
		bend.Cross(side, fwd);
		bend.Normalise();
		fwd *= cosLimit;
		bend *= sinLimit;
		fwd += bend;
		dir = fwd;
	}
	Quaternion ori;
	Vector up(0.0f, 1.0f, 0.0f);
	ori.CreateLineOfSightOri(dir, Vector(0.0f, 0.0f, 0.0f), up, 0);
	SetOrientation(ori);
	m_matrix = Rot;
	float lowLimit = 0.7f;
	float highLimit = 0.85f;
	if (p_mode != 0) {
		lowLimit = 0.99f;
		highLimit = 0.99f;
	}
	float step = cWeaponBloodhound::m_AccelVal * cMobilePhysics::DeltaTime;
	if (dot < lowLimit) {
		m_FlySpeed = m_FlySpeed - (step + step);
		if (m_FlySpeed < cWeaponBloodhound::m_MinSpeed) {
			m_FlySpeed = cWeaponBloodhound::m_MinSpeed;
		}
	} else if (dot > highLimit) {
		m_FlySpeed = step + m_FlySpeed;
		if (m_FlySpeed > cWeaponBloodhound::m_MaxSpeed) {
			m_FlySpeed = cWeaponBloodhound::m_MaxSpeed;
		}
	}
	dir *= m_FlySpeed;
	Vel = dir;
}

// FUNCTION: LEGORACERS2 0x483460
void cWeaponBloodhound::CollisionCallBack(cCollisionInfo* p_contact, cPhysicsCollInfo& p_phys)
{
	cObject* other = p_contact->m_Objects[0]->pOwner;
	if (this == other) {
		other = p_contact->m_Objects[1]->pOwner;
	}
	if (other == gpRaceData->m_pBaseTerrain || other->pPhysicsObject->GetPhysicsGroup() == 0 || other->pPhysicsObject->GetPhysicsGroup() >= 0x400) {
		m_SubState = tBloodhoundExplode;
		PlusBrickWalker::HitAt(Pos); // PLUS
		other->ProcessMessage(LRMSG_HitByBloodhound, this);
	}
}

// FUNCTION: LEGORACERS2 0x4834c0
int cWeaponBloodhound::GetWeaponTarget(cLegoRacer*& p_target)
{
	if (!m_pOwnerRacer->IsDriving()) { // PLUS: also a played walker
		return 0;
	}
	if (!(m_State > tWeaponStateSelecting)) {
		return 0;
	}
	if (m_pTarget == 0) {
		return 0;
	}
	p_target = m_pTarget;
	return 1;
}

