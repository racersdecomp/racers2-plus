// Unit 0x4fb7d0 - 0x4fb860, between scPartitionerInfo.cpp and D3D Overlay Clipping.cpp: the material-to-D3D copy of
// cMaterial (Textures.cpp's class, written in a file of its own).
// Like every includer of maths.h it starts with the 2 pi initialiser 0x4fb7d0 / 0x4fb7e0 (compiler-generated, not
// annotated), reading this unit's pi 0x5371f0 and writing its 2 pi copy 0x6f9980.

#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"
#include "Engine/Render/Textures.h"
#include "Engine/Core/maths.h"

// Copies the material into a D3DMATERIAL8 (diffuse, ambient, specular, emissive, power). The diffuse and
// ambient colours are swapped and every alpha is 1 - opacity.
// FUNCTION: LEGORACERS2 0x4fb7f0
void cMaterial::CopyToD3DMaterial(void* p_out)
{
	float* out = (float*) p_out;
	float* in = (float*) this;
	float alpha = 1.0f - in[0x11];
	out[4] = in[0];
	out[5] = in[1];
	out[6] = in[2];
	out[7] = alpha;
	out[0] = in[4];
	out[1] = in[5];
	out[2] = in[6];
	out[3] = alpha;
	out[12] = in[12];
	out[13] = in[13];
	out[14] = in[14];
	out[15] = alpha;
	out[8] = in[8];
	out[9] = in[9];
	out[10] = in[10];
	out[11] = alpha;
	out[0x10] = in[0x10];
}
