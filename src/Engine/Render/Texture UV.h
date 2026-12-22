#ifndef TEXTUREUV_H
#define TEXTUREUV_H

// PS2 cTextureUV: one texture coordinate pair. It replaces the per-unit u/v structs.
// SIZE 0x08
struct cTextureUV {
	// FUNCTION: LEGORACERS2 0x409190 FOLDED
	cTextureUV() {}
	cTextureUV(float p_u, float p_v)
	{
		U = p_u;
		V = p_v;
	}
	// Both components in place (no temporary): texture corners (0x40b6f0, the 0x47e3e0 node texture) and the
	// whole-texture uv pairs; the original stores the constants straight into the member. UNSURE-NAME
	void Set(float p_u, float p_v)
	{
		U = p_u;
		V = p_v;
	}

	float U; // 0x00
	float V; // 0x04
};

#endif // TEXTUREUV_H
