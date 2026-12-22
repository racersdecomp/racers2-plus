// Unit 0x4ea420 - 0x4ea550, between D3D Buffers.cpp and D3D Render Terrain.cpp: two display texture-slot functions.
// Like every includer of maths.h it starts with the 2 pi initialiser 0x4ea420 / 0x4ea430 (compiler-generated, not
// annotated), reading this unit's pi 0x536e40 and writing its 2 pi copy 0x6e4508.

#include "Engine/Core/Speed Conversion.h"
#include "Engine/Direct3D/D3D Renderer Setup.h"
#include "Engine/Direct3D/D3D Display Unused.h"

#include "Engine/Core/maths.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Textures.h"
#include <string.h>

// Release (slot 3) of the display's named textures: drops the renderer's reference to the texture id.
// FUNCTION: LEGORACERS2 0x4ea440
void cDisplayMovieTexture::Remove()
{
	gpRenderer->UnloadTexture(m_Id, 0);
}

// Find the texture of this name among the 4 slots at 0xc7a30 (0x124 bytes each), or set up a free
// slot for it (and load it when p_load is set); 0 when all four are in use.
// FUNCTION: LEGORACERS2 0x4ea460
cBaseTexture* cDisplay::CreateAVIVideoFile(char* p_name, int p_load)
{
	int i;
	for (i = 0; i < 4; i++) {
		if (m_MovieTextures[i].m_inUse != 0 && strcmp(p_name, m_MovieTextures[i].m_Name) == 0) {
			return &m_MovieTextures[i];
		}
	}

	for (i = 0; i < 4; i++) {
		if (m_MovieTextures[i].m_inUse == 0) {
			cDisplayMovieTexture* movie = &m_MovieTextures[i];
			movie->m_inUse = 1;
			movie->m_delayed = 1;
			movie->cBaseTexture::Initialise(p_name);
			if (p_load != 0) {
				movie->Load();
			}
			return movie;
		}
	}

	return 0;
}

// Out of line: the vtable slots point at the extern copies of these bodies, not the inline ones.
// FUNCTION: LEGORACERS2 0x486a70 FOLDED
int cDisplayMovieTexture::Load() { return 1; }
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cDisplayMovieTexture::Update() {}
