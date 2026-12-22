#include <stdlib.h> // PORT
#include "Engine/Sound/Wav Stream.h"

#include <mmreg.h>

#include "Engine/Core/maths.h"
#include "Engine/Sound/Sound Device.h"

// 0x4f1300 jmp thunk and 0x4f1310 initialiser for TWOPI (0x6e4808): see maths.h

// Data of dxguid.lib, named so reccmp pairs the original's copy.
// GLOBAL: LEGORACERS2 0x5382c8
// IID_IDirectSoundNotify

DWORD __stdcall WavStreamThreadLoop(cWavStream* p_stream, void* p_unused);

#ifdef __EMSCRIPTEN__
// PORT: no threads in the browser. The mixer sets the event as the buffer plays; the refill runs at the next frame
// (port/web/web_compat.cpp).
static void WavStreamRefill(void* p_param)
{
	cWavStream* stream = (cWavStream*) p_param;
	if (stream->m_Playing == 1) {
		stream->FillBuffer(eWavFill_Segments);
	}
}
#else
// Thread entry point.
// FUNCTION: LEGORACERS2 0x4f1320
DWORD __stdcall WavStreamThreadProc(void* p_param)
{
	if (p_param) {
		return WavStreamThreadLoop((cWavStream*) p_param, p_param);
	}

	return 0;
}

// Worker thread: wakes when a buffer segment has been played and refills it.
// FUNCTION: LEGORACERS2 0x4f1340
DWORD __stdcall WavStreamThreadLoop(cWavStream* p_stream, void* p_unused)
{
#ifndef _WIN32 // PORT: no message queue: the destructor sets the event with m_Quit
	while (WaitForSingleObject(p_stream->m_Event, INFINITE) == WAIT_OBJECT_0 && !p_stream->m_Quit) {
		if (p_stream->m_Playing == 1) {
			p_stream->FillBuffer(eWavFill_Segments);
		}
	}
	return 0;
#else
	int quit = 0;

	do {
		switch (MsgWaitForMultipleObjects(1, &p_stream->m_Event, FALSE, INFINITE, QS_ALLEVENTS)) {
		case WAIT_OBJECT_0:
			if (p_stream->m_Playing == 1) {
				p_stream->FillBuffer(eWavFill_Segments);
			}
			break;
		case WAIT_OBJECT_0 + 1:
			MSG msg;
			while (PeekMessage(&msg, 0, 0, 0, PM_REMOVE)) {
				if (msg.message == WM_QUIT) {
					quit = 1;
				}
			}
			break;
		}
	} while (!quit);

	return 0;
#endif
}
#endif

// FUNCTION: LEGORACERS2 0x4f13e0
cWavStream::cWavStream(const char* p_name, int p_loop, IDirectSound* p_ds)
	: m_File(0), m_AsyncEvent(0), m_pDecoder(0), m_ExtraBytes(0), m_pExtra(0), m_pDs(0), m_pBuffer(0), m_Event(0),
	  m_Thread(0), m_Busy(1)
{
	m_Event = CreateEvent(0, FALSE, FALSE, 0);
#ifndef _WIN32
	m_Quit = 0;
#endif
#ifdef __EMSCRIPTEN__
	WebOnEvent(m_Event, WavStreamRefill, this);
#else
	m_Thread = CreateThread(0, 0, WavStreamThreadProc, this, 0, &m_ThreadId);
	SetThreadPriority(m_Thread, THREAD_PRIORITY_HIGHEST);
#endif
	Open(p_name, p_loop, p_ds);
}

// FUNCTION: LEGORACERS2 0x4f1470
cWavStream::~cWavStream()
{
	Close();

#ifndef __EMSCRIPTEN__
	if (m_Thread) {
#ifndef _WIN32
		m_Quit = 1;
		SetEvent(m_Event);
#else
		// PORT: posting fails until the thread has a message queue (its first wait); the original then waited for ever.
		while (!PostThreadMessage(m_ThreadId, WM_QUIT, 0, 0) && WaitForSingleObject(m_Thread, 1) == WAIT_TIMEOUT) {
		}
#endif
		WaitForSingleObject(m_Thread, INFINITE);
		CloseHandle(m_Thread);
		m_Thread = 0;
	}
#endif

	if (m_Event) {
		CloseHandle(m_Event);
		m_Event = 0;
	}
}

