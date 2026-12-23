#ifndef SOUNDMANAGER_H
#define SOUNDMANAGER_H

#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>

#include "Engine/Core/maths.h"
#include "Engine/Core/Misc.h"

// Sound manager: mixes and positions sound effects ("SSFX" in its strings), owns a sound driver and
// plays through DirectSound buffers. cSoundInterface::GetSoundSystem is its accessor.

class cObject;

// Sound output back end (cSoundDevice, Sound Device.h), chosen by cPS2SoundInterface's mode: cSoundMono
// (0x4f0aa0), cSoundStereo (0x4f04e0) or the 3D device cSound3D (Sound 3D.h).
class cSoundDevice;

// Loaded sound sample, 0x100 of them in cPS2SoundInterface (methods at 0x4b0a20 - 0x4b0bd0).
// SIZE 0x98
class cSoundSample {
public:
	cSoundSample();  // 0x4b0a20
	~cSoundSample(); // 0x4b0a80

	void Reset(); // reset
	void Release(); // release
	int LoadFile(sFileName p_name); // read the file into m_data (the name is passed by value)
	void FreeFileData(); // free the loaded file

	int m_RefCount;      // 0x00
	sFileName m_Name;    // 0x04
	int m_InUse; // 0x84 the slot holds a loaded sample
	int m_DataSize; // 0x88 size of the file data
	void* m_pData; // 0x8c file data, freed once the DirectSound buffer has a copy
	IDirectSoundBuffer* m_pBuffer; // 0x90 the sample's DirectSound buffer; voices play duplicates
	int m_Frequency;     // 0x94
};

// SIZE 0x34 (methods at 0x4b0fa0 - 0x4b1010)
class cSoundListener { // UNSURE-NAME
public:
	cSoundListener();  // 0x4b0fa0
	~cSoundListener(); // 0x4b1000

	void Reset(); // reset
	void Clear(); // calls Reset (the destructor's body)

	int m_Active;     // 0x00
	int m_Paused;     // 0x04
	int m_Index;     // 0x08
	String24 m_Name;    // 0x0c
	cObject* m_pObject; // 0x24 the object the listener follows
	float m_SfxVolume;   // 0x28 UNSURE-NAME
	float m_EngineVolume;   // 0x2c UNSURE-NAME
	int m_Reverb;     // 0x30
};

// cSoundVoice::m_FadePhase, the phase of the on / off cycle. UNSURE-NAME.
enum eVoiceFade { eVoiceFade_Waiting, eVoiceFade_Out, eVoiceFade_In };

// Interface of a playing sound. Only the destructor is not pure.
// VTABLE: LEGORACERS2 0x535b8c
class cSoundVoiceBase {
public:
	virtual ~cSoundVoiceBase() {}
	virtual void SetPriority(unsigned int p_priority) = 0;
	virtual void SetFlags(unsigned int p_flags) = 0;
	virtual void SetOffTimes(float p_min, float p_max) = 0;
	virtual void SetOnTimes(float p_min, float p_max) = 0;
	virtual void SetFadeTimes(float p_fadeIn, float p_fadeOut) = 0;
	virtual void SetVol(float p_volume, float p_pan) = 0;
	virtual void SetPitch(float p_pitch) = 0;
	virtual void SetPosition(float p_x, float p_y, float p_z) = 0;
	virtual void SetVelocity(float p_x, float p_y, float p_z) = 0;
	virtual void SetDirection(float p_x, float p_y, float p_z) = 0;
	virtual void SetObjectDistances(float p_unused, float p_minDist) = 0;
	virtual int GetSoundIndex() = 0;
	virtual void StartSound() = 0;
	virtual void StopSound() = 0;
	virtual void AllowReverb(int p_flag) = 0;
};

// PLUS: how many sounds can be loaded at once, playing or not. The original has 0x200, and a race of eight comes near that (PLUS.md "The table
// of sounds"). netplay.cpp keeps as many.
enum { c_soundSlots = 0x400 };

// One of the c_soundSlots voices in cPS2SoundInterface.
// VTABLE: LEGORACERS2 0x535b4c
// SIZE 0xd8
class cSoundVoice : public cSoundVoiceBase {
public:
	cSoundVoice();
	~cSoundVoice();

