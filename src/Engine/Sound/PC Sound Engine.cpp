#include "Engine/Core/Text Case.h" // PORT
#include "Engine/Sound/PC Sound Engine.h"

#include "Engine/Sound/Commentary Player.h"
#include "Engine/Core/Debug Handling.h"
#include "Engine/Core/File Support.h"
#include "Engine/Core/Memory.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Sound/Sound 3D.h"
#include "Engine/Sound/Sound Device.h"
#include "Engine/Sound/Sound Mono.h"
#include "Engine/Sound/Sound Stereo.h"
#include "Engine/Sound/Wav Stream.h"
#include "Game Code/Game Control/Plus Settings.h" // PLUS
#include "platform/Sound.h" // PLUS

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Engine/Windows/Window Setup.h"

// 0x4af290 / 0x4af2a0: dynamic initialiser of this unit's copy of TWOPI (maths.h).

// 0x653120: nothing refers to it on PC (PS2 Sound Engine.cpp uses it).
int cPS2SoundInterface::FirstTime = 0;

enum { c_plusVoices = 64 }; // PLUS: more than a race of eight wants (PLUS.md "More sounds at once")

// GLOBAL: LEGORACERS2 0x653124
cSoundDevice* g_soundDriver = 0;

// GLOBAL: LEGORACERS2 0x653128
HWND g_soundHwnd = 0;

// GLOBAL: LEGORACERS2 0x65312c
cPS2SoundInterface* g_soundManager = 0;

// GLOBAL: LEGORACERS2 0x549f50
int g_soundAtExitPending = 1; // set until the sound system exit handler is registered. UNSURE-NAME

// PORT: out-of-class redeclaration removed: int cSoundInterface::GetReverbType();

// FloatToInt (rounds with the FPU mode): maths.h.

// FUNCTION: LEGORACERS2 0x4af2b0
float Vector::Magnitude() const
{
	return sqrt(x * x + y * y + z * z);
}


// FUNCTION: LEGORACERS2 0x4af2e0
void DestroySoundSystemAtExit()
{
	DestroySoundSystem();
}

// FUNCTION: LEGORACERS2 0x4af2f0
cPS2SoundInterface* cSoundInterface::GetSoundSystem(int p_create)
{
	if (!g_soundManager && p_create == 1) {
		g_soundHwnd = GetMainWindowHandle();
		g_soundManager = new cPS2SoundInterface(cSoundInterface::GetReverbType());

		if (g_soundAtExitPending) {
			g_soundAtExitPending = 0;
			atexit(DestroySoundSystemAtExit);
		}
	}

	return g_soundManager;
}

// FUNCTION: LEGORACERS2 0x4af360
void DestroySoundSystem()
{
	if (g_soundManager) {
		delete g_soundManager;
		g_soundManager = NULL;
	}
}

// FUNCTION: LEGORACERS2 0x4af380
cPS2SoundInterface::cPS2SoundInterface(int p_unused)
{
	Initialise();
}

// SYNTHETIC: LEGORACERS2 0x4af3f0
// cSoundInterface::`scalar deleting destructor'

// SYNTHETIC: LEGORACERS2 0x4af410
// cPS2SoundInterface::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4af430
cPS2SoundInterface::~cPS2SoundInterface()
{
	ReleaseVoices();
	ReleaseSamples();
	ShutdownCdAudio();

	cMemorySystem::GetMemorySys()->m_UseCrt = 1;
	if (g_soundDriver) {
		delete g_soundDriver;
		g_soundDriver = NULL;
	}
	cMemorySystem::GetMemorySys()->m_UseCrt = 0;
}

// FUNCTION: LEGORACERS2 0x4af4e0
void cPS2SoundInterface::Initialise()
{
	// PLUS: the original's 12 are six cars' engines, and the rest is cut off
	m_maxVoices = PlusSettings::Original() ? 12 : c_plusVoices;
	// PLUS: at a race's start more sounds add up to peaks of 2.8. Held at 1.6 it is as loud as with twelve, and about as much of it is
	// above full scale
	Platform::SoundLimit(PlusSettings::Original() ? 0.0f : 1.6f);
	m_CommentaryRunning = 0;
	m_UseMusicFiles = 0;
	m_MusicPlaying = 0;
	m_CdTrack = 0;
	m_MusicVolume = 0;
	m_pMusicStream = NULL;
	m_MusicStreamCreated = 0;
	m_Suspended = 0;
	m_Disabled = 0;
	m_ListenerCount = 0;
	MasterSetReverb(0.0f, 0.0f);
	m_Dt = GetSecondsPerFrame();

	cMemorySystem::GetMemorySys()->m_UseCrt = 1;

	switch (m_Mode) {
	case cSoundInterface::eSoundQuality_Mono:
		g_soundDriver = new cSoundMono(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			m_Disabled = 1;
			if (g_soundDriver) {
				delete g_soundDriver;
				g_soundDriver = NULL;
			}
		}
		break;
	case cSoundInterface::eSoundQuality_Stereo:
		g_soundDriver = new cSoundStereo(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			SetQuality(eSoundQuality_Mono);
		}
		break;
	case cSoundInterface::eSoundQuality_3D:
		g_soundDriver = new cSound3D(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			SetQuality(eSoundQuality_Stereo);
		}
		break;
	case cSoundInterface::eSoundQuality_Off:
		m_Disabled = 1;
		if (g_soundDriver) {
			delete g_soundDriver;
			g_soundDriver = NULL;
		}
		break;
	default:
		g_soundDriver = new cSoundStereo(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			SetQuality(eSoundQuality_Mono);
		}
		break;
	}

	cMemorySystem::GetMemorySys()->m_UseCrt = 0;

	InitVoices();
	InitSamples();
	InitListeners();
	MasterSetVolume(1.0f, 1.0f);
	MasterSetReverb(0.0f, 0.0f);
	m_LastVoice = -1;
	MasterPauseSounds(0);
}

