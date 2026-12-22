#include "Engine/Sound/Sound Stereo.h"
#include "platform/Sound.h"

#include <math.h>

#include "Engine/Core/maths.h"

// 0x4f04c0 jmp thunk and 0x4f04d0 initialiser for TWOPI (0x6e47f0): see maths.h

// GLOBAL: LEGORACERS2 0x6e47f4
static cPS2SoundInterface* s_sound = 0;

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e47f8
static float s_volumeScale = 0.0f;

// original hand-written asm: the dot product with the sum started from s_volumeScale (0x4f0730's three dots;
// the pointer parameters and the result live in the caller's frame, which is why 0x4f0730 has an ebp frame).
static inline float Dot(const Vector* p_a, const Vector* p_b)
{
	float r;
	__asm {
		mov ecx, p_a
		mov edx, p_b
		fld s_volumeScale
		fld dword ptr [ecx]
		fmul dword ptr [edx]
		fld dword ptr [ecx + 4]
		fmul dword ptr [edx + 4]
		fxch st(1)
		faddp st(2), st
		fld dword ptr [ecx + 8]
		fmul dword ptr [edx + 8]
		fxch st(1)
		faddp st(2), st
		faddp st(1), st
		fstp r
	}
	return r;
}

// FUNCTION: LEGORACERS2 0x4f04e0
cSoundStereo::cSoundStereo(HWND p_hwnd)
{
	m_Ok = 0;
	m_pPrimary = 0;
	m_pDs = 0;
	Init(p_hwnd);
}

// SYNTHETIC: LEGORACERS2 0x4f0510
// cSoundStereo::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4f0530
cSoundStereo::~cSoundStereo()
{
	Shutdown();
}

// FUNCTION: LEGORACERS2 0x4f0550
void cSoundStereo::Init(HWND p_hwnd)
{
	IDirectSound8** ds = &m_pDs;

	if (Platform::SoundCreate(ds)) {
		*ds = 0;
		return;
	}

	if ((*ds)->SetCooperativeLevel(p_hwnd, DSSCL_PRIORITY)) {
		(*ds)->Release();
		return;
	}

	DSBUFFERDESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.dwBufferBytes = 0;
	desc.lpwfxFormat = 0;
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DSBCAPS_PRIMARYBUFFER;
	IDirectSoundBuffer** primary = &m_pPrimary;

	if ((*ds)->CreateSoundBuffer(&desc, primary, 0)) {
		(*ds)->Release();
		return;
	}

	WAVEFORMATEX format;
	memset(&format, 0, sizeof(format));
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = 2;
	format.nSamplesPerSec = 22100;
	format.wBitsPerSample = 16;
	format.cbSize = 0;
	format.nBlockAlign = 4;
	format.nAvgBytesPerSec = 88400;

	if ((*primary)->SetFormat(&format)) {
		(*primary)->Release();
		(*ds)->Release();
		return;
	}

	if ((*primary)->Release()) {
		(*ds)->Release();
		return;
	}

	m_Ok = 1;
	*primary = 0;
}

