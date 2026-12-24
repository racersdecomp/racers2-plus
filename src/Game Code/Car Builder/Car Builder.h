#ifndef CARBUILDERSCREEN_H
#define CARBUILDERSCREEN_H

class cCarDisplay;
class cAmbientLight;
class cDirectionalLight;

#include "Game Code/Bricks/Unique Blocks.h"

class cLegoMiniFig; // Minifigs.h
#include "Game Code/Character Builder/Builder Common.h"

class cModel;
struct cFont;
class cTextString;

// Car builder front-end screen (unit 0x4663c0 - 0x46a240).

// A saved car (0x2f4 bytes) as kept in the per-player data: sBrickCreationWrapper (Brick Builder.h).
struct sBrickCreationWrapper;

// Stand-in view of a saved car: GetDriverPos reads the record at [m_index] to find the seat.
struct sCarBuilderRec {
	int m_pad0x00[3];
	int m_Brick; // 0x0c UNSURE-NAME
	int m_Rot;   // 0x10 UNSURE-NAME
};

struct sCarBuilderListEntry {
	int m_Index;               // 0x00
	int m_pad0x04[3];          // 0x04
	sCarBuilderRec m_Recs[1];  // 0x10
};

// Five ids, all -1 when unused.
// SIZE 0x14
struct sCarBuilderIds {
	static void Clear(int* p_ids)
	{
		for (int i = 0; i < 5; i++) {
			p_ids[i] = -1;
		}
	}

	int m_Ids[5];
};

// The menu item description the Make*MenuItem helpers fill in is cScrollingMenu::sInitScrollingMenuItem (Builder Common.h).

// Sub-objects of the screen: the icon set (m_menuA) and the scrolling menu (m_menuB) of
// Builder Common.h. The resource tracker gTheGameManager.m_pSecondaryManager is cSecondaryManager (Secondaries.h), the object
// gTheGameManager.m_pNPCTextManager cNPCTextManager (NPC Text.h): Game Manager members (Game Data.h).



class cBrickManager; // Brick Builder.h (the car builder's brick grid object)

// Screen state (m_state): named from Update's per-state behaviour.
enum eCarBuilderState {
	CBS_Inactive = -1,  // not started / after End
	CBS_Intro = 0,      // intro NPC text, then the menu is shown
	CBS_Menu = 1,       // the scrolling menu is active
	CBS_PlaceBrick = 2, // a brick is being placed (m_object->Update)
	CBS_Finished = 3    // car chosen: NPC text, then Update returns 1
};

// Update's return value (UNSURE-NAME): named from what Update returns them for and what
// cSecondaryManager::UpdateObject does with them (finished -> next screen / race; back -> character builder or menu).
enum eCarBuilderResult {
	CBRes_None = 0,     // still running
	CBRes_Finished = 1, // car chosen and the closing NPC text is done
	CBRes_Back = 2      // the back button (0x202) in the intro or on the top row
};

// Menu rows (sScrollingMenuItem::m_row) the screen tests, named from the Make*MenuItem helpers and Update's behaviour;
// rows 4-8 are the other brick categories (p_flag + 3), 0 and 2 are not identified.
enum eCarBuilderRow {
	CBR_PreBuiltCar = 1, // MakePreBuiltCarMenuItem
	CBR_Chassis = 3,     // first brick category (flag 0 = chassis)
	CBR_UseCar = 9,      // id 0 takes the car being built / chosen, else keeps building
	CBR_SaveCar = 10,    // id 0 saves into the first free garage slot
	CBR_GarageCar = 11,  // MakeGarageCarMenuItem
	CBR_PlusCar = 12     // PLUS: the special vehicles, in place of a world's cars
};

// UNSURE-NAME: GetState's codes, the point of the screen the NPC talks about (named from the NPC_PV_* text each shows).
enum eCarBuilderPrompt {
	CBP_Intro = 0,
	CBP_TopBar = 1,
	CBP_PreBuiltCar = 2,
	CBP_BuildStart = 3,
	CBP_Chassis = 4,
	CBP_Bricks = 5,
	CBP_PlaceBrick = 6,
	CBP_UseCar = 7,
	CBP_SaveCar = 8,
	CBP_GarageFull = 9,
	CBP_Finished = 10
};

// SIZE 0x27e4
class cCarBuilderManager {
public:
	cCarBuilderManager();
	~cCarBuilderManager();

