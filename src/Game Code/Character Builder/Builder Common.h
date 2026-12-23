#ifndef SCROLLINGMENU_H
#define SCROLLINGMENU_H

#include "Game Code/Car Builder/Car Display.h"
#include "Engine/Objects/GenStatic.h"

#include "Game Code/Overlay/HUD Widget.h" // cSecondaryManager, cCarDisplay

struct cFont;
struct cOverlay;
class cTextString;
class cModel;

// The scrolling menu of the car and character builder front-end. It is a table of up to 64 rows
// ("tiers"); each row holds five doubly linked item lists, one per "direction" (bit n of an item's
// mask puts it in list n). Items come from one block sized by the constructor.

// One sprite of a table that cStaticOverlayManager::Build creates. UNSURE-NAME (member names)
// SIZE 0x44
struct sInitOverlayProps {
	const char* m_pName;    // 0x00 looked up by GetOverlay
	float m_X;             // 0x04 UNSURE-NAME
	float m_Y;             // 0x08 UNSURE-NAME
	float m_Width;         // 0x0c UNSURE-NAME
	float m_Height;        // 0x10 UNSURE-NAME
	float m_TileX;         // 0x14 UNSURE-NAME
	float m_TileY;         // 0x18 UNSURE-NAME
	unsigned char m_R;     // 0x1c
	unsigned char m_G;     // 0x1d
	unsigned char m_B;     // 0x1e
	unsigned char m_A;     // 0x1f
	const char* m_pTexture; // 0x20
	float m_U0;            // 0x24 UNSURE-NAME
	float m_v0;            // 0x28 UNSURE-NAME
	float m_U1;            // 0x2c UNSURE-NAME
	float m_v1;            // 0x30 UNSURE-NAME
	float m_Angle;         // 0x34 UNSURE-NAME
	int m_Transparency;    // 0x38 UNSURE-NAME (eTransparencyType)
	int m_Mode;            // 0x3c UNSURE-NAME
	int m_Layer;           // 0x40 UNSURE-NAME
};

// The icon tables and the two texture path buffers, all defined in Builder Overlays.cpp (one object file of data).
extern sInitOverlayProps CharBuilderProps[];
extern int NumCharBuilderProps;
extern char g_redPegTexture[256];
extern char g_bluePegTexture[256];
extern sInitOverlayProps ScrollingMenuProps[];
extern int NumScrollingMenuProps;

// Named sprites (the table at 0x5447f8). SIZE 0x404
class cStaticOverlayManager {
public:
	cStaticOverlayManager();
	~cStaticOverlayManager();                                      // empty
	void Build(sInitOverlayProps* p_descs, int p_count); // build the sprites
	void Show();                              // show all
	void Hide();                              // hide all
	void Destroy();                              // free all
	cOverlay* GetOverlay(const char* p_name); // PS2 name: find by name

	cOverlay* m_Sprites[0x80]; // 0x000
	const char* m_Names[0x80];       // 0x200
	int m_Count;                     // 0x400
};

// A text with its width, used for the two label slots. SIZE 0x0c
class cScrollingTextString {
public:
	static const float TEXT_SCROLL_SPEED;
	enum { c_plus = -2 }; // PLUS: "PLUS", in place of a string's number
	cScrollingTextString();
	~cScrollingTextString(); // empty
	void Initialise();             // create the text
	void Update(float p_dt);   // scroll
	void ShutDown();             // free the text
	void MovePosition(const sPoint* p_pos);
	void SetFontAndSize(cFont* p_font, float p_scale);
	void SetText(int p_id, int p_flags, float p_speed);
	void RepeatString(wchar_t* p_text, int p_flags, float p_speed);

	cTextString* m_pText; // 0x00
	float m_Width;        // 0x04
	float m_Scale;        // 0x08
};

// cScrollingMenu::sMenuItemInternal::m_type / cScrollingMenu::sInitScrollingMenuItem::m_type: what the item is drawn as. UNSURE-NAME (from the draw branches)
enum eScrollingMenuItemType {
	eScrollingMenuItemType_Sprite = 0,
	eScrollingMenuItemType_Model = 1,
	eScrollingMenuItemType_CarDisplay = 2
};