	void SetPriority(unsigned int p_priority);           // vtable+0x04
	void SetFlags(unsigned int p_flags);              // vtable+0x08
	void SetOffTimes(float p_min, float p_max);          // vtable+0x0c
	void SetOnTimes(float p_min, float p_max);          // vtable+0x10
	void SetFadeTimes(float p_fadeIn, float p_fadeOut);   // vtable+0x14
	void SetVol(float p_volume, float p_pan);       // vtable+0x18
	void SetPitch(float p_pitch);                     // vtable+0x1c
	void SetPosition(float p_x, float p_y, float p_z);   // vtable+0x20
	void SetVelocity(float p_x, float p_y, float p_z);   // vtable+0x24
	void SetDirection(float p_x, float p_y, float p_z);   // vtable+0x28
	void SetObjectDistances(float p_unused, float p_minDist);   // vtable+0x2c
	int GetSoundIndex();                                   // vtable+0x30
	void StartSound();                                  // vtable+0x34 play
	void StopSound();                                  // vtable+0x38 stop
	void AllowReverb(int p_flag);                        // vtable+0x3c

	void Reset(); // reset
	void Release(); // release and reset
	void ReleaseBuffer(); // release the DirectSound buffers and drop the sample reference

	Vector m_Velocity; // 0x04 IDirectSound3DBuffer::SetVelocity
	Vector m_Position; // 0x10 IDirectSound3DBuffer::SetPosition
	Vector m_Direction;             // 0x1c
	int m_Index;                 // 0x28
	int m_Active;                // 0x2c
	int m_PlayPending; // 0x30 Play() on the next update
	int m_Finished; // 0x34 a one-shot that was cut off; not mixed again until StartSound
	int m_Audible; // 0x38 among the m_maxVoices chosen this frame
	int m_RewindPending; // 0x3c SetCurrentPosition(0) on the next update (not for loops)
	int m_JustAdded; // 0x40 first update: mute, then look up the owner by name
	cObject* m_pOwner;            // 0x44
	int m_HasOwnerObject; // 0x48 0 for the owner name "NON C OBJECT"
	String24 m_OwnerName;         // 0x4c
	String24 m_Name;              // 0x64
	float m_Pitch;               // 0x7c
	float m_Volume;              // 0x80
	float m_Pan;                 // 0x84
	float m_maxDistance; // 0x88 IDirectSound3DBuffer::SetMaxDistance
	float m_minDistance; // 0x8c IDirectSound3DBuffer::SetMinDistance
	float m_OffTimeMin; // 0x90 SetOffTimes
	float m_OffTimeMax; // 0x94
	float m_OnTimeMin; // 0x98 SetOnTimes
	float m_OnTimeMax; // 0x9c
	float m_FadeInTime; // 0xa0 SetFadeTimes
	float m_FadeOutTime; // 0xa4
	float m_PhaseDuration; // 0xa8 length of the current on / off / fade phase
	float m_PhaseTime; // 0xac time spent in the phase
	int m_FadePhase; // 0xb0 eVoiceFade
	float m_Gain; // 0xb4 fade and distance attenuation, multiplied into the volume
	unsigned int m_Flags;        // 0xb8
	cSoundSample* m_pSample;      // 0xbc
	LPDIRECTSOUNDBUFFER m_Buffer; // 0xc0
	IDirectSound3DBuffer* m_pBuffer3D; // 0xc4 QueryInterface of m_buffer
	intptr_t m_p3DBuffer;          // 0xc8 UNSURE-NAME PORT: holds an interface pointer
	int m_Frequency;             // 0xcc
	cSoundVoice* m_pNext;         // 0xd0
	float m_Distance;            // 0xd4
};

