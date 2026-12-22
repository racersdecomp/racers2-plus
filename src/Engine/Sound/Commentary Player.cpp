#include "Engine/Core/maths.h"
#include "Engine/Sound/Commentary Player.h"
#include "Engine/Sound/PC Sound Engine.h"

// LIBRARY: LEGORACERS2 0x51b1a2
// _exit

#include <stdlib.h>
#include <string.h>

// Speech commentary player (0x4f20f0 - 0x4f2fb0): an Ogg Vorbis file read in 0x1000-byte chunks
// through a small table of async file reads and decoded into a streaming DirectSound buffer.

// SIZE 0x30
struct sAsyncRead {
	int m_active;        // 0x00
	int m_pending;       // 0x04 an overlapped read was issued
	Platform::sFile* m_file; // 0x08
	DWORD m_size;        // 0x0c bytes requested
	DWORD m_done;        // 0x10 bytes transferred
	char* m_buffer;      // 0x14
	char* m_dest;        // 0x18
	OVERLAPPED m_overlapped; // 0x1c
};

// The name's .bss hash bucket must precede TWOPI's, so renaming this moves data.
// GLOBAL: LEGORACERS2 0x6e4810
sAsyncRead g_asyncReadTable[32];


// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x6e4e14
int g_commentaryCount;

// GLOBAL: LEGORACERS2 0x54b728
unsigned int g_commentaryWriteCursor = 0x1000; // IDirectSoundBuffer::Lock offset of the next write. UNSURE-NAME

// An int set to 1 that nothing reads, after the write cursor in .data (this unit or Network.cpp's first
// variable; the layout cannot tell). UNSURE-NAME
// GLOBAL: LEGORACERS2 0x54b72c
int g_commentaryEnabled = 1;

