#ifndef COMMENTARYPLAYER_H
#define COMMENTARYPLAYER_H

#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

#include "platform/Platform.h"

// Vendored Xiph headers (third_party/xiph, libogg 1.0rc2 / libvorbis 1.0rc1).
#include <ogg/ogg.h>
#include <vorbis/codec.h>

// Speech commentary player: streams clips of an Ogg Vorbis file through a looping DirectSound buffer,
// reading through the async read table and decoding with libvorbis (decoder_example.c pattern).
// ogg_stream_state holds 64-bit fields, so the class is 8-byte aligned.
// UNSURE-NAME (PS2 has no counterpart class)
// SIZE 0x42f8
class cCommentaryPlayer {
public:
	cCommentaryPlayer(intptr_t p_file, LPDIRECTSOUND p_dsound, int p_rate, int p_channels); // 0x4f2110
	~cCommentaryPlayer();                                                              // 0x4f2250

	void FillBuffer();                  // top up the DirectSound buffer
	void Play(int p_offset, int p_length); // play the clip at this file offset (-1 length: to the end)
	void Stop();                        // stop and silence the buffer
	void SetVolume(float p_volume);     // 0..1 mapped linearly to -4000..0 (hundredths of dB)
	int IsBusy();                       // a clip still has audio to decode
	void ReadHeaders();                 // read the Vorbis headers and set up the decoder
	void ClearDecoder();                // release the Ogg / Vorbis state
	int Decode(char* p_dest, int p_size); // decode into p_dest, returns bytes (-1 at the end)
	void ReleaseBuffer();               // stop and release the buffer
	void CreateBuffer(LPDIRECTSOUND p_dsound, int p_rate, int p_channels); // recreate the buffer and replay

	int m_DecoderReady;           // 0x00 vorbis_synthesis_init done
	int m_Playing;                // 0x04 buffer started (written only)
	int m_ClipOffset;             // 0x08 file offset of the clip
	int m_ClipLength;             // 0x0c clip length in bytes (written only) UNSURE-NAME
	LPDIRECTSOUNDBUFFER m_Buffer; // 0x10
	int m_ClipActive;             // 0x14 the clip has not run out
	Platform::sFile* m_File;      // 0x18
	int m_FilePos;                // 0x1c offset of the next read
	int m_EndReached;             // 0x20 silence has been written after the clip (written only) UNSURE-NAME
	int m_Volume;                // 0x24 UNSURE-NAME
	char m_Staging[0x2000];       // 0x28 decoded PCM for the DirectSound buffer
	ogg_sync_state m_Sync;        // 0x2028
	ogg_stream_state m_Stream;    // 0x2048
	ogg_page m_Page;              // 0x21b0
	ogg_packet m_Packet;          // 0x21c0
	vorbis_info m_Info;           // 0x21e0
	vorbis_comment m_Comment;     // 0x2200
	vorbis_dsp_state m_Dsp;       // 0x2210
	vorbis_block m_Block;         // 0x2280
	char* m_pReadBuffer;           // 0x22f0 ogg_sync_buffer result
	short m_Pcm[0x1000];          // 0x22f4 interleaved 16-bit samples of one pcmout call
	int m_maxSamplesPerPass;      // 0x42f4 most samples per channel converted at once
};

#endif // COMMENTARYPLAYER_H
