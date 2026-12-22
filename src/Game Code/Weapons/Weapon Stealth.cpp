#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Game Code/Weapons/Weapon Stealth.h"

#include "Engine/Core/maths.h"
#include "Engine/Sound/PC Sound Engine.h" // sInitSoundEffect
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Lego Object Messages.h"

#include <math.h>

// match-only GUARD-PAD (rules D35, D37): 1 unused class-static declaration moves the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00;
};

// Unit 0x48da50 - 0x48e470: the stealth weapon. The 2 pi initialiser is 0x48da50/0x48da60; each
// global initialiser below has its own jmp thunk (0x48da70, 0x48da90, ...). 0x48dfa0 - 0x48dfd0
// are the atexit destructors of the statics in cWeaponStealth::InitialiseObject. 0x48e460 is the compiler's
// this-adjusting thunk for the destructor in the cMobilePhysics vtable.

// GLOBAL: LEGORACERS2 0x533d58
const float cWeaponStealth::m_FadeDownTime = 3.0f;
// GLOBAL: LEGORACERS2 0x533d5c
const float cWeaponStealth::m_StealthTime = 5.0f;
// GLOBAL: LEGORACERS2 0x533d60
const float cWeaponStealth::m_FadeUpTime = 0.5f;
// PS2: file-local, seven keys.
// GLOBAL: LEGORACERS2 0x533d68
static const sStealthKey StealthFadeTable[7] = {
	{0.0f, 0.0f},
	{0.85f, 0.167f},
	{0.5f, 0.333f},
	{0.95f, 0.5f},
	{0.75f, 0.667f},
	{1.0f, 0.833f},
	{0.9f, 1.0f},
};

// GLOBAL: LEGORACERS2 0x576920
const float cWeaponStealth::m_FadeDownTimeInv = 1.0f / cWeaponStealth::m_FadeDownTime;

// GLOBAL: LEGORACERS2 0x5766d8
const float cWeaponStealth::m_FadeUpTimeInv = 1.0f / cWeaponStealth::m_FadeUpTime;

// FUNCTION: LEGORACERS2 0x48db50
cWeaponStealth::cWeaponStealth(sInitLegoWeapon* p_desc) : cWeapon(p_desc)
{
	m_Kind = tWeaponStealth;
}

// SYNTHETIC: LEGORACERS2 0x48dbb0
// cWeaponStealth::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x48dbd0 (the scalar deleting destructor 0x48dbb0 is generated)
cWeaponStealth::~cWeaponStealth()
{
}

// FUNCTION: LEGORACERS2 0x48dbf0
void cWeaponStealth::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
		String24 loopName("Stealth Loop");
		String24 stealName("Stealth Steal");
		static sFileName SFXFileLoop("Game Data\\sounds\\weapons\\loops\\Stealth.vag");
		static sFileName SFXFileSteal("Game Data\\sounds\\weapons\\Ststeal.vag");
		static sInitSoundEffect SFXLoop(loopName, SFXFileLoop, GetName());
		static sInitSoundEffect SFXSteal(stealName, SFXFileSteal, GetName());
		sm->SfxAddSound(&SFXLoop, this, 0);
		sm->SfxAddSound(&SFXSteal, this, 0);
		m_pLoopSound = sm->SfxGetSound(this, &loopName);
		m_pStealSound = sm->SfxGetSound(this, &stealName);
		m_pLoopSound->SetVol(0.85f, 0.85f);
		m_pLoopSound->SetPitch(1.0f);
		m_pLoopSound->SetFlags(0x5c0);
		m_pLoopSound->StopSound();
		m_pStealSound->SetVol(1.0f, 1.0f);
		m_pStealSound->SetPitch(1.0f);
		m_pStealSound->SetFlags(0x1c0);
		m_pStealSound->StopSound();
	}
	cWeapon::InitialiseObject();
	GetControl().SetRenderSleep(1);
	GetControl().SetUpdateSleep(1);
	GetControl().SetPhysicsSleep(1);
}

// FUNCTION: LEGORACERS2 0x48dfe0
void cWeaponStealth::ShutDownObject()
{
	cWeapon::ShutDownObject();
	cPS2SoundInterface* sm = cSoundInterface::GetSoundSystem(1);
	sm->SfxRemoveSound(m_pStealSound);
	sm->SfxRemoveSound(m_pLoopSound);
}

// FUNCTION: LEGORACERS2 0x48e020 FOLDED
void cWeaponStealth::ActivateWeapon(cLegoRacer* p_a)
{
	cWeapon::ActivateWeapon(p_a);
}

// FUNCTION: LEGORACERS2 0x48e030
void cWeaponStealth::UseWeapon()
{
	m_State = tWeaponStateInUse;
	m_SubState = tStealthFadeDown;
	m_pOwnerRacer->m_FadeValue = 0;
	m_pOwnerRacer->m_RacerFlags |= 0x80;
	m_PhaseTime = 0;
	m_FadeKey = 0;
	m_FadeFrom = 0;
	m_FadeTo = 0;
	m_pStolenWeapon = 0;
	m_pLoopSound->StartSound();
}