// cScrollingMenu::m_state, and the queued move in m_pending. UNSURE-NAME (from what Update runs per value)
enum eScrollingMenuState {
	eScrollingMenuState_Idle = 0,
	eScrollingMenuState_MoveLeft = 1,
	eScrollingMenuState_MoveRight = 2,
	eScrollingMenuState_MoveUp = 3,
	eScrollingMenuState_MoveDown = 4,
	eScrollingMenuState_FadeText = 5
};

// The menu's camera comes from the Game Manager's cSecondaryManager (gTheGameManager.m_pSecondaryManager).

// Hide / show an object the way the menu does.
// UNSURE-NAME: invented helper name.
inline void HideObject(cObject* p_object)
{
	p_object->GetControl().SetRenderSleep(1);
}

// Show an object again the way the menu does.
// UNSURE-NAME: invented helper name.
inline void ShowObject(cObject* p_object)
{
	p_object->GetControl().SetRenderSleep(0);
}


// What cScrollingMenu::GetCurrentSelection reports about the current item. SIZE 0x1c
struct sScrollingMenuItem {
	int m_Row;        // 0x00
	int m_Link;       // 0x04 UNSURE-NAME
	int m_Id;         // 0x08
	int m_Texture;    // 0x0c UNSURE-NAME
	intptr_t m_Model; // 0x10 the item's model UNSURE-NAME PORT: pointer-sized
	intptr_t m_Creation; // 0x14 UNSURE-NAME PORT
	float m_Scale;    // 0x18
};

// Description of a row for AddTier.
struct sInitScrollingMenuTier {
	int m_Row;      // 0x00
	int m_Parent;   // 0x04
	int m_TextId;   // 0x08 UNSURE-NAME
	int m_Loop;     // 0x0c
};


// SIZE 0x230c at least
class cScrollingMenu {
public:
	// Description of an item for AddItem. SIZE 0x44
	struct sInitScrollingMenuItem {
		int m_Row;              // 0x00
		int m_Link;             // 0x04 row the item leads to
		int m_Id;               // 0x08
		const char* m_pTexture;  // 0x0c
		const char* m_pModel;    // 0x10
		intptr_t m_Creation;    // 0x14 UNSURE-NAME PORT
		int m_Type;             // 0x18 UNSURE-NAME
		int m_TextId;           // 0x1c UNSURE-NAME
		int m_ChassisIndex;     // 0x20 UNSURE-NAME
		float m_Size;           // 0x24
		int m_Rotation;         // 0x28 degrees; UNSURE-NAME
		float m_OffsetY;        // 0x2c
		int m_Values[5];        // 0x30
	};

	// One item of a row; linked in each of the five directions. SIZE 0x74
	struct sMenuItemInternal {
		// The row a move goes to: the given one, or this item's link. UNSURE-NAME
		int GetTargetRow(int p_row) const
		{
			int target;

			if (p_row == -1) {
				target = m_Link;
			}
			else {
				target = p_row;
			}

			return target;
		}
		sMenuItemInternal* m_Prev[5]; // 0x00
		sMenuItemInternal* m_Next[5]; // 0x14
		int m_Texture;        // 0x28 icon texture page, -1: none; UNSURE-NAME
		cModel* m_pModel;      // 0x2c
		intptr_t m_Creation;  // 0x30 PORT: sBrickCreationWrapper* of a car item, else 0; UNSURE-NAME
		int m_Type;           // 0x34 eScrollingMenuItemType; UNSURE-NAME
		int m_TextId;         // 0x38 label string, -1: use the row's; UNSURE-NAME
		int m_Id;             // 0x3c
		int m_Link;           // 0x40 row the item leads to, -1: none; UNSURE-NAME
		unsigned int m_Mask;  // 0x44 directions in which the item is reachable
		int m_ChassisIndex;   // 0x48 WheelData entry whose wheels are drawn on the model, -1: none; UNSURE-NAME
		float m_Scale;        // 0x4c
		int m_Rotation;       // 0x50 turn about the vertical axis, in degrees; UNSURE-NAME
		Vector m_Offset;      // 0x54
		int m_Values[5];      // 0x60 per direction: number drawn under the icon; an item with one >= 0 cannot be selected
	};

