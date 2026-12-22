#ifndef SOUNDDEVICE_H
#define SOUNDDEVICE_H

#include <windows.h>
#include <dsound.h>

#include "Engine/Sound/PC Sound Engine.h"

// A playing sound is a cSoundVoice (PC Sound Engine.h); the devices read its position (m_Position),
// owner (m_owner), volume (0x84 m_pan), range (0x88, 0x8c), 0xb4, flags and buffer.
typedef cSoundVoice cSoundInstance;

// Abstract DirectSound device, 0x10 bytes. The names are guesses.
// VTABLE: LEGORACERS2 0x536f8c
class cSoundDevice {
public:
	cSoundDevice() : m_pDs(0), m_pPrimary(0), m_Ok(0) {}
	virtual ~cSoundDevice() {}                                // vtable+0x00 (0x4ef9b0)
	virtual void Init(HWND p_hwnd) = 0;                       // vtable+0x04
	virtual void Shutdown() = 0;                              // vtable+0x08
	virtual IDirectSoundBuffer* CreateBuffer(void* p_wav, int p_unused) = 0; // vtable+0x0c
	virtual void DestroyBuffer(IDirectSoundBuffer** p_buf) = 0; // vtable+0x10
	virtual IDirectSoundBuffer* DuplicateBuffer(IDirectSoundBuffer* p_buf) = 0; // vtable+0x14
	virtual void ReleaseSound(cSoundInstance* p_sound) = 0;   // vtable+0x18
	virtual void UpdateListener() = 0;                        // vtable+0x1c UNSURE-NAME
	virtual int GetSampleRate(void* p_wav, int p_unused) = 0; // vtable+0x20 UNSURE-NAME
	virtual int Play(IDirectSoundBuffer* p_buf, int p_loop) = 0; // vtable+0x24
	virtual int StopBuffer(IDirectSoundBuffer* p_buf) = 0;    // vtable+0x28
	virtual int IsPlaying(IDirectSoundBuffer* p_buf) = 0;     // vtable+0x2c
	virtual int SetFrequency(IDirectSoundBuffer* p_buf, int p_freq) = 0; // vtable+0x30
	virtual int Rewind(IDirectSoundBuffer* p_buf) = 0;        // vtable+0x34
	virtual void Update(cSoundInstance* p_sound) = 0;         // vtable+0x38

	IDirectSound8* m_pDs;               // 0x04
	IDirectSoundBuffer* m_pPrimary;     // 0x08
	int m_Ok;                          // 0x0c
};

// Sound file helpers (Sound Utilities.cpp); all cdecl. ZeroBytes / CopyBytes (zero /
// copy memory) and LinearToLogVolume (linear volume to a log scale): PC Sound Engine.h.
int ParseSoundFile(void* p_wav, WAVEFORMATEX** p_format, void** p_data, int* p_length, int* p_bits); // parse a WAV (RIFF) or AIFF (FORM) image. UNSURE-NAME
void CopySamples(void* p_dst, const void* p_src, int p_count, int p_bits);                       // copy samples (8-bit: sign flip, 16: byte swap). UNSURE-NAME

// DirectX error reporting (0x5032f0): debug-prints the formatted message, the code and its text.
void PrintDirectSoundError(int p_result, const char* p_format, ...); // printf + DirectSoundErrorText(p_result). UNSURE-NAME

// The DirectSound 3D device is cSound3D (Sound 3D.h).

// Linear volume to hundredths of a dB for the 2D (mono / stereo) voices. The 3D voices use their own, steeper
// curve (Sound 3D.cpp).
inline LONG VolumeToDb(float p_volume)
{
	return (LONG) ((LinearToLogVolume(p_volume) * 4.0f - 4.0f) * 1000.0f);
}

#endif // SOUNDDEVICE_H