	void Initialise(cFont* p_font, int p_a);
	// PLUS: p_choose: only a car that is there already is taken, nothing is built; the world is then PlusSpecial::Category or one
	void Begin(int p_a, int p_b, int p_c, int p_choose = 0);
	void ShowChosen(); // PLUS: its name
	void PlaceTitle(); // PLUS
	int CarsRow() { return m_Special ? CBR_PlusCar : CBR_PreBuiltCar; } // PLUS
	int Update(float p_time, class cSecondaryControls* p_input);     // the per frame update
	void LoadWheelModels();
	void BuildScrollingMenu();
	void SetUpCameras();
	void UpdateCameras(float p_dt);
	void SetUpMiniFig();
	void SetUpLights();
	void DestroyWheelModels();
	cModel* GetStoredWheelModel(int p_index);
	void LoadPreBuiltCars();
	void DestroyPreBuiltCars();
	void SaveCarToGarage(int p_slot); // PS2 name: store the car in garage slot p_slot (-1: first free)
	void End();
	void Destroy();
	void ReturnMiniFig();
	void ReturnLights();
	void ReturnCameras();
	void GetDriverPos(Vector& p_out);
	// Helpers that fill a menu item description (members: the callers load ecx = this; they do not use it).
	void MakeTickMenuItem(int p_a, cScrollingMenu::sInitScrollingMenuItem& p_desc);
	void MakeDividerMenuItem(int p_a, int* p_b, cScrollingMenu::sInitScrollingMenuItem& p_desc); // PS2 MakeDividerMenuItem(int,int*,sInitScrollingMenuItem&) per the mangled name; no PC body, so the return type is assumed
	// PS2: MakePreBuiltCarMenuItem(int,int,sBrickCreationWrapper*,sInitScrollingMenuItem&) and
	// MakeGarageCarMenuItem(int,sBrickCreationWrapper*,sInitScrollingMenuItem&) (global, Car Builder.cpp).
	void MakePreBuiltCarMenuItem(int p_index, int p_car, sBrickCreationWrapper* p_bricks, cScrollingMenu::sInitScrollingMenuItem& p_desc);
	void MakeGarageCarMenuItem(int p_index, sBrickCreationWrapper* p_bricks, cScrollingMenu::sInitScrollingMenuItem& p_desc);
	void MakeBrickMenuItem(cLegoUniqueBlocks* p_bricks, char* p_name, tBrickType p_flag, int p_id, cScrollingMenu::sInitScrollingMenuItem& p_desc);
	void GoBackToScrollingMenu();
	void DisableMenuItems();
	void SetBricksLeftText();
	int GetState(int& p_out);
	int GetChooseBrickState();
	int GetChassisIndexFromChassisName(char* p_name);
	int GetChassisIndexFromChassisName(const sFileName& p_name) { return GetChassisIndexFromChassisName((char*) p_name.Name); }

	int m_Worlds; // 0x00 bit per world whose parts are offered, -1 for all. UNSURE-NAME
	int m_Player;                      // 0x04 index into the per-player data
	eCarBuilderState m_State;          // 0x08
	int m_Racer;                       // 0x0c racer slot being built for. UNSURE-NAME
	int m_Flags;                       // 0x10 progress bits (4: building a custom car). UNSURE-NAME
	int m_CanGoBack;                   // 0x14 the back button is accepted. UNSURE-NAME
	float m_Timer;                     // 0x18 time in the current state. UNSURE-NAME
	cFont* m_pFont;                     // 0x1c
	cBrickManager* m_pObject;           // 0x20 PS2 pBrickManager
	cCarDisplay* m_pCarDisplay;         // 0x24 UNSURE-NAME
	int m_CountA;                      // 0x28
	int m_CountB;                      // 0x2c
	int m_Selected;                    // 0x30
	sBrickCreationWrapper* m_List[80]; // 0x34 PLUS: was 16; after a world's cars the adventure's own one; or the special vehicles
	int m_Choose, m_Special;           // PLUS: Begin's p_choose; m_List is the special vehicles
	int OwnCar() { return m_CountA + 8; } // PLUS: where in m_List the adventure's own car is
	int KeptCar() { return m_CountA + 9; } // PLUS: and the one of the player's profile, which the save no longer has
	void OfferOwnCar(int p_column);       // PLUS
	void ListCars(int p_special);         // PLUS: the other row's cars into m_List
	void ScaleSpecials();                 // PLUS
	cTextString* m_Texts[4];           // 0x74 the four positioned labels
	cTextString* m_Counters[2];        // 0x84 the two counters (freed and cleared by their own loops)
	cStaticOverlayManager m_MenuA;     // 0x8c
	cScrollingMenu m_MenuB;            // 0x490
	int m_PegTexture;                  // 0x279c blue peg tile, the menu background. UNSURE-NAME
	int m_Handles2[2];                 // 0x27a0
	cCamera* m_Ptrs2[2];               // 0x27a8
	sBrickCreationWrapper* m_pFramedCar; // PLUS: what the cameras were last put before
	float m_OrbitAngle;                // 0x27b0 UNSURE-NAME
	float m_OrbitSpeed;                // 0x27b4 UNSURE-NAME
	cAmbientLight* m_pAmbientLight;     // 0x27b8 UNSURE-NAME
	int m_AmbientLightHandle;          // 0x27bc -1 when not borrowed. UNSURE-NAME
	cDirectionalLight* m_Ptrs3[3];     // 0x27c0
	int m_Handles3[3];                 // 0x27cc
	cLegoMiniFig* m_pMiniFig;           // 0x27d8 the driver. UNSURE-NAME
	int m_MiniFigHandle;               // 0x27dc -1 when not borrowed. UNSURE-NAME
	cModel** m_ppWheelModels;            // 0x27e0
	int GetBrickRootName(char*, char*); // PS2, dead-stripped; STAND-IN body
	int GetCarBuilderWorldDir(int, char*); // PS2, dead-stripped; STAND-IN body
};


#endif // CARBUILDERSCREEN_H
