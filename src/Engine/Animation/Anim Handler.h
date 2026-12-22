#ifndef ANMCACHE_H
#define ANMCACHE_H

#include "Engine/Core/maths.h"
#include "Engine/Core/Misc.h"

// Reference-counted cache of loaded .bsa animation files ("ANIMBIN") (0x4f63a0 - 0x4f6820).
// One shared instance (cAnimHandler::m_pHandler, reference count cAnimHandler::m_ActiveHandlers), acquired by the animation
// master at 0x4c5230 and released at 0x4c52e0.

// First 0x20 bytes of a .bsa file.
struct sAnmHeader {
	int m_Magic[4];  // 0x00 "ANIMBIN" magic and version; never read. UNSURE-NAME
	short m_numFrames; // 0x10 UNSURE-NAME
	short m_Flags;     // 0x12 bit 0: see sAnimLoaderEntry. UNSURE-NAME
	float m_FrameRate; // 0x14 frames per second. UNSURE-NAME
	int m_numBones;    // 0x18 UNSURE-NAME
	float m_HeaderValue;   // 0x1c UNSURE-NAME
};

// SIZE 0x148
struct sAnimLoaderEntry {
	char m_Path[0x100]; // 0x000 directory
	String24 m_Name;    // 0x100 file name without the ".bsa"
	int m_Used;         // 0x118
	int m_RefCount;     // 0x11c
	void* m_pData;       // 0x120 everything after the header
	int m_Flags;        // 0x124 bit 0: frames store root velocity, not position. UNSURE-NAME
	int m_numBones;     // 0x128 rotations per frame. UNSURE-NAME
	int m_numFrames;    // 0x12c UNSURE-NAME
	float m_Length;     // 0x130 m_numFrames as a float, in frames. UNSURE-NAME
	int m_FrameSize;    // 0x134 bytes per frame: two Vectors and the rotations. UNSURE-NAME
	float m_FrameRate;  // 0x138 frames per second. UNSURE-NAME
	float m_FrameTime;  // 0x13c 1 / m_frameRate. UNSURE-NAME
	float m_HeaderValue;   // 0x140 header 0x1c; never read UNSURE-NAME
	float m_Duration;   // 0x144 seconds. UNSURE-NAME
};

// SIZE 0xa404
class cAnimHandler {
public:
	static int m_ActiveHandlers; // PS2 cAnimHandler::m_ActiveHandlers (0x6e4e98)
	static cAnimHandler* m_pHandler; // PS2 cAnimHandler::m_pHandler (0x6e4e9c)
	cAnimHandler();
	~cAnimHandler();

	static cAnimHandler* GetHandler(); // acquire the shared instance
	static void FreeHandler();       // release it

	int SetupAnimation(char* p_path, String24* p_name, int p_load); // find or add, returns the index or -1
	void ActivateAnim(int p_index);   // add a reference, loading the file on the first one
	void FreeAnim(int p_index);   // drop a reference, freeing the data on the last one

	int m_Count;                // 0x000
	sAnimLoaderEntry m_Entries[0x80];  // 0x004
};

// Pose produced by an animation track or by blending them.
// SIZE 0x20
struct sAnimFrame {
	float m_Frame;      // 0x00 (the master's pose: unused) the track's current frame position
	Vector m_Pos;       // 0x04
	Vector m_Velocity;  // 0x10 root motion velocity. UNSURE-NAME
	Quaternion* m_pRots; // 0x1c one per bone
};

// One animation track of the animation master (unit 0x4f6820 - 0x4f6dd0, Anim Player.cpp).
// SIZE 0x34
class cAnimPlayer {
public:
	cAnimPlayer(int p_numBones); // 0x4f6840
	~cAnimPlayer();              // 0x4f68a0
	void Activate(sAnimLoaderEntry* p_anim, float p_a, float p_b); // start an animation
	void UpdateAnim(float p_dt, int p_flag);                   // advance
	void ResetAnim();

	int m_Anim;       // 0x00 nonzero while playing
	sAnimLoaderEntry* m_pEntry; // 0x04 the animation being played
	int m_numBones;   // 0x08
	float m_Speed;    // 0x0c
	float m_Weight;   // 0x10
	sAnimFrame m_Pose; // 0x14
};

#endif // ANMCACHE_H
