#ifndef TEXTURE_H
#define TEXTURE_H

// Textures and the renderer's texture and material lists (0x4bf900 - 0x4c1630): "_NM.TGA",
// "DEFAULT SKY BOX.TGA", "Temporary IFL file", "HighRes\". The renderer gpRenderer is seen
// through cRenderer (Models.h); the functions at 0x4bfb50 and 0x4c06d0 - 0x4c1540 that use its
// fields are its methods. Class names below are guesses.

#include "Engine/Render/Models.h"


int ComputeHash(const char* p_str); // name hash (byte sum); PS2: a member of cBaseTexture

// The renderer's texture slots are cTexture (D3D Renderer Setup.h).

// Animated texture / IFL sequence (vtable 0x536394): frame ids at +0x88, frame count at +0x188.
// VTABLE: LEGORACERS2 0x536394
// SIZE 0x194
class cMultiFrameTexture : public cBaseTexture {
public:
	// The constructor is inlined where the renderer creates its 0x20 sequences (0x4be0a0): the base
	// constructor (0x4be2f0), then this class's vtable, then the fields.
	cMultiFrameTexture(); // inline, below

	// Slots 4 and 6 return 1 and 0 (shared stubs 0x403920 / 0x403910 in the original).
	virtual int Initialise(const char* p_name);            // 0x00: 0x4c0070
	virtual int Load();                                    // 0x04: 0x4c00c0, load the .IFL file
	virtual void Update();                                 // 0x08: 0x4c03c0
	virtual void Remove();                                 // 0x0c: 0x4c0450
	// FUNCTION: LEGORACERS2 0x403920 FOLDED
	virtual int IsAnimated() { return 1; } // VTable0x10
	virtual void SetAnimationFrame(unsigned int p_pos);    // 0x14: 0x4c04a0


	short TextureIndices[0x40];    // 0x88
	short Intervals[0x40];     // 0x108 frame end times
	int NumFrames;        // 0x188
	unsigned int Time;      // 0x18c
	unsigned int TimeFrames;   // 0x190
};

// The original expands this body in 0x4be0a0 but calls the base constructor (0x4be2f0) there: an inline-budget cut.
inline cMultiFrameTexture::cMultiFrameTexture() : cBaseTexture(1), NumFrames(0), Time(0), TimeFrames(0)
{
}

#endif
