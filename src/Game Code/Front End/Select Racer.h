#ifndef HUDICONSELECT_H
#define HUDICONSELECT_H

class cAmbientLight;
class cDirectionalLight;

#include "Game Code/Game Objects/Character Info.h"
#include "Game Code/Overlay/HUD Widget.h"
#include "Engine/Core/Vec2.h"

class cLegoMiniFig; // Minifigs.h

// Widget (0x12c bytes) that shows one of up to 10 entries through a sprite and its own small 3D
// view, like cCarSelect (Select Car.h). The name is a guess.
// VTABLE: LEGORACERS2 0x530670
class cMiniFigSelect : public cHudWidget {
public:
	cMiniFigSelect();                                            // 0x42c410

	virtual void FindMenuItemBounds();                                 // 0x42c910 slot 0
	virtual void Initialise(cFont* p_font); // slot 1: out of line (PS2)
	virtual void ShutDown();                                 // 0x42c4b0 slot 2
	virtual void End();                                 // 0x42c7a0 slot 3
	virtual int Update(int& p_out, const sEdgeControlData& p_a);               // 0x42c6d0 slot 4
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);           // 0x42c880 slot 5

	void Begin(int p_id, const sPoint& p_pos, float p_scale, int p_flag, int p_build, int p_wrap);
	void AddMiniFig(const sCharacterInfo& p_entry);
	void SetCurrMiniFig(int p_index);
	void PickMiniFigParts(int p_index); // PS2 name: show the parts of entry p_index
	int GetMiniFigInfo(sCharacterInfo& p_out);
	void SetUpLights();
	void RemoveLights();
	void SetUpViewPort(const sPoint& p_pos, const sPoint& p_size);

	int m_HideArrows;                    // 0x48. UNSURE-NAME
	sCharacterInfo m_Entries[10];      // 0x4c
	int m_Count;                      // 0xec
	int m_Current;                    // 0xf0
	cCamera* m_pCamera;      // 0xf4
	int m_CameraHandle;               // 0xf8
	cLegoMiniFig* m_pSprite;  // 0xfc
	int m_SpriteHandle;               // 0x100
	cAmbientLight* m_pScene;  // 0x104
	int m_SceneHandle;                // 0x108
	cDirectionalLight* m_Lights[2]; // 0x10c
	int m_LightHandles[2];            // 0x114
	sPoint m_Size;                  // 0x11c
	sPoint m_Pos;                   // 0x124
};

#endif // HUDICONSELECT_H
