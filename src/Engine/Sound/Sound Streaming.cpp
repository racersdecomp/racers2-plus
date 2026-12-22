#include "Engine/Core/Net Play.h"
#include "Engine/Sound/Commentary Player.h"
#include "Engine/Core/maths.h"
#include "Engine/Sound/Sound Device.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Core/Debug Handling.h"

#include <string.h>

// Sound manager: speech commentary queue and the streaming sound buffer (0x4ee6e0 - 0x4eec10).
// The unit starts with the maths.h initialiser (0x4ee6e0 thunk, 0x4ee6f0).

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e47d8
char g_commentaryStarted;

// FUNCTION: LEGORACERS2 0x4ee700
void cPS2SoundInterface::StreamingSFXInit(int p_a, int p_unused1, int p_unused2)
{
	if (m_CommentaryRunning == 1) {
		MyPrintf("SSFX Commentary already running");
		return;
	}

	m_QueueHead = 0;
	m_QueueCount = 0;
	m_pCommentaryPlayer = 0;
	for (int i = 0; i < 8; i++) {
		m_QueueLength[i] = 0;
		m_QueueOffset[i] = 0;
		m_QueueUsed[i] = 0;
	}

	m_pCommentaryPlayer = new cCommentaryPlayer(p_a, (LPDIRECTSOUND) g_soundDriver->m_pDs, /* PORT: mingw IDirectSound8 is a separate type */ 0x5622, 1);
	if (m_pCommentaryPlayer) {
		m_CommentaryRunning = 1;
	}
}

// FUNCTION: LEGORACERS2 0x4ee7a0
void cPS2SoundInterface::StreamingSFXShutDown()
{
	StreamingSFXStop(1);
	delete m_pCommentaryPlayer;
	m_pCommentaryPlayer = 0;
}

// FUNCTION: LEGORACERS2 0x4ee7e0
void cPS2SoundInterface::StreamingSFXVol(float p_volume)
{
	if (m_CommentaryRunning) {
		m_pCommentaryPlayer->SetVolume(p_volume);
	}
}

// FUNCTION: LEGORACERS2 0x4ee800
void cPS2SoundInterface::StreamingSFXPlay(int p_clip, int p_param)
{
	if (m_CommentaryRunning && !NetResim()) { // PLUS: queued when the tick ran the first time
		QueueCommentary(p_clip, p_param);
	}
}

// FUNCTION: LEGORACERS2 0x4ee820
void cPS2SoundInterface::StreamingSFXStop(int p_flush)
{
	if (m_CommentaryRunning) {
		if (p_flush) {
			m_pCommentaryPlayer->Stop();
			m_QueueHead = 0;
			m_QueueCount = 0;
			for (int i = 0; i < 8; i++) {
				m_QueueLength[i] = 0;
				m_QueueOffset[i] = 0;
				m_QueueUsed[i] = 0;
			}
			return;
		}

		m_pCommentaryPlayer->Stop();
		PlayNextCommentary();
	}
}

// FUNCTION: LEGORACERS2 0x4ee880
int cPS2SoundInterface::QueueCommentary(int p_offset, int p_length)
{
	if (m_QueueCount >= 8) {
		return 0;
	}

	int slot = m_QueueHead + m_QueueCount;
	if (slot > 7) {
		slot -= 8;
	}

	m_QueueLength[slot] = p_length;
	m_QueueOffset[slot] = p_offset;
	m_QueueUsed[slot] = 1;
	m_QueueCount++;
	if (!m_pCommentaryPlayer->IsBusy() && !m_pCommentaryPlayer->m_DecoderReady) {
		PlayNextCommentary();
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4ee900
int cPS2SoundInterface::PlayNextCommentary()
{
	if (!m_QueueCount) {
		return 0;
	}

	if (m_pCommentaryPlayer->IsBusy()) {
		return 0;
	}

	m_QueueCount--;
	m_pCommentaryPlayer->Play(m_QueueOffset[m_QueueHead], m_QueueLength[m_QueueHead]);
	m_QueueLength[m_QueueHead] = 0;
	m_QueueOffset[m_QueueHead] = 0;
	m_QueueUsed[m_QueueHead] = 0;
	m_QueueHead++;
	if (m_QueueHead > 7) {
		m_QueueHead -= 8;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4ee9b0
void cPS2SoundInterface::MediaStreamInit(intptr_t p_format) // PORT

{
	m_StreamBufferSize = 0x15888;
	m_StreamWritePos = 0;
	m_StreamPlaying = 0;
	m_StreamActive = 1;
	g_commentaryStarted = 1;

	DSBUFFERDESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = 0x10180;
	desc.dwBufferBytes = m_StreamBufferSize;
	desc.lpwfxFormat = (LPWAVEFORMATEX) p_format;
	if (g_soundDriver->m_pDs->CreateSoundBuffer(&desc, &m_StreamBuffer, NULL) == DS_OK) {
		void* ptr = NULL;
		DWORD size = 0;
		CheckResult(m_StreamBuffer->Lock(0, 0, &ptr, &size, NULL, NULL, DSBLOCK_ENTIREBUFFER));
		ZeroBytes(ptr, size);
		CheckResult(m_StreamBuffer->Unlock(ptr, size, NULL, 0));
		g_soundDriver->m_pDs->Compact();
	}
}

// FUNCTION: LEGORACERS2 0x4eeaa0
void cPS2SoundInterface::MediaStreamShutdown()
{
	m_StreamBuffer->Stop();
	m_StreamBuffer->Release();
	m_StreamPlaying = 0;
	m_StreamWritePos = 0;
}

// FUNCTION: LEGORACERS2 0x4eead0
void cPS2SoundInterface::MediaStreamSample(const void* p_data, int p_size, int p_unused)
{
	if (g_commentaryStarted) {
		if (m_StreamWritePos + p_size >= 0x15888) {
			void* ptr1;
			DWORD size1;
			void* ptr2;
			DWORD size2;
			g_commentaryStarted = 0;
			m_StreamBuffer->Lock(0, m_StreamWritePos, &ptr1, &size1, &ptr2, &size2, DSBLOCK_ENTIREBUFFER);
			CopyBytes(ptr1, m_StreamData, size1);
			if (size2 > 0) {
				CopyBytes(ptr2, m_StreamData + size1, size2);
			}
			m_StreamBuffer->Unlock(ptr1, size1, ptr2, size2);
			m_StreamBuffer->Play(0, 0, DSBPLAY_LOOPING);
			m_StreamPlaying = 1;
			return;
		}

		CopyBytes(m_StreamData + m_StreamWritePos, p_data, p_size);
	}
	else {
		if (m_StreamWritePos + p_size >= 0xac44) {
			m_StreamWritePos = 0;
		}

		CopyBytes(m_StreamData + m_StreamWritePos, p_data, p_size);
	}

	m_StreamWritePos += p_size;
}
