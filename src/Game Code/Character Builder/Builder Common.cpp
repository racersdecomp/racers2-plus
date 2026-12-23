#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Screen Shape.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Character Builder/Builder Common.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Overlay/Font.h"
#include "Engine/Core/Math Macros.h"

#include "Engine/Core/maths.h"

#include "Game Code/Ensure Objects Linked.h"
#include "Game Code/Game Objects/cFlare.h"
#include "Engine/Core/Localisation Strings.h"
#include "Engine/Core/Memory.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Bricks/LegoBrick Utils.h"
#include "Engine/Objects/GenStatic.h"
#include "Game Code/Car Builder/Car Builder.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game View.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Render/Sub Frame.h" // PLUS
#include <stdio.h>

#include <math.h>
#include <string.h>

#include "Game Code/Car Builder/Car Display.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Core/Timer bars.h"
#include "Engine/Render/Camera.h"
#include "Engine/Core/Vec2.h"

// 0x4604c0 / 0x4604d0: compiler-generated dynamic initialiser (pi + pi, from maths.h).

// Float constants of this unit (the pool after pi, 2.237 and 3.6). 0x5326e8 is not annotated because
// Camera.cpp uses the same address with a literal (the linker pools identical float constants).

// GLOBAL: LEGORACERS2 0x532698
const float c_iconModelViewExtent = 13.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53269c
const float c_iconModelGrowScale = 1.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5326a0
const float c_iconCameraZoom = 80.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5326a4
const float cScrollingMenu::ICON_SIZE = 0.08f;

// GLOBAL: LEGORACERS2 0x5326a8
const float cScrollingMenu::ENLARGED_ICON_SIZE = 0.115f;

// GLOBAL: LEGORACERS2 0x5326ac
const float cScrollingMenu::SCALE_AREA_X = 0.03f;

// GLOBAL: LEGORACERS2 0x5326b0
const float cScrollingMenu::ICON_SPACING = 0.07f;

// GLOBAL: LEGORACERS2 0x5326b4
const float cScrollingMenu::ICON_SPACING_Y = 0.025f;

// GLOBAL: LEGORACERS2 0x5326b8
const float cScrollingMenu::ASPECT_RATIO = 1.3333334f;

// GLOBAL: LEGORACERS2 0x5326bc
const float cScrollingMenu::ICON_Y_POSITION = 0.19f;

// GLOBAL: LEGORACERS2 0x5326c0
const float cScrollingMenu::LEFT_RIGHT_TIME = 0.3f;

// GLOBAL: LEGORACERS2 0x5326c4
const float cScrollingMenu::UP_DOWN_TIME = 0.4f;

// GLOBAL: LEGORACERS2 0x5326c8
const float cScrollingMenu::FADE_TEXT_TIME = 0.2f;

// GLOBAL: LEGORACERS2 0x5326cc
const float cScrollingMenu::TEXT_Y_POSITION = 0.252f;

// GLOBAL: LEGORACERS2 0x5326d0
const float cScrollingMenu::TEXT_SCALE = 0.4f;

// GLOBAL: LEGORACERS2 0x5326d4
const float cScrollingTextString::TEXT_SCROLL_SPEED = -0.125f;

// GLOBAL: LEGORACERS2 0x5326d8
const float c_invWindUpPhase = 1.5384616f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5326dc
const float c_invScrollPhase = 2.8571427f; // UNSURE-NAME

// 0x5326e0 (4.166667) and 0x5326e4 (0.24) are literals in 0x463390 (a const global loads first in the X16 compare).


// 0x4604e0 / 0x4604f0: initialiser of NoName.

// .data of this unit.

// Dynamic initialisers (thunk + function pairs, not annotated):
// 0x460500 / 0x460510: MF_IntoRunBlend = 1.0f / MF_IntoRunTime

// 0x460530 / 0x460540: MF_FromBuilderAnimBlend = 1.0f / MF_BuilderAnimTime

// 0x460560 / 0x460570
// GLOBAL: LEGORACERS2 0x570cc8
const Vector IconObjectCentrePos(100.0f, -100.0f, 0.0f);

// 0x460590 / 0x4605a0
// GLOBAL: LEGORACERS2 0x570cd8
const Vector IconObjectCamOffset = Vector(-6.25f, 5.0f, 0.0f);

// 0x4605c0 / 0x4605d0
// GLOBAL: LEGORACERS2 0x570c98
const Vector IconObjectCamTargetOffset(0.0f, 0.0f, 0.0f);

// 0x4605f0 / 0x460600
// GLOBAL: LEGORACERS2 0x570c70
const Vector IconObjectCamUpDir(0.0f, 1.0f, 0.0f);

// 0x460620 / 0x460630
// GLOBAL: LEGORACERS2 0x570c88
const sPoint IconObjectCamViewPortPos(0.0f, 0.13f);

// 0x460650 / 0x460660
// GLOBAL: LEGORACERS2 0x570c58
const sPoint IconObjectCamViewPortSize(1.0f, 0.12f);

// The next three initialisers (0x462120 / 0x462130, 0x462150 / 0x462160, 0x462180 / 0x462190)
// are in the middle of the unit; they are defined further down.

// GLOBAL: LEGORACERS2 0x543e48
const char* cScrollingMenu::pDISABLED_ICON_NAME = "Game Data\\Frontend\\Ch Builder Bits\\cross2.tga";

// GLOBAL: LEGORACERS2 0x543e4c
const char* cScrollingMenu::pARROW_INACTIVE_NAME = "Game Data\\Frontend\\Ch Builder Bits\\Arrows Inactive.tga";

// GLOBAL: LEGORACERS2 0x543e50
const char* cScrollingMenu::pARROW_ACTIVE_NAME = "Game Data\\Frontend\\Ch Builder Bits\\Arrows Active.tga";