// FUNCTION: LEGORACERS2 0x4af6c0
void cPS2SoundInterface::GetQuality(int* p_mode)
{
	*p_mode = m_Mode;
}

// FUNCTION: LEGORACERS2 0x4af6d0
void cPS2SoundInterface::SetQuality(int p_mode)
{
	if (m_Mode != p_mode) {
		m_Mode = p_mode;
		if (!m_Disabled && g_soundDriver->m_Ok) {
			Suspend();
		}
		Restore();
	}
}

// FUNCTION: LEGORACERS2 0x4af710
void cPS2SoundInterface::MasterSetVolume(float p_volume, float p_sfxVolume)
{
	float volume = p_volume;
	if (p_volume < 0.0f || p_volume > 1.0f) {
		if (p_volume < 0.0f) {
			volume = 0.0f;
		}
		else {
			volume = 1.0f;
		}
	}
	m_Volume = volume;

	float sfxVolume = p_sfxVolume;
	if (p_sfxVolume < 0.0f || p_sfxVolume > 1.0f) {
		if (p_sfxVolume < 0.0f) {
			sfxVolume = 0.0f;
		}
		else {
			sfxVolume = 1.0f;
		}
	}
	m_SfxVolume = sfxVolume;
}

// FUNCTION: LEGORACERS2 0x4af790
void cPS2SoundInterface::MasterGetVolume(float* p_volume, float* p_sfxVolume)
{
	*p_volume = m_Volume;
	*p_sfxVolume = m_SfxVolume;
}

// FUNCTION: LEGORACERS2 0x4af7b0
void cPS2SoundInterface::MasterSetReverb(float p_a, float p_b)
{
	m_ReverbChanged = 1;
	m_ReverbLevel = p_a * 4000.0f - 2000.0f;
	m_ReverbTime = p_b * (1.0f / 10.0f); // PORT: times the reciprocal, as VC6 compiled the division
}

// FUNCTION: LEGORACERS2 0x4af7e0
void cPS2SoundInterface::MasterPauseSounds(int p_flag)
{
	m_Paused = p_flag != 0;
	if (m_pMusicStream) {
		m_pMusicStream->Pause(p_flag);
	}
}

