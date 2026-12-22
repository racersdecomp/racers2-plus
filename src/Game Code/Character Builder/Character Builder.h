#ifndef CHARACTER_BUILDER_H
#define CHARACTER_BUILDER_H

#include "Engine/Core/maths.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Lighting.h"
#include "Game Code/Character Builder/Builder Common.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/NPC/NPC Text.h"
#include "Game Code/Game Objects/Character Info.h"

struct cFont;
struct cOverlay;
class cTextString;
class cSecondaryControls;

// The front-end character builder ("Game Data\Frontend\Ch Builder Bits"; unit Character Builder.cpp). All class names
// are guesses.

struct sGameData; // Game Settings.h

extern int NumCharacterBuilderMenuTiers;
extern sInitScrollingMenuTier CharacterBuilderMenuTiers[];
extern int NumCharacterBuilderMenuItems;
extern cScrollingMenu::sInitScrollingMenuItem CharacterBuilderMenuItems[];


// SIZE 0x27b4
class cCharacterBuilderManager {
public:
	// UNSURE-NAME (no PS2 enums): the menu tiers in order (their CB_* animations and body parts).
	enum eBuilderStep {
		eBuilderInactive = -1,
		eBuilderHead,
		eBuilderHat,
		eBuilderTorso,
		eBuilderLegs,
		eBuilderConfirm,
		eBuilderFinished
	};
	// UNSURE-NAME: the items of the confirm tier (tick.tga / cross2.tga).
	enum eConfirmItem { eConfirmAccept, eConfirmRedo };
	// UNSURE-NAME: the menu move the preview sprites slide with (MoveLeft / Right / Up / Down).
	enum eSlideDirection { eSlideLeft = 1, eSlideRight, eSlideUp, eSlideDown };
	// UNSURE-NAME: cScrollingMenu::CheckMouseActivation's results.
	enum eMouseActivation { eMouseLeftArrow = 1, eMouseRightArrow, eMouseIcon };

	cCharacterBuilderManager();
	~cCharacterBuilderManager();

	void Initialise(cFont* p_font);
	int Update(float p_time, class cSecondaryControls* p_input);
	void Begin(int p_player);
	void DrawPartOverlays(float p_time);
	void ClipOverlayToViewport(cOverlay* p_sprite);
	void End();
	void Destroy();
	void BuildScrollingMenu();
	void SetUpMiniFig();
	void ReturnMiniFig();
	void SetUpLights();
	void ReturnLights();
	void SetUpCamera();
	void ReturnCamera();
	void InitScrollingState(int p_direction, float p_duration);
	int SelectBodyPart(sScrollingMenuItem& p_item);
	void ApplyBodyPart(sScrollingMenuItem& p_item);

	// Member names are inferred from behaviour (UNSURE-NAME, all of them).
	int m_Step;                                // 0x00 eBuilderStep
	int m_Player;                              // 0x04
	cFont* m_pFont;                             // 0x08
	cStaticOverlayManager m_Overlays;          // 0x0c the fixed sprites (pegs, logo, frames)
	cScrollingMenu m_Menu;                     // 0x410
	cLegoMiniFig* m_pMiniFig;                   // 0x271c
	int m_MiniFigSlot;                         // 0x2720 secondary manager handle, -1 when not held (also the other slots)
	cCamera* m_pCamera;                         // 0x2724
	int m_CameraSlot;                          // 0x2728
	cAmbientLight* m_pAmbientLight;             // 0x272c
	int m_AmbientLightSlot;                    // 0x2730
	cDirectionalLight* m_DirectionalLights[2]; // 0x2734
	int m_DirectionalLightSlots[2];            // 0x273c
	int m_SlideDirection;                      // 0x2744 eSlideDirection of the running slide
	int m_NextSlideDirection;                  // 0x2748 taken over when the delay ends
	float m_SlideTimeLeft;                     // 0x274c
	float m_SlideDuration;                     // 0x2750
	float m_SlideRate;                         // 0x2754 1 / duration
	float m_SlideDelayLeft;                    // 0x2758 time until the next slide starts
	cOverlay* m_pPartOverlay;                   // 0x275c preview of the selected part
	cOverlay* m_pPreviousPartOverlay;           // 0x2760 preview sliding out
	int m_PartPage;                            // 0x2764 texture page of m_partOverlay
	int m_PreviousPartPage;                    // 0x2768 texture page of m_previousPartOverlay
	int m_PegTexture;                          // 0x276c
	cFont* m_pFontCopy;                        // 0x2770 copy of the font. UNSURE-NAME
	cTextString* m_pFirstPromptText;            // 0x2774
	cTextString* m_pFirstPromptShadow;          // 0x2778
	cTextString* m_pSecondPromptText;           // 0x277c
	cTextString* m_pSecondPromptShadow;         // 0x2780
	cTextString* m_pPlayerNameText;             // 0x2784
	int m_FirstTorsoID;                        // 0x2788 part ID of menu item 0 (menus offer the last 8 parts)
	int m_FirstLegsID;                         // 0x278c
	int m_FirstHeadID;                         // 0x2790
	int m_FirstFaceID;                         // 0x2794
	sCharacterInfo m_Character;                // 0x2798 the parts picked so far
	int m_Male;                                // 0x27a8 set from the face picked
	int m_ApplyPending;                        // 0x27ac apply the selection once the menu has stopped
	float m_FinishedTime;                      // 0x27b0 time spent on the finished step
};

#endif // CHARACTER_BUILDER_H
