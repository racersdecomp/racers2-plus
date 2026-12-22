#ifndef WAVSTREAM_H
#define WAVSTREAM_H

#include "platform/Platform.h"
#include <windows.h>
#include <dsound.h>

// Decoder state, allocated with GlobalAlloc together with the block buffers. The names are guesses.
struct sAdpcmState {
	int m_Blocks;               // 0x00: blocks decoded
	int m_ReadPos;              // 0x04: read position in the decoded samples
	int m_SamplesDecoded;       // 0x08: total samples decoded so far
	int m_SamplesInBlock;       // 0x0c: samples in the current decoded block
	unsigned char* m_pCompressed; // 0x10: compressed block (0x18 bytes into the allocation)
	short* m_pDecoded;           // 0x14: decoded samples (follows the compressed block)
	unsigned char m_Buffer[1];  // 0x18: the compressed block, then the decoded samples
};

// RIFF chunk ids of a .wav file, as little-endian dwords.
enum eRiffId {
	eRiffId_Riff = 0x46464952, // "RIFF"
	eRiffId_Wave = 0x45564157, // "WAVE"
	eRiffId_Fmt = 0x20746d66,  // "fmt "
	eRiffId_Fact = 0x74636166, // "fact"
	eRiffId_Data = 0x61746164  // "data"
};

// What cWavStream::FillBuffer writes (UNSURE-NAME).
enum eWavFillMode {
	eWavFill_ToPlayCursor = 0, // from the write position up to the play cursor
	eWavFill_WholeBuffer = 1,  // the whole buffer, from its start
	eWavFill_Segments = 2      // the segments the notification thread saw played
};

// MS-ADPCM block headers (one and two channels).
#pragma pack(push, 1)
struct sAdpcmMonoHeader {
	unsigned char m_Predictor; // 0x00
	short m_Delta;             // 0x01
	short m_Sample1;           // 0x03
	short m_Sample2;           // 0x05
};

struct sAdpcmStereoHeader {
	unsigned char m_Predictor[2]; // 0x00
	short m_Delta[2];             // 0x02
	short m_Sample1[2];           // 0x06
	short m_Sample2[2];           // 0x0a
};
#pragma pack(pop)

// Streams an MS-ADPCM .wav file into a looping DirectSound buffer from a worker thread, 0xb0 bytes.
// The name is a guess; there are no strings in the unit. Method names are from behaviour (UNSURE-NAME).
// Allocated by the music/commentary code
// around 0x4ef520 (it passes a file name, a loop flag and the IDirectSound interface).
class cWavStream {
public:
	cWavStream(const char* p_name, int p_loop, IDirectSound* p_ds);
	~cWavStream();

	int Open(const char* p_name, int p_loop, IDirectSound* p_ds); // open the file and read its chunks
	int Close();                                                  // close everything
	int Play(int p_unused1, int p_unused2);                      // start playing
	int Stop();                                                  // stop
	int Pause(int p_pause);                                       // pause (1) / resume
	int Rewind();                                                  // rewind the file to the data chunk
	int StopAndRewind();                                                  // stop and rewind
	int FillBuffer(int p_mode);                                          // fill part of the buffer (eWavFillMode)
	void ReleaseBuffer();                                                 // stop and release the buffer
	void CreateBuffer(IDirectSound* p_ds, int p_unused1, int p_unused2); // create the streaming buffer
	void Reopen(const char* p_name);                               // reopen another file
	void SetVolume(float p_volume);                                   // set the volume
	void DecodeBlock();                                                 // decode one ADPCM block
	int ReadSamples(short* p_dst, int p_count);                         // read decoded samples
	int ReadBytes(void* p_buffer, DWORD p_size);                      // ReadFile wrapper
	void SkipBytes(int p_count);                                      // skip bytes in the file

	Platform::sFile* m_File;      // 0x00
	HANDLE m_AsyncEvent;          // 0x04 UNSURE-NAME
	int m_FilePos;                // 0x08
	WORD m_FormatTag;             // 0x0c: ADPCMWAVEFORMAT (0x34 bytes) starts here
	WORD m_Channels;              // 0x0e
	DWORD m_SamplesPerSec;        // 0x10
	DWORD m_AvgBytesPerSec;       // 0x14
	WORD m_BlockAlign;            // 0x18
	WORD m_BitsPerSample;         // 0x1a
	WORD m_ExtraSize;             // 0x1c
	WORD m_SamplesPerBlock;       // 0x1e
	WORD m_numCoef;               // 0x20
	char m_Coefs[0x1e];           // 0x22
	WAVEFORMATEX m_PcmFormat;     // 0x40: format of the streaming buffer (see CreateBuffer)
	sAdpcmState* m_pDecoder;       // 0x54: decoder state block
	DWORD m_FactSamples;          // 0x58
	int m_DataStart;              // 0x5c
	int m_ExtraBytes;             // 0x60
	void* m_pExtra;                // 0x64
	int m_DataSize;               // 0x68
	IDirectSound* m_pDs;           // 0x6c
	IDirectSoundBuffer* m_pBuffer; // 0x70
	int m_BufferSize;             // 0x74
	int m_SegmentSize;            // 0x78
	LONG m_Pending;    // 0x7c
	HANDLE m_Event;               // 0x80
	HANDLE m_Thread;              // 0x84
	DWORD m_ThreadId;             // 0x88
	int m_WritePos;               // 0x8c
#ifndef _WIN32
	volatile int m_Quit;          // PORT: ends the thread (Windows: WM_QUIT)
#endif
	volatile LONG m_Busy;         // 0x90
	volatile int m_Playing;       // 0x94
	volatile int m_WasPlaying;    // 0x98
	int m_Loop;                   // 0x9c
	int m_BlockExtraBytes;          // 0xa0: block align - samples per block (UNSURE-NAME)
	int m_BlockSamples;               // 0xa4: samples per block * 2 (UNSURE-NAME)
	int m_BlockCount;                 // 0xa8: blocks in the data chunk (UNSURE-NAME)
	int m_TotalSamples;               // 0xac: decoded samples in the file (UNSURE-NAME)
};

#endif // WAVSTREAM_H
