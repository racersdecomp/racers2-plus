#include "Engine/Core/Net Play.h"
#include "Engine/Sound/Sound 3D.h"
#include "Game Code/Game Control/Plus Settings.h" // PLUS
#include "platform/Sound.h"

#include "Engine/Core/maths.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Core/Debug Handling.h"

#include <dsound.h>
#include <string.h>

// DirectSound 3D sound driver (0x4ef910 - 0x4f04c0). The unit starts with the maths.h initialiser
// (0x4ef910 thunk, 0x4ef920 initialiser). The functions at 0x4efd30, 0x4efdd0, 0x4efe40, 0x4f0e60,
// 0x4f0ed0, 0x4f0f20, 0x4f0fb0 in the vtable are shared with the other drivers.

// Data of dxguid.lib, named so reccmp pairs the original's copies.
// GLOBAL: LEGORACERS2 0x5382b8
// DS3DALG_NO_VIRTUALIZATION

// GLOBAL: LEGORACERS2 0x5382d8
// IID_IDirectSound3DBuffer

// GLOBAL: LEGORACERS2 0x5382e8
// IID_IDirectSound3DListener

// FUNCTION: LEGORACERS2 0x4ef930
cSound3D::cSound3D(HWND p_hwnd)
{
	m_pNotify = 0;
	m_pListener = 0;
	m_pPropertySet = 0;
	m_pSoundBuffer = 0;
	m_pBuffer3D = 0;
	m_pPrimary = 0;
	m_Ok = 0;
	m_pDs = 0;
	cSound3D::Init(p_hwnd);
}

// SYNTHETIC: LEGORACERS2 0x4ef970
// cSound3D::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4ef990
cSound3D::~cSound3D()
{
	cSound3D::Shutdown();
}

// SYNTHETIC: LEGORACERS2 0x4ef9b0
// cSoundDevice::`scalar deleting destructor'

// PLUS: HIGH quality against MEDIUM, dB (the original's HIGH is 14 to 20 under it)
static const float c_plusCentre = -6.5f;

// FUNCTION: LEGORACERS2 0x4ef9d0
void cSound3D::Init(HWND p_hwnd)
{
	IDirectSound8** ds = &m_pDs;

	if (Platform::SoundCreate(ds) >= 0) {
		Platform::Sound3DCentre(PlusSettings::Original() ? -7.8f : c_plusCentre); // PLUS
		if ((*ds)->SetCooperativeLevel(p_hwnd, DSSCL_PRIORITY)) {
			(*ds)->Release();
			return;
		}

		DSBUFFERDESC desc;
		memset(&desc, 0, sizeof(desc));
		desc.dwBufferBytes = 0;
		desc.lpwfxFormat = 0;
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
		LPDIRECTSOUNDBUFFER* primary = &m_pPrimary;

		if ((*ds)->CreateSoundBuffer(&desc, primary, 0)) {
			(*ds)->Release();
			return;
		}

		int result = (*primary)->QueryInterface(IID_IDirectSound3DListener, (void**) &m_pListener);

		if (result) {
			PrintDirectSoundError(result, "DS3d listener creation");
			(*ds)->Release();
			return;
		}

		LPDIRECTSOUND3DLISTENER* listener = &m_pListener;
		(*listener)->SetDopplerFactor(0.75f, DS3D_DEFERRED);
		m_Ok = 1;
	}
}