// FUNCTION: LEGORACERS2 0x4f2110
cCommentaryPlayer::cCommentaryPlayer(intptr_t p_file, // PORT: it is the name
	 LPDIRECTSOUND p_dsound, int p_rate, int p_channels)
{
	m_ClipActive = 0;
	m_ClipOffset = 0;
	m_ClipLength = 0;
	m_DecoderReady = 0;
	m_Buffer = 0;
	m_EndReached = 0;
	m_Playing = 0;
	m_maxSamplesPerPass = 0x1000;
	m_File = Platform::FileOpen((LPCSTR) p_file, Platform::eOpen_Read);
	if (!m_File) {
		__builtin_debugtrap(); // PORT: was int 3
		return;
	}

	m_FilePos = 0;
	WAVEFORMATEX format;
	memset(&format, 0, sizeof(format));
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = (WORD) p_channels;
	format.cbSize = 0;
	format.nSamplesPerSec = p_rate;
	format.wBitsPerSample = 16;
	format.nBlockAlign = (WORD) (p_channels * 2);
	format.nAvgBytesPerSec = format.nBlockAlign * p_rate;

	DSBUFFERDESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = 0x10080;
	desc.dwBufferBytes = 0x5622;
	desc.lpwfxFormat = &format;
	if (p_dsound->CreateSoundBuffer(&desc, &m_Buffer, NULL) != DS_OK) {
		__builtin_debugtrap(); // PORT: was int 3
	}

	void* ptr = NULL;
	DWORD size = 0;
	if (m_Buffer->Lock(0, 0, &ptr, &size, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		memset(ptr, 0, size);
		m_Buffer->Unlock(ptr, size, NULL, 0);
	}
}

// FUNCTION: LEGORACERS2 0x4f2250
cCommentaryPlayer::~cCommentaryPlayer()
{
	Stop();
	m_Buffer->Release();
	Platform::FileClose(m_File);
}

// FUNCTION: LEGORACERS2 0x4f2270
void cCommentaryPlayer::FillBuffer()
{
	if (m_DecoderReady) {
		DWORD write = 0;
		DWORD play = 0;
		m_Buffer->GetCurrentPosition(&play, &write);
		unsigned int start = g_commentaryWriteCursor;
		unsigned int end = start + 0x2000;
		if ((play <= start || end <= play) && (start <= play || end <= 0x5622 || end - 0x5622 <= play)) {
			char* staging = &m_Staging[0];
			int decoded = Decode(staging, 0x2000);
			if (decoded <= 0 || !m_ClipActive) {
				DWORD* clear = (DWORD*) staging;
				for (int n = 0x800; n != 0; n--) {
					*clear++ = 0;
				}
				m_EndReached = 1;
				void* ptr1;
				DWORD size1;
				void* ptr2;
				DWORD size2;
				if (m_Buffer->Lock(g_commentaryWriteCursor, 0x2000, &ptr1, &size1, &ptr2, &size2, 0) == DS_OK) {
					CopyBytes(ptr1, staging, size1);
					g_commentaryWriteCursor += size1;
					if (size2) {
						CopyBytes(ptr2, &m_Staging[size1], size2);
						g_commentaryWriteCursor = size2;
					}
					m_Buffer->Unlock(ptr1, size1, ptr2, size2);
				}
				if (g_commentaryWriteCursor >= 0x5622) {
					g_commentaryWriteCursor = 0;
				}
				m_ClipActive = 0;
			}
			else {
				void* ptr1;
				DWORD size1;
				void* ptr2;
				DWORD size2;
				if (m_Buffer->Lock(g_commentaryWriteCursor, decoded, &ptr1, &size1, &ptr2, &size2, 0) == DS_OK) {
					CopyBytes(ptr1, staging, size1);
					g_commentaryWriteCursor += size1;
					if (size2) {
						CopyBytes(ptr2, &m_Staging[size1], size2);
						g_commentaryWriteCursor = size2;
					}
					m_Buffer->Unlock(ptr1, size1, ptr2, size2);
				}
				else {
					__builtin_debugtrap(); // PORT: was int 3
				}
				if (g_commentaryWriteCursor >= 0x5622) {
					g_commentaryWriteCursor = 0;
					return;
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4f2450
void cCommentaryPlayer::Play(int p_offset, int p_length)
{
	if (p_length == -1) {
		p_length = (int) Platform::FileSize(m_File);
		if (p_length == -1) {
			__builtin_debugtrap(); // PORT: was int 3
		}
	}

	m_ClipActive = 1;
	m_EndReached = 0;
	m_ClipOffset = p_offset;
	m_ClipLength = p_length;
	Platform::FileSeek(m_File, p_offset, Platform::eSeek_Set);
	m_FilePos = p_offset;
	if (m_DecoderReady) {
		ClearDecoder();
	}
	if (!m_DecoderReady) {
		ReadHeaders();
	}
	FillBuffer();
	if (m_Buffer->Play(0, 0, DSBPLAY_LOOPING)) {
		__builtin_debugtrap(); // PORT: was int 3
	}
	m_Playing = 1;
}

// FUNCTION: LEGORACERS2 0x4f24e0
void cCommentaryPlayer::Stop()
{
	m_Playing = 0;
	m_Buffer->Stop();
	void* ptr = NULL;
	DWORD size = 0;
	if (m_Buffer->Lock(0, 0, &ptr, &size, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		memset(ptr, 0, size);
		m_Buffer->Unlock(ptr, size, NULL, 0);
	}
}

// FUNCTION: LEGORACERS2 0x4f2560
void cCommentaryPlayer::SetVolume(float p_volume)
{
	m_Buffer->SetVolume((long) (((p_volume * 4.0f) - 4.0f) * 1000.0f));
}

// FUNCTION: LEGORACERS2 0x4f2590
int cCommentaryPlayer::IsBusy()
{
	return m_ClipActive;
}

// FUNCTION: LEGORACERS2 0x4f25a0
int StartRead(Platform::sFile* p_file, int p_unused, void* p_dest, DWORD p_size)
{
	int i;
	sAsyncRead* entry;
	for (i = 0; i < 32; i++) {
		if (!g_asyncReadTable[i].m_active) {
			goto found;
		}
	}
	return -1;

found:
	entry = &g_asyncReadTable[i];
	entry->m_file = p_file;
	entry->m_size = p_size;
	entry->m_dest = (char*) p_dest;
	entry->m_pending = 0;
	if (!p_dest) {
		entry->m_dest = entry->m_buffer;
	}
	entry->m_active = 1;
	int read = Platform::FileRead(p_file, entry->m_buffer, p_size);
	entry->m_done = read > 0 ? read : 0;
	if (read < 0) {
		return -1;
	}
	return i;
}

// FUNCTION: LEGORACERS2 0x4f2610
int FinishRead(int p_index, DWORD* p_size)
{
	*p_size = 0;
	if (p_index < 0) {
		return 0;
	}

	sAsyncRead* entry = &g_asyncReadTable[p_index];
	if (entry->m_dest != entry->m_buffer) {
		CopyBytes(entry->m_dest, entry->m_buffer, entry->m_done);
	}
	*p_size = entry->m_done;
	entry->m_active = 0;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4f2690
int CountActiveReads()
{
	int count = 0;
	for (int i = 0; i < 32; i++) {
		if (g_asyncReadTable[i].m_active == 1) {
			count++;
		}
	}
	return count;
}

// FUNCTION: LEGORACERS2 0x4f26b0
int PollFinishedRead(int* p_index)
{
	int i;
	sAsyncRead* entry;
	for (i = *p_index; i < 32; i++) {
		entry = &g_asyncReadTable[i];
		if (entry->m_active == 1) {
			goto found; // PORT: reads are never overlapped, so an active one is done
		}
	}
	return 0;

found:
	entry->m_active = 0;
	*p_index = i;
	return 1;
}

// FUNCTION: LEGORACERS2 0x4f2730
sAsyncRead* GetRead(int p_index)
{
	return &g_asyncReadTable[p_index];
}

// FUNCTION: LEGORACERS2 0x4f2740
void cCommentaryPlayer::ReadHeaders()
{
	DWORD bytes;
	ogg_sync_state* sync = &m_Sync;
	ogg_sync_init(sync);
	char* buffer = ogg_sync_buffer(sync, 0x1000);
	m_pReadBuffer = buffer;
	if (!FinishRead(StartRead(m_File, m_FilePos, buffer, 0x1000), &bytes)) {
		return;
	}
	m_FilePos += bytes;
	ogg_sync_wrote(sync, bytes);
	ogg_page* page = &m_Page;
	if (ogg_sync_pageout(sync, page) != 1) {
		if ((unsigned int) bytes < 0x1000) {
			return;
		}
		exit(1);
	}
	ogg_stream_state* stream = &m_Stream;
	ogg_stream_init(stream, ogg_page_serialno(page));
	vorbis_info_init(&m_Info);
	vorbis_comment_init(&m_Comment);
	if (ogg_stream_pagein(stream, page) < 0) {
		exit(1);
	}
	ogg_packet* packet = &m_Packet;
	if (ogg_stream_packetout(stream, packet) != 1) {
		exit(1);
	}
	if (vorbis_synthesis_headerin(&m_Info, &m_Comment, packet) < 0) {
		exit(1);
	}

	int i = 0;
	while (i < 2) {
		while (i < 2) {
			int result = ogg_sync_pageout(&m_Sync, &m_Page);
			if (result == 0) {
				break;
			}
			if (result == 1) {
				ogg_stream_pagein(&m_Stream, &m_Page);
				while (i < 2) {
					result = ogg_stream_packetout(&m_Stream, packet);
					if (result == 0) {
						break;
					}
					if (result < 0) {
						exit(1);
					}
					vorbis_synthesis_headerin(&m_Info, &m_Comment, packet);
					i++;
				}
			}
		}
		buffer = ogg_sync_buffer(&m_Sync, 0x1000);
		m_pReadBuffer = buffer;
		if (!FinishRead(StartRead(m_File, m_FilePos, buffer, 0x1000), &bytes)) {
			__builtin_debugtrap(); // PORT: was int 3
			return;
		}
		m_FilePos += bytes;
		if (bytes == 0 && i < 2) {
			exit(1);
		}
		ogg_sync_wrote(&m_Sync, bytes);
	}

	m_maxSamplesPerPass = 0x1000 / m_Info.channels;
	vorbis_dsp_state* dsp = &m_Dsp;
	vorbis_synthesis_init(dsp, &m_Info);
	vorbis_block_init(dsp, &m_Block);
	m_DecoderReady = 1;
}

// FUNCTION: LEGORACERS2 0x4f2990
void cCommentaryPlayer::ClearDecoder()
{
	m_DecoderReady = 0;
	ogg_stream_clear(&m_Stream);
	vorbis_block_clear(&m_Block);
	vorbis_dsp_clear(&m_Dsp);
	vorbis_comment_clear(&m_Comment);
	vorbis_info_clear(&m_Info);
	ogg_sync_clear(&m_Sync);
}

// libvorbis os.h vorbis_ftoi: the product goes through a double, then fistp.
inline int vorbis_ftoi(double p_f)
{
	return (int) __builtin_lrint(p_f); // PORT: was fistp
}

// Decodes one packet of the stream into p_dest. Sets p_full when p_dest cannot take more: the caller
// then returns at once.
inline void DecodePacket(cCommentaryPlayer* p_this, char* p_dest, int p_size, int& p_done, bool& p_full, float**& pcm, int& ch)
{
	if (vorbis_synthesis(&p_this->m_Block, &p_this->m_Packet) == 0) {
		vorbis_synthesis_blockin(&p_this->m_Dsp, &p_this->m_Block);
	}
	int samples = vorbis_synthesis_pcmout(&p_this->m_Dsp, NULL);
	if (samples >= p_this->m_maxSamplesPerPass) {
		samples = p_this->m_maxSamplesPerPass;
	}
	if (p_done + samples * p_this->m_Info.channels * 2 > p_size) {
		p_full = true;
	}
	while ((samples = vorbis_synthesis_pcmout(&p_this->m_Dsp, &pcm)) > 0) {
		if (p_full) {
			return;
		}
		int bout = samples;
		if (bout >= p_this->m_maxSamplesPerPass) {
			bout = p_this->m_maxSamplesPerPass;
		}
		for (ch = 0; ch < p_this->m_Info.channels; ch++) {
			float* src = pcm[ch];
			short* out = &p_this->m_Pcm[ch];
			for (int n = bout; n > 0; n--) {
				int value = vorbis_ftoi(32767.0f * *src);
				if (value > 0x7fff) {
					value = 0x7fff;
				}
				else if (value < -0x8000) {
					value = -0x8000;
				}
				*out = (short) value;
				src++;
				out += p_this->m_Info.channels;
			}
		}
		CopyBytes(p_dest + p_done, p_this->m_Pcm, bout * p_this->m_Info.channels * 2);
		p_done += bout * p_this->m_Info.channels * 2;
		vorbis_synthesis_read(&p_this->m_Dsp, bout);
	}
}

// FUNCTION: LEGORACERS2 0x4f29f0
int cCommentaryPlayer::Decode(char* p_dest, int p_size)
{
	int eof = 0;
	int done = 0;
	bool full = false;
	float** pcmA;
	// Both decode loops share one channel counter and pcmB stays inside the page loop: the stack layout
	// depends on it.
	int ch;

	// Packets left in the stream from the previous call come first.
	while (ogg_stream_packetpeek(&m_Stream, NULL) == 1) {
		int result = ogg_stream_packetout(&m_Stream, &m_Packet);
		if (result == 0) {
			break;
		}
		if (result < 0) {
			continue;
		}
		DecodePacket(this, p_dest, p_size, done, full, pcmA, ch);
		if (full) {
			return done;
		}
	}

	// libvorbis decoder_example: pages until the stream ends.
	while (!eof) {
		while (!eof) {
			int result = ogg_sync_pageout(&m_Sync, &m_Page);
			if (result == 0) {
				break;
			}
			if (result >= 0) {
				ogg_stream_pagein(&m_Stream, &m_Page);
				while (1) {
					float** pcmB;
					result = ogg_stream_packetout(&m_Stream, &m_Packet);
					if (result == 0) {
						break;
					}
					if (result < 0) {
						continue;
					}
					DecodePacket(this, p_dest, p_size, done, full, pcmB, ch);
					if (full) {
						return done;
					}
				}
				if (ogg_page_eos(&m_Page)) {
					eof = 1;
				}
			}
		}

		if (!eof) {
			// Need more data: keep one 0x1000-byte read in flight and feed the finished ones.
			if (CountActiveReads() < 1) {
				StartRead(m_File, m_FilePos, NULL, 0x1000);
			}
			m_FilePos += 0x1000;
			int index = 0;
			while (PollFinishedRead(&index) == 1) {
				sAsyncRead* read = GetRead(index);
				int bytes = read->m_done;
				if (bytes == 0) {
					eof = 1;
				}
				else {
					m_pReadBuffer = ogg_sync_buffer(&m_Sync, 0x1000);
					CopyBytes(m_pReadBuffer, read->m_buffer, read->m_done);
					ogg_sync_wrote(&m_Sync, bytes);
				}
			}
		}
	}

	if (done == 0) {
		return -1;
	}
	else {
		return done;
	}
}

// FUNCTION: LEGORACERS2 0x4f2ea0
void cCommentaryPlayer::ReleaseBuffer()
{
	Stop();
	m_Buffer->Release();
	m_Buffer = 0;
}

// FUNCTION: LEGORACERS2 0x4f2ec0
void cCommentaryPlayer::CreateBuffer(LPDIRECTSOUND p_dsound, int p_rate, int p_channels)
{
	WAVEFORMATEX format;
	memset(&format, 0, sizeof(format));
	format.wBitsPerSample = 16;
	format.cbSize = 0;
	format.nChannels = (WORD) p_channels;
	format.nSamplesPerSec = p_rate;
	format.nBlockAlign = (WORD) (p_channels * 2);
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nAvgBytesPerSec = format.nBlockAlign * p_rate;

	DSBUFFERDESC desc;
	memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	desc.dwFlags = 0x10080;
	desc.dwBufferBytes = 0x5622;
	desc.lpwfxFormat = &format;
	if (p_dsound->CreateSoundBuffer(&desc, &m_Buffer, NULL) != DS_OK) {
		__builtin_debugtrap(); // PORT: was int 3
	}

	void* ptr = NULL;
	DWORD size = 0;
	if (m_Buffer->Lock(0, 0, &ptr, &size, NULL, NULL, DSBLOCK_ENTIREBUFFER) == DS_OK) {
		memset(ptr, 0, size);
		m_Buffer->Unlock(ptr, size, NULL, 0);
	}
	Play(0, -1);
}