// Description of a sound effect, the argument of cPS2SoundInterface::SfxAddSound (PS2 sInitSoundEffect).
// The type name affects the .bss order of function-local statics of this type, so renaming it moves bytes.
// SIZE 0x118
struct sInitSoundEffect {
	// p_positional is 0 for sounds with no place in the world (start lights, the HUD's "Power spin").
	sInitSoundEffect(const String24& p_name, const sFileName& p_file, const String24& p_ownerName, int p_positional = 1)
		: m_OwnerName(p_ownerName), m_Name(p_name), m_File(p_file), m_Volume(1.0f), m_Pan(1.0f), m_Pitch(1.0f),
		  m_UseOwnerVelocity(0), m_Positional(p_positional), m_Reverb(1), m_Priority(5), m_minDistance(30.0f), m_maxDistance(150.0f), m_AutoStart(0),
		  m_Looped(0), m_TimedCycle(0), m_SyncGroup(0)
	{
		m_CycleTimes[0] = 0;
		m_CycleTimes[1] = 0;
		m_CycleTimes[2] = 0;
		m_CycleTimes[3] = 0;
		m_CycleTimes[4] = 0;
		m_CycleTimes[5] = 0;
		m_PlayWhenPaused = 0;
		m_GroupName = String24("Empty");
	}

	String24 m_OwnerName;     // 0x00
	String24 m_Name;          // 0x18
	sFileName m_File;        // 0x30
	String24 m_GroupName;       // 0xb0 UNSURE-NAME
	float m_Volume;          // 0xc8
	float m_Pan;             // 0xcc
	float m_Pitch;           // 0xd0
	int m_UseOwnerVelocity; // 0xd4 flag 0x40: Doppler from the owner, not the listener
	int m_Positional; // 0xd8 flag 0x80: 3D position and distance culling
	int m_Reverb;            // 0xdc flag 0x100: AllowReverb
	unsigned int m_Priority; // 0xe0
	float m_minDistance;     // 0xe4
	float m_maxDistance;     // 0xe8
	int m_AutoStart; // 0xec flag 0x10: playing from the start
	int m_Looped; // 0xf0 flag 0x400: DSBPLAY_LOOPING
	int m_TimedCycle; // 0xf4 flags 0x210: switch on and off using m_cycleTimes
	int m_SyncGroup;           // 0xf8 UNSURE-NAME
	float m_CycleTimes[6]; // 0xfc off min / max, on min / max, fade in, fade out
	int m_PlayWhenPaused; // 0x114 flag 0x4000: not silenced by MasterPauseSounds
};

class cWavStream; // streamed music player (0xb0 bytes, 0x4f13e0 - 0x4f2110): Wav Stream.h

// Speech commentary player (Ogg Vorbis stream, 0x42f8 bytes, 0x4f2110 - 0x4f2ec0),
// cPS2SoundInterface::m_commentaryPlayer: Commentary Player.h.
class cCommentaryPlayer;

class cPS2SoundInterface;