// FUNCTION: LEGORACERS2 0x4efab0
void cSound3D::Shutdown()
{
	if (m_pPrimary) {
		IUnknown* object = m_pPropertySet;
		if (object) {
			object->Release();
		}

		object = m_pListener;
		if (object) {
			object->Release();
		}

		object = m_pSoundBuffer;
		if (object) {
			object->Release();
		}

		object = m_pBuffer3D;
		if (object) {
			object->Release();
		}

		m_pPrimary->Release();
		m_pPrimary = 0;
	}

	if (m_pDs) {
		m_pDs->Release();
		m_pDs = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4efb20
IDirectSoundBuffer* cSound3D::CreateBuffer(void* p_wav, int p_unused)
{
	WAVEFORMATEX* format;
	char* data;
	int length;
	void* ptr1;
	DWORD bytes1;
	void* ptr2;
	DWORD bytes2;
	int copied1;
	int copied2;
	int bits;
	LPDIRECTSOUNDBUFFER buffer;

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
		desc.dwBufferBytes = length;
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DSBCAPS_CTRL3D | DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLFREQUENCY | DSBCAPS_LOCDEFER;
		desc.lpwfxFormat = format;
		desc.guid3DAlgorithm = DS3DALG_NO_VIRTUALIZATION;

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

			if (buffer->Unlock(ptr1, copied1, ptr2, copied2)) {
				buffer->Release();
			}
			else {
				return buffer;
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4efd30 FOLDED
void cSound3D::DestroyBuffer(IDirectSoundBuffer** p_buf)
{
	if (*p_buf) {
		StopBuffer(*p_buf);
		if (!NetHold(*p_buf)) { // PLUS: netplay may still want it
			(*p_buf)->Release();
		}
		*p_buf = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f0e60 FOLDED
IDirectSoundBuffer* cSound3D::DuplicateBuffer(IDirectSoundBuffer* p_buf)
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

// FUNCTION: LEGORACERS2 0x4efd60
void cSound3D::ReleaseSound(cSoundInstance* p_sound)
{
	cSoundInstance* voice = p_sound;

	if (voice->m_Buffer) {
		StopBuffer(voice->m_Buffer);

		if (voice->m_p3DBuffer) {
			if (!NetHold((void*) voice->m_p3DBuffer)) { // PLUS
				((IUnknown*) voice->m_p3DBuffer)->Release();
			}
			voice->m_p3DBuffer = 0;
		}

		if (voice->m_pBuffer3D) {
			if (!NetHold((void*) voice->m_pBuffer3D)) { // PLUS
				((IUnknown*) voice->m_pBuffer3D)->Release();
			}
			voice->m_pBuffer3D = 0;
		}

		if (!NetHold(voice->m_Buffer)) { // PLUS
				voice->m_Buffer->Release();
			}
		voice->m_Buffer = 0;
	}
}

// The cSoundDevice members shared by the drivers are spread over this unit, Sound Stereo.cpp and Sound Mono.cpp.
// FUNCTION: LEGORACERS2 0x4efdd0 FOLDED
int cSound3D::GetSampleRate(void* p_wav, int p_unused)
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
int cSound3D::Play(IDirectSoundBuffer* p_buf, int p_loop)
{
	if (!p_buf) {
		return 0;
	}

	if (!cSound3D::IsPlaying(p_buf)) {
		if (p_buf->Play(0, 0, p_loop != 0)) {
			return 0;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4efe40 FOLDED
int cSound3D::StopBuffer(IDirectSoundBuffer* p_buf)
{
	if (!p_buf) {
		return 0;
	}

	if (cSound3D::IsPlaying(p_buf)) {
		if (p_buf->Stop()) {
			return 0;
		}
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f0f20 FOLDED
int cSound3D::IsPlaying(IDirectSoundBuffer* p_buf)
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

// FUNCTION: LEGORACERS2 0x4efe80
int cSound3D::SetFrequency(IDirectSoundBuffer* p_buffer, int p_frequency)
{
	int result = 1;

	if (!p_buffer) {
		return 0;
	}

	if (p_frequency < 100) {
		p_frequency = 100;
	}
	else if (p_frequency > 100000) {
		p_frequency = 100000;
	}

	if (p_buffer->SetFrequency(p_frequency)) {
		Fatal("DXS_SetBufferFrequency:IDirectSoundBuffer_SetFrequency, frequency=%d", p_frequency);
		result = 0;
	}

	return result;
}

// GLOBAL: LEGORACERS2 0x6e47e8
static cPS2SoundInterface* s_updateManager = 0;

// The 3D voices use a steeper volume curve than the mono / stereo ones (10, not 4).
// PLUS: with that curve and DirectSound's 7.8 dB off every 3D sound, HIGH quality had the effects 14 to 20 dB under the
// music and MEDIUM. Here the curve is MEDIUM's, and Init sets how far HIGH is under it; /stretch keeps the original's.
static inline LONG VolumeToDb3D(float p_volume)
{
	if (!PlusSettings::Original()) {
		return VolumeToDb(p_volume);
	}
	ExtFloat level = LinearToLogVolume(p_volume); // PORT: not rounded, as in the original
	return (LONG) ((level * 10.0f - 10.0f) * 1000.0f);
}

// FUNCTION: LEGORACERS2 0x4f0fb0 FOLDED
int cSound3D::Rewind(IDirectSoundBuffer* p_buf)
{
	if (!p_buf) {
		return 0;
	}

	return p_buf->SetCurrentPosition(0) == 0;
}

// FUNCTION: LEGORACERS2 0x4efee0
void cSound3D::Update(cSoundInstance* p_sound)
{
	IDirectSoundBuffer* buffer = p_sound->m_Buffer;
	if (!buffer) {
		return;
	}

	if (!s_updateManager) {
		s_updateManager = cSoundInterface::GetSoundSystem(1);
	}

	if (!p_sound->m_pBuffer3D) {
		Create3DBuffer(p_sound);
	}

	IDirectSound3DBuffer* buf3d = (IDirectSound3DBuffer*) p_sound->m_pBuffer3D;
	// One pointer serves as both the nearest listener and the manager's first listener.
	cSoundListener* listener = 0;
	{
	Vector pos;

	if (p_sound->m_Flags & 0x80) {
		if (!buf3d) {
			return;
		}

		if (!p_sound->m_HasOwnerObject) {
			pos = p_sound->m_Position;
		}
		else if (cSoundInterface::ObjectHasPhysics(p_sound->m_pOwner)) {
			cSoundInterface::ObjectGetPositionVector(p_sound->m_pOwner, &pos);
		}
		else {
			pos = p_sound->m_Position;
		}

		s_updateManager->FindNearestListener(&pos, &listener);

		if (listener) {
			if (!listener->m_Index) {
				Vector listenerPos;
				buf3d->SetPosition(pos.x, pos.y, pos.z, DS3D_DEFERRED);
				cSoundInterface::ObjectGetPositionVector(listener->m_pObject, &listenerPos);
				pos.x = pos.x - listenerPos.x;
				pos.y = pos.y - listenerPos.y;
				pos.z = pos.z - listenerPos.z;

				float ratio = (pos.Magnitude() - p_sound->m_maxDistance) * (1.0f / 50.0f); // PORT: times the reciprocal, as VC6 compiled the division
				if (ratio > 1.0f) {
					ratio = 1.0f;
				}
				else if (ratio < 0.0f) {
					ratio = 0.0f;
				}

				p_sound->m_Gain = (1.0f - ratio) * p_sound->m_Gain;
			}
			else {
				Vector mainPos;
				Vector listenerPos;
				cSoundInterface::ObjectGetPositionVector(s_updateManager->m_Listeners[0].m_pObject, &mainPos);
				cSoundInterface::ObjectGetPositionVector(listener->m_pObject, &listenerPos);
				pos.x = pos.x - listenerPos.x;
				pos.y = pos.y - listenerPos.y;
				pos.z = pos.z - listenerPos.z;
				pos.x = mainPos.x + pos.x;
				pos.y = mainPos.y + pos.y;
				pos.z = mainPos.z + pos.z;
				buf3d->SetPosition(pos.x, pos.y, pos.z, DS3D_DEFERRED);
				pos.x = pos.x - mainPos.x;
				pos.y = pos.y - mainPos.y;
				pos.z = pos.z - mainPos.z;

				float dist = pos.Magnitude();
				float range = p_sound->m_minDistance + p_sound->m_maxDistance;
				float ratio = (range - dist) / range;
				if (ratio > 1.0f) {
					ratio = 1.0f;
				}
				else if (ratio < 0.0f) {
					ratio = 0.0f;
				}

				p_sound->m_Gain = ratio * p_sound->m_Gain;
			}

			if (!p_sound->m_HasOwnerObject) {
				pos = p_sound->m_Velocity;
				buf3d->SetVelocity(pos.x, pos.y, pos.z, DS3D_DEFERRED);
			}
			else if (cSoundInterface::ObjectHasPhysics(p_sound->m_pOwner)) {
				if (p_sound->m_Flags & 0x40) {
					cSoundInterface::ObjectGetVelocityVector(p_sound->m_pOwner, &pos);
					buf3d->SetVelocity(pos.x, pos.y, pos.z, DS3D_DEFERRED);
				}
				else {
					listener = &s_updateManager->m_Listeners[0];
					if (listener && listener->m_Active) {
						cSoundInterface::ObjectGetVelocityVector(listener->m_pObject, &pos);
						buf3d->SetVelocity(pos.x, pos.y, pos.z, DS3D_DEFERRED);
					}
				}
			}
		}
	}
	else {
		if (!buf3d) {
			return;
		}

		listener = &s_updateManager->m_Listeners[0];
		if (listener && listener->m_Active) {
			Vector mainPos;
			cSoundInterface::ObjectGetPositionVector(listener->m_pObject, &mainPos);
			buf3d->SetPosition(mainPos.x, mainPos.y, mainPos.z, DS3D_DEFERRED);
			cSoundInterface::ObjectGetVelocityVector(listener->m_pObject, &mainPos);
			buf3d->SetVelocity(mainPos.x, mainPos.y, mainPos.z, DS3D_DEFERRED);
		}
	}
	}
	buffer->SetVolume(VolumeToDb3D(s_updateManager->m_SfxVolume * p_sound->m_Gain * p_sound->m_Pan));
}

// FUNCTION: LEGORACERS2 0x4f02f0
void cSound3D::Create3DBuffer(cSoundInstance* p_voice)
{
	if (p_voice->m_pOwner) {
		IDirectSound3DBuffer** buf3d = &p_voice->m_pBuffer3D;

		if (!p_voice->m_Buffer->QueryInterface(IID_IDirectSound3DBuffer, (void**) buf3d)) {
			if ((p_voice->m_minDistance > p_voice->m_maxDistance) || (p_voice->m_maxDistance < 0.0f) || (p_voice->m_minDistance < 0.0f)) {
				MyPrintf("Sound Distance weirdness: min %f 	max %f OBJECT %s", (double) p_voice->m_minDistance, (double) p_voice->m_maxDistance, p_voice->m_OwnerName.Name);
			}

			(*buf3d)->SetMinDistance(p_voice->m_minDistance, DS3D_DEFERRED);
			(*buf3d)->SetMaxDistance(p_voice->m_maxDistance, DS3D_DEFERRED);
		}
	}
}

// GLOBAL: LEGORACERS2 0x6e47ec
static cPS2SoundInterface* s_soundManager = 0;

// FUNCTION: LEGORACERS2 0x4f03b0
void cSound3D::UpdateListener()
{
	if (!s_soundManager) {
		s_soundManager = cSoundInterface::GetSoundSystem(1);
	}

	if (s_soundManager->HasListeners()) {
		cObject** object = &s_soundManager->m_Listeners[0].m_pObject;
		Vector front;
		Vector top;
		Vector side;

		cSoundInterface::ObjectGetPositionVector(*object, &front);
		LPDIRECTSOUND3DLISTENER listener = m_pListener;

		if (listener) {
			listener->SetPosition(front.x, front.y, front.z, DS3D_DEFERRED);
			cSoundInterface::ObjectGetVelocityVector(*object, &front);
			m_pListener->SetVelocity(front.x, front.y, front.z, DS3D_DEFERRED);
			cSoundInterface::ObjectGetOrientMat(*object, &side, &top, &front);
			m_pListener->SetOrientation(front.x, front.y, front.z, top.x, top.y, top.z, DS3D_DEFERRED);
			listener = m_pListener;
			int result = listener->CommitDeferredSettings();

			if (result) {
				PrintDirectSoundError(result, "DS3D Get3dbufint failed");
				Fatal("commit deferred failed");
			}
		}
	}
}
