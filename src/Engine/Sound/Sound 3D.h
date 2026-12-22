#ifndef SOUND3D_H
#define SOUND3D_H

#include "Engine/Sound/Sound Device.h"

// DirectSound 3D device (0x4ef910 - 0x4f04c0, Sound 3D.cpp): a primary buffer with DSBCAPS_CTRL3D, an
// IDirectSound3DListener driven from the sound manager's first listener object and an
// IDirectSound3DBuffer per voice. UNSURE-NAME: the class name is a guess.
// cSoundDevice is fully abstract (14 pure slots); each driver defines its own copy of every body and the linker folds
// the identical ones (// FUNCTION ... FOLDED annotations).
// VTABLE: LEGORACERS2 0x536f50
// SIZE 0x24
class cSound3D : public cSoundDevice {
public:
	cSound3D(HWND p_hwnd);
	virtual ~cSound3D();                                                // vtable+0x00 (0x4ef970)
	virtual void Init(HWND p_hwnd);                                     // vtable+0x04
	virtual void Shutdown();                                            // vtable+0x08
	virtual IDirectSoundBuffer* CreateBuffer(void* p_wav, int p_unused); // vtable+0x0c
	virtual void DestroyBuffer(IDirectSoundBuffer** p_buf);              // vtable+0x10 (0x4efd30)
	virtual void ReleaseSound(cSoundInstance* p_sound);                 // vtable+0x18
	virtual void VTable0x1c();                                          // vtable+0x1c update the listener
	virtual int SetFrequency(IDirectSoundBuffer* p_buf, int p_freq);    // vtable+0x30
	virtual void Update(cSoundInstance* p_sound);                       // vtable+0x38 per-voice 3D update

	void Create3DBuffer(cSoundInstance* p_sound); // a voice's 3D buffer with its min/max distance. UNSURE-NAME

	IUnknown* m_pNotify;                   // 0x10 (never set) UNSURE-NAME
	IDirectSound3DListener* m_pListener;    // 0x14
	IUnknown* m_pPropertySet;                   // 0x18 UNSURE-NAME
	IUnknown* m_pBuffer3D;                   // 0x1c UNSURE-NAME
	IUnknown* m_pSoundBuffer;                   // 0x20 UNSURE-NAME
	virtual IDirectSoundBuffer* DuplicateBuffer(IDirectSoundBuffer* p_buf);
	virtual int VTable0x20(void* p_wav, int p_unused);
	virtual int Play(IDirectSoundBuffer* p_buf, int p_loop);
	virtual int StopBuffer(IDirectSoundBuffer* p_buf);
	virtual int IsPlaying(IDirectSoundBuffer* p_buf);
	virtual int Rewind(IDirectSoundBuffer* p_buf);
};

#endif // SOUND3D_H