// PS2 cSoundInterface (slots 1-3: Suspend / IsSuspended / Restore, PS2 names). Interface of the sound manager. Slots 1-3 and 38 are trivial, the rest pure.
// VTABLE: LEGORACERS2 0x535a9c
class cSoundInterface {
public:
	static cPS2SoundInterface* GetSoundSystem(int p_create); // 0x4af2f0 (PS2 cSoundInterface::GetSoundSystem)
	static int GetReverbType(); // 0x43dcd0 (PS2 cSoundInterface::GetReverbType)
	// PS2 enum name (from the mangled GetQuality / SetQuality); enumerator names UNSURE-NAME, from the driver each
	// value creates ("/nosfx" selects Off).
	enum SoundQuality { eSoundQuality_Mono, eSoundQuality_Stereo, eSoundQuality_3D, eSoundQuality_Off };
	virtual ~cSoundInterface() {}
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Suspend() {}
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual int IsSuspended() { return 0; }
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void Restore() {}
	virtual void GetQuality(int* p_mode) = 0;
	virtual void SetQuality(int p_mode) = 0;
	virtual void CreateSoundSample() = 0;
	virtual void UpdateSoundSystem(int p_time) = 0;
	virtual void MasterSetVolume(float p_volume, float p_sfxVolume) = 0;
	virtual void MasterGetVolume(float* p_volume, float* p_sfxVolume) = 0;
	virtual void MasterSetReverb(float p_a, float p_b) = 0;
	virtual void MasterPauseSounds(int p_flag) = 0;
	virtual void MasterStopSounds(int, int) = 0;
	virtual void SfxAddSound(sInitSoundEffect* p_desc, void* p_owner, unsigned int p_unused) = 0;
	virtual void UpLoadAllSounds() = 0;
	virtual void SfxRemoveSound(cSoundVoice* p_voice) = 0;
	virtual void SfxRemoveAllFromObj(cObject* p_owner) = 0;
	virtual cSoundVoice* SfxGetSound(cObject* p_owner, const String24* p_name) = 0;
	virtual int GetSoundStatus(int p_index) = 0;
	virtual void SetCacheSizes(int, int, int) = 0;
	virtual void FlushCache(int) = 0;
	virtual void SetFileRootPath(const char* p_path) = 0;
	virtual void CdSetStreamingMusic(const char* p_path, int p_unused) = 0;
	virtual void CdPlayTrack(int p_track) = 0;
	virtual void CdStopTrack() = 0;
	virtual void CdPauseTrack(int p_pause) = 0;
	virtual void CdSetVol(float p_left, float p_right) = 0;
	virtual void CdGetVol(float* p_left, float* p_right) = 0;
	virtual void ListenerAdd(String24* p_name, cObject* p_owner) = 0; // registers a camera as listener
	virtual void ListenerRemove(cObject* p_object) = 0; // takes the camera that was registered
	virtual void ListenerPause(cObject* p_object, int p_value) = 0;
	virtual void ListenerReverb(cObject* p_object, int p_value) = 0;
	virtual void ListenerVol(cObject* p_object, float p_a, float p_b) = 0;
	virtual void StreamingSFXInit(int p_a, int p_unused1, int p_unused2) = 0;
	virtual void StreamingSFXVol(float p_volume) = 0;
	virtual void StreamingSFXPlay(int p_a, int p_b) = 0;
	virtual void StreamingSFXStop(int p_flush) = 0;
	virtual void StreamingSFXShutDown() = 0;
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	virtual void StreamingSFXMainLoop() {} // vtable+0x98
	virtual void MediaStreamInit(intptr_t p_format) = 0; // PORT: a WAVEFORMATEX*
	virtual void MediaStreamShutdown() = 0;
	virtual void MediaStreamSample(const void* p_data, int p_size, int p_unused) = 0;
	// The sound code's view of the game objects (Sound Engine External.cpp; PS2 Sound Engine External.cpp, same order). Static:
	// the callers pass no this.
	static cObject* ObjectGetFromName(String24 p_name);
	static int ObjectHasPhysics(cObject* p_object);
	static void ObjectGetPositionVector(cObject* p_object, Vector* p_out); // zero if no physics part
	static void ObjectGetVelocityVector(cObject* p_object, Vector* p_out);
	static void ObjectGetOrientMat(cObject* p_object, Vector* p_x, Vector* p_y, Vector* p_z); // matrix columns
	static float GetSecondsPerFrame(); // 1 / physics FPS
	void ObjectIsMobile(void*); // PS2 (no PC body; return type assumed)
};

// VTABLE: LEGORACERS2 0x5359f4
// SIZE 0x2a624
class cPS2SoundInterface : public cSoundInterface {
public:
	static int FirstTime; // 0x653120 (PS2 name); not used on PC

	cPS2SoundInterface(int p_unused);
	~cPS2SoundInterface();