// Opens the file and walks its RIFF chunks (fmt, fact, data; the data chunk's position is kept for
// rewinding), then allocates the decoder state and creates the streaming buffer. The chunk tag is
// read into the p_name parameter's own stack slot.
// FUNCTION: LEGORACERS2 0x4f14e0
int cWavStream::Open(const char* p_name, int p_loop, IDirectSound* p_ds)
{
	int flags = 0;
	DWORD chunkSize;
	DWORD riffSize;

	m_File = Platform::FileOpen(p_name, Platform::eOpen_Read);
	if (!m_File) {
		return 0;
	}

	m_FilePos = 0;
	ReadBytes(&p_name, 4);
	if ((DWORD) (uintptr_t) p_name != eRiffId_Riff) {
		return 0;
	}

	ReadBytes(&riffSize, 4);
	ReadBytes(&p_name, 4);
	if ((DWORD) (uintptr_t) p_name != eRiffId_Wave) {
		return 0;
	}

	while (ReadBytes(&p_name, 4)) {
		switch ((DWORD) (uintptr_t) p_name) {
		case eRiffId_Fact:
			ReadBytes(&chunkSize, 4);
			if (chunkSize == 4) {
				ReadBytes(&m_FactSamples, chunkSize);
			}
			else {
				SkipBytes(chunkSize);
			}
			break;
		case eRiffId_Data:
			ReadBytes(&m_DataSize, 4);
			if (m_FormatTag == WAVE_FORMAT_ADPCM) {
				if (m_DataSize % 2 != 0) {
					m_DataSize++;
				}
			}

			flags |= 2;
			m_DataStart = m_FilePos;
			if (flags != 3) {
				SkipBytes(m_DataSize);
			}
			break;
		case eRiffId_Fmt:
			ReadBytes(&chunkSize, 4);
			if (chunkSize > 0xe) {
				ZeroBytes(&m_FormatTag, 0x34);
				if (chunkSize < 0x34) {
					ReadBytes(&m_FormatTag, chunkSize);
					m_ExtraBytes = 0;
				}
				else {
					ReadBytes(&m_FormatTag, 0x34);
					m_ExtraBytes = chunkSize - 0x34;
				}

				if (m_ExtraBytes > 0) {
					m_pExtra = malloc(m_ExtraBytes); // PORT: was GlobalAlloc
					if (!m_pExtra) {
						m_ExtraBytes = 0;
						SkipBytes(0);
					}
					else {
						ReadBytes(m_pExtra, m_ExtraBytes);
					}
				}

				if (m_BitsPerSample != 4) {
					return 0;
				}

				if (m_Channels < 1 || m_Channels > 2) {
					return 0;
				}

				if (m_numCoef > 7) {
					m_numCoef = 7;
				}
			}
			else if (chunkSize == 0xe) {
				ReadBytes(&m_FormatTag, 0xe);
				m_ExtraBytes = 0;
				m_BitsPerSample = 0;
				m_ExtraSize = 0;
			}
			else {
				SkipBytes(chunkSize);
			}

			flags |= 1;
			break;
		}

		if (flags == 3) {
			break;
		}
	}

	int twice = m_SamplesPerBlock * 2;
	m_BlockSamples = twice;
	m_BlockExtraBytes = m_BlockAlign - m_SamplesPerBlock;
	int bytes = m_BlockAlign + sizeof(sAdpcmState) + twice * 2; // PORT: was 0x1c
	m_pDecoder = (sAdpcmState*) malloc(bytes); // PORT: was GlobalAlloc
	if (!m_pDecoder) {
		return 0;
	}

	ZeroBytes(m_pDecoder, bytes);
	Rewind();
	m_pDecoder->m_pCompressed = m_pDecoder->m_Buffer;
	m_pDecoder->m_pDecoded = (short*) (m_pDecoder->m_Buffer + m_BlockAlign);
	int size = m_DataSize;
	int blocks = size / m_BlockAlign;
	m_BlockCount = blocks;
	if (size % m_BlockAlign != 0) {
		m_BlockCount = blocks + 1;
	}

	m_TotalSamples = (size - m_BlockCount * m_BlockExtraBytes) * 2;
	m_WasPlaying = 0;
	m_Playing = 0;
	CreateBuffer(p_ds, 0x5622, 1);
	m_Loop = p_loop;
	m_Busy = 0;
	m_Pending = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4f1800
int cWavStream::Close()
{
	ReleaseBuffer();

	if (m_pDecoder) {
		free(m_pDecoder); // PORT: was GlobalFree
		m_pDecoder = 0;
	}

	if (m_pExtra) {
		free(m_pExtra); // PORT: was GlobalFree
		m_pExtra = 0;
	}

	if (m_AsyncEvent) {
		CloseHandle(m_AsyncEvent);
		m_AsyncEvent = 0;
	}

	Platform::FileClose(m_File);
	m_File = 0;

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f1860
int cWavStream::Play(int p_unused1, int p_unused2)
{
	if (m_pBuffer && !m_Playing) {
		FillBuffer(eWavFill_WholeBuffer);
		m_WasPlaying = 1;
		m_Playing = 1;
		m_pBuffer->SetCurrentPosition(0);
		m_pBuffer->Play(0, 0, DSBPLAY_LOOPING);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f18c0
int cWavStream::Stop()
{
	if (m_Playing == 1) {
		if (m_pBuffer) {
			m_pBuffer->Stop();
		}

		m_WasPlaying = 0;
		m_Playing = 0;
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f1900
int cWavStream::Pause(int p_pause)
{
	if (p_pause == 1) {
		m_WasPlaying = m_Playing;

		if (m_Playing == 1) {
			if (m_pBuffer) {
				m_pBuffer->Stop();
			}

			m_Playing = 0;
			return 1;
		}
	}
	else if (m_WasPlaying == 1) {
		Play(0, -1);
	}

	return 1;
}

// FUNCTION: LEGORACERS2 0x4f1970
int cWavStream::Rewind()
{
	if (m_pDecoder) {
		m_pDecoder->m_Blocks = 0;
		m_pDecoder->m_ReadPos = 0;
		m_pDecoder->m_SamplesDecoded = 0;

		if (m_FilePos != m_DataStart) {
			Platform::FileSeek(m_File, m_DataStart, Platform::eSeek_Set);
		}

		return 1;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f19b0
int cWavStream::StopAndRewind()
{
	Stop();
	Rewind();
	return 1;
}

// FUNCTION: LEGORACERS2 0x4f19d0
int cWavStream::FillBuffer(int p_mode)
{
	volatile LONG* busy = &m_Busy;
	DWORD position;
	void* ptr1;
	DWORD bytes1;
	void* ptr2;
	DWORD bytes2;
	int bytes;

	if (!InterlockedExchange((LONG*) busy, 1)) {
		if (m_pBuffer) {
			if (m_Playing != 1 && p_mode != eWavFill_WholeBuffer) {
				goto done;
			}

			// one reset arm; c2's tail duplication copies it into the not-playing path
			if (p_mode == eWavFill_WholeBuffer) {
				bytes = m_BufferSize;
				m_WritePos = 0;
				m_Pending = 0;
			}
			else if (p_mode == eWavFill_ToPlayCursor) {
				if (m_pBuffer->GetCurrentPosition(&position, 0)) {
					goto done;
				}

				if (position > (DWORD) m_WritePos) {
					bytes = position - m_WritePos;
				}
				else {
					bytes = m_BufferSize - m_WritePos + position;
				}
			}
			else {
				if (p_mode != eWavFill_Segments) {
					goto done;
				}

				int count = (m_Pending + 1) % 8;
				bytes = m_SegmentSize * count;

				for (int i = count - 1; i > 0; i--) {
					InterlockedDecrement(&m_Pending);
				}
			}

			if (bytes > 0 && !m_pBuffer->Lock(m_WritePos, bytes, &ptr1, &bytes1, &ptr2, &bytes2, 0)) {
				if (ptr1) {
					ReadSamples((short*) ptr1, bytes1 >> 1);
				}

				if (ptr2) {
					ReadSamples((short*) ptr2, bytes2 >> 1);
				}

				m_pBuffer->Unlock(ptr1, bytes1, ptr2, bytes2);

				if (p_mode == eWavFill_ToPlayCursor) {
					m_WritePos = position;
				}
				else if (p_mode == eWavFill_Segments) {
					m_WritePos += bytes;

					if ((DWORD) m_WritePos >= (DWORD) m_BufferSize) {
						m_WritePos -= m_BufferSize;
					}
				}
			}
		}

	done:
		InterlockedExchange((LONG*) busy, 0);
		return 1;
	}

	if (p_mode == eWavFill_Segments) {
		InterlockedIncrement(&m_Pending);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4f1bc0
void cWavStream::ReleaseBuffer()
{
	StopAndRewind();

	// PORT: m_Busy stays 1 when the first Open failed: without a buffer there is no refill to wait for.
	while (m_pBuffer && *(volatile LONG*) &m_Busy == 1) { // PORT: volatile, else clang drops the wait
	}

	if (m_pBuffer) {
		m_pBuffer->Release();
		m_pBuffer = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f1c00
void cWavStream::CreateBuffer(IDirectSound* p_ds, int p_unused1, int p_unused2)
{
	IDirectSoundNotify* notify = 0;

	m_pDs = p_ds;
	ZeroBytes(&m_PcmFormat, sizeof(m_PcmFormat));
	m_PcmFormat.nChannels = m_Channels;
	m_PcmFormat.nSamplesPerSec = m_SamplesPerSec;
	m_PcmFormat.nBlockAlign = m_Channels * 2;
	m_PcmFormat.nAvgBytesPerSec = m_PcmFormat.nBlockAlign * m_SamplesPerSec;
	m_PcmFormat.wFormatTag = WAVE_FORMAT_PCM;
	m_PcmFormat.wBitsPerSample = 16;
	m_PcmFormat.cbSize = 0;
	m_SegmentSize = (m_SamplesPerSec >> 4) * m_Channels * 2;
	m_BufferSize = m_SegmentSize * 8;

	DSBUFFERDESC desc;
	ZeroBytes(&desc, sizeof(desc));
	desc.dwBufferBytes = m_BufferSize;
	desc.lpwfxFormat = &m_PcmFormat;
	desc.dwSize = sizeof(desc);
	desc.dwFlags = DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLVOLUME;
	m_pDs->CreateSoundBuffer(&desc, &m_pBuffer, 0);
	m_pBuffer->QueryInterface(IID_IDirectSoundNotify, (void**) &notify);

	DSBPOSITIONNOTIFY positions[8];
	HANDLE event = m_Event;
	int segment = m_SegmentSize;
	for (int i = 0; i < 8; i++) {
		positions[i].dwOffset = (i + 1) * segment - 1;
		positions[i].hEventNotify = event;
	}

	notify->SetNotificationPositions(8, positions);
	notify->Release();
}

// FUNCTION: LEGORACERS2 0x4f1d10
void cWavStream::Reopen(const char* p_name)
{
	Close();
	Open(p_name, m_Loop, m_pDs);
}

// FUNCTION: LEGORACERS2 0x4f1d40
void cWavStream::SetVolume(float p_volume)
{
	if (m_pBuffer) {
		m_pBuffer->SetVolume((LONG) ((p_volume * 4.0f - 4.0f) * 1000.0f));
	}
}

// Tables of the MS ADPCM decoder (step adaptation, then the two prediction coefficient sets).
// GLOBAL: LEGORACERS2 0x54b6b0
static int g_adpcmAdapt[16] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230};
// GLOBAL: LEGORACERS2 0x54b6f0
static int g_adpcmCoef1[7] = {256, 512, 0, 192, 240, 460, 392};
// GLOBAL: LEGORACERS2 0x54b70c
static int g_adpcmCoef2[7] = {0, -256, 0, 64, 0, -208, -232};

// Reads and decodes one ADPCM block into m_decoder->m_decoded (16-bit samples, channels
// interleaved): the block header gives the predictor, step and the first two samples of each
// channel, the 4-bit codes follow.
// FUNCTION: LEGORACERS2 0x4f1d70
void cWavStream::DecodeBlock()
{
	int st[4];
	int channels = m_Channels;
	int mask = channels - 1;
	int total = m_TotalSamples - m_pDecoder->m_SamplesDecoded;
	int count = m_BlockSamples < total ? m_BlockSamples : total;

	int back = -channels;
	int back2 = back * 2;
	int bytes = count / channels + m_BlockExtraBytes;
	ReadBytes(m_pDecoder->m_pCompressed, bytes);
	int header;
	if (m_Channels == 1) {
		st[0] = ((sAdpcmMonoHeader*) m_pDecoder->m_pCompressed)->m_Predictor;
		st[3] = 0;
		st[2] = ((sAdpcmMonoHeader*) m_pDecoder->m_pCompressed)->m_Delta;
		m_pDecoder->m_pDecoded[1] = ((sAdpcmMonoHeader*) m_pDecoder->m_pCompressed)->m_Sample1;
		m_pDecoder->m_pDecoded[0] = ((sAdpcmMonoHeader*) m_pDecoder->m_pCompressed)->m_Sample2;
		header = sizeof(sAdpcmMonoHeader);
	}
	else {
		st[0] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Predictor[0];
		st[1] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Predictor[1];
		st[2] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Delta[0];
		st[3] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Delta[1];
		m_pDecoder->m_pDecoded[2] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Sample1[0];
		m_pDecoder->m_pDecoded[3] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Sample1[1];
		m_pDecoder->m_pDecoded[0] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Sample2[0];
		m_pDecoder->m_pDecoded[1] = ((sAdpcmStereoHeader*) m_pDecoder->m_pCompressed)->m_Sample2[1];
		header = sizeof(sAdpcmStereoHeader);
	}

	if (st[2] & 0x8000) {
		st[2] -= 0x10000;
	}

	if (st[3] & 0x8000) {
		st[3] -= 0x10000;
	}

	bytes -= header;
	unsigned char* src = m_pDecoder->m_pCompressed + header;
	short* p = m_pDecoder->m_pDecoded + m_Channels * 2;
	// split every code byte into two samples, one per 32-bit word
	for (int b = 0; b < bytes; b++) { // PORT: was asm
		p[b * 2] = (short) (src[b] >> 4);
		p[b * 2 + 1] = (short) (src[b] & 0xf);
	}

	for (int n = m_Channels * 2; n < count; p++, n++) {
		int idx = n & mask;
		int nibble = *p;
		int delta = st[idx + 2];
		int step = (g_adpcmAdapt[nibble] * delta) >> 8;
		st[idx + 2] = step;
		if (step < 0x10) {
			st[idx + 2] = 0x10;
		}

		if (nibble & 8) {
			nibble -= 0x10;
		}

		int s1 = p[back];
		int s2 = p[back2];
		int value = ((s2 * g_adpcmCoef2[st[idx]] + s1 * g_adpcmCoef1[st[idx]]) >> 8) + delta * nibble;
		if (value > 0x7fff) {
			value = 0x7fff;
		}
		else if (value < -0x8000) {
			value = -0x8000;
		}

		*p = (short) value;
	}

	m_pDecoder->m_Blocks++;
	m_pDecoder->m_SamplesDecoded += count;
	m_pDecoder->m_SamplesInBlock = count;
}

// FUNCTION: LEGORACERS2 0x4f1fa0
int cWavStream::ReadSamples(short* p_dst, int p_count)
{
	int done = 0;

	while (done < p_count) {
		if (m_pDecoder->m_SamplesDecoded >= m_TotalSamples) {
			if (!m_Loop) {
				ZeroBytes(p_dst + done, (p_count - done) * 2);
				return done;
			}

			Rewind();
		}

		if (m_pDecoder->m_ReadPos == 0) {
			DecodeBlock();
		}

		int count = p_count - done;
		int available = m_pDecoder->m_SamplesInBlock - m_pDecoder->m_ReadPos;
		if (count >= available) {
			count = available;
		}

		CopyBytes(p_dst + done, m_pDecoder->m_pDecoded + m_pDecoder->m_ReadPos, count * 2);
		done += count;
		m_pDecoder->m_ReadPos += count;

		if (m_pDecoder->m_ReadPos >= m_pDecoder->m_SamplesInBlock) {
			m_pDecoder->m_ReadPos -= m_pDecoder->m_SamplesInBlock;
		}
	}

	return done;
}

// FUNCTION: LEGORACERS2 0x4f2070
int cWavStream::ReadBytes(void* p_buffer, DWORD p_size)
{
	int read = Platform::FileRead(m_File, p_buffer, p_size);

	if (read != (int) p_size) {
		return 0;
	}

	m_FilePos += read;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4f20c0
void cWavStream::SkipBytes(int p_count)
{
	Platform::FileSeek(m_File, p_count, Platform::eSeek_Current);
	m_FilePos += p_count;
}