// FUNCTION: LEGORACERS2 0x4af810
void cPS2SoundInterface::UpdateSoundSystem(int p_time)
{
	if (!m_Disabled && !m_Suspended) {
		m_Dt = GetSecondsPerFrame();
		UpdateVoices();
		StopInaudibleVoices();
		PlayAudibleVoices();
		g_soundDriver->UpdateListener();

		if (m_CommentaryRunning) {
			PlayNextCommentary();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4af860
void cPS2SoundInterface::StopInaudibleVoices()
{
	cSoundVoice* voice = m_Voices;
	for (int i = 0; i < c_soundSlots; i++, voice++) {
		if (voice->m_Active && !voice->m_Audible && (!voice->m_Finished || !voice->m_PlayPending)) {
			unsigned int loop = (voice->m_Flags >> 10) & 1;
			g_soundDriver->StopBuffer(voice->m_Buffer);
			if (loop) {
				voice->m_PlayPending = 1;
			}
			else {
				voice->m_Finished = 1;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4af8d0
void cPS2SoundInterface::PlayAudibleVoices()
{
	for (cSoundVoice* voice = m_pList; voice; voice = voice->m_pNext) {
		unsigned int flags = voice->m_Flags;
		LPDIRECTSOUNDBUFFER buffer = voice->m_Buffer;
		unsigned int loop = (flags >> 10) & 1;

		if (voice->m_RewindPending) {
			if (!(flags & 0x400)) {
				g_soundDriver->Rewind(buffer);
			}
			voice->m_RewindPending = 0;
		}

		if (voice->m_Frequency) {
			g_soundDriver->SetFrequency(buffer, FloatToInt(voice->m_Frequency * voice->m_Pitch));
		}

		if (voice->m_PlayPending) {
			g_soundDriver->Play(buffer, loop);
			voice->m_PlayPending = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4af980
void cPS2SoundInterface::UpdateVoices()
{
	m_pList = NULL;

	cSoundVoice* voice = m_Voices;
	for (int i = c_soundSlots; i != 0; i--, voice++) {
		voice->m_pNext = NULL;
		voice->m_Audible = 0;

		if (!(voice->m_Flags & 0x200) || voice->m_OnTimeMax == 0.0f) {
			voice->m_Gain = 1.0f;
		}
		else if (voice->m_OnTimeMax - voice->m_OnTimeMin >= 0.0f && voice->m_OffTimeMax - voice->m_OffTimeMin >= 0.0f) {
			voice->m_PhaseTime = m_Dt + voice->m_PhaseTime;

			switch (voice->m_FadePhase) {
			case eVoiceFade_Waiting:
				if (voice->m_PhaseTime >= voice->m_PhaseDuration) {
					if (voice->m_PlayPending == 1 || voice->m_Finished == 1) {
						if (voice->m_FadeInTime == 0.0f) {
							voice->m_FadePhase = eVoiceFade_Waiting;
							voice->m_PhaseTime = 0.0f;
							if (voice->m_OnTimeMax - voice->m_OnTimeMin == 0.0f) {
								voice->m_PhaseDuration = voice->m_OnTimeMin;
							}
							else {
								voice->m_PhaseDuration =
									(float) (rand() % FloatToInt(voice->m_OnTimeMax - voice->m_OnTimeMin)) +
									voice->m_OnTimeMin + 1.0f;
							}
							voice->StartSound();
						}
						else {
							voice->StartSound();
							voice->m_FadePhase = eVoiceFade_In;
							voice->m_PhaseTime = 0.0f;
							voice->m_PhaseDuration = voice->m_FadeInTime;
						}
					}
					else if (voice->m_FadeOutTime == 0.0f) {
						voice->m_FadePhase = eVoiceFade_Waiting;
						voice->m_PhaseTime = 0.0f;
						if (voice->m_OffTimeMax - voice->m_OffTimeMin == 0.0f) {
							voice->m_PhaseDuration = voice->m_OffTimeMin;
						}
						else {
							voice->m_PhaseDuration =
								(float) (rand() % FloatToInt(voice->m_OffTimeMax - voice->m_OffTimeMin)) +
								voice->m_OffTimeMin + 1.0f;
						}
						voice->StopSound();
					}
					else {
						voice->m_FadePhase = eVoiceFade_Out;
						voice->m_PhaseTime = 0.0f;
						voice->m_PhaseDuration = voice->m_FadeOutTime;
					}
				}
				break;
			case eVoiceFade_Out:
				if (voice->m_Gain <= 0.0f) {
					voice->StopSound();
					voice->m_PhaseTime = 0.0f;
					if (voice->m_OnTimeMax - voice->m_OnTimeMin == 0.0f) {
						voice->m_PhaseDuration = voice->m_OnTimeMin;
					}
					else {
						voice->m_PhaseDuration =
							(float) (rand() % FloatToInt(voice->m_OnTimeMax - voice->m_OnTimeMin)) +
							voice->m_OnTimeMin + 1.0f;
					}
					voice->m_FadePhase = eVoiceFade_Waiting;
				}
				else {
					voice->m_Gain = 1.0f - voice->m_PhaseTime / voice->m_PhaseDuration;
				}
				break;
			case eVoiceFade_In:
				if (voice->m_Gain >= 1.0f) {
					voice->StartSound();
					voice->m_PhaseTime = 0.0f;
					if (voice->m_OffTimeMax - voice->m_OffTimeMin == 0.0f) {
						voice->m_PhaseDuration = voice->m_OffTimeMin;
					}
					else {
						voice->m_PhaseDuration =
							(float) (rand() % FloatToInt(voice->m_OffTimeMax - voice->m_OffTimeMin)) +
							voice->m_OffTimeMin + 1.0f;
					}
					voice->m_FadePhase = eVoiceFade_Waiting;
				}
				else {
					voice->m_Gain = voice->m_PhaseTime / voice->m_PhaseDuration;
				}
				break;
			}
		}

		g_soundDriver->Update(voice);

		if (!voice->m_Active || voice->m_Finished || !(voice->m_Flags & 0x10)) {
			continue;
		}

		if (!voice->m_Buffer) { // PLUS: no place among the samples, or no such file
			continue;
		}

		if (m_Paused && !(voice->m_Flags & 0x4000)) {
			continue;
		}

		if (voice->m_JustAdded) {
			voice->m_Buffer->SetVolume(-8000);
			if (!voice->m_pOwner) {
				voice->m_pOwner = ObjectGetFromName(voice->m_OwnerName);
			}
			voice->m_JustAdded = 0;
		}

		LPDIRECTSOUNDBUFFER buffer = voice->m_Buffer;
		if (!(voice->m_Flags & 0x400) && !voice->m_PlayPending && !g_soundDriver->IsPlaying(buffer)) {
			continue;
		}

		if (voice->m_Flags & 0x80) {
			Vector pos;
			if (!voice->m_HasOwnerObject) {
				// Culling uses the velocity here, as the original does; the drivers use m_position.
				pos = voice->m_Velocity;
			}
			else if (ObjectHasPhysics(voice->m_pOwner)) {
				ObjectGetPositionVector(voice->m_pOwner, &pos);
			}
			else {
				pos = voice->m_Position;
			}

			Vector listener;
			GetNearestListenerPosition(&pos, &listener);
			pos.x -= listener.x;
			pos.y -= listener.y;
			pos.z -= listener.z;

			voice->m_Distance = pos.Magnitude();
			if (voice->m_maxDistance + 50.0f < voice->m_Distance) {
				continue;
			}
		}
		else if (!PlusSettings::Original()) {
			// PLUS: not in the world, so no distance. The original leaves what an earlier sound in this slot (an engine of the last
			// race) had, and then a dozen cars nearby take all the voices: the checkpoint sound was missing in a crowd.
			voice->m_Distance = 0.0f;
		}

		cSoundVoice** link = &m_pList;
		for (int j = 0; j < m_maxVoices; j++) {
			cSoundVoice* other = *link;
			if (!other ||
				(10.0f - (other->m_Flags & 0xf)) * 50.0f + other->m_Distance >
					(10.0f - (voice->m_Flags & 0xf)) * 50.0f + voice->m_Distance ||
				!(voice->m_Flags & 0x80)) {
				voice->m_pNext = other;
				*link = voice;
				break;
			}

			link = &other->m_pNext;
		}
	}

	voice = m_pList;
	for (int k = 0; k < m_maxVoices; k++) {
		if (!voice) {
			break;
		}

		voice->m_Audible = 1;
		voice = voice->m_pNext;
	}
}

// PLUS: how full the tables are, for tools/netplay_test.py and tools/audio_test.py: a line for every new most and every refusal
void cPS2SoundInterface::LogTable(const char* p_what, sInitSoundEffect* p_desc)
{
	const char* path = getenv("LR2_SOUND_LOG");
	FILE* file = path ? fopen(path, "a") : NULL;
	if (file) {
		fprintf(file, "%ssounds %d of %d samples %d of 256: %s, %s\n", p_what, m_MostSounds, m_SlotLimit, m_MostSamples,
			p_desc->m_OwnerName.Name, p_desc->m_Name.Name);
		fclose(file);
	}
}

// FUNCTION: LEGORACERS2 0x4aff40
void cPS2SoundInterface::SfxAddSound(sInitSoundEffect* p_desc, void* p_owner, unsigned int p_unused)
{
	int most = m_MostSounds;
	cSoundVoice* voice = FindFreeVoice();
	m_Refused += !voice; // PLUS
	if (!voice || m_MostSounds > most) {
		LogTable(voice ? "" : "refused ", p_desc);
	}
	if (!voice) {
		return;
	}

	voice->m_pOwner = (cObject*) p_owner;
	voice->m_OwnerName = p_desc->m_OwnerName;
	voice->m_Name = p_desc->m_Name;

	if (strcmp(voice->m_OwnerName.Name, "NON C OBJECT") == 0) {
		voice->m_HasOwnerObject = 0;
	}
	else {
		voice->m_HasOwnerObject = 1;
	}

	float value = p_desc->m_Volume;
	if (value < 0.0f || value > 1.0f) {
		if (value < 0.0f) {
			value = 0.0f;
		}
		else {
			value = 1.0f;
		}
	}
	voice->m_Volume = value;

	value = p_desc->m_Pan;
	if (value < 0.0f || value > 1.0f) {
		if (value < 0.0f) {
			value = 0.0f;
		}
		else {
			value = 1.0f;
		}
	}
	voice->m_Pan = value;

	value = p_desc->m_Pitch;
	if (value < 0.0f || value > 4.0f) {
		if (value < 0.0f) {
			value = 0.0f;
		}
		else {
			value = 4.0f;
		}
	}
	voice->m_Pitch = value;

	voice->m_Flags = (p_desc->m_PlayWhenPaused ? 0x4000 : 0) | (p_desc->m_Looped ? 0x400 : 0) |
					 (p_desc->m_TimedCycle ? 0x210 : 0) | (p_desc->m_Reverb ? 0x100 : 0) |
					 (p_desc->m_Positional ? 0x80 : 0) | (p_desc->m_UseOwnerVelocity ? 0x40 : 0) |
					 (p_desc->m_AutoStart ? 0x10 : 0) | (p_desc->m_Priority & 0xf);

	voice->m_OffTimeMin = p_desc->m_CycleTimes[0];
	voice->m_OffTimeMax = p_desc->m_CycleTimes[1];
	voice->m_OnTimeMin = p_desc->m_CycleTimes[2];
	voice->m_OnTimeMax = p_desc->m_CycleTimes[3];
	voice->m_FadeInTime = p_desc->m_CycleTimes[4];
	voice->m_FadeOutTime = p_desc->m_CycleTimes[5];

	if (p_desc->m_maxDistance >= 0.0f && p_desc->m_minDistance >= 0.0f) {
		voice->m_maxDistance = p_desc->m_maxDistance;
		voice->m_minDistance = p_desc->m_minDistance;
	}

	voice->m_PlayPending = 1;
	voice->m_JustAdded = 1;
	voice->m_Active = 1;
	voice->m_Finished = 0;
	voice->m_RewindPending = 0;

	cSoundSample* sample = GetSample(p_desc->m_File.Name);
	if (sample) {
		voice->m_Buffer = g_soundDriver->DuplicateBuffer(sample->m_pBuffer);
		voice->m_Frequency = sample->m_Frequency;
		voice->m_pSample = sample;
		sample->m_RefCount++;
	}
}

// FUNCTION: LEGORACERS2 0x4b01e0
void cPS2SoundInterface::SfxRemoveSound(cSoundVoice* p_voice)
{
	if (p_voice) {
		p_voice->Release();
	}
}

// FUNCTION: LEGORACERS2 0x4b01f0
void cPS2SoundInterface::SfxRemoveAllFromObj(cObject* p_owner)
{
	if (p_owner) {
		for (int i = 0; i < c_soundSlots; i++) {
			if (m_Voices[i].m_pOwner == p_owner) {
				m_Voices[i].Release();
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b0220
cSoundVoice* cPS2SoundInterface::SfxGetSound(cObject* p_owner, const String24* p_name)
{
	if (p_owner) {
		for (int i = 0; i < c_soundSlots; i++) {
			cSoundVoice* voice = &m_Voices[i];
			if (voice->m_Active && voice->m_pOwner == p_owner && voice->m_Name == *p_name) {
				return voice;
			}
		}
	}

	// PLUS: most callers use what they get without looking. A sound that had no place is this one: silent, and never in use.
	if (m_Refused) {
		return &m_Voices[c_soundSlots];
	}

	return NULL;
}

// Out of line in the original: the slot points at the extern ret-4 body.
// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cPS2SoundInterface::FlushCache(int)
{
}

// FUNCTION: LEGORACERS2 0x4b0290
int cPS2SoundInterface::GetSoundStatus(int p_index)
{
	DWORD status;
	if (!m_Voices[p_index].m_Buffer) { // PLUS: a sound without a place or without its file
		return 0;
	}
	if (m_Voices[p_index].m_Buffer->GetStatus(&status)) {
		Fatal("Invalid Parameter");
	}

	status &= 0xff;
	return status & DSBSTATUS_PLAYING;
}

// FUNCTION: LEGORACERS2 0x4b02d0
void cPS2SoundInterface::InitVoices()
{
	for (int i = 0; i <= c_soundSlots; i++) {
		cSoundVoice* voice = &m_Voices[i];
		voice->Reset();
		voice->m_Index = i;
	}
	const char* limit = getenv("LR2_SOUND_SLOTS"); // PLUS: from here on
	m_SlotLimit = limit ? atoi(limit) : c_soundSlots;
	m_SlotLimit = m_SlotLimit < 0 ? 0 : m_SlotLimit > c_soundSlots ? c_soundSlots : m_SlotLimit;
	m_MostSounds = 0;
	m_MostSamples = 0;
	m_Refused = 0;
}

// FUNCTION: LEGORACERS2 0x4b0300
void cPS2SoundInterface::ReleaseVoices()
{
	for (int i = 0; i < c_soundSlots; i++) {
		m_Voices[i].Release();
	}
}

// FUNCTION: LEGORACERS2 0x4b0320
cSoundVoice* cPS2SoundInterface::FindFreeVoice()
{
	for (int i = 0; i < m_SlotLimit; i++) {
		cSoundVoice* voice = &m_Voices[i];
		if (!voice->m_Active) {
			if (m_MostSounds <= i) { // PLUS: all before it are in use
				m_MostSounds = i + 1;
			}
			return voice;
		}
	}

	return NULL;
}

// FUNCTION: LEGORACERS2 0x4b0340
cSoundVoice::cSoundVoice()
{
	Reset();
}

// SYNTHETIC: LEGORACERS2 0x4b0370
// cSoundVoiceBase::`scalar deleting destructor'

// SYNTHETIC: LEGORACERS2 0x4b0390
// cSoundVoice::`scalar deleting destructor'

// Zeroes a vector. UNSURE-NAME file-local helper.
static inline void ZeroVector(Vector& p_v) // HELPER-FIT
{
	p_v.x = p_v.y = p_v.z = 0.0f;
}

// FUNCTION: LEGORACERS2 0x4b03b0
void cSoundVoice::Reset()
{
	m_pNext = NULL;
	m_Active = 0;
	m_PlayPending = 0;
	m_Finished = 0;
	m_RewindPending = 0;
	m_JustAdded = 1;
	m_HasOwnerObject = 1;
	m_pOwner = NULL;
	m_Flags = 0;
	{
		String24 name("");
		m_OwnerName = name;
	}
	{
		String24 name("");
		m_Name = name;
	}
	m_Pan = m_Volume = m_Pitch = 1.0f;
	m_OffTimeMin = 0.0f;
	m_OffTimeMax = 0.0f;
	m_OnTimeMin = 0.0f;
	m_OnTimeMax = 0.0f;
	m_FadeInTime = 0.0f;
	m_FadeOutTime = 0.0f;
	m_maxDistance = 150.0f;
	m_minDistance = 30.0f;
	m_pSample = NULL;
	m_Buffer = NULL;
	m_pBuffer3D = 0;
	m_Frequency = 0;
	m_p3DBuffer = 0;
	ZeroVector(m_Direction);
	ZeroVector(m_Position);
	ZeroVector(m_Velocity);
	m_PhaseTime = 0.0f;
	m_FadePhase = eVoiceFade_Waiting;
	m_Gain = 1.0f;
}

// FUNCTION: LEGORACERS2 0x4b04c0
cSoundVoice::~cSoundVoice()
{
	Release();
}

// FUNCTION: LEGORACERS2 0x4b04e0
void cSoundVoice::Release()
{
	ReleaseBuffer();
	Reset();
}

// FUNCTION: LEGORACERS2 0x4b0500
void cSoundVoice::ReleaseBuffer()
{
	if (m_Buffer) {
		g_soundDriver->ReleaseSound(this);
		m_Buffer = NULL;

		if (m_pSample) {
			m_pSample->m_RefCount--;
			if (m_pSample->m_RefCount == 0) {
				m_pSample->Release();
				m_pSample = NULL;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b0550
int cSoundVoice::GetSoundIndex()
{
	return m_Index;
}

// FUNCTION: LEGORACERS2 0x4b0560
void cSoundVoice::SetPosition(float p_x, float p_y, float p_z)
{
	m_Position.x = p_x;
	m_Position.y = p_y;
	m_Position.z = p_z;
}

// FUNCTION: LEGORACERS2 0x4b0580
void cSoundVoice::SetVelocity(float p_x, float p_y, float p_z)
{
	m_Velocity.x = p_x;
	m_Velocity.y = p_y;
	m_Velocity.z = p_z;
}

// FUNCTION: LEGORACERS2 0x4b05a0
void cSoundVoice::SetDirection(float p_x, float p_y, float p_z)
{
	m_Direction.x = p_x;
	m_Direction.y = p_y;
	m_Direction.z = p_z;
}

// FUNCTION: LEGORACERS2 0x4b05c0
void cSoundVoice::SetObjectDistances(float p_unused, float p_minDist)
{
	m_minDistance = p_minDist;
}

// FUNCTION: LEGORACERS2 0x4b05d0
void cSoundVoice::SetPriority(unsigned int p_priority)
{
	m_Flags = (m_Flags & ~0xf) | p_priority;
}

// FUNCTION: LEGORACERS2 0x4b05f0
void cSoundVoice::SetFlags(unsigned int p_flags)
{
	m_Flags = (m_Flags & 0xf) | p_flags;
}

// FUNCTION: LEGORACERS2 0x4b0610
void cSoundVoice::SetOffTimes(float p_min, float p_max)
{
	m_OffTimeMin = p_min;
	m_OffTimeMax = p_max;
}

// FUNCTION: LEGORACERS2 0x4b0630
void cSoundVoice::SetOnTimes(float p_min, float p_max)
{
	m_OnTimeMin = p_min;
	m_OnTimeMax = p_max;
}

// FUNCTION: LEGORACERS2 0x4b0650
void cSoundVoice::SetFadeTimes(float p_fadeIn, float p_fadeOut)
{
	m_FadeInTime = p_fadeIn;
	m_FadeOutTime = p_fadeOut;
}

// FUNCTION: LEGORACERS2 0x4b0670
void cSoundVoice::SetVol(float p_volume, float p_pan)
{
	float volume = p_volume;
	if (p_volume < 0.0f || p_volume > 1.0f) {
		if (p_volume < 0.0f) {
			volume = 0.0f;
		}
		else {
			volume = 1.0f;
		}
	}
	m_Volume = volume;

	float pan = p_pan;
	if (p_pan < 0.0f || p_pan > 1.0f) {
		if (p_pan < 0.0f) {
			pan = 0.0f;
		}
		else {
			pan = 1.0f;
		}
	}
	m_Pan = pan;
}

// FUNCTION: LEGORACERS2 0x4b0700
void cSoundVoice::SetPitch(float p_pitch)
{
	float pitch = p_pitch;
	if (p_pitch < 0.0f || p_pitch > 4.0f) {
		if (p_pitch < 0.0f) {
			pitch = 0.0f;
		}
		else {
			pitch = 4.0f;
		}
	}
	m_Pitch = pitch;
}

// FUNCTION: LEGORACERS2 0x4b0750
void cSoundVoice::StartSound()
{
	m_Finished = 0;
	m_Flags |= 0x10;
	m_PlayPending = 1;
	m_RewindPending = 1;
}

// FUNCTION: LEGORACERS2 0x4b0780
void cSoundVoice::StopSound()
{
	m_Flags &= ~0x10;
}

// FUNCTION: LEGORACERS2 0x4b0790
void cSoundVoice::AllowReverb(int p_flag)
{
	if (p_flag) {
		m_Flags |= 0x100;
	}
	else {
		m_Flags &= ~0x100;
	}
}

// FUNCTION: LEGORACERS2 0x4b07c0
void cPS2SoundInterface::InitSamples()
{
	for (int i = 0; i < 0x100; i++) {
		m_Samples[i].Reset();
	}
}

// FUNCTION: LEGORACERS2 0x4b07e0
void cPS2SoundInterface::ReleaseSamples()
{
	for (int i = 0; i < 0x100; i++) {
		m_Samples[i].Release();
	}
}

// Loaded samples, listeners, and driver shutdown and restart.
// Finds the loaded sample of a file name.
// FUNCTION: LEGORACERS2 0x4b0800
cSoundSample* cPS2SoundInterface::FindSample(const char* p_name)
{
	for (int i = 0; i < 0x100; i++) {
		cSoundSample* sample = &m_Samples[i];
		if (sample->m_InUse != 0 && strcmp(sample->m_Name.Name, p_name) == 0) {
			return sample;
		}
	}

	return 0;
}

// Finds a sample slot that is not in use.
// FUNCTION: LEGORACERS2 0x4b0870
cSoundSample* cPS2SoundInterface::FindFreeSample()
{
	int i = 0;
	cSoundSample* sample = m_Samples;
	for (; i < 0x100; i++, sample++) {
		if (sample->m_InUse == 0) {
			if (m_MostSamples <= i) { // PLUS
				m_MostSamples = i + 1;
			}
			return sample;
		}
	}

	return 0;
}

// Finds or loads the sample of a sound file ("aif" in lower case) and gives the driver the data.
// FUNCTION: LEGORACERS2 0x4b08a0
cSoundSample* cPS2SoundInterface::GetSample(const char* p_file)
{
	if (m_Disabled != 0) {
		return 0;
	}

	sFileName name;
	MakeSampleFileName(name.Name, p_file);
	cSoundSample* sample = FindSample(name.Name);
	if (sample == 0) {
		sample = FindFreeSample();
		if (sample == 0) {
			return 0;
		}

		if (sample->LoadFile(name) == 0) {
			sample->Release();
			return 0;
		}

		sample->m_pBuffer = g_soundDriver->CreateBuffer(sample->m_pData, sample->m_DataSize);
		sample->m_Frequency = g_soundDriver->GetSampleRate(sample->m_pData, sample->m_DataSize);
		sample->FreeFileData();
		sample->m_RefCount = 0;
		sample->m_InUse = 1;
	}

	return sample;
}

// Copies a file name and changes its extension to "aif", in lower case.
// FUNCTION: LEGORACERS2 0x4b09b0
void cPS2SoundInterface::MakeSampleFileName(char* p_dest, const char* p_src)
{
	char* extension = 0;
	memcpy(p_dest, p_src, 0x80);
	for (unsigned int i = 0; i < 0x7e; i++) {
		if (p_dest[i] == 0) {
			break;
		}

		if (p_dest[i] == '.') {
			extension = &p_dest[i + 1];
		}
	}

	if (extension != 0) {
		strcpy(extension, "aif");
	}

	StrToLower(p_dest); // PORT: strlwr
}

// FUNCTION: LEGORACERS2 0x4b0a20
cSoundSample::cSoundSample()
{
	Reset();
}

// FUNCTION: LEGORACERS2 0x4b0a40
void cSoundSample::Reset()
{
	m_InUse = 0;
	m_RefCount = 0;
	m_Name.SetName("");
	m_DataSize = 0;
	m_pData = 0;
	m_pBuffer = 0;
	m_Frequency = 0;
}

// FUNCTION: LEGORACERS2 0x4b0a80
cSoundSample::~cSoundSample()
{
	Release();
}

// FUNCTION: LEGORACERS2 0x4b0a90
void cSoundSample::Release()
{
	if (m_pBuffer != 0) {
		g_soundDriver->DestroyBuffer(&m_pBuffer);
		m_pBuffer = 0;
	}

	FreeFileData();
	Reset();
}

// Reads the sound file into memory (not counted in the heap): m_dataSize is its size and m_data
// the data.
// FUNCTION: LEGORACERS2 0x4b0ad0
int cSoundSample::LoadFile(sFileName p_name)
{
	m_Name = p_name;
	int result = 0;
	cFile file(p_name.Name, tFileRead, &result);
	if (result == 0) {
		return 0;
	}

	m_DataSize = file.Size();
	if (m_DataSize <= 0) {
		return 0;
	}

	cMemorySystem::GetMemorySys()->m_UseCrt = 1;
	m_pData = operator new(m_DataSize);
	cMemorySystem::GetMemorySys()->m_UseCrt = 0;
	if (m_pData == 0) {
		return 0;
	}

	if (file.Read(m_pData, m_DataSize, 1) == 0) {
		return 0;
	}

	file.CloseFile();
	return 1;
}

// Frees the loaded file data.
// FUNCTION: LEGORACERS2 0x4b0bd0
void cSoundSample::FreeFileData()
{
	if (m_pData != 0) {
		cMemorySystem::GetMemorySys()->m_UseCrt = 1;
		operator delete(m_pData);
		cMemorySystem::GetMemorySys()->m_UseCrt = 0;
		m_pData = 0;
		m_DataSize = 0;
	}
}

// Adds a listener (the camera) under an object.
// FUNCTION: LEGORACERS2 0x4b0c20
void cPS2SoundInterface::ListenerAdd(String24* p_name, cObject* p_owner)
{
	cSoundListener* listener = FindFreeListener();
	if (listener != 0) {
		listener->m_Name = *p_name;
		listener->m_Active = 1;
		listener->m_pObject = p_owner;
		m_ListenerCount++;
	}
}

// Removes the listener of an object.
// FUNCTION: LEGORACERS2 0x4b0c60
void cPS2SoundInterface::ListenerRemove(cObject* p_object)
{
	cSoundListener* listener = FindListener(p_object);
	if (listener != 0) {
		listener->m_Active = 0;
		m_ListenerCount--;
		if (m_ListenerCount < 0) {
			Fatal("Invalid amount of listeners <0");
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b0ca0
void cPS2SoundInterface::ListenerPause(cObject* p_object, int p_value)
{
	cSoundListener* listener = FindListener(p_object);
	if (listener != 0) {
		listener->m_Paused = p_value;
	}
}

// FUNCTION: LEGORACERS2 0x4b0cc0
void cPS2SoundInterface::ListenerReverb(cObject* p_object, int p_value)
{
	cSoundListener* listener = FindListener(p_object);
	if (listener != 0) {
		listener->m_Reverb = p_value;
	}
}

// Sets two values of a listener, each limited to 0 - 1.
// FUNCTION: LEGORACERS2 0x4b0ce0
void cPS2SoundInterface::ListenerVol(cObject* p_object, float p_sfxVolume, float p_engineVolume)
{
	cSoundListener* listener = FindListener(p_object);
	if (listener != 0) {
		float sfxVolume = p_sfxVolume;
		if (sfxVolume < 0.0f || sfxVolume > 1.0f) {
			if (sfxVolume < 0.0f) {
				sfxVolume = 0.0f;
			}
			else {
				sfxVolume = 1.0f;
			}
		}
		listener->m_SfxVolume = sfxVolume;
		float engineVolume = p_engineVolume;
		if (engineVolume < 0.0f || engineVolume > 1.0f) {
			if (engineVolume < 0.0f) {
				engineVolume = 0.0f;
			}
			else {
				engineVolume = 1.0f;
			}
		}
		listener->m_EngineVolume = engineVolume;
	}
}

// FUNCTION: LEGORACERS2 0x4b0d80
void cPS2SoundInterface::InitListeners()
{
	int i = 0;
	cSoundListener* listener = m_Listeners;
	for (; i < 8; i++, listener++) {
		listener->Reset();
		listener->m_Index = i;
	}
}

// FUNCTION: LEGORACERS2 0x4b0da0
cSoundListener* cPS2SoundInterface::FindFreeListener()
{
	int i = 0;
	cSoundListener* listener = m_Listeners;
	for (; i < 8; i++, listener++) {
		if (listener->m_Active == 0) {
			return listener;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4b0dc0
cSoundListener* cPS2SoundInterface::FindListener(cObject* p_object)
{
	int i = 0;
	cSoundListener* listener = m_Listeners;
	for (; i < 8; i++, listener++) {
		if (listener->m_Active != 0 && listener->m_pObject == p_object) {
			return listener;
		}
	}

	return 0;
}

// The position of the listener nearest to a position; uninitialised when no listener qualifies.
// FUNCTION: LEGORACERS2 0x4b0df0
void cPS2SoundInterface::GetNearestListenerPosition(const Vector* p_pos, Vector* p_out)
{
	float nearest = 900001000.0f;
	Vector best; // left uninitialised when no listener qualifies
	for (int i = 0; i < 8; i++) {
		Vector pos = *p_pos;
		if (m_Listeners[i].m_Active != 0 && m_Listeners[i].m_Paused == 0 && m_Listeners[i].m_pObject != 0) {
			Vector listener;
			ObjectGetPositionVector(m_Listeners[i].m_pObject, &listener);
			float dx = pos.x - listener.x;
			float dy = pos.y - listener.y;
			float dz = pos.z - listener.z;
			float distance = (dy * dy + dz * dz) + dx * dx; // PORT: grouped as the original
			if (distance < nearest) {
				best = listener;
				nearest = distance;
			}
		}
	}

	*p_out = best;
}

// The listener nearest to a position.
// FUNCTION: LEGORACERS2 0x4b0ed0
void cPS2SoundInterface::FindNearestListener(const Vector* p_pos, cSoundListener** p_out)
{
	float nearest = 1000000000.0f;
	for (int i = 0; i < 8; i++) {
		Vector pos = *p_pos;
		if (m_Listeners[i].m_Active != 0 && m_Listeners[i].m_Paused == 0 && m_Listeners[i].m_pObject != 0) {
			Vector listener;
			ObjectGetPositionVector(m_Listeners[i].m_pObject, &listener);
			float dx = pos.x - listener.x;
			float dy = pos.y - listener.y;
			float dz = pos.z - listener.z;
			float distance = (dy * dy + dz * dz) + dx * dx; // PORT: grouped as the original
			if (distance < nearest) {
				nearest = distance;
				*p_out = &m_Listeners[i];
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4b0f90
int cPS2SoundInterface::HasListeners()
{
	return m_ListenerCount > 0;
}

// FUNCTION: LEGORACERS2 0x4b0fa0
cSoundListener::cSoundListener()
{
	Reset();
}

// FUNCTION: LEGORACERS2 0x4b0fc0
void cSoundListener::Reset()
{
	m_Active = 0;
	m_Paused = 0;
	String24 name("");
	m_pObject = 0;
	m_Name = name;
	m_Reverb = 0;
	m_SfxVolume = 0;
	m_EngineVolume = 0;
}

// The destructor forwards to 0x4b1010, which forwards to the reset (two tail jumps).
// FUNCTION: LEGORACERS2 0x4b1000
cSoundListener::~cSoundListener()
{
	Clear();
}

// FUNCTION: LEGORACERS2 0x4b1010
void cSoundListener::Clear()
{
	Reset();
}

// Shuts the driver down: releases every voice and sample buffer, reports what is still in use and
// deletes the driver.
// FUNCTION: LEGORACERS2 0x4b1020
void cPS2SoundInterface::Suspend()
{
	if (m_Suspended == 0 && m_Disabled == 0) {
		if (m_CommentaryRunning != 0 && m_pCommentaryPlayer != 0) {
			m_pCommentaryPlayer->ReleaseBuffer();
		}

		if (m_UseMusicFiles != 0 && m_pMusicStream != 0) {
			m_pMusicStream->ReleaseBuffer();
		}

		int i;
		for (i = 0; i < c_soundSlots; i++) {
			if (m_Voices[i].m_Active != 0) {
				g_soundDriver->ReleaseSound(&m_Voices[i]);
			}
		}

		for (i = 0; i < 0x100; i++) {
			if (m_Samples[i].m_InUse != 0) {
				g_soundDriver->DestroyBuffer(&m_Samples[i].m_pBuffer);
			}
		}

		for (i = 0; i < c_soundSlots; i++) {
			if (m_Voices[i].m_pBuffer3D != 0 || m_Voices[i].m_Buffer != 0) {
				MyPrintf("Monkeys on fire: %s", m_Voices[i].m_OwnerName.Name);
			}
		}

		for (i = 0; i < 0x100; i++) {
			if (m_Samples[i].m_pBuffer != 0) {
				MyPrintf("Monkeys exploding: %s %x", m_Samples[i].m_Name.Name, m_Samples[i].m_pBuffer);
			}
		}

		cMemorySystem::GetMemorySys()->m_UseCrt = 1;
		if (g_soundDriver != 0) {
			delete g_soundDriver;
			g_soundDriver = 0;
		}

		cMemorySystem::GetMemorySys()->m_UseCrt = 0;
		m_Suspended = 1;
	}
}

// Creates the driver for the current mode again and gives it the buffers of the samples and voices.
// FUNCTION: LEGORACERS2 0x4b1150
void cPS2SoundInterface::Restore()
{
	int i;
	cMemorySystem::GetMemorySys()->m_UseCrt = 1;
	switch (m_Mode) {
	case cSoundInterface::eSoundQuality_Mono:
		g_soundDriver = new cSoundMono(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			m_Disabled = 1;
			if (g_soundDriver) {
				delete g_soundDriver;
				g_soundDriver = NULL;
			}
		}
		break;
	case cSoundInterface::eSoundQuality_Stereo:
		g_soundDriver = new cSoundStereo(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			SetQuality(eSoundQuality_Mono);
		}
		break;
	case cSoundInterface::eSoundQuality_3D:
		g_soundDriver = new cSound3D(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			SetQuality(eSoundQuality_Stereo);
		}
		break;
	case cSoundInterface::eSoundQuality_Off:
		m_Disabled = 1;
		if (g_soundDriver) {
			delete g_soundDriver;
			g_soundDriver = NULL;
		}
		break;
	default:
		g_soundDriver = new cSoundStereo(g_soundHwnd);
		if (!g_soundDriver->m_Ok) {
			SetQuality(eSoundQuality_Mono);
		}
		break;
	}

	cMemorySystem::GetMemorySys()->m_UseCrt = 0;
	if (m_Disabled == 0) {
		for (i = 0; i < 0x100; i++) {
			if (m_Samples[i].m_InUse != 0 && &m_Samples[i] != 0) {
				m_Samples[i].LoadFile(m_Samples[i].m_Name);
				int len = m_Samples[i].m_DataSize;
				m_Samples[i].m_pBuffer = g_soundDriver->CreateBuffer(m_Samples[i].m_pData, len);
				m_Samples[i].FreeFileData();
			}
		}

		for (i = 0; i < c_soundSlots; i++) {
			if (m_Voices[i].m_pSample != 0) {
				m_Voices[i].m_Buffer = g_soundDriver->DuplicateBuffer(m_Voices[i].m_pSample->m_pBuffer);
			}

			if (m_Voices[i].m_Audible != 0) {
				m_Voices[i].StartSound();
			}
		}

		if (m_CommentaryRunning != 0 && m_pCommentaryPlayer != 0) {
			m_pCommentaryPlayer->CreateBuffer((LPDIRECTSOUND) g_soundDriver->m_pDs, 0x5622, 1);
		}

		if (m_UseMusicFiles != 0 && m_pMusicStream != 0) {
			m_pMusicStream->CreateBuffer((IDirectSound*) g_soundDriver->m_pDs, 0x5622, 2);
		}

		m_Suspended = 0;
	}
}

// Defined out of class and last in the unit: an in-class body is emitted earlier and folds differently.
// FUNCTION: LEGORACERS2 0x4b13d0
inline int cPS2SoundInterface::IsSuspended()
{
	return m_Suspended;
}