	void Suspend();                                                       // vtable+0x04 0x4b1020 shut the driver down
	int IsSuspended();                                                    // vtable+0x08 0x4b13d0: inline, defined last in PC Sound Engine.cpp
	void Restore();                                                       // vtable+0x0c 0x4b1150 (re)create the driver and the buffers
	void GetQuality(int* p_mode);                                         // vtable+0x10
	void SetQuality(int p_mode);                                          // vtable+0x14
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void CreateSoundSample() {}                                                  // vtable+0x18
	void UpdateSoundSystem(int p_time);                                          // vtable+0x1c update
	void MasterSetVolume(float p_volume, float p_sfxVolume);                         // vtable+0x20
	void MasterGetVolume(float* p_volume, float* p_sfxVolume);                       // vtable+0x24
	void MasterSetReverb(float p_a, float p_b);                                // vtable+0x28
	void MasterPauseSounds(int p_flag);                                          // vtable+0x2c
	// FUNCTION: LEGORACERS2 0x4038e0 FOLDED
	void MasterStopSounds(int, int) {}                                          // vtable+0x30
	void SfxAddSound(sInitSoundEffect* p_desc, void* p_owner, unsigned int p_unused);  // vtable+0x34 play
	// FUNCTION: LEGORACERS2 0x4038d0 FOLDED
	void UpLoadAllSounds() {}                                                  // vtable+0x38
	void SfxRemoveSound(cSoundVoice* p_voice);                                // vtable+0x3c
	void SfxRemoveAllFromObj(cObject* p_owner);                                    // vtable+0x40
	cSoundVoice* SfxGetSound(cObject* p_owner, const String24* p_name);     // vtable+0x44
	int GetSoundStatus(int p_index);                                          // vtable+0x48
	// FUNCTION: LEGORACERS2 0x4aefe0 FOLDED
	void SetCacheSizes(int, int, int) {}                                     // vtable+0x4c
	void FlushCache(int);                                               // vtable+0x50 0x4ef550 (empty)
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	void SetFileRootPath(const char*) {}                                         // vtable+0x54 0x403930 (empty)
	void CdSetStreamingMusic(const char* p_path, int p_unused);                    // vtable+0x58 music directory
	void CdPlayTrack(int p_track);                                         // vtable+0x5c play CD track
	void CdStopTrack();                                                    // vtable+0x60 stop CD
	void CdPauseTrack(int p_pause);                                         // vtable+0x64 pause / resume CD
	void CdSetVol(float p_left, float p_right);                         // vtable+0x68 set CD volume
	void CdGetVol(float* p_left, float* p_right);                       // vtable+0x6c get CD volume
	void ListenerAdd(String24* p_name, cObject* p_owner);                   // vtable+0x70 0x4b0c20 add a listener
	void ListenerRemove(cObject* p_object);                                   // vtable+0x74 0x4b0c60 remove it
	void ListenerPause(cObject* p_object, int p_value);                      // vtable+0x78 0x4b0ca0
	void ListenerReverb(cObject* p_object, int p_value);                      // vtable+0x7c 0x4b0cc0
	void ListenerVol(cObject* p_object, float p_a, float p_b);             // vtable+0x80 0x4b0ce0
	void StreamingSFXInit(int p_a, int p_unused1, int p_unused2);               // vtable+0x84 start commentary
	void StreamingSFXVol(float p_volume);                                           // vtable+0x88
	void StreamingSFXPlay(int p_a, int p_b);                                    // vtable+0x8c queue a sample
	void StreamingSFXStop(int p_flush);                                         // vtable+0x90 stop
	void StreamingSFXShutDown();                                                    // vtable+0x94 end commentary
	void MediaStreamInit(intptr_t p_format);                                        // vtable+0x9c create stream buffer
	void MediaStreamShutdown();                                                    // vtable+0xa0 release stream buffer
	void MediaStreamSample(const void* p_data, int p_size, int p_unused);        // vtable+0xa4 stream data

	void Initialise(); // init
	void StopInaudibleVoices();
	void PlayAudibleVoices();
	void UpdateVoices();
	void InitVoices();
	void ReleaseVoices();
	cSoundVoice* FindFreeVoice(); // free voice
	void LogTable(const char* p_what, sInitSoundEffect* p_desc); // PLUS
	void InitSamples();
	void ReleaseSamples();
	cSoundSample* FindSample(const char* p_name); // the loaded sample of that file name
	cSoundSample* FindFreeSample();                   // a free sample slot
	void MakeSampleFileName(char* p_dest, const char* p_src); // copy a file name, extension -> "aif", lower case
	cSoundSample* GetSample(const char* p_file); // find or load a sample
	cSoundListener* FindFreeListener();                  // a free listener slot
	cSoundListener* FindListener(cObject* p_object); // the listener slot of an object
	void InitListeners();
	void GetNearestListenerPosition(const Vector* p_pos, Vector* p_out);
	void FindNearestListener(const Vector* p_pos, cSoundListener** p_out); // the listener nearest to a position
	int HasListeners();                 // true while any listener is registered
	int QueueCommentary(int p_offset, int p_length); // queue a span of the commentary file
	int PlayNextCommentary();                 // play the next queued sample
	void ShutdownCdAudio();
	void PlayMusicFile(int p_track);     // play a music file in place of a CD track
	void StopMusicFile();
	void PauseMusicFile(int);             // empty
	void SetMusicVolume(float p_left, float p_right);
	void GetMusicVolume(float* p_left, float* p_right);
	void DestroyMusicStream();
	int CheckResult(HRESULT p_result); // reports a failed DirectSound / COM result

