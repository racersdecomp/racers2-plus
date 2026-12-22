#ifndef HUDGRAPHICS_H
#define HUDGRAPHICS_H

#include "Engine/Render/Overlay Props.h"

// The HUD / frontend graphics table (unit 0x4341a0 - 0x4377b0), owned by the game manager
// (cGameManager::pOverlayTextureManager, allocated with 0x15ec bytes in 0x407250). A flat table of 280 sprite
// entries (texture handle plus a UV rectangle) filled in groups by the loaders below; a bit of
// m_flags records which group is loaded. The class name is a guess (the manager slot is 0x90).

// Group bits of m_flags: 0x01 HUD graphics, 0x02 text box, 0x04 text box faces, 0x08 map faces
// (players), 0x10 pause menu, 0x20 menu boxes, 0x40 backgrounds, 0x80 circular menu, 0x100 cursors,
// 0x200 loading screen.
// SIZE 0x15ec
struct sCharacterInfo;
struct sFileName;
class cOverlayTextureManager {
public:
	cOverlayTextureManager();                       // 0x434240
	~cOverlayTextureManager();                      // empty (FOLDED 0x479030)
	void LoadHUDTextures(int p_owner);              // load the HUD graphics (numbers, weapon icons, map)
	void RemoveHUDTextures(int p_owner);              // release them
	void LoadTextBoxTextures();                // load the text box pieces
	void SetTextureRect(int p_x0, int p_y0, int p_x1, int p_y1, int p_idx, float p_sx, float p_sy); // uv of entry p_idx from a pixel rectangle. UNSURE-NAME
	void SetWholeTexture(int p_idx); // whole texture for entry p_idx. UNSURE-NAME
	void RemoveTextBoxTextures();                // release the text box pieces
	unsigned int GetWorldCharacterFaceMask(int p_world); // PS2 name: face groups (bit mask) of a world's characters
	void LoadCharacterFaceTextures(int p_mask);      // load the text box faces for a character set
	void RemoveCharacterFaceTextures(int p_mask);      // release them
	void GetPlayerFaceFileName(char* p_out, int p_idx); // PS2 name: faces file name for entry p_idx
	int GetPlayerFaceIndex(const sCharacterInfo* p_info); // face entry for a character
	void LoadPlayerFace(unsigned int p_idx); // PS2 name: load one player face quarter
	void LoadPlayerFaceTextures(const sCharacterInfo* p_info); // PS2 name: load the faces (0: all, else the one for a character)
	void RemovePlayerFaceTextures(const sCharacterInfo* p_pos);      // release them
	void LoadMenuTextures(int p_a);         // load the pause menu graphics
	void RemoveMenuTextures(int p_a);         // release them
	void LoadMenuBoxTextures(int p_mode);      // load the menu boxes
	void RemoveMenuBoxTextures(int p_mode);      // release them
	void LoadSecondaryBackGroundTextures();                // load the 4 frontend background sets
	void RemoveSecondaryBackGroundTextures();                // release them
	void LoadSecondaryCircularThingTextures();                // load the circular menu
	void RemoveSecondaryCircularThingTextures();                // release it
	void LoadMouseCursorTextures();                // load the cursors
	void RemoveMouseCursorTextures();                // release them
	void LoadLoadingScreenTextures(int p_world);     // load the loading screen for a world
	void RemoveLoadingScreenTextures(int p_unused);              // release it

	// Texture coordinates of sprite p_idx, written through the array and the index (inlined with a constant index):
	// all these stores share one alias class, so the scheduler keeps them in source order and lets the pushes of the
	// next load interleave as in the original (rule Q10; 0x437430). Name ours.
	void SetTextureUVs(int p_idx, float p_u0, float p_v0, float p_u1, float p_v1)
	{
		TextureInfo[p_idx].Uv[0].U = p_u0;
		TextureInfo[p_idx].Uv[0].V = p_v0;
		TextureInfo[p_idx].Uv[1].U = p_u1;
		TextureInfo[p_idx].Uv[1].V = p_v1;
	}

	// UNSURE-NAME: invented helper name.
	cTextureRect* GetTextureRect(int p_index) { return &TextureInfo[p_index]; }

	unsigned int State; // 0x00
	cTextureRect TextureInfo[280];  // 0x04
	int m_LoadedPlayerFaces[2];        // 0x15e4
};

#endif // HUDGRAPHICS_H
