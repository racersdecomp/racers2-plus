#ifndef PARTICLE_H
#define PARTICLE_H

#include "Engine/Render/Renderer.h" // eTransparencyType
#include "Engine/Core/maths.h"
#include "Engine/Render/Overlay Props.h" // cTextureRect
#include "Engine/Render/BGRA.h"         // cBGRA (cParticle Colour / ColourStore)

// PS2 name cParticle (Particles.cpp; the pool is cParticleManager)
// SIZE 0x60
class cParticle {
public:

	// Inline colour setter (PS2 inlines it everywhere). VC6 does not inline an inline function whose by-value class
	// argument comes from an implicit conversion and builds that argument in the argument slot: the three callers
	// that pass a plain value (shockwave 0xffff8000, waterfall 0) call this out-of-line copy (Weapon Shockwave.cpp's COMDAT).
	// FUNCTION: LEGORACERS2 0x48b0c0
	void SetColour(cBGRA p_color) { Colour = p_color; } // UNSURE-NAME
	const cBGRA& GetColourStore() const { return ColourStore; } // base colour the effects fade from
	void SetColourStore(cBGRA p_colour) { ColourStore = p_colour; } // (Dust Puffs.cpp's file-local copy). UNSURE-NAME
	Vector& GetPosition() { return Position; } // PS2 Position; by reference: the effects read and write through it (acs2: the geyser update needs the write sites)
	Vector& GetVelocity() { return Velocity; } // PS2 Velocity

	// UNSURE-NAME: invented helper name.
	void SetSize(float p_w, float p_h)
	{
		XSize = p_w;
		YSize = p_h;
	}
	// Sizes read by value: the renderer's particle setup receives them through the FPU.
	// UNSURE-NAME: invented helper names (these one-liners).
	float GetXSize() const { return XSize; }
	float GetMaxSize() const { return MaxSize; }

	Vector Velocity;           // 0x00
	cBGRA ColourStore;         // 0x0c PS2 ColourStore: base colour (the effects fade it into m_colour)
	Vector Position;           // 0x10
	cBGRA Colour;              // 0x1c PS2 Colour
	cTextureRect Texture;      // 0x20
	float MaxSize;             // 0x34
	float XSize;               // 0x38
	float YSize;               // 0x3c
	int Angle;                 // 0x40
	float ZBias;               // 0x44 PS2 ZBias (depth bias)
	eTransparencyType Transparency; // 0x48
	// PS2 DWARF: an anonymous union of five per-effect user slots (PS2 UserFloats / UserInts); each effect
	// gives them its own meaning (age, life, state, size, ...).
	union {
		float UserFloats[5]; // 0x4c
		int m_userInts[5];     // 0x4c
	};
};

// PS2 cParticleLink (Particles.cpp; its ctor zeroes +0x60 / +0x64): a cParticle plus the free / used list
// links. cParticleManager's pool is an array of these. Base vs leading member is not attested (no PS2 DWARF).
// SIZE 0x68
class cParticleLink : public cParticle {
public:
	cParticleLink() : m_pPrev(0), m_pNext(0) {}

	cParticleLink* m_pPrev; // 0x60
	cParticleLink* m_pNext; // 0x64
};

// PS2 cEffectRenderer (size 4, vptr only): the common base of the effect renderers the particle manager
// registers (RegisterRenderer). The effects manager calls all five slots, the pool calls Update and Render.
// Its empty inline ctor is a nested inline site of the derived ctors (cExplosionRenderer, Explosion Effects.h).
// VTABLE: LEGORACERS2 0x532a3c
class cEffectRenderer {
public:
	cEffectRenderer() {}
	virtual void Initialise() = 0;        // init
	virtual int Update() = 0;             // VTable0x04: update
	virtual void Render() = 0;            // VTable0x08: queue for drawing
	// FUNCTION: LEGORACERS2 0x403930 FOLDED
	virtual void RenderDirectly(void* p_a) {}   // draw (called back by the render queue); empty (0x403930) in the original base
	virtual void Shutdown() = 0;          // shut down
};

// Clamps to 0 - 255 (the sign is tested with a mask in the original).
inline unsigned int ClampByte(unsigned int p_value)
{
	if (p_value & 0x80000000) {
		return 0;
	}
	if (p_value > 0xff) {
		return 0xff;
	}
	return p_value;
}

#endif // PARTICLE_H
