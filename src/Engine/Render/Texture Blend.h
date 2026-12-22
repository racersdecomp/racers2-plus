#ifndef TEXTUREBLEND_H
#define TEXTUREBLEND_H

#include <string.h>

// One texture layer of a render group, an overlay or a forced object texture (PS2 cTextureBlend, DWARF
// size 8: Effect, TextureIndex, CoordIndex, TilingInfo). The effect is the map type (bit number in the
// owner's effect mask); the coordinate index's low nibble is the texture coordinate set (0xf = none) and
// its high nibble the renderer's coordinate modifier (slot 0x120); the tiling bits pick the address modes.
// SIZE 0x08
struct cTextureBlend {
	// Inline; out-of-line copy where the nested inline share runs out.
	// FUNCTION: LEGORACERS2 0x43b860
	cTextureBlend() : Effect(-1), TextureIndex(-1), CoordIndex(0xf), TilingInfo(3) {}

	// Sets all four fields. An inline member in the original: called where the nested inline share runs out
	// (0x4b5fd0 is its out-of-line copy, emitted in the cAITrack unit: cAIQuad::MakeModel calls it), expanded
	// elsewhere.
	// FUNCTION: LEGORACERS2 0x4b5fd0
	void Set(int p_effect, short p_texture, unsigned char p_coord, unsigned char p_tiling)
	{
		Effect = p_effect;
		TextureIndex = p_texture;
		CoordIndex = p_coord;
		TilingInfo = p_tiling;
	}

	// User-defined: the original has an out-of-line copy (0x4e2730, called once from 0x4e24f0's third
	// KeepKinds expansion), which the implicit assignment never gets. The body
	// copies the object as two ints (every copy in the original is two dword moves; a memberwise copy gives word +
	// byte moves). It must be MORE than 40 IL - c2 never refuses a callee of <= 40 IL, so the intrinsic
	// memcpy body (<= 40) can never give the 0x4e24f0 call; this body is ~57 IL, same code. The exact spelling
	// among same-code > 40 IL forms (`((int*) this)[i]` ~49, two memcpy halves ~57) is not determined.
	// FUNCTION: LEGORACERS2 0x4e2730
	inline cTextureBlend& operator=(const cTextureBlend& p_other)
	{
		int* dst = (int*) this;
		const int* src = (const int*) &p_other;
		dst[0] = src[0];
		dst[1] = src[1];
		return *this;
	}

	int Effect;              // 0x00 PS2 Effect (eMapType)
	short TextureIndex;      // 0x04 texture index or -1
	signed char CoordIndex;  // 0x06 low nibble: coordinate set; high nibble: coordinate modifier
	signed char TilingInfo;  // 0x07 address mode bits (stage states 0xd / 0xe)
};

// The texture layers of a render group (cRenderGroup +0x14), of the display's own primitive state
// (cDisplay +0xc7f04) and of an overlay draw (PS2 cTextureBlends, DWARF size 0x28: Effects, NumEffects, Spare,
// NumCoords, Blends[4]). Effects is the set of map types in use (bit n = type n) and also indexes
// cMaterialList::m_index; the renderer's overlay slot 0xf4 and cTextString::Render take it by reference.
// SIZE 0x28
struct cTextureBlends {
	// An inline constructor; 0x479490 is its out-of-line copy (called where the nested inline share runs out).
	// FUNCTION: LEGORACERS2 0x479490
	cTextureBlends() : Effects(0), NumEffects(0), Spare(0), NumCoords(1) {}

	// UNSURE-NAME: invented helper name.
	void AddBlend(const cTextureBlend& p_layer)
	{
		if (NumEffects < 4) {
			Blends[NumEffects++] = p_layer;
			Effects |= 1 << p_layer.Effect;
		}
	}

	// Starts a new layer list (the original writes these three fields through a pointer to the layer block).
	// UNSURE-NAME: invented helper name.
	void Reset(unsigned char p_numCoords)
	{
		Effects = 0;
		NumEffects = 0;
		NumCoords = p_numCoords;
	}

	// Appends a layer (the texture is narrowed by the layer setter).
	// UNSURE-NAME: invented helper name.
	void AddLayer(int p_id, int p_texture, unsigned char p_a, unsigned char p_b)
	{
		if (NumEffects < 4) {
			Blends[NumEffects++].Set(p_id, p_texture, p_a, p_b);
			Effects |= 1 << p_id;
		}
	}

	inline void RemoveEffect(unsigned int p_id); // remove the entry with this effect and clear its bit. UNSURE-NAME
	inline void KeepKinds(unsigned int p_mask); // remove every entry whose effect is not in the mask (D3D Render States.cpp)
	// The lowest channel (0..3) no layer uses; raises the channel count to cover it (was Models.cpp's file-local
	// copy). UNSURE-NAME
	int GetFreeCoordIndex()
	{
		int n = NumEffects;
		int value = 0;
		do {
			int k;
			for (k = 0; k < n; k++) {
				if ((Blends[k].CoordIndex & 0xf) == value) {
					break;
				}
			}
			if (k == n) {
				break;
			}
			value++;
		} while (value < 4);

		if (value >= (signed char) NumCoords) {
			NumCoords = (unsigned char) (value + 1);
		}
		return value;
	}
	// The entry with that effect, or 0. Expanded at every site but two in 0x4de990, which call 0x4dede0 (the plain
	// function in D3D Rendering.cpp with the same body): the original has both forms (call / expansion / call, one
	// budget cannot give that). UNSURE-NAME (both).
	cTextureBlend* FindEffect(int p_id); // UNSURE-NAME
	// UNSURE-NAME: invented helper name.
	cTextureBlend* FindBlend(int p_id) // HELPER-FIT
	{
		for (short i = 0; i < NumEffects; i++) {
			if (Blends[i].Effect == p_id) {
				return &Blends[i];
			}
		}
		return 0;
	}

	unsigned int Effects;    // 0x00 PS2 Effects (int)
	short NumEffects;        // 0x04 number of used m_blends entries
	signed char Spare;       // 0x06
	signed char NumCoords;   // 0x07
	cTextureBlend Blends[4]; // 0x08
};

#endif // TEXTUREBLEND_H
