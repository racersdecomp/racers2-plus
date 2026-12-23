#ifndef PLATFORM_SOUND_H
#define PLATFORM_SOUND_H

// Sound, the platform layer's way: a software mixer on an SDL3 audio stream behind the DirectSound 8 interfaces that the
// game's sound code already speaks, so that code is unchanged and the harness compares the same calls. Only what the
// game uses is there; the rest answers E_NOTIMPL. The rules for volume, pan, distance, direction and doppler are
// measured from DirectSound (port/sound_probe.cpp, which also compares the two; port/platform_test.cpp holds them).
//
// Not in Platform.h: these are Windows types (dsound.h). Another system needs its own declarations of them.
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

namespace Platform
{

// In place of DirectSoundCreate8. DSERR_NODRIVER without an audio device. The harness replaces it at its entry point.
HRESULT SoundCreate(IDirectSound8** p_out);

// For tests: before SoundCreate, p_use 0 opens no device, and SoundRender() is the only thing that plays.
void SoundUseDevice(int p_use);

// PLUS: how loud a 3D sound straight ahead at its minimum distance is against a plain one, dB. The default is -7.8, as
// DirectSound has it.
void Sound3DCentre(float p_db);

// PLUS: the mixer turns itself down while the sum's peaks are above p_peak (1 is full scale). 0, the default: never. What is
// above full scale is the system's: Windows turns it down, elsewhere it may be cut off.
void SoundLimit(float p_peak);

// One streamed source beside the game's buffers, for the movies: p_read fills up to p_frames stereo frames (floats, left
// then right) at p_rate and says how many; it is called from the mixer's thread. Full volume, with or without the focus.
// Opens the audio device if the game's sound has not. 0 without a device; the one stream before it stops.
int StreamStart(int p_rate, int (*p_read)(void* p_user, float* p_out, int p_frames), void* p_user);
void StreamStop(void* p_user); // if that is what plays; p_read is not running and will not be called once this returns

// Mixes the next p_frames stereo frames (floats, left then right) at p_rate, and moves the play positions on.
void SoundRender(float* p_out, int p_frames, int p_rate);

// For replays: a hash of what the game has asked of the mixer: the listener and every sound buffer's controls. The
// streamed buffers are left out (their thread runs on its own), and so are the samples and the play positions.
unsigned int SoundStateHash();

// PLUS, for tests: how many of the game's sounds are playing (without the streamed buffers).
int SoundPlaying();

} // namespace Platform

#endif // PLATFORM_SOUND_H