	// One row ("tier") of the menu: the items in each of the five directions. SIZE 0x74
	// UNSURE-NAME (struct and field names; PS2 debug info does not cover the menu). Nested like
	// sMenuItemInternal, whose pointers it holds: UNSURE (PS2 names no function taking it)
	struct sScrollingMenuTier {
		int m_Parent;          // 0x00 row to go back to, -1: none
		int m_Count[5];        // 0x04 items in the direction, -1: row unused
		int m_Active[5];       // 0x18 items with their mask bit set
		int m_Dir;             // 0x2c current direction
		sMenuItemInternal* m_Cur[5];   // 0x30 current item
		sMenuItemInternal* m_Head[5];  // 0x44 first item
		sMenuItemInternal* m_Tail[5];  // 0x58 last item
		int m_TextId;          // 0x6c label string for items without their own; UNSURE-NAME
		int m_Loop;            // 0x70 the list wraps around
	};

	static const float ENLARGED_ICON_SIZE;
	static const float ICON_Y_POSITION;
	static const float LEFT_RIGHT_TIME;
	static const float UP_DOWN_TIME;
	static const float FADE_TEXT_TIME;
	static const float TEXT_Y_POSITION;
	static const float TEXT_SCALE;
	static const char* pDISABLED_ICON_NAME;
	static const char* pARROW_INACTIVE_NAME;
	static const char* pARROW_ACTIVE_NAME;
private:
	// private: the .bss order of ARROW_SIZE and INV_SCALE_AREA_X needs the access letter 0.
	static const sPoint ARROW_SIZE;
public:
	static const float ICON_SIZE;
	static const float SCALE_AREA_X;
	static const float ICON_SPACING;
	static const float ICON_SPACING_Y;
	static const float ASPECT_RATIO;
private:
	static float INV_GROW_SIZE;
	static float INV_SCALE_AREA_X;
public:
	cScrollingMenu(int p_capacity);
	~cScrollingMenu();
	void BeginBuild();                            // allocate
	void AddTier(sInitScrollingMenuTier& p_desc);            // set up a row
	void AddItem(sInitScrollingMenuItem& p_desc, int p_mask); // add an item
	void SetFont(cFont* p_font);
	void FindModelParams(cModel* p_model, sMenuItemInternal* p_item); // scale and offset from the model's bounds
	void FindCarDisplayOffset(sBrickCreationWrapper* p_box, Vector& p_out);
	void CalculateRotationQuat(Quaternion& p_out, int p_degrees);
	void EndBuild();
	void Show(int p_a, int p_b);
	void Hide();
	void SetUpCamera();
	void ReturnCamera();                            // release the camera
	void ShowText();
	void HideText();
	void HideIcons();
	void Destroy();
	int MoveLeft();
	int MoveRight();
	void MoveUp();
	void MoveDown(int p_a);
	void MakeSureCurrentItemIsEnabled();
	int GetCurrentSelection(sScrollingMenuItem& p_out);
	void SetDefaultSelection(int p_row, int p_id, int p_dir);
	void SetCurrList(int p_row, int p_dir);
	void SetItemEnabled(int p_row, int p_id, int p_set, int p_dir);
	int CheckMouseActivation(class cMouseControl* p_in);
	int Update(float p_dt);
	// UNSURE-NAME: invented helper name.
	inline void HideUnused()  // hide everything not drawn this frame
	{
		int i;
		for (i = m_numSprites; i < 0x20; i++) {
			cOverlay* s = m_Sprites[i];
			s->SetVisibility(0);
		}

		for (i = m_numObjects; i < 0x32; i++) {
			cGeneralStatic* o = m_Objects[i];
			if (o) {
				HideObject(o);
			}
		}

		for (i = m_numCarDisplays; i < CarDisplays(); i++) {
			cCarDisplay* e = m_CarDisplays[i];
			if (e) {
				e->DestroyCar();
			}
		}

		for (i = m_numTexts; i < 8; i++) {
			cTextString* t = m_Texts[i];
			if (t) {
				t->Free();
				m_Texts[i] = 0;
			}
		}
	}
	sMenuItemInternal* GetNewItem();
	void NewLinkedListEntry(int p_row, sMenuItemInternal* p_item, int p_mask);
	sMenuItemInternal* FindTierItemWithId(int p_row, int p_id, int p_dir);
	void InitIconOverlays();
	void InitIconObjects();
	void InitIconCarDisplays();
	void SetTierIconPositions(int p_row, sMenuItemInternal* p_item, float p_x, float p_y);
	// PLUS: what the last Update showed and where. The sprites, objects and car displays go to the items in the order they
	// are drawn, so one shows another item as the row moves on, and must be blended from that item's place, not its own.
	struct sShownItem {
		sMenuItemInternal* m_pItem;
		float m_X;
		float m_Y;
		Vector m_Place;        // a model's or car's
		sOverlayProps m_Look;  // a sprite's
	};
	sShownItem m_Shown[2][0x40]; // the last Update's and this one's
	int m_numShown[2];
	void ShownBegin();
	const sShownItem* ShownBefore(sMenuItemInternal* p_item, float p_x);
	sShownItem* ShownNow(sMenuItemInternal* p_item, float p_x, float p_y);
	void DoMoveLeft();
	void DoMoveRight();
	void DoMoveUp();
	void DoMoveDown();
	void DoFadeText();
	void DoTextCrossFade(float p_alpha);
	void InitArrows();
	void ShutDownArrows();