// FUNCTION: LEGORACERS2 0x460680 FOLDED
cStaticOverlayManager::cStaticOverlayManager()
{
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
cStaticOverlayManager::~cStaticOverlayManager()
{
}

// FUNCTION: LEGORACERS2 0x460690
void cStaticOverlayManager::Build(sInitOverlayProps* p_descs, int p_count)
{
	int i;

	m_Count = 0;

	sOverlayProps desc;

	for (i = 0; i < p_count; i++, p_descs++) {
		cBGRA color(p_descs->m_B, p_descs->m_G, p_descs->m_R, p_descs->m_A);
		cTextureUV uv0(p_descs->m_U0, p_descs->m_v0);
		cTextureUV uv1(p_descs->m_U1, p_descs->m_v1);
		desc.Colour = color;
		desc.Texture.Uv[0] = uv0;
		desc.Texture.Uv[1] = uv1;
		desc.Texture.Page = gpRenderer->LoadTexture(p_descs->m_pTexture, tMapTypeBase, -1, 1, 1);
		sPoint pos(p_descs->m_X, p_descs->m_Y);
		sPoint size(p_descs->m_Width, p_descs->m_Height);
		sPoint tile(p_descs->m_TileX, p_descs->m_TileY);
		desc.Angle = p_descs->m_Angle;
		desc.Transparency = (eTransparencyType) p_descs->m_Transparency;
		desc.Positions[0] = pos;
		desc.Positions[1] = size;
		desc.TileSize = tile;
		desc.OverlayFlags = p_descs->m_Mode;

		m_Sprites[m_Count] = gOverlayManager.GetOverlay(desc);
		m_Sprites[m_Count]->SetLayer(p_descs->m_Layer);
		m_Names[m_Count] = p_descs->m_pName;
		m_Sprites[m_Count]->SetVisibility(0);
		m_Count++;
	}
}

// FUNCTION: LEGORACERS2 0x4608a0
void cStaticOverlayManager::Show()
{
	int i;

	for (i = 0; i < m_Count; i++) {
		m_Sprites[i]->SetVisibility(1);
	}
}

// FUNCTION: LEGORACERS2 0x4608d0
void cStaticOverlayManager::Hide()
{
	int i;

	for (i = 0; i < m_Count; i++) {
		m_Sprites[i]->SetVisibility(0);
	}
}

// FUNCTION: LEGORACERS2 0x460900
void cStaticOverlayManager::Destroy()
{
	int i;

	for (i = 0; i < m_Count; i++) {
		m_Names[i] = 0;
		m_Sprites[i]->SetVisibility(0);
		gpRenderer->UnloadTexture(m_Sprites[i]->Desc.Texture.Page, 1);
		m_Sprites[i]->Free();
		m_Sprites[i] = 0;
	}

	m_Count = 0;
}

// FUNCTION: LEGORACERS2 0x460970
cOverlay* cStaticOverlayManager::GetOverlay(const char* p_name)
{
	int i;

	for (i = 0; i < m_Count; i++) {
		if (strcmp(p_name, m_Names[i]) == 0) {
			return m_Sprites[i];
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4609e0
cScrollingMenu::cScrollingMenu(int p_capacity)
	: m_Capacity(p_capacity), m_HasObjects(0), m_HasCarDisplays(0), m_pIconModel(0), m_UpCamera(-1),
	  m_pCurrent(0), m_Icons()
{
	int i;

	m_numShown[0] = m_numShown[1] = 0; // PLUS

	for (i = 0; i < 0x32; i++) {
		m_Objects[i] = 0;
	}

	for (i = 0; i < 10; i++) {
		m_CarDisplays[i] = 0;
	}

	for (i = 0; i < 8; i++) {
		m_Texts[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x460a50
cScrollingMenu::~cScrollingMenu()
{
}

// FUNCTION: LEGORACERS2 0x460a60
void cScrollingMenu::BeginBuild()
{
	int i;

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	m_pItems = (sMenuItemInternal*) mm->GetMemory(m_Capacity * sizeof(sMenuItemInternal), "Memory for cScrollingMenu");
	m_numItems = 0;
	m_HasObjects = 0;
	m_HasCarDisplays = 0;

	for (i = 0; i < 2; i++) {
		cScrollingTextString* text = new cScrollingTextString;
		m_Labels[i] = text;
		text->Initialise();
	}

	for (int j = 0; j < 0x40; j++) {
		for (int col = 0; col < 5; col++) {
			m_Tiers[j].m_Count[col] = -1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x460b10
void cScrollingMenu::AddTier(sInitScrollingMenuTier& p_desc)
{
	sScrollingMenuTier* tier = &m_Tiers[p_desc.m_Row];
	int i;

	for (i = 0; i < 5; i++) {
		tier->m_Head[i] = 0;
		tier->m_Tail[i] = 0;
		tier->m_Cur[i] = 0;
		tier->m_Count[i] = 0;
		tier->m_Active[i] = 0;
	}

	tier->m_Dir = 0;
	tier->m_Parent = p_desc.m_Parent;
	tier->m_TextId = p_desc.m_TextId;
	tier->m_Loop = p_desc.m_Loop;
}

// FUNCTION: LEGORACERS2 0x460b60
void cScrollingMenu::AddItem(cScrollingMenu::sInitScrollingMenuItem& p_desc, int p_mask)
{
	int link = p_desc.m_Link;
	int row = p_desc.m_Row;
	sMenuItemInternal* item = GetNewItem();

	NewLinkedListEntry(row, item, p_mask);

	if (p_desc.m_pTexture != 0) {
		item->m_Texture = gpRenderer->LoadTexture(p_desc.m_pTexture, tMapTypeBase, -1, 1, 1);
	}
	else {
		item->m_Texture = -1;
	}

	if (p_desc.m_pModel != 0) {
		item->m_pModel = cModel::Read(p_desc.m_pModel, 0, 0, 1);
		FindModelParams(item->m_pModel, item);

		float scale = 1.0f;

		if (p_desc.m_Size != 0.0f) {
			scale = 1.0f / p_desc.m_Size;
		}

		item->m_Scale = scale * item->m_Scale;
		item->m_Offset.y = p_desc.m_OffsetY + item->m_Offset.y;
		m_HasObjects = 1;
	}
	else {
		item->m_pModel = 0;
	}

	if (p_desc.m_Creation != 0) {
		item->m_Creation = p_desc.m_Creation;

		if (p_desc.m_Size > 0.001f) {
			item->m_Scale = 1.0f / p_desc.m_Size;
		}
		else {
			item->m_Scale = 1.0f;
		}

		float y = p_desc.m_OffsetY;
		Vector offset;
		offset.x = 0.0f;
		offset.y = y;
		offset.z = 0.0f;
		item->m_Offset = offset;
		m_HasCarDisplays = 1;
	}
	else {
		item->m_Creation = 0;
	}

	item->m_ChassisIndex = p_desc.m_ChassisIndex;
	item->m_Rotation = p_desc.m_Rotation;
	item->m_Type = p_desc.m_Type;
	item->m_TextId = p_desc.m_TextId;
	item->m_Id = p_desc.m_Id;
	item->m_Link = link;
	item->m_Mask = p_mask;

	int i;

	for (i = 0; i < 5; i++) {
		item->m_Values[i] = p_desc.m_Values[i];
	}
}

// FUNCTION: LEGORACERS2 0x460cd0
void cScrollingMenu::EndBuild()
{
	int i;
	int j;

	for (i = 0; i < 0x40; i++) {
		for (j = 0; j < 5; j++) {
			m_Tiers[i].m_Cur[j] = m_Tiers[i].m_Head[j];
		}
	}

	m_DisabledIconTexture = gpRenderer->LoadTexture(cScrollingMenu::pDISABLED_ICON_NAME, tMapTypeBase, -1, 1, 1);
	InitIconOverlays();
	InitIconObjects();
	InitIconCarDisplays();
	InitArrows();
	m_Icons.Build(ScrollingMenuProps, NumScrollingMenuProps);

	cOverlay* background = m_Icons.GetOverlay("icon_background");
	m_BackgroundTexture = background->Desc.Texture.Page;

	cBGRA color(0xff, 0xff, 0xff, 0xff);
	sPoint pos;
	float y = cScrollingMenu::TEXT_Y_POSITION;
	pos.m_Y = y;
	pos.m_X = 0.0f;

	m_Labels[0]->m_pText->SetColour(color);
	m_Labels[1]->m_pText->SetColour(color);
	m_Labels[0]->m_pText->SetPosition(pos, -1);
	m_Labels[1]->m_pText->SetPosition(pos, -1);
	m_Labels[0]->m_pText->SetLayer(6);
	m_Labels[1]->m_pText->SetLayer(6);
	m_Labels[0]->m_pText->SetVisibility(0);
	m_Labels[1]->m_pText->SetVisibility(0);
}

// FUNCTION: LEGORACERS2 0x460e20
void cScrollingMenu::Show(int p_texture, int p_keep)
{
	int i;

	cOverlay* background = m_Icons.GetOverlay("icon_background");
	background->SetTexturePage(p_texture);
	m_Icons.Show();
	m_IconsHidden = 1;

	if (p_keep == 0) {
		m_Labels[0]->m_pText->SetVisibility(1);
		m_Labels[1]->m_pText->SetVisibility(1);

		for (i = 0; i < 2; i++) {
			m_Arrows[i]->SetVisibility(1);
		}

		m_IconsHidden = 0;
		m_Row = 0;
		m_PreviousRow = -1;
		m_pCurrent = m_Tiers[m_Row].m_Cur[m_Tiers[m_Row].m_Dir];

		int id = m_pCurrent->m_TextId;

		if (id != -1) {
			m_Labels[0]->SetText(id, 0, 0);
		}
		else {
			m_Labels[0]->SetText(m_Tiers[0].m_TextId, 0, 0);
		}
		m_Flip = 0;
		m_Time = 0;
		m_Speed = 1.0f;
		m_State = eScrollingMenuState_Idle;
		m_Pending = eScrollingMenuState_Idle;
		SetUpCamera();
	}
}

// FUNCTION: LEGORACERS2 0x460f10
void cScrollingMenu::Hide()
{
	int i;

	m_Icons.Hide();
	m_Labels[0]->m_pText->SetVisibility(0);
	m_Labels[1]->m_pText->SetVisibility(0);

	for (i = 0; i < 0x20; i++) {
		m_Sprites[i]->SetVisibility(0);
	}

	for (i = 0; i < 0x32; i++) {
		if (m_Objects[i]) {
			HideObject(m_Objects[i]);
		}
	}

	for (i = 0; i < CarDisplays(); i++) {
		if (m_CarDisplays[i]) {
			m_CarDisplays[i]->DestroyCar();
		}
	}

	for (i = 0; i < 2; i++) {
		m_Arrows[i]->SetVisibility(0);
	}

	ReturnCamera();
}

// FUNCTION: LEGORACERS2 0x460fd0
void cScrollingMenu::SetUpCamera()
{
	if (m_UpCamera == -1) {
		m_UpCamera = gTheGameManager.pSecondaryManager->GetCamera3D(m_pCamera);
	}

	sDisplayOptions* options = gpDisplayChars;
	float width = (float) options->m_Width;
	float height = (float) options->m_Height;
	int y0 = FloatToInt(IconObjectCamViewPortSize.m_Y * height);
	int x1 = FloatToInt(IconObjectCamViewPortSize.m_X * width);
	int y1 = FloatToInt(IconObjectCamViewPortPos.m_Y * height);
	int x0 = FloatToInt(IconObjectCamViewPortPos.m_X * width);

	ScreenShape::Window(m_pCamera, cRect(x0, y1, x1, y0)); // PLUS: widescreen

	float fov = c_iconCameraZoom;
	m_pCamera->Zoom = fov;
	m_pCamera->SetCameraActive();

	Vector target = IconObjectCentrePos;
	Vector position = IconObjectCentrePos;

	target += IconObjectCamOffset;
	m_pCamera->PointAtThereFromHere(target, position, IconObjectCamUpDir);
}

// FUNCTION: LEGORACERS2 0x461110
void cScrollingMenu::ReturnCamera()
{
	if (m_UpCamera != -1) {
		gTheGameManager.pSecondaryManager->ReturnCamera3D(m_pCamera, m_UpCamera);
		m_pCamera = 0;
		m_UpCamera = -1;
	}
}

// FUNCTION: LEGORACERS2 0x461150
void cScrollingMenu::ShowText()
{
	if (m_State == eScrollingMenuState_Idle) {
		m_Flip = (m_Flip == 0);
		m_State = eScrollingMenuState_FadeText;
		m_Time = cScrollingMenu::FADE_TEXT_TIME;
		m_invTime = 1.0f / cScrollingMenu::FADE_TEXT_TIME;
		m_Labels[0]->m_pText->SetVisibility(1);
		m_Labels[1]->m_pText->SetVisibility(1);
	}
}

// FUNCTION: LEGORACERS2 0x4611c0
void cScrollingMenu::HideText()
{
	m_Flip = (m_Flip == 0);
	m_Labels[m_Flip]->SetText(-1, 0, 0);
	m_Labels[m_Flip]->m_pText->SetVisibility(1);
	m_State = eScrollingMenuState_FadeText;
	m_Time = cScrollingMenu::FADE_TEXT_TIME;
	m_invTime = 1.0f / cScrollingMenu::FADE_TEXT_TIME;
}

// FUNCTION: LEGORACERS2 0x461230
void cScrollingMenu::HideIcons()
{
	int i;

	for (i = 0; i < 2; i++) {
		m_Arrows[i]->SetVisibility(0);
	}

	m_IconsHidden = 1;
}

// FUNCTION: LEGORACERS2 0x461260
void cScrollingMenu::SetFont(cFont* p_font)
{
	m_Labels[0]->SetFontAndSize(p_font, cScrollingMenu::TEXT_SCALE);
	m_Labels[1]->SetFontAndSize(p_font, cScrollingMenu::TEXT_SCALE);
}

// FUNCTION: LEGORACERS2 0x4612a0
void cScrollingMenu::Destroy()
{
	int i;

	cOverlay* background = m_Icons.GetOverlay("icon_background");
	background->SetTexturePage(m_BackgroundTexture);
	m_Icons.Destroy();
	ShutDownArrows();

	cCarDisplay** effect = &m_CarDisplays[CarDisplays() - 1];

	for (i = CarDisplays(); i != 0; i--, effect--) {
		if (*effect) {
			(*effect)->ShutDown();
			delete *effect;
			*effect = 0;
		}
	}

	cGeneralStatic** object = &m_Objects[0x31];

	for (i = 0x32; i != 0; i--, object--) {
		if (*object) {
			(*object)->pRenderObject->pModel = m_pIconModel;
			(*object)->ShutDownObject();
			delete *object;
			*object = 0;
		}
	}

	for (i = 0; i < 0x20; i++) {
		m_Sprites[i]->Free();
	}

	gpRenderer->UnloadTexture(m_DisabledIconTexture, 1);

	sMenuItemInternal* items = m_pItems;

	for (i = m_numItems - 1; i >= 0; i--) {
		cModel* model = items[i].m_pModel;
		if (model) {
			if (ModelTracker.DeleteModel(model)) {
				items[i].m_pModel = 0;
			}
		}

		if (items[i].m_Texture > -1) {
			gpRenderer->UnloadTexture(items[i].m_Texture, 1);
		}
	}

	for (i = 1; i >= 0; i--) {
		m_Labels[i]->ShutDown();
		delete m_Labels[i];
	}

	cMemorySystem* mm = cMemorySystem::GetMemorySys();
	mm->FreeMemory(m_pItems);
}

// FUNCTION: LEGORACERS2 0x461410
int cScrollingMenu::MoveLeft()
{
	if (m_State != eScrollingMenuState_Idle) {
		if (m_Pending == eScrollingMenuState_Idle) {
			m_Pending = eScrollingMenuState_MoveLeft;
		}

		return 0;
	}

	sMenuItemInternal* start = m_pCurrent;
	int found = 0;
	int dir = m_Tiers[m_Row].m_Dir;
	sMenuItemInternal* item = start->m_Prev[dir];

	if (item) {
		do {
			int value = item->m_Values[dir];

			if (value >= 0) {
				found = 1;
			}

			if ((item->m_Mask & (1 << dir)) && value < 0) {
				if (!item) {
					return 0;
				}

				m_pCurrent = item;

				if (item->m_TextId != -1) {
					m_Flip = (m_Flip == 0);
					m_Labels[m_Flip]->SetText(item->m_TextId, 0, 0);
					m_Labels[m_Flip]->m_pText->SetVisibility(1);
				}
				else if (start->m_TextId != -1) {
					m_Flip = (m_Flip == 0);
					m_Labels[m_Flip]->SetText(m_Tiers[m_Row].m_TextId, 0, 0);
					m_Labels[m_Flip]->m_pText->SetVisibility(1);
				}

				m_Arrows[0]->SetTexturePage(m_ArrowTex1);
				m_State = eScrollingMenuState_MoveLeft;
				m_Time = cScrollingMenu::LEFT_RIGHT_TIME;
				m_invTime = 1.0f / cScrollingMenu::LEFT_RIGHT_TIME;

				if (found) {
					m_Speed = 2.0f;
				}
				else {
					m_Speed = 1.0f;
				}

				return 1;
			}

			item = item->m_Prev[dir];
		} while (item);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4615a0
int cScrollingMenu::MoveRight()
{
	if (m_State != eScrollingMenuState_Idle) {
		if (m_Pending == eScrollingMenuState_Idle) {
			m_Pending = eScrollingMenuState_MoveRight;
		}

		return 0;
	}

	sMenuItemInternal* start = m_pCurrent;
	int found = 0;
	int dir = m_Tiers[m_Row].m_Dir;
	sMenuItemInternal* item = start->m_Next[dir];

	if (item) {
		do {
			int value = item->m_Values[dir];

			if (value >= 0) {
				found = 1;
			}

			if ((item->m_Mask & (1 << dir)) && value < 0) {
				if (!item) {
					return 0;
				}

				m_pCurrent = item;

				if (item->m_TextId != -1) {
					m_Flip = (m_Flip == 0);
					m_Labels[m_Flip]->SetText(item->m_TextId, 0, 0);
					m_Labels[m_Flip]->m_pText->SetVisibility(1);
				}
				else if (start->m_TextId != -1) {
					m_Flip = (m_Flip == 0);
					m_Labels[m_Flip]->SetText(m_Tiers[m_Row].m_TextId, 0, 0);
					m_Labels[m_Flip]->m_pText->SetVisibility(1);
				}

				m_Arrows[1]->SetTexturePage(m_ArrowTex1);
				m_State = eScrollingMenuState_MoveRight;
				m_Time = cScrollingMenu::LEFT_RIGHT_TIME;
				m_invTime = 1.0f / cScrollingMenu::LEFT_RIGHT_TIME;

				if (found) {
					m_Speed = 2.0f;
				}
				else {
					m_Speed = 1.0f;
				}

				return 1;
			}

			item = item->m_Next[dir];
		} while (item);
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x461740
void cScrollingMenu::MoveUp()
{
	if (m_State != eScrollingMenuState_Idle) {
		if (m_Pending == eScrollingMenuState_Idle) {
			m_Pending = eScrollingMenuState_MoveUp;
		}

		return;
	}

	int row = m_Row;

	if (m_Tiers[row].m_Parent != -1) {
		m_PreviousRow = row;
		m_pPrevious = m_pCurrent;
		m_Tiers[row].m_Cur[m_Tiers[row].m_Dir] = m_pCurrent;

		int parent = m_Tiers[m_Row].m_Parent;

		while (parent != -1) {
			m_Row = parent;

			if (m_Tiers[parent].m_Active[m_Tiers[parent].m_Dir] > 1) {
				break;
			}

			parent = m_Tiers[parent].m_Parent;
		}

		m_pCurrent = m_Tiers[m_Row].m_Cur[m_Tiers[m_Row].m_Dir];
		MakeSureCurrentItemIsEnabled();
		m_Flip = (m_Flip == 0);

		if (m_pCurrent->m_TextId != -1) {
			m_Labels[m_Flip]->SetText(m_pCurrent->m_TextId, 0, 0);
		}
		else {
			m_Labels[m_Flip]->SetText(m_Tiers[m_Row].m_TextId, 0, 0);
		}
		m_Labels[m_Flip]->m_pText->SetVisibility(1);
		m_State = eScrollingMenuState_MoveUp;
		m_Time = cScrollingMenu::UP_DOWN_TIME;
		m_invTime = 1.0f / cScrollingMenu::UP_DOWN_TIME;
		m_Speed = 1.0f;
	}
}

// FUNCTION: LEGORACERS2 0x4618d0
void cScrollingMenu::MoveDown(int p_row)
{
	if (m_State != eScrollingMenuState_Idle) {
		if (m_Pending == eScrollingMenuState_Idle) {
			m_Pending = eScrollingMenuState_MoveDown;
		}

		return;
	}

	if (p_row != -1 || ((m_pCurrent->m_Mask & (1 << m_Tiers[m_Row].m_Dir)) != 0 && m_pCurrent->m_Link != -1)) {
		int row = m_Row;
		int target;

		m_PreviousRow = row;
		m_pPrevious = m_pCurrent;
		m_Tiers[row].m_Cur[m_Tiers[row].m_Dir] = m_pCurrent;

		do {
			target = m_pCurrent->GetTargetRow(p_row);

			if (target == -1) {
				break;
			}

			if (gTheGameManager.pSecondaryManager->SecState != tSSCharacterBuilder && p_row == -1) {
				m_Tiers[target].m_Parent = m_Row;
			}

			m_Row = target;
			m_pCurrent = m_Tiers[target].m_Cur[m_Tiers[target].m_Dir];
		} while (m_Tiers[target].m_Active[m_Tiers[target].m_Dir] <= 1);

		MakeSureCurrentItemIsEnabled();
		m_Flip = (m_Flip == 0);
		if (m_pCurrent->m_TextId != -1) {
			m_Labels[m_Flip]->SetText(m_pCurrent->m_TextId, 0, 0);
		}
		else {
			m_Labels[m_Flip]->SetText(m_Tiers[m_Row].m_TextId, 0, 0);
		}
		m_Labels[m_Flip]->m_pText->SetVisibility(1);
		m_State = eScrollingMenuState_MoveDown;
		m_Time = cScrollingMenu::UP_DOWN_TIME;
		m_invTime = 1.0f / cScrollingMenu::UP_DOWN_TIME;
		m_Speed = 1.0f;
	}
}

// PLUS
void cScrollingMenu::StartAt(int p_row)
{
	m_Row = p_row;
	m_pCurrent = m_Tiers[p_row].m_Cur[m_Tiers[p_row].m_Dir];
	MakeSureCurrentItemIsEnabled();
	m_Labels[0]->SetText(m_pCurrent->m_TextId != -1 ? m_pCurrent->m_TextId : m_Tiers[p_row].m_TextId, 0, 0);
}

// FUNCTION: LEGORACERS2 0x461aa0
void cScrollingMenu::MakeSureCurrentItemIsEnabled()
{
	sMenuItemInternal* start = m_pCurrent;
	int dir = m_Tiers[m_Row].m_Dir;
	sMenuItemInternal* item = start;

	while (!(item->m_Mask & (1 << dir)) || item->m_Values[dir] >= 0) {
		item = item->m_Next[dir];

		if (!item) {
			break;
		}
	}

	if (!item) {
		item = start;

		while (!(item->m_Mask & (1 << dir)) || item->m_Values[dir] >= 0) {
			item = item->m_Prev[dir];

			if (!item) {
				break;
			}
		}
	}

	if (item) {
		m_pCurrent = item;
	}
}

// FUNCTION: LEGORACERS2 0x461b10
int cScrollingMenu::GetCurrentSelection(sScrollingMenuItem& p_out)
{
	if (!m_pCurrent) {
		return 0;
	}

	p_out.m_Id = m_pCurrent->m_Id;
	p_out.m_Link = m_pCurrent->m_Link;
	p_out.m_Row = m_Row;
	p_out.m_Texture = m_pCurrent->m_Texture;
	p_out.m_Model = (intptr_t) m_pCurrent->m_pModel; // PORT
	p_out.m_Creation = m_pCurrent->m_Creation;
	p_out.m_Scale = m_pCurrent->m_Scale;
	return 1;
}

// FUNCTION: LEGORACERS2 0x461b80
void cScrollingMenu::SetDefaultSelection(int p_row, int p_id, int p_dir)
{
	sMenuItemInternal* item;

	if (m_Tiers[p_row].m_Count[p_dir] != 0) {
		if (p_id == -1) {
			item = m_Tiers[p_row].m_Cur[p_dir]->m_Next[p_dir];
		}
		else {
			item = FindTierItemWithId(p_row, p_id, p_dir);
		}

		m_Tiers[p_row].m_Cur[p_dir] = item;

		if (m_Row == p_row) {
			m_pCurrent = item;
		}
	}
}

// FUNCTION: LEGORACERS2 0x461be0
void cScrollingMenu::SetCurrList(int p_row, int p_dir)
{
	if (m_Tiers[p_row].m_Count[p_dir] != 0) {
		m_Tiers[p_row].m_Dir = p_dir;
	}
}

// FUNCTION: LEGORACERS2 0x461c20
void cScrollingMenu::SetItemEnabled(int p_row, int p_id, int p_set, int p_dir)
{
	sMenuItemInternal* item = m_Tiers[p_row].m_Head[p_dir];
	int i = 0;
	int step = p_set ? 1 : -1;

	while (i < m_Tiers[p_row].m_Count[p_dir]) {
		if (item->m_Id == p_id) {
			int enabled;

			if (item->m_Mask & (1 << p_dir)) {
				enabled = 1;
			}
			else {
				enabled = 0;
			}

			if (p_set != enabled) {
				m_Tiers[p_row].m_Active[p_dir] += step;
			}

			if (p_set) {
				item->m_Mask |= (1 << p_dir);
			}
			else {
				item->m_Mask &= ~(1 << p_dir);
			}
		}

		item = item->m_Next[p_dir];
		i++;
	}
}

// FUNCTION: LEGORACERS2 0x461cc0
int cScrollingMenu::CheckMouseActivation(cMouseControl* p_in)
{
	int i = 0;
	if ((p_in == 0) || (p_in->m_Active == 0)) {
		return 0;
	}
	p_in->SetCursorActive(0);
	unsigned int pressed = p_in->EdgeButtons & 1;
	int result = 0;
	cOverlay** arrow = m_Arrows;
	do {
		if ((p_in->IsCursorWithinOverlayBounds(*arrow) != 0) && (p_in->SetCursorActive(1), pressed != 0)) {
			result = (i != 0) + 1;
		}
		i++;
		arrow++;
	} while (i < 2);
	float half = cScrollingMenu::ENLARGED_ICON_SIZE * 0.5f;
	float x0 = 0.5f - half;
	float x1 = cScrollingMenu::ENLARGED_ICON_SIZE + x0;
	float y0 = cScrollingMenu::ICON_Y_POSITION - half;
	float y1 = cScrollingMenu::ENLARGED_ICON_SIZE + y0;
	sPoint pos;
	p_in->GetCursorPosition(pos);
	if ((((pos.m_X >= x0) && (pos.m_X <= x1)) && (pos.m_Y >= y0)) && ((pos.m_Y <= y1 && (p_in->SetCursorActive(1), pressed != 0)))) {
		result = 3;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x461de0
int cScrollingMenu::Update(float p_dt)
{
	int i;
	cScrollingTextString** label = m_Labels;
	for (i = 2; i != 0; i--) {
		(*label)->Update(p_dt);
		label++;
	}
	m_numSprites = 0;
	m_numObjects = 0;
	m_numCarDisplays = 0;
	m_numTexts = 0;
	ShownBegin(); // PLUS
	if (m_Time > p_dt) {
		m_Time = m_Time - p_dt;
		switch (m_State) {
		case eScrollingMenuState_MoveLeft:
			DoMoveLeft();
			break;
		case eScrollingMenuState_MoveRight:
			DoMoveRight();
			break;
		case eScrollingMenuState_MoveUp:
			DoMoveUp();
			break;
		case eScrollingMenuState_MoveDown:
			DoMoveDown();
			break;
		case eScrollingMenuState_FadeText:
			DoFadeText();
		}
		if (m_State != eScrollingMenuState_FadeText) {
			HideUnused();
		}
		return 0;
	}
	if (m_IconsHidden == 0) {
		SetTierIconPositions(m_Row, m_pCurrent, 0.0f, 0.0f);
	}
	HideUnused();
	m_Labels[m_Flip == 0]->m_pText->SetVisibility(0);
	m_State = eScrollingMenuState_Idle;
	cOverlay** arrow = m_Arrows;
	for (i = 2; i != 0; i--) {
		(*arrow)->SetTexturePage(m_ArrowTex0);
		arrow++;
	}
	switch (m_Pending) {
	case eScrollingMenuState_MoveLeft:
		MoveLeft();
		break;
	case eScrollingMenuState_MoveRight:
		MoveRight();
		break;
	case eScrollingMenuState_MoveUp:
		MoveUp();
		break;
	case eScrollingMenuState_MoveDown:
		MoveDown(-1);
	}
	m_Pending = eScrollingMenuState_Idle;
	return 1;
}

// 0x462120 / 0x462130
// GLOBAL: LEGORACERS2 0x570cc0
float cScrollingMenu::INV_GROW_SIZE = 1.0f / (cScrollingMenu::ENLARGED_ICON_SIZE - cScrollingMenu::ICON_SIZE);

// 0x462150 / 0x462160
// GLOBAL: LEGORACERS2 0x570c7c
float cScrollingMenu::INV_SCALE_AREA_X = 1.0f / cScrollingMenu::SCALE_AREA_X;

// 0x462180 / 0x462190
// GLOBAL: LEGORACERS2 0x570c60
const sPoint cScrollingMenu::ARROW_SIZE = sPoint(0.0537f, 0.1224f);

// FUNCTION: LEGORACERS2 0x4621b0
cScrollingMenu::sMenuItemInternal* cScrollingMenu::GetNewItem()
{
	return &m_pItems[m_numItems++];
}

// FUNCTION: LEGORACERS2 0x4621e0
void cScrollingMenu::NewLinkedListEntry(int p_row, sMenuItemInternal* p_item, int p_mask)
{
	int dir;

	for (dir = 0; dir < 5; dir++) {
		if ((1 << dir) & p_mask) {
			if (m_Tiers[p_row].m_Count[dir] == 0) {
				m_Tiers[p_row].m_Head[dir] = p_item;
				m_Tiers[p_row].m_Tail[dir] = p_item;

				if (m_Tiers[p_row].m_Loop != 0) {
					p_item->m_Next[dir] = p_item;
					p_item->m_Prev[dir] = p_item;
				}
				else {
					p_item->m_Next[dir] = 0;
					p_item->m_Prev[dir] = 0;
				}
			}
			else {
				sMenuItemInternal* head = m_Tiers[p_row].m_Head[dir];
				sMenuItemInternal* last = m_Tiers[p_row].m_Tail[dir];

				last->m_Next[dir] = p_item;
				p_item->m_Prev[dir] = last;

				if (m_Tiers[p_row].m_Loop != 0) {
					head->m_Prev[dir] = p_item;
					p_item->m_Next[dir] = head;
				}
				else {
					p_item->m_Next[dir] = 0;
				}

				m_Tiers[p_row].m_Tail[dir] = p_item;
			}

			m_Tiers[p_row].m_Count[dir]++;
			m_Tiers[p_row].m_Active[dir]++;
		}
	}
}

// FUNCTION: LEGORACERS2 0x462310
cScrollingMenu::sMenuItemInternal* cScrollingMenu::FindTierItemWithId(int p_row, int p_id, int p_dir)
{
	int i = 0;
	sMenuItemInternal* item = m_Tiers[p_row].m_Head[p_dir];
	int count = m_Tiers[p_row].m_Count[p_dir];

	while (i < count) {
		if (item->m_Id == p_id) {
			return item;
		}

		item = item->m_Next[p_dir];
		i++;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x462350
void cScrollingMenu::InitIconOverlays()
{
	sOverlayProps desc;
	int i;

	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);
	desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] = sPoint(cScrollingMenu::ICON_SIZE, cScrollingMenu::ICON_SIZE * cScrollingMenu::ASPECT_RATIO);
	desc.Colour = cBGRA(0xff, 0xff, 0xff, 0xff);
	desc.Texture.Page = -1;
	desc.Angle = 0;
	desc.OverlayCamera = tOverlayCameraFull;
	desc.Layer = 0;
	desc.OverlayFlags = tOverlayFlagCentred;
	desc.Texture.Uv[0] = cTextureUV(0.0f, 1.0f);
	desc.Texture.Uv[1] = cTextureUV(1.0f, 0.0f);
	desc.Transparency = tAdditiveAlphaOptimised;

	cOverlay** sprite = m_Sprites;

	for (i = 0x20; i != 0; i--) {
		cOverlay* icon = gOverlayManager.GetOverlay(desc);
		icon->SetLayer(2);
		icon->SetVisibility(0);
		icon->SetTexturePage(-1);
		*sprite = icon;
		sprite++;
	}
}

// Create the icon objects. The head stays a temporary nested in the description's arguments: that order
// builds "NoName" before the parent name.
// FUNCTION: LEGORACERS2 0x4624c0
void cScrollingMenu::InitIconObjects()
{
	if (m_HasObjects) {
		sPlacementDesc placement(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 0.0f, 0);
		sInitGeneralStatic desc(sInitCObject(cObjectControl(1, 1, 1, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")), placement,
			sFileName("Game Data\\Objects\\bricks\\square\\1X1 red.MD2"));

		cGeneralStatic** object = m_Objects;
		int i;
		for (i = 0x32; i != 0; i--) {
			*object = new cGeneralStatic(9, &desc);
			(*object)->InitialiseObject();
			cObjectControl& flags = (*object)->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
			flags.SetNoAutoDelete(1);
			object++;
		}
		m_pIconModel = m_Objects[0]->pRenderObject->pModel;
	}
}

// FUNCTION: LEGORACERS2 0x462680
void cScrollingMenu::InitIconCarDisplays()
{
	if (m_HasCarDisplays) {
		cCarDisplay** effect = m_CarDisplays;
		int i;

		for (i = CarDisplays(); i != 0; i--) {
			*effect = new cCarDisplay;
			(*effect)->Initialise();
			effect++;
		}
	}
}

// PLUS
int cScrollingMenu::CarDisplays()
{
	return PlusSpecial::Kinds() ? 10 : 8;
}

// PLUS
void cScrollingMenu::ShownBegin()
{
	memcpy((void*) m_Shown[0], (const void*) m_Shown[1], m_numShown[1] * sizeof(sShownItem));
	m_numShown[0] = m_numShown[1];
	m_numShown[1] = 0;
}

// PLUS: 0: it was not to be seen. A row that goes round can have the item twice: the nearer one.
const cScrollingMenu::sShownItem* cScrollingMenu::ShownBefore(sMenuItemInternal* p_item, float p_x)
{
	const sShownItem* found = 0;
	float nearest = cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING; // a tick moves it less than that
	for (int i = 0; i < m_numShown[0]; i++) {
		float distance = fabsf(m_Shown[0][i].m_X - p_x);
		if (m_Shown[0][i].m_pItem == p_item && distance < nearest) {
			nearest = distance;
			found = &m_Shown[0][i];
		}
	}
	return found;
}

// PLUS: 0: not kept
cScrollingMenu::sShownItem* cScrollingMenu::ShownNow(sMenuItemInternal* p_item, float p_x, float p_y)
{
	if (!SubFrame::On() || m_numShown[1] == 0x40) {
		return 0;
	}
	sShownItem* now = &m_Shown[1][m_numShown[1]++];
	now->m_pItem = p_item;
	now->m_X = p_x;
	now->m_Y = p_y;
	return now;
}

// PLUS: p_object is at p_place's item now
static void BlendIcon(cGeneralStatic* p_object, const Vector& p_place, const Vector* p_before)
{
	cRenderObject* icon = p_object->pRenderObject;
	Vector from = icon->Pos;
	if (p_before) {
		from += *p_before;
		from -= p_place;
	}
	SubFrame::CameFrom(&icon->Pos.x, p_before ? &from.x : 0, 3);
	SubFrame::CameFrom(&icon->Rot.V.x, 0, 4);
}

// FUNCTION: LEGORACERS2 0x4626e0
void cScrollingMenu::SetTierIconPositions(int p_row, sMenuItemInternal* p_item, float p_x, float p_y)
{
	float y = cScrollingMenu::ICON_Y_POSITION + p_y;
	float x = p_x + 0.5f;
	sMenuItemInternal* startItem = p_item;
	float step = cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING;
	int dir = m_Tiers[p_row].m_Dir;
	float startX = x;
	int backward = 0;
	int done = 0;

	while (1) {
		if (x > -0.1f && x < 1.1f) {
			float size = cScrollingMenu::ICON_SIZE;
			if (0.5f - cScrollingMenu::SCALE_AREA_X <= x && x <= cScrollingMenu::SCALE_AREA_X + 0.5f) {
				size = (((cScrollingMenu::SCALE_AREA_X - AbsBits(x - 0.5f)) * cScrollingMenu::INV_SCALE_AREA_X) * (cScrollingMenu::ENLARGED_ICON_SIZE - cScrollingMenu::ICON_SIZE)) + cScrollingMenu::ICON_SIZE;
			}
			const sShownItem* before = ShownBefore(p_item, x); // PLUS
			sShownItem* now = ShownNow(p_item, x, y);           // PLUS
			if (p_item->m_Type == eScrollingMenuItemType_Sprite) {
				cOverlay* sprite = m_Sprites[m_numSprites];
				{
				sPoint spos;
				spos.m_X = x;
				m_numSprites++;
				spos.m_Y = y;
				sprite->SetPosition(spos);
				}
				sprite->SetTexturePage(p_item->m_Texture);
				sPoint ssize;
				ssize.m_Y = FMUL(cScrollingMenu::ASPECT_RATIO, size);     // aspect scaling
				ssize.m_X = size;
				sprite->SetSize(ssize);
				sprite->SetVisibility(1);
				if (now) { // PLUS
					now->m_Look = sprite->Desc;
					if (before) {
						SubFrame::CameFrom(sprite, before->m_Look);
					}
					else {
						SubFrame::Fresh(sprite);
					}
				}
			}
			else if (p_item->m_Type == eScrollingMenuItemType_Model) {
				cGeneralStatic* obj = m_Objects[m_numObjects];
				float fx = x;
				fx -= 0.5f;
				m_numObjects++;
				obj->pRenderObject->pModel = p_item->m_pModel;
				Vector pos = IconObjectCentrePos;
				pos.z = IconObjectCentrePos.z - fx * c_iconModelViewExtent;
				pos.y -= c_iconModelViewExtent * p_y;
				Vector v = pos;
				cCamera* camera = m_pCamera;
				v -= *camera->GetPosition();
				Vector w = v;
				float s = (1.0f - (size - cScrollingMenu::ICON_SIZE) * (1.0f - 1.0f / c_iconModelGrowScale) * cScrollingMenu::INV_GROW_SIZE) * p_item->m_Scale - 1.0f;
				float wx = w.x;
				w.x = wx * s;
				w.y = w.y * s;
				w.z = s * w.z;
				pos.x = pos.x + w.x;
				pos.y = w.y + pos.y;
				pos.z = w.z + pos.z;
				pos.x = pos.x + p_item->m_Offset.x;
				pos.y = pos.y + p_item->m_Offset.y;
				pos.z = pos.z + p_item->m_Offset.z;
				obj->SetPosition(pos);
				Quaternion quat;
				CalculateRotationQuat(quat, p_item->m_Rotation);
				obj->SetOrientation(quat);
				ShowObject(obj);
				if (now) { // PLUS
					now->m_Place = pos;
					BlendIcon(obj, pos, before ? &before->m_Place : 0);
				}

				int index = p_item->m_ChassisIndex;
				if (index != -1) {
					sCarBuilderEntry* entry = &WheelData[index];
					cCarBuilderManager* cb = gTheGameManager.pSecondaryManager->pCarBuilder; // local keeps the manager read ahead of the argument
					cModel* wheel = cb->GetStoredWheelModel(entry->m_Type);
					if (wheel != 0) {
						Quaternion flip;
						Vector& axis = flip.V; // UNSURE-REF: the Vector part of the quaternion
						axis = Vector(0.0f, 1.0f, 0.0f);
						flip.R = 0.0f;
						flip *= quat;
						for (int i = 0; i < 4; i++) {
							obj = m_Objects[m_numObjects];
							m_numObjects++;
							obj->pRenderObject->pModel = wheel;
							Vector wv;
							if (entry->m_Type >= 2 && entry->m_Type <= 8) {
								switch (i) {
								case 0:
									wv.x = entry->m_B.x + entry->m_A.x;
									wv.z = entry->m_B.z + entry->m_A.z;
									break;
								case 2:
									wv.x = entry->m_B.x + entry->m_A.x;
									wv.z = entry->m_A.z - entry->m_B.z;
									break;
								case 3:
									wv.x = entry->m_A.x - entry->m_B.x;
									wv.z = entry->m_A.z - entry->m_B.z;
									break;
								default:
									wv.x = entry->m_A.x - entry->m_B.x;
									wv.z = entry->m_B.z + entry->m_A.z;
								}
							}
							else {
								switch (i) {
								case 1:
									wv.x = entry->m_B.x + entry->m_A.x;
									wv.z = entry->m_B.z + entry->m_A.z;
									break;
								case 2:
									wv.x = entry->m_A.x - entry->m_B.x;
									wv.z = entry->m_A.z - entry->m_B.z;
									break;
								case 3:
									wv.x = entry->m_B.x + entry->m_A.x;
									wv.z = entry->m_A.z - entry->m_B.z;
									break;
								default:
									wv.x = entry->m_A.x - entry->m_B.x;
									wv.z = entry->m_B.z + entry->m_A.z;
								}
							}
							wv.y = entry->m_A.y;
							Matrix matrix;
							matrix = quat;
							wv *= matrix;
							wv.x = wv.x + pos.x;
							wv.y = wv.y + pos.y;
							wv.z = wv.z + pos.z;
							obj->SetPosition(wv);
							if (i & 1) obj->SetOrientation(quat);
							else obj->SetOrientation(flip);
							if (now) { // PLUS
								BlendIcon(obj, pos, before ? &before->m_Place : 0);
							}
							if (entry->m_Type <= 8) {
								ShowObject(obj);
							}
							else {
								HideObject(obj);
							}
						}
					}
				}
			}
			else if (p_item->m_Type == eScrollingMenuItemType_CarDisplay) {
				cCarDisplay* effect = m_CarDisplays[m_numCarDisplays];
				float fx = x - 0.5f;
				m_numCarDisplays++;
				Vector pos = IconObjectCentrePos;
				pos.z = IconObjectCentrePos.z - fx * c_iconModelViewExtent;
				pos.y -= c_iconModelViewExtent * p_y;
				Vector v = pos;
				cCamera* camera = m_pCamera;
				v -= *camera->GetPosition();
				Vector center;
				FindCarDisplayOffset((sBrickCreationWrapper*) p_item->m_Creation, center);
				Vector w = v;
				float s = ((1.0f - (size - cScrollingMenu::ICON_SIZE) * (1.0f - 1.0f / c_iconModelGrowScale) * cScrollingMenu::INV_GROW_SIZE) * 8.0f) * p_item->m_Scale - 1.0f;
				float wx = w.x;
				w.x = wx * s;
				w.y = w.y * s;
				w.z = s * w.z;
				pos.x = pos.x + w.x;
				pos.y = w.y + pos.y;
				pos.z = w.z + pos.z;
				pos.x = center.x + pos.x;
				pos.y = center.y + pos.y;
				pos.z = pos.z + center.z;
				pos.x = pos.x + p_item->m_Offset.x;
				pos.y = pos.y + p_item->m_Offset.y;
				pos.z = pos.z + p_item->m_Offset.z;
				Quaternion quat;
				CalculateRotationQuat(quat, p_item->m_Rotation);
				int special = PlusSpecial::KindOf(*(sBrickCreationWrapper*) p_item->m_Creation);
				if (special >= 0) { // PLUS: it is not where its bricks' box is
					Vector low, high;
					PlusSpecial::Bounds(special, low, high);
					Vector middle((low.x + high.x) * 0.5f, 0.0f, (low.z + high.z) * 0.5f);
					Matrix turn;
					turn = quat;
					middle *= turn;
					pos.x -= center.x + middle.x;
					pos.y -= center.y + (low.y + high.y) * 0.5f;
					pos.z -= center.z + middle.z;
				}
				effect->SetNewCar((sBrickCreationWrapper*) p_item->m_Creation, pos, quat, 0, before ? &before->m_Place : 0); // PLUS: before
				if (now) { // PLUS
					now->m_Place = pos;
				}
			}

			if (p_item->m_Values[dir] >= 0) {
				if (m_Texts[m_numTexts] == 0) {
					sTextStringProps desc;
					desc.m_font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle];
					desc.Layer = 3;
					m_Texts[m_numTexts] = gOverlayManager.GetTextString(desc, -1);
				}
				cTextString* text = m_Texts[m_numTexts];
				m_numTexts++;
				String24 name;
				sprintf(name.Name, "%d", p_item->m_Values[dir]);
				text->SetScale(0.7f);
				sPoint tpos;
				tpos.m_X = x;
				tpos.m_Y = y - 0.04f;
				text->SetPosition(tpos, -1);
				text->SetText((unsigned char*) name.Name, 9, 0);
				if (now) { // PLUS
					sPoint from = text->Desc.Position;
					if (before) {
						from.m_X += before->m_X - x;
						from.m_Y += before->m_Y - y;
					}
					SubFrame::CameFrom(text, from);
				}
			}
		}
		float limit = 1.1f - step;
	test:
		if (x <= limit) {
			if (backward) {
				goto back;
			}
			if (p_item != 0) {
				goto forward;
			}
		}
		backward = 1;
		p_item = startItem;
		x = startX;
	back:
		if (p_item == 0) {
			if (backward) {
				done = 1;
				goto check;
			}
		}
		else if (backward) {
			p_item = p_item->m_Prev[dir];
			x = x - step;
			goto found;
		}
	forward:
		p_item = p_item->m_Next[dir];
		x = step + x;
	found:
		if (p_item != 0) {
			unsigned int bit = 1 << dir;
			while (1) {
				if (p_item->m_Mask & bit) {
					break;
				}
				if (backward) {
					p_item = p_item->m_Prev[dir];
				}
				else {
					p_item = p_item->m_Next[dir];
				}
				if (p_item == 0) {
					break;
				}
			}
			if (p_item != 0 && (p_item->m_Mask & bit)) {
				goto check;
			}
		}
		goto test;
	check:
		if (x < -0.1f || done) {
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x463060
void cScrollingMenu::DoMoveLeft()
{
	float frac = m_invTime * m_Time;

	SetTierIconPositions(m_Row, m_pCurrent, -((cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING) * m_Speed * frac), 0.0f);
	DoTextCrossFade(frac);
}

// FUNCTION: LEGORACERS2 0x4630c0
void cScrollingMenu::DoMoveRight()
{
	float frac = m_invTime * m_Time;

	SetTierIconPositions(m_Row, m_pCurrent, (cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING) * m_Speed * frac, 0.0f);
	DoTextCrossFade(frac);
}

// FUNCTION: LEGORACERS2 0x463120
void cScrollingMenu::DoMoveUp()
{
	float local;
	float other;
	float value;
	float frac = m_invTime * m_Time;

	if (frac > 0.65f) {
		local = (frac - 0.65f) * c_invScrollPhase;
		value = (cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING_Y) * cScrollingMenu::ASPECT_RATIO * local;
		other = (1.0f - local) * (cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING_Y) * cScrollingMenu::ASPECT_RATIO;
	}
	else {
		ExtFloat wave = sinf((frac * g_pi) * c_invWindUpPhase); // PORT: not rounded, as in the original
		local = wave * 0.03f;
		value = -(wave * 0.03f);
		other = (cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING_Y) * cScrollingMenu::ASPECT_RATIO + local;
	}

	SetTierIconPositions(m_Row, m_pCurrent, 0.0f, -value);
	SetTierIconPositions(m_PreviousRow, m_pPrevious, 0.0f, other);
	DoTextCrossFade(local);
}

// FUNCTION: LEGORACERS2 0x463200
void cScrollingMenu::DoMoveDown()
{
	float local;
	float first;
	float second;
	float frac = m_invTime * m_Time;

	if (frac > 0.65f) {
		local = (frac - 0.65f) * c_invScrollPhase;
		first = (cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING_Y) * cScrollingMenu::ASPECT_RATIO * local;
		second = (1.0f - local) * (cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING_Y) * cScrollingMenu::ASPECT_RATIO;
	}
	else {
		ExtFloat wave = sinf((frac * g_pi) * c_invWindUpPhase); // PORT: not rounded, as in the original
		local = wave * 0.03f;
		first = -(wave * 0.03f);
		second = (cScrollingMenu::ICON_SIZE + cScrollingMenu::ICON_SPACING_Y) * cScrollingMenu::ASPECT_RATIO + local;
	}

	SetTierIconPositions(m_Row, m_pCurrent, 0.0f, first);
	SetTierIconPositions(m_PreviousRow, m_pPrevious, 0.0f, -second);
	DoTextCrossFade(local);
}

// FUNCTION: LEGORACERS2 0x4632f0
void cScrollingMenu::DoFadeText()
{
	DoTextCrossFade(m_invTime * m_Time);
}

// FUNCTION: LEGORACERS2 0x463310
void cScrollingMenu::DoTextCrossFade(float p_alpha)
{
	if (m_Labels[m_Flip == 0]->m_pText->Flags & 2) {
		cBGRA color(0xff, 0xff, 0xff, 0);
		color.Alpha = (unsigned char) (int) (p_alpha * 255.0f);
		m_Labels[m_Flip == 0]->m_pText->SetColour(color);
		color.Alpha = 0xff - color.Alpha;
		m_Labels[m_Flip]->m_pText->SetColour(color);
	}
}

// FUNCTION: LEGORACERS2 0x463390
void cScrollingMenu::FindModelParams(cModel* p_model, sMenuItemInternal* p_item)
{
	Vector min;
	Vector max;
	min.x = 3.4028235e+38f;
	min.y = 3.4028235e+38f;
	min.z = 3.4028235e+38f;
	max.x = -3.4028235e+38f;
	max.y = -3.4028235e+38f;
	max.z = -3.4028235e+38f;

	int meshes = p_model->pDetailLevels->NumRenderGroups;
	for (int i = 0; i < meshes; i++) {
		cVertexBuffer* vb = p_model->pDetailLevels->pRenderGroups[i].pVertexBuffer;
		int count = vb->GetNumVertices();
		vb->Open(0, count, 0, 0);
		int vert;
		for (vert = 0; vert < count; vert++) {
			vb->SetVertex(vert);
			float* pos = (float*) vb->GetVector();
			if (pos[0] > max.x) {
				max.x = pos[0];
			}
			if (pos[0] < min.x) {
				min.x = pos[0];
			}
			if (pos[1] > max.y) {
				max.y = pos[1];
			}
			if (pos[1] < min.y) {
				min.y = pos[1];
			}
			if (pos[2] > max.z) {
				max.z = pos[2];
			}
			if (pos[2] < min.z) {
				min.z = pos[2];
			}
		}
		vb->Close(0);
	}

	float height = max.y - min.y;
	if (height > 0.24f) {
		p_item->m_Scale = height * 4.166667f;
	}
	else {
		p_item->m_Scale = 1.0f;
	}
	p_item->m_Offset = min;
	p_item->m_Offset += max;
	p_item->m_Offset *= -0.5f;
}

// FUNCTION: LEGORACERS2 0x463550
void cScrollingMenu::FindCarDisplayOffset(sBrickCreationWrapper* p_box, Vector& p_out)
{
	p_out = p_box->CarMinBound;
	p_out.x = p_box->CarMaxBound.x + p_out.x;
	p_out.y = p_box->CarMaxBound.y + p_out.y;
	p_out.z = p_box->CarMaxBound.z + p_out.z;
	p_out.x = p_out.x * 0.5f;
	p_out.z = p_out.z * 0.5f;
	p_out.y = p_out.y * -0.5f;
}

// FUNCTION: LEGORACERS2 0x4635c0
void cScrollingMenu::InitArrows()
{
	int i;

	m_ArrowTex0 = gpRenderer->LoadTexture(cScrollingMenu::pARROW_INACTIVE_NAME, tMapTypeBase, -1, 1, 1);
	m_ArrowTex1 = gpRenderer->LoadTexture(cScrollingMenu::pARROW_ACTIVE_NAME, tMapTypeBase, -1, 1, 1);

	sOverlayProps desc;

	desc.Positions[1] = desc.Positions[0] = sPoint(0.0f, 0.0f);
	desc.Positions[1] += cScrollingMenu::ARROW_SIZE;
	desc.OverlayFlags = tOverlayFlagCentred;
	desc.Texture.Page = m_ArrowTex0;

	for (i = 0; i < 2; i++) {
		float x;

		if (i == 0) {
			x = 3.0f;
		}
		else {
			x = 69.0f;
		}

		desc.Texture.Uv[0] = cTextureUV(x * 0.0078125f, 0.1328125f);
		desc.Texture.Uv[1] = cTextureUV((x + 55.0f) * 0.0078125f, 0.8671875f);

		m_Arrows[i] = gOverlayManager.GetOverlay(desc);
		m_Arrows[i]->SetLayer(0xe);
		m_Arrows[i]->SetVisibility(0);

		sPoint pos;
		pos.m_X = ((cScrollingMenu::ICON_SIZE + cScrollingMenu::ENLARGED_ICON_SIZE) * 0.5f + cScrollingMenu::ICON_SPACING) * 0.5f;

		if (i == 0) {
			pos.m_X = 0.5f - pos.m_X;
		}
		else {
			pos.m_X = pos.m_X + 0.5f;
		}

		pos.m_Y = cScrollingMenu::ICON_Y_POSITION + 0.002f;
		m_Arrows[i]->SetPosition(pos);
	}
}

// FUNCTION: LEGORACERS2 0x4637a0
void cScrollingMenu::ShutDownArrows()
{
	int i;

	for (i = 1; i >= 0; i--) {
		m_Arrows[i]->Free();
		m_Arrows[i] = 0;
	}

	gpRenderer->UnloadTexture(m_ArrowTex1, 1);
	gpRenderer->UnloadTexture(m_ArrowTex0, 1);
}


// FUNCTION: LEGORACERS2 0x4637f0
void cScrollingMenu::CalculateRotationQuat(Quaternion& p_out, int p_degrees)
{
	float turns = (float) (p_degrees % 360);
	turns = turns * (1.0f / 360.0f);
	float angle = turns * (g_pi + g_pi) * 0.5f;
	Vector axis(0.0f, 1.0f, 0.0f);
	axis *= F32(sinf(angle)); // PORT: rounded, as in the original
	Quaternion rot(axis, F32(cosf(angle)));
	p_out = rot;
}

// FUNCTION: LEGORACERS2 0x463870
cScrollingTextString::cScrollingTextString()
{
	m_pText = 0;
	m_Scale = 1.0f;
}

// FUNCTION: LEGORACERS2 0x479030 FOLDED
cScrollingTextString::~cScrollingTextString()
{
}

// FUNCTION: LEGORACERS2 0x463880
void cScrollingTextString::Initialise()
{
	sTextStringProps desc;

	desc.m_font = 0;
	desc.Colour = 0xffffffff;
	desc.ClipWindow[0] = sPoint(0.0f, 0.0f);
	desc.TextFlags = 0;
	desc.Layer = 0;
	desc.Scale = 1.0f;
	desc.WorkTime = 0.0f;
	desc.OverlayCamera = tOverlayCameraFull;
	desc.ClipWindow[1] = sPoint(1.0f, 1.0f);

	m_pText = gOverlayManager.GetTextString(desc, -1);
	m_Width = 0.0f;
}

// FUNCTION: LEGORACERS2 0x463900
void cScrollingTextString::ShutDown()
{
	if (m_pText) {
		m_pText->Free();
		m_pText = 0;
	}
}

// FUNCTION: LEGORACERS2 0x463920
void cScrollingTextString::MovePosition(const sPoint* p_pos)
{
	sPoint pos = m_pText->Desc.Position;

	pos.m_X += p_pos->m_X;
	pos.m_Y += p_pos->m_Y;

	if (pos.m_X <= -m_Width) {
		pos.m_X = 0.0f;
	}

	if (pos.m_X >= m_Width) {
		pos.m_X = 0.0f;
	}

	m_pText->SetPosition(pos, -1);
}

// FUNCTION: LEGORACERS2 0x4639a0
void cScrollingTextString::SetFontAndSize(cFont* p_font, float p_scale)
{
	m_pText->SetFont(*p_font);
	m_pText->SetScale(p_scale);
	m_Scale = p_scale;
}

// FUNCTION: LEGORACERS2 0x4639d0
void cScrollingTextString::SetText(int p_id, int p_flags, float p_speed)
{
	if (p_id == -1) {
		m_pText->SetText(-1, 0, 0);
	}
	else if (p_id == c_plus) { // PLUS
		wchar_t text[] = {'~', '~', 'X', ' ', 'P', 'L', 'U', 'S', ' ', ' ', ' ', ' ', ' ', ' ', 0}; // as the others: the key's picture
		RepeatString(text, p_flags, p_speed);
	}
	else {
		cLocalisationStringsManager* localisation = gOverlayManager.pLocalisationManager;

		wchar_t* string;

		if (!localisation->GetString(p_id, string)) {
			return;
		}

		RepeatString(string, p_flags, p_speed);
	}

	sPoint pos = m_pText->Desc.Position;

	pos.m_X = 0.0f;
	m_pText->SetPosition(pos, -1);
	m_pText->SetScale(m_Scale);
}

// FUNCTION: LEGORACERS2 0x463a60
void cScrollingTextString::RepeatString(wchar_t* p_text, int p_flags, float p_speed)
{
	m_pText->SetText(p_text, p_flags, p_speed);
	m_pText->SetScale(m_Scale);

	int count = 0;
	float width = m_pText->StringWidth;
	m_Width = width;
	if (width > 0.0001f) {
		count = FloatToInt(1.0f / width + 0.49999f);
	}

	for (int i = 0; i < count; i++) {
		m_pText->CatText(p_text, 0);
		m_pText->SetScale(m_Scale);
	}
}

// FUNCTION: LEGORACERS2 0x463af0
void cScrollingTextString::Update(float p_dt)
{
	float delta[2];

	delta[0] = cScrollingTextString::TEXT_SCROLL_SPEED * p_dt;
	delta[1] = 0.0f;
	MovePosition((const sPoint*) delta);
}

// STAND-IN, size fitted: PS2 cScrollingMenu::ShowIcons is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cScrollingMenu::ShowIcons()
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++;
}
