#ifndef SOUNDSTEREO_H
#define SOUNDSTEREO_H

#include "Engine/Sound/Sound Device.h"

// DirectSound device with a 22100 Hz 16-bit stereo primary buffer, 0x10 bytes. The name is a guess.
// Created by the sound start-up switch at 0x4af5xx (case 1 and the default case).
// VTABLE: LEGORACERS2 0x536fcc
class cSoundStereo : public cSoundDevice {
public:
	cSoundStereo(HWND p_hwnd);
	virtual ~cSoundStereo();                                                  // vtable+0x00
	virtual void Init(HWND p_hwnd);                                           // vtable+0x04
	virtual void DestroyBuffer(IDirectSoundBuffer** p_buf);                   // vtable+0x10
	virtual void ReleaseSound(cSoundInstance* p_sound);                       // vtable+0x18
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void UpdateListener() {}                                              // vtable+0x1c
	virtual int StopBuffer(IDirectSoundBuffer* p_buf);                        // vtable+0x28
	virtual void Update(cSoundInstance* p_sound);                             // vtable+0x38
	virtual void Shutdown();
	virtual IDirectSoundBuffer* CreateBuffer(void* p_wav, int p_unused);
	virtual IDirectSoundBuffer* DuplicateBuffer(IDirectSoundBuffer* p_buf);
	virtual int GetSampleRate(void* p_wav, int p_unused);
	virtual int Play(IDirectSoundBuffer* p_buf, int p_loop);
	virtual int IsPlaying(IDirectSoundBuffer* p_buf);
	virtual int SetFrequency(IDirectSoundBuffer* p_buf, int p_freq);
	virtual int Rewind(IDirectSoundBuffer* p_buf);
};

#endif // SOUNDSTEREO_H