	sScrollingMenuTier m_Tiers[0x40]; // 0x0000
	sMenuItemInternal* m_pItems;               // 0x1d00 block of m_capacity items
	int m_numItems;                   // 0x1d04
	int m_Capacity;                   // 0x1d08
	cOverlay* m_Sprites[0x20];  // 0x1d0c
	int m_numSprites;                 // 0x1d8c
	cGeneralStatic* m_Objects[0x32];  // 0x1d90
	int m_numObjects;                 // 0x1e58
	int m_HasObjects;                 // 0x1e5c
	cCarDisplay* m_CarDisplays[10];   // 0x1e60 UNSURE-NAME PLUS: was 8
	static int CarDisplays();         // PLUS: the top row can have one too, seen while it leaves
	int m_numCarDisplays;             // 0x1e80 used this frame; UNSURE-NAME
	int m_HasCarDisplays;             // 0x1e84 UNSURE-NAME
	cTextString* m_Texts[8];         // 0x1e88
	int m_numTexts;                   // 0x1ea8
	cOverlay* m_Arrows[2];      // 0x1eac
	int m_ArrowTex0;                  // 0x1eb4
	int m_ArrowTex1;                  // 0x1eb8
	cModel* m_pIconModel;              // 0x1ebc icon objects' own model, restored before shutdown; UNSURE-NAME
	cCamera* m_pCamera;                // 0x1ec0
	int m_UpCamera;                  // 0x1ec4
	sMenuItemInternal* m_pCurrent;             // 0x1ec8
	int m_Row;                        // 0x1ecc
	int m_State;                      // 0x1ed0
	int m_Pending;                    // 0x1ed4
	float m_Time;                     // 0x1ed8
	float m_invTime;                  // 0x1edc
	float m_Speed;                    // 0x1ee0
	sMenuItemInternal* m_pPrevious;            // 0x1ee4
	int m_PreviousRow;                // 0x1ee8
	cScrollingTextString* m_Labels[2];           // 0x1eec
	unsigned int m_Flip;              // 0x1ef4 index into m_labels is m_flip == 0
	cStaticOverlayManager m_Icons;                 // 0x1ef8
	int m_SelectedIconTexture;                  // 0x22fc UNSURE-NAME
	int m_DisabledIconTexture;        // 0x2300 UNSURE-NAME
	int m_BackgroundTexture;          // 0x2304 "icon_background" page, restored by Destroy; UNSURE-NAME
	int m_IconsHidden;                // 0x2308 UNSURE-NAME
	void ShowIcons(); // PS2 (no PC body; return type assumed)
	void StartAt(int p_row); // PLUS: after Show: this row at once
};

#endif // SCROLLINGMENU_H
