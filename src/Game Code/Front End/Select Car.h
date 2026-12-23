#ifndef HUDMODELSELECT_H
#define HUDMODELSELECT_H

struct sBrickCreationWrapper;
class cCarDisplay;
class cAmbientLight;
class cDirectionalLight;

#include "Game Code/Overlay/HUD Widget.h"
#include "Engine/Core/Vec2.h"

// Widget (0x1c8 bytes) that shows one of up to 128 (PLUS: was 80) models in its own small 3D view (a camera, a
// scene with an ambient colour and two directional lights) and steps through them with the
// controls. The name is a guess.
// VTABLE: LEGORACERS2 0x530640
class cCarSelect : public cHudWidget {
public:
	cCarSelect();                                           // 0x42b690

	virtual void FindMenuItemBounds();                                 // 0x42bb90 slot 0
	virtual void Initialise(cFont* p_font);                          // 0x42b710 slot 1
	virtual void ShutDown();                                 // 0x42b770 slot 2
	virtual void End();                                 // 0x42baa0 slot 3
	virtual int Update(int& p_out, const sEdgeControlData& p_a);               // 0x42b990 slot 4
	virtual void SetClipWindow(const sPoint& p_min, const sPoint& p_max);           // 0x42bb00 slot 5

	void Begin(int p_id, const sPoint& p_pos, float p_scale, int p_flag, int p_build, int p_wrap);
	void AddCar(sBrickCreationWrapper* p_model, int p_category = 0);
	void SetCategory(int p_category); // PLUS: to its car last shown
	int Category() const { return m_Categories[m_Current]; }
	void SetCurrCar(int p_index);
	int GetCCData(sBrickCreationWrapper*& p_out);
	void SetUpLights();
	void RemoveLights();
	void SetUpViewPort(const sPoint& p_pos, const sPoint& p_size);

	int m_HideArrows;                    // 0x48. UNSURE-NAME
	sBrickCreationWrapper* m_Models[128];     // 0x4c PLUS: was 80; 36 prebuilt, 40 own, 2 to unlock, and the special vehicles
	int m_Categories[128];            // PLUS: whose car each is; left and right stay with those of the current one
	int m_Last[6];                    // PLUS: of each category, the one last shown; -1: none
	int m_Count;                      // 0x18c
	int m_Current;                    // 0x190
	cCamera* m_pCamera;      // 0x194
	int m_CameraHandle;               // 0x198
	cCarDisplay* m_pView;              // 0x19c
	cAmbientLight* m_pScene;  // 0x1a0
	int m_SceneHandle;                // 0x1a4
	cDirectionalLight* m_Lights[2]; // 0x1a8
	int m_LightHandles[2];            // 0x1b0
	sPoint m_Size;                  // 0x1b8
	sPoint m_Pos;                   // 0x1c0
};

#endif // HUDMODELSELECT_H
