#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Collision SFX Holder.h"

#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Sound/PC Sound Engine.h"

#include "Game Code/Game Control/Plus Settings.h" // PLUS

#include <stdio.h>
#include <string.h>

// Static initialisers: 0x43c930/0x43c940 (2 pi, maths.h), 0x43c950/0x43c960, 0x43c970/0x43c980,
// 0x43c9a0/0x43c9b0 (Game Statics.h).

// GLOBAL: LEGORACERS2 0x531118
const float g_minImpactSpeed = 5.0f;

// GLOBAL: LEGORACERS2 0x53111c
const float g_maxImpactSpeed = 40.0f;

// FUNCTION: LEGORACERS2 0x43c9d0
cCollisionSFXManager::cCollisionSFXManager(sInitCObject* p_desc) : cObject(tGeneral, p_desc, 0), m_Count(0)
{
	memset(m_More, 0, sizeof(m_More)); // PLUS
}

// FUNCTION: LEGORACERS2 0x43ca10
void cCollisionSFXManager::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		m_Count = 14;
		cSoundInterface* sound = cSoundInterface::GetSoundSystem(1);

		for (int i = 0; i < m_Count; i++) {
			char name[16] = "Colxx";
			char path[0x80];
			name[3] = '0' + (i + 1) / 10;
			name[4] = '0' + (i + 1) % 10;
			sprintf(path, "Game Data\\Sounds\\impacts\\%s.vag", name);

			sFileName file(path);
			String24 sample(name);
			sInitSoundEffect desc(sample, file, GetName());
			sound->SfxAddSound(&desc, this, 0);

			String24 voiceName(name);
			m_Voices[i] = sound->SfxGetSound(this, &voiceName);
			m_Voices[i]->SetVol(0.9f, 0.9f);
			m_Voices[i]->SetPitch(1.0f);
			m_Voices[i]->SetFlags(0x1c0);

			for (int k = 0; k < c_more && !PlusSettings::Original(); k++) { // PLUS
				name[5] = 'b' + k;
				String24 moreName(name);
				sInitSoundEffect more(moreName, file, GetName());
				sound->SfxAddSound(&more, this, 0);
				m_More[k][i] = sound->SfxGetSound(this, &moreName);
				if (m_More[k][i]) { // the table of sounds can be full
					m_More[k][i]->SetFlags(0x1c0);
				}
			}
		}
	}

	cObject::InitialiseObject();
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cCollisionSFXManager::CalculateSlideVolume is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 4 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cCollisionSFXManager::CalculateSlideVolume(float p_speed)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++; fill++;

	float volume = p_speed / 20.0f; // the original's pool has 1/20 at this unit's place (0x531174)
	if (volume > 1.0f) {
		volume = 1.0f;
	}

	for (int i = 0; i < m_Count; i++) {
		if (m_Voices[i]) {
			m_Voices[i]->SetVol(volume, 0.0f);
		}
	}
}

// FUNCTION: LEGORACERS2 0x43cc80
void cCollisionSFXManager::ShutDownObject()
{
	cObject::ShutDownObject();

	cSoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = m_Count - 1; i >= 0; i--) {
		sound->SfxRemoveSound(m_Voices[i]);
		for (int k = 0; k < c_more; k++) { // PLUS
			sound->SfxRemoveSound(m_More[k][i]);
			m_More[k][i] = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4047a0 FOLDED
int cCollisionSFXManager::UpdateObject(float p_time)
{
	return 0;
}

// FUNCTION: LEGORACERS2 0x43ccc0
void cCollisionSFXManager::StartCollSFX(int p_index, Vector* p_pos, float p_speed, int p_racer)
{
	if (p_index > 0 && p_index <= m_Count) {
		float volume = CalculateImpactVolume(p_speed);
		if (volume >= 0.001f) {
			p_index--;
			cSoundInterface::GetSoundSystem(1);
			cSoundVoice* voice = m_Voices[p_index];
			int copy = p_racer & c_more; // PLUS
			if (copy && m_More[copy - 1][p_index]) {
				voice = m_More[copy - 1][p_index];
			}
			voice->SetPosition(p_pos->x, p_pos->y, p_pos->z);
			voice->SetVol(volume, volume);
			voice->StartSound();
		}
	}
}

// FUNCTION: LEGORACERS2 0x43cd30
float cCollisionSFXManager::CalculateImpactVolume(float p_speed)
{
	float t = (p_speed - g_minImpactSpeed) / (g_maxImpactSpeed - g_minImpactSpeed);
	if (t > 1.0f) {
		t = 1.0f;
	}

	return t;
}

// The 0.05 of the 0x531174 pool (Lego Car Bricks.cpp loads it), not annotated.
