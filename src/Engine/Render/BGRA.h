#ifndef BGRA_H
#define BGRA_H

// A colour in memory order blue, green, red, alpha (PS2 cBGRA, size 4). The user-declared constructor makes VC6
// return it through a hidden pointer (cRenderer::ConvertHSVToBGR's first stack argument). No user copy constructor:
// by-value cBGRA arguments are pushed as a dword (0x4780b0 -> cGeyserObject::GetParticles, PS2 by value) and
// copies into inline setters stay in a register (dust puffs, flares, waterfall). One type for the particle colour
// (the former Particles.h sColorBGRA, Geyser.h sGeyserColor, Sparkles.h sStarColor ... twins).
#include "Engine/Render/RGBA.h"
#include "Engine/Core/maths.h" // FloatToInt

class cBGRA {
public:
	cBGRA() {}
	// Channels given red first, stored in member (memory) order blue, green, red, alpha (start lights 0x40f0e0,
	// explosion debris 0x472900, the waterfall zero colour; PS2 ThunderBall::ActivateWeapon stores its two colour
	// members in this order too). int parameters so that literal arguments pick this overload, not the one below.
	cBGRA(int p_r, int p_g, int p_b, int p_a)
		: Blue(p_b), Green(p_g), Red(p_r), Alpha(p_a)
	{
	}
	// Channels computed as unsigned values, stored in argument order red, green, blue, alpha (the skid mark colour,
	// 0x44c340; PS2 AddSkidding stores its temporaries this way too). PS2 keeps no out-of-line copy, so the
	// parameter type is inferred from the arguments.
	cBGRA(unsigned int p_r, unsigned int p_g, unsigned int p_b, unsigned int p_a)
	{
		Red = p_r;
		Green = p_g;
		Blue = p_b;
		Alpha = p_a;
	}
	// From a packed 0xAARRGGBB value: one dword store (the shockwave sparks' 0xffff8000, 0x48ae20; the PS2 caller
	// also stores the packed word into the temporary).
	cBGRA(unsigned int p_packed) { *(unsigned int*) this = p_packed; }
	// From a packed int 0xAARRGGBB, channel by channel. An int literal picks this one (explosion 0xffff00, the
	// waterfall's SetColour(0)) and an unsigned literal (0xffff8000) the dword form above. Inline, but rarely
	// inlined: an implicit conversion in an argument list with other arguments already pushed calls it out of line
	// (explosion Initiate, bonus pickup). Its one out-of-line copy follows its first caller,
	// cExplosionManager::Initiate. The original's D3D vertex ctors (display 0x4df260 / 0x4e00d0) also call it out
	// of line, ours inline it (their nested budgets, ~330 / ~125 IL, exceed its ~70): open.
	// FUNCTION: LEGORACERS2 0x474280
	cBGRA(int p_packed)
		: Blue(p_packed & 0xff), Green((p_packed >> 8) & 0xff), Red((p_packed >> 16) & 0xff),
		  Alpha((unsigned int) p_packed >> 24)
	{
	}

	// From four bytes red, green, blue, alpha (the laser description colour, 0x478110; was Laser.h sLaserColor).
	cBGRA(const unsigned char* p_rgba)
	{
		Red = p_rgba[0];
		Green = p_rgba[1];
		Blue = p_rgba[2];
		Alpha = p_rgba[3];
	}

	// From a cRGBA, out of line (0x4403d0, Lego Car Bricks.cpp; the collision spark colour of 0x4403f0). The three collision
	// callbacks pass the surface's cRGBA straight to the by-value cBGRA parameter: the IMPLICIT conversion builds it
	// in place in the argument slot (reserve a dword, mov ecx, esp, call). An explicit cBGRA(x) temporary is built in
	// a local and copied instead. PS2 has no distinct colour type there (cBGRA::operator*= and
	// MakeDustParticle(const Vector&, const cBGRA&, ...) in all three callbacks).
	cBGRA(const cRGBA& p_colour);

	// From a cRGBA (sea / waterfall / steam point description colour).
	// UNSURE-NAME: invented helper name.
	void SetRGBA(const cRGBA& p_rgba)
	{
		Red = p_rgba.Red;
		Green = p_rgba.Green;
		Blue = p_rgba.Blue;
		Alpha = p_rgba.Alpha;
	}

	// Scales all four channels by p_scale (0..1), taken as a byte fraction clamped to 0..255 (PS2 operator*=(float)).
	cBGRA& operator*=(float p_scale)
	{
		unsigned int scale = FloatToInt(p_scale * 255.0f);
		if (scale & 0x80000000) {
			scale = 0;
		}
		else if (scale > 0xff) {
			scale = 0xff;
		}
		Red = (Red * scale) >> 8;
		Green = (Green * scale) >> 8;
		Blue = (Blue * scale) >> 8;
		Alpha = (Alpha * scale) >> 8;
		return *this;
	}

	// Scales all four channels by p_scale / 256 (a fixed-point or precomputed byte scale).
	// UNSURE-NAME: invented helper name.
	void Scale(unsigned int p_scale)
	{
		Red = (Red * p_scale) >> 8;
		Green = (Green * p_scale) >> 8;
		Blue = (Blue * p_scale) >> 8;
		Alpha = (Alpha * p_scale) >> 8;
	}

	// The four channels as one dword in memory order (PS2 compares / stores the colour whole). UNSURE-NAME
	unsigned int Packed() const { return *(const unsigned int*) this; }

	unsigned char Blue;
	unsigned char Green;
	unsigned char Red;
	unsigned char Alpha;
};

#endif // BGRA_H