// FUNCTION: LEGORACERS2 0x48e090
void cWeaponStealth::DeactivateWeapon()
{
	GetControl().SetRenderSleep(1);
	GetControl().SetPhysicsSleep(1);
	cWeapon::DeactivateWeapon();
	if (m_pOwnerRacer) {
		m_pOwnerRacer->m_FadeValue = 0;
		m_pOwnerRacer->m_RenderInAllCameras = 1;
	}
	m_pOwnerRacer->m_RacerFlags &= ~0x80;
	m_pLoopSound->StopSound();
	m_pStealSound->StopSound();
}

// FUNCTION: LEGORACERS2 0x48e120
int cWeaponStealth::UpdateObject(float p_time)
{
	int result = cWeapon::UpdateObject(p_time);
	if (m_State >= tWeaponStateInUse) {
		SetPosition(*m_pOwnerRacer->GetPosition());
		int one = 1;
		switch (m_SubState) {
		case tStealthFadeUp:
			m_PhaseTime += p_time;
			p_time = CalcFadeValue(m_FadeFrom, m_FadeTo, m_PhaseTime * cWeaponStealth::m_FadeUpTimeInv);
			if (m_PhaseTime > cWeaponStealth::m_FadeUpTime) {
				p_time = 0;
				DeactivateWeapon();
				if (m_pStolenWeapon) {
					m_pStolenWeapon->StealWeaponFinish(m_pOwnerRacer);
				}
			}
			m_pOwnerRacer->m_FadeValue = p_time;
			break;
		case tStealthActive:
			m_PhaseTime += p_time;
			if (m_PhaseTime > cWeaponStealth::m_StealthTime) {
				m_SubState = tStealthFadeUp;
				m_PhaseTime = 0;
				m_FadeFrom = m_pOwnerRacer->FUN_inline_GetFadeValue();
				m_FadeTo = 0;
				m_pOwnerRacer->m_RenderInAllCameras = one;
				break;
			}
			break;
		case tStealthFadeDown:
			m_PhaseTime += p_time;
			if (m_PhaseTime > cWeaponStealth::m_FadeDownTime * StealthFadeTable[m_FadeKey].m_time) {
				do {
					int n = m_FadeKey + 1;
					m_FadeKey = n;
					if (n <= 6) {
						m_FadeFrom = StealthFadeTable[n - 1].m_value;
						m_FadeTo = StealthFadeTable[n].m_value;
						if (n == 6) {
							cLegoRacer* owner = m_pOwnerRacer;
							cCamera* camera = owner->m_pCamera;
							owner->m_RenderInAllCameras = 0;
							owner->m_pRenderCamera = camera;
						}
					} else {
						m_SubState = one;
						m_PhaseTime = 0;
						m_FadeTo = StealthFadeTable[6].m_value;
						m_FadeFrom = StealthFadeTable[6].m_value;
						break;
					}
				} while (cWeaponStealth::m_FadeDownTime * StealthFadeTable[m_FadeKey].m_time < m_PhaseTime);
			}
			if (m_FadeKey <= 6) {
				p_time = (cWeaponStealth::m_FadeDownTimeInv * m_PhaseTime - StealthFadeTable[m_FadeKey - 1].m_time) /
					(StealthFadeTable[m_FadeKey].m_time - StealthFadeTable[m_FadeKey - 1].m_time);
				m_pOwnerRacer->m_FadeValue = CalcFadeValue(m_FadeFrom, m_FadeTo, p_time);
			}
			break;
		}
		return one;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x48e360
float cWeaponStealth::CalcFadeValue(float p_from, float p_to, float p_t)
{
	return sinf((p_t - 0.5f) * g_pi) * ((p_to - p_from) * 0.5f) + (p_from + p_to) * 0.5f;
}

// FUNCTION: LEGORACERS2 0x48e3a0
void cWeaponStealth::ProcessMessage(String24& p_event, void* p_data)
{
	if (m_State == tWeaponStateInUse) {
		const char* name = p_event.Name;
		const char* expected = LRMSG_HitRacer.Name;
		int i = 0;
		do {
			if (expected[i] == name[i]) {
				if (name[i]) {
					i++;
				} else {
					break;
				}
			} else {
				return;
			}
		} while (i < 0x18);
		{
			if (m_SubState == tStealthActive && !m_pStolenWeapon) {
				cLegoWeapon* victim = gTheGameManager.pWeaponsManager->DoesRacerHaveAWeapon((cLegoRacer*) p_data);
				if (victim && victim->StealWeapon()) {
					m_pStolenWeapon = victim;
					m_SubState = tStealthFadeUp;
					m_PhaseTime = 0;
					m_FadeFrom = m_pOwnerRacer->FUN_inline_GetFadeValue();
					m_FadeTo = 0;
					m_pOwnerRacer->m_RenderInAllCameras = 1;
					m_pLoopSound->StopSound();
					m_pStealSound->StartSound();
				}
			}
		}
	}
}