	int m_Initialised;                    // 0x04 UNSURE-NAME
	int m_Suspended;                    // 0x08
	int m_Mode;                       // 0x0c SoundQuality
	int m_Disabled;                   // 0x10
	float m_Dt;                       // 0x14
	int m_LastVoice;                    // 0x18 UNSURE-NAME
	int m_maxVoices;                  // 0x1c
	cSoundVoice* m_pList;              // 0x20 audible voices, by priority and distance
	float m_Volume;                   // 0x24
	float m_SfxVolume; // 0x28 scales every voice's IDirectSoundBuffer::SetVolume
	float m_ReverbLevel;                  // 0x2c. UNSURE-NAME
	float m_ReverbTime;                  // 0x30 UNSURE-NAME
	int m_ReverbChanged;                    // 0x34. UNSURE-NAME
	int m_Paused;                    // 0x38
	cSoundVoice m_Voices[c_soundSlots + 1]; // 0x3c PLUS: 0x200; the last is never used, see SfxGetSound
	int m_SlotLimit;                 // PLUS: c_soundSlots, or less to try out a full table (LR2_SOUND_SLOTS)
	int m_MostSounds;                // PLUS: loaded at once so far
	int m_MostSamples;               // PLUS: of 0x100
	int m_Refused;                   // PLUS: sounds there was no place for
	cSoundSample m_Samples[0x100]; // 0x1b03c
	char m_SamplePadding[0x10];          // 0x2483c UNSURE-NAME
	MCI_OPEN_PARMS m_MciOpen;         // 0x2484c
	int m_CdTrack; // 0x24860
	int m_CdOpen; // 0x24864 MCI device open
	int m_MusicPlaying; // 0x24868
	int m_UseMusicFiles; // 0x2486c play music files instead of the CD
	int m_MusicStreamCreated; // 0x24870
	char m_MusicPath[0x80]; // 0x24874 path the track number is appended to
	WCHAR m_MusicFile[0x80]; // 0x248f4 the current file name, wide
	cWavStream* m_pMusicStream; // 0x249f4
	float m_MusicVolume; // 0x249f8
	cSoundListener m_Listeners[8];    // 0x249fc
	int m_ListenerCount; // 0x24b9c
	int m_CommentaryRunning; // 0x24ba0
	cCommentaryPlayer* m_pCommentaryPlayer;       // 0x24ba4 commentary player
	int m_QueueHead; // 0x24ba8 commentary queue: first entry
	int m_QueueCount; // 0x24bac entries queued
	int m_QueueLength[8]; // 0x24bb0 bytes to play, -1 = to the end of the file
	int m_QueueOffset[8]; // 0x24bd0 file offset to start at
	int m_QueueUsed[8]; // 0x24bf0 set while the entry is queued
	LPDIRECTSOUNDBUFFER m_StreamBuffer; // 0x24c10 movie / media stream buffer
	int m_StreamPlaying; // 0x24c14
	int m_StreamActive;                 // 0x24c18 UNSURE-NAME
	int m_StreamBufferSize; // 0x24c1c DSBUFFERDESC::dwBufferBytes
	int m_StreamWritePos; // 0x24c20
	char m_StreamData[0x2a624 - 0x24c24]; // 0x24c24 data staged for the Lock / copy
};


extern cSoundDevice* g_soundDriver; // 0x653124
extern HWND g_soundHwnd;           // 0x653128

// Copies and fills built from inline rep movs / rep stos (0x503390, 0x5033c0), and the
// volume-to-attenuation conversion (0x503340), in another unit.
void CopyBytes(void* p_dst, const void* p_src, int p_size);
void ZeroBytes(void* p_dst, int p_size);
ExtFloat LinearToLogVolume(float p_volume); // PORT: was float

void DestroySoundSystem();

#endif // SOUNDMANAGER_H