// FUNCTION: LEGORACERS2 0x4f0690 FOLDED
void cSoundStereo::Shutdown()
{
	if (m_pPrimary) {
		m_pPrimary->Release();
		m_pPrimary = 0;
	}

	if (m_pDs) {
		m_pDs->Release();
		m_pDs = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f0c50 FOLDED
IDirectSoundBuffer* cSoundStereo::CreateBuffer(void* p_wav, int p_unused)
{
	WAVEFORMATEX* format;
	char* data;
	int length;
	int bits;
	void* ptr1;
	DWORD bytes1;
	void* ptr2;
	DWORD bytes2;
	int copied1;
	int copied2;
	IDirectSoundBuffer* buffer;

	ptr1 = 0;
	bytes1 = 0;
	copied1 = 0;
	ptr2 = 0;
	bytes2 = 0;
	copied2 = 0;
	format = 0;
	data = 0;
	length = 0;
	bits = 0;

	if (m_pDs && ParseSoundFile(p_wav, &format, (void**) &data, &length, &bits) && format && data && length > 0) {
		DSBUFFERDESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY;
		desc.dwBufferBytes = length;
		desc.lpwfxFormat = format;

		if (!m_pDs->CreateSoundBuffer(&desc, &buffer, 0)) {
			if (buffer->Lock(0, length, &ptr1, &bytes1, &ptr2, &bytes2, DSBLOCK_ENTIREBUFFER)) {
				buffer->Release();
				return 0;
			}

			if ((int) bytes1 > length) {
				bytes1 = length;
			}

			if (ptr1 && (int) bytes1 > 0) {
				CopySamples(ptr1, data, bytes1, bits);
				length -= bytes1;
				data += bytes1;
				copied1 = bytes1;
			}

			if ((int) bytes2 > length) {
				bytes2 = length;
			}

			if (ptr2 && (int) bytes2 > 0) {
				CopySamples(ptr2, data, bytes2, bits);
				length -= bytes2;
				data += bytes2;
				copied2 = bytes2;
			}

			if (!buffer->Unlock(ptr1, copied1, ptr2, copied2)) {
				return buffer;
			}

			buffer->Release();
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4efd30 FOLDED
void cSoundStereo::DestroyBuffer(IDirectSoundBuffer** p_buf)
{
	if (*p_buf) {
		StopBuffer(*p_buf);
		(*p_buf)->Release();
		*p_buf = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f0e60 FOLDED
IDirectSoundBuffer* cSoundStereo::DuplicateBuffer(IDirectSoundBuffer* p_buf)
{
	if (!p_buf) {
		return 0;
	}

	IDirectSoundBuffer* duplicate;
	if (m_pDs->DuplicateSoundBuffer(p_buf, &duplicate)) {
		return 0;
	}

	m_pDs->Compact();
	return duplicate;
}

// FUNCTION: LEGORACERS2 0x4f06c0
void cSoundStereo::ReleaseSound(cSoundInstance* p_sound)
{
	if (p_sound->m_Buffer) {
		cSoundStereo::StopBuffer(p_sound->m_Buffer);
		p_sound->m_Buffer->Release();
		p_sound->m_Buffer = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4efdd0 FOLDED
int cSoundStereo::VTable0x20(void* p_wav, int p_unused)
{
	WAVEFORMATEX* format = 0;
	char* data = 0;
	int length = 0;

	if (ParseSoundFile(p_wav, &format, (void**) &data, &length, 0) && format && data && length > 0) {
		return format->nSamplesPerSec;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f0ed0 FOLDED
int cSoundStereo::Play(IDirectSoundBuffer* p_buf, int p_loop)
{
	if (!p_buf) {
		return 0;
	}

	if (!cSoundStereo::IsPlaying(p_buf)) {
		if (p_buf->Play(0, 0, p_loop != 0)) {
			return 0;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f06f0
int cSoundStereo::StopBuffer(IDirectSoundBuffer* p_buf)
{
	if (!p_buf) {
		return 0;
	}

	if (IsPlaying(p_buf)) {
		if (p_buf->Stop()) {
			return 0;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f0f20 FOLDED
int cSoundStereo::IsPlaying(IDirectSoundBuffer* p_buf)
{
	DWORD status;

	if (!p_buf) {
		return 0;
	}

	if (p_buf->GetStatus(&status)) {
		return 0;
	}

	return status & DSBSTATUS_PLAYING;
}

// FUNCTION: LEGORACERS2 0x4f0f50 FOLDED
int cSoundStereo::SetFrequency(IDirectSoundBuffer* p_buf, int p_freq)
{
	int result = 1;

	if (!p_buf) {
		return 0;
	}

	if (p_freq < 100) {
		p_freq = 100;
	}
	else if (p_freq > 100000) {
		p_freq = 100000;
	}

	DWORD current;
	if (p_buf->GetFrequency(&current) || (int) current != p_freq) {
		if (p_buf->SetFrequency(p_freq)) {
			result = 0;
		}
	}

	return result;
}

// FUNCTION: LEGORACERS2 0x4f0fb0 FOLDED
int cSoundStereo::Rewind(IDirectSoundBuffer* p_buf)
{
	if (!p_buf) {
		return 0;
	}

	return p_buf->SetCurrentPosition(0) == 0;
}

// FUNCTION: LEGORACERS2 0x4f0730
void cSoundStereo::Update(cSoundInstance* p_sound)
{
	IDirectSoundBuffer* buffer = p_sound->m_Buffer;

	if (buffer) {
		if (!s_sound) {
			s_sound = cSoundInterface::GetSoundSystem(1);
		}

		if (p_sound->m_JustAdded == 1) {
			buffer->SetVolume(-8000);
			return;
		}

		if (p_sound->m_Flags & 0x80) {
			Vector pos;

			if (!p_sound->m_HasOwnerObject) {
				pos = p_sound->m_Position;
			}
			else if (cSoundInterface::ObjectHasPhysics(p_sound->m_pOwner)) {
				cSoundInterface::ObjectGetPositionVector(p_sound->m_pOwner, &pos);
			}
			else {
				pos = p_sound->m_Position;
			}

			cSoundUnk0x34* listener = 0;
			s_sound->FindNearestListener(&pos, &listener);

			if (listener) {
				Vector listenerPos;
				cSoundInterface::ObjectGetPositionVector(listener->m_pObject, &listenerPos);

				Vector delta = pos;
				delta -= listenerPos;

				Vector axis[3];
				cSoundInterface::ObjectGetOrientMat(listener->m_pObject, &axis[0], &axis[1], &axis[2]);

				Vector local;
				local.x = Dot(&delta, &axis[0]);
				local.y = Dot(&delta, &axis[1]);
				local.z = Dot(&delta, &axis[2]);
				delta = local;

				float pan = local.x;

				if (pan != 0.0f) {
					float length = delta.Magnitude();

					if (length != 0.0f) {
						float scale;
						delta.x *= (scale = 1.0f / length);
						delta.y *= scale;
						delta.z *= scale;
					}

					pan = delta.x;
				}

				buffer->SetPan((long) (fabsf(pan) * pan * 10000.0f));

				pos.x = pos.x - listenerPos.x;
				pos.y = pos.y - listenerPos.y;
				pos.z = pos.z - listenerPos.z;

				float dist = pos.Magnitude();
				float range = p_sound->m_minDistance + p_sound->m_maxDistance;
				float ratio = (range - dist) / range;

				if (ratio > 1.0f) {
					ratio = 1.0f;
				}
				else if (ratio < 0.0f) {
					ratio = 0.0f;
				}

				float volume = s_sound->m_SfxVolume * p_sound->m_Gain * p_sound->m_Pan * ratio;
				long db = VolumeToDb(volume);
				buffer->SetVolume(db);
			}
		}
		else {
			long db = VolumeToDb(s_sound->m_SfxVolume * p_sound->m_Pan);
			buffer->SetVolume(db);
		}
	}
}
