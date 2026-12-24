#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Screen Shape.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "port/lobby.h" // PLUS
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Character Builder/Character Builder.h"
#include "Game Code/Game Objects/Minifigs.h"

#include "Game Code/Ensure Objects Linked.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Timer bars.h"
#include "Game Code/Character Builder/Builder Common.h"
#include "Game Code/Front End/Secondary Manager.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Render/Renderer.h"
#include "Engine/Sound/PC Sound Engine.h"

// The front-end character builder (unit 0x463b60 - 0x4654b0). The stubs from 0x463b60 to 0x463ca0 are the
// maths.h initialiser and the dynamic initialisers of the globals below.

// GLOBAL: LEGORACERS2 0x532724
static const float k_slideDelay = 0.1f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532728
static const float k_firstPromptY = 0.009f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53272c
static const float k_secondPromptY = 0.055f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532730
static const float k_secondPromptX = 0.9f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532734
static const float k_promptMargin = 0.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x532738
static const float k_promptShadowOffset = 0.005f; // UNSURE-NAME

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x570d80
static float g_ScrollMaxX = k_secondPromptX - 0.05f;

// PS2 Character Builder.cpp fig_init.
// GLOBAL: LEGORACERS2 0x570d00
static sInitLegoMiniFig fig_init(0, 5, 0, 0, 0, NoName);

// GLOBAL: LEGORACERS2 0x570cf8
static cRGBA CharacterBuilderAmbLightCol(0x96, 0x96, 0x96, 0xff);

// The two lights of the builder scene. Colours and direction are by-value temporaries handed to the inline
// constructor, which gives the table its dynamic initialiser (0x463ca0).

// The array's name fixes its .bss order (last in this unit): do not rename it.
// GLOBAL: LEGORACERS2 0x570d88
static sLightInit CharacterBuilderDirLightInit[2] = {
	sLightInit(sColour(0.5f, 0.5f, 0.5f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
		sColour(1.0f, 1.0f, 1.0f, 1.0f), Vector(1.0f, -1.0f, 0.0f)),
	sLightInit(sColour(0.7f, 0.7f, 0.7f, 1.0f), sColour(1.0f, 1.0f, 1.0f, 1.0f),
		sColour(1.0f, 1.0f, 1.0f, 1.0f), Vector(-1.0f, 1.0f, -1.0f))
};

// FUNCTION: LEGORACERS2 0x463ec0
cCharacterBuilderManager::cCharacterBuilderManager()
	: m_Step(eBuilderInactive), m_Menu(0x28), m_MiniFigSlot(-1), m_CameraSlot(-1), m_AmbientLightSlot(-1)
{
		for (int i = 0; i < 2; i++) {
		m_DirectionalLightSlots[i] = -1;
	}
}

// FUNCTION: LEGORACERS2 0x463f20
cCharacterBuilderManager::~cCharacterBuilderManager()
{
}

// Height of one quarter-screen-wide square tile. The macro's extra paren layer matters: use it at every site.
#define CB_TILE_HEIGHT (cScrollingMenu::ASPECT_RATIO * 0.25f)

// Sets the screen up: the fixed sprites, the scrolling menu, five texts, the two part preview overlays and the
// red peg texture.
// FUNCTION: LEGORACERS2 0x463f40
void cCharacterBuilderManager::Initialise(cFont* p_font)
{
	m_pFont = p_font;
	m_Overlays.Build(CharBuilderProps, NumCharBuilderProps);
	BuildScrollingMenu();
	m_pFontCopy = m_pFont;
	sTextStringProps textDesc;
	textDesc.m_font = m_pFont;
	textDesc.Scale = 0.71428573f;
	m_pFirstPromptText = gOverlayManager.GetTextString(textDesc, -1);
	m_pFirstPromptText->SetLayer(6);
	m_pFirstPromptShadow = gOverlayManager.GetTextString(textDesc, -1);
	m_pFirstPromptShadow->SetLayer(5);
	m_pFirstPromptShadow->SetColour(cBGRA(0, 0, 0, 0x80));
	m_pSecondPromptText = gOverlayManager.GetTextString(textDesc, -1);
	m_pSecondPromptText->SetLayer(6);
	m_pSecondPromptShadow = gOverlayManager.GetTextString(textDesc, -1);
	m_pSecondPromptShadow->SetLayer(5);
	m_pSecondPromptShadow->SetColour(cBGRA(0, 0, 0, 0x80));
	textDesc.Scale = 0.6857143f;
	m_pPlayerNameText = gOverlayManager.GetTextString(textDesc, -1);
	m_pPlayerNameText->SetPosition(sPoint(0.225f, 0.9f), -1);
	m_pPlayerNameText->SetLayer(6);
	m_pPlayerNameText->SetScale(0.6857143f);
	sOverlayProps spriteDesc;
	spriteDesc.Colour = cBGRA(0xff, 0xff, 0xff, 0xff);
	spriteDesc.Positions[0] = sPoint(0.0f, 0.0f);
	// Set again although the constructor zeroes them (the compiler drops the constructor's stores).
	spriteDesc.OverlayFlags = 0;
	spriteDesc.Transparency = tNotTransparent;
	spriteDesc.Texture.Page = -1;
	spriteDesc.Positions[1] = sPoint(0.25f, CB_TILE_HEIGHT);
	// GetOverlay is called directly and gpRenderer read directly, as on PS2; wrappers change what gets inlined.
	m_pPartOverlay = gOverlayManager.GetOverlay(spriteDesc);
	m_pPreviousPartOverlay = gOverlayManager.GetOverlay(spriteDesc);
	m_pPartOverlay->SetLayer(6);
	m_pPreviousPartOverlay->SetLayer(6);
	m_PegTexture = gpRenderer->LoadTexture("Game Data\\Frontend\\Ch Builder Bits\\red_peg_tile.tga", tMapTypeBase, -1, 1, 1);
	End();
}

// The per frame update of the builder screen. p_input is the input set (devices 0 - 2 are merged into one
// record). Returns 1 when the screen is done, -1 when the player went back a page, else 0.
// FUNCTION: LEGORACERS2 0x464240
int cCharacterBuilderManager::Update(float p_time, cSecondaryControls* p_input)
{
	int result = 0;
	int idx = -1;
	sEdgeControlData input;
	input.EdgeAxesBits = 0;
	input.AxesBits = 0;
	input.EdgeButtons = 0;
	input.Buttons = 0;
	if (p_input) {
		for (int i = 0; i <= 2; i++) {
			if (p_input->IsControllerActive(i)) {
				input.MergeControlData(*p_input->GetEdgeControlData(i));
			}
		}
	}

	cMouseControl* cursor = gTheGameManager.pSecondaryManager->pMouseControl;
	if (cursor) {
		cursor->SetCursorActive(0);
	}

	DrawPartOverlays(p_time);
	if (m_Step != eBuilderFinished) {
		cScrollingMenu* menu = &m_Menu;
		if (menu->Update(p_time)) {
			sScrollingMenuItem selection;
			menu->GetCurrentSelection(selection);
			if (m_ApplyPending) {
				m_ApplyPending = 0;
				ApplyBodyPart(selection);
			}

			int select = input.EdgeButtons & 1;
			int nav = 0;
			if (select == 0) {
				if (input.AxesBits & 1) {
					nav = eSlideLeft;
				}
				else if (input.AxesBits & 2) {
					nav = eSlideRight;
				}
				else if (cursor && cursor->m_Active) {
					switch (menu->CheckMouseActivation(cursor)) {
					case eMouseLeftArrow:
						nav = eSlideLeft;
						break;
					case eMouseRightArrow:
						nav = eSlideRight;
						break;
					case eMouseIcon:
						select = 1;
						break;
					}
				}
			}

			if (nav == eSlideLeft) {
				if (menu->MoveLeft()) {
					InitScrollingState(eSlideLeft, cScrollingMenu::LEFT_RIGHT_TIME);
					idx = 3;
				}
			}
			else if (nav == eSlideRight) {
				if (menu->MoveRight()) {
					InitScrollingState(eSlideRight, cScrollingMenu::LEFT_RIGHT_TIME);
					idx = 3;
				}
			}
			else if (select) {
				idx = SelectBodyPart(selection);
			}
			else if ((input.EdgeButtons & 0x202) || (PlusSpecial::Kinds() && cursor && cursor->m_Active && (cursor->EdgeButtons & 2))) { // PLUS: right click
				idx = 2;
				if (selection.m_Row != 0) {
					menu->MoveUp();
					InitScrollingState(eSlideUp, cScrollingMenu::UP_DOWN_TIME);
					m_Step--;
					gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, (eNPCTextType) idx, -1.0f, m_Player);
				}
				else {
					result = -1;
				}
			}
		}
	}
	else {
		m_FinishedTime = p_time + m_FinishedTime;
		if (m_FinishedTime > 5.0f || (input.EdgeButtons & 1)) {
			result = 1;
			sInitRacerData* player = &gpRaceData->RacerData[m_Player];
			player->Character = m_Character;
			player->bMale = m_Male;
			int who = m_Player;
			if (!Lobby::ChoosingDriver()) { // PLUS: the one for online play is not the save's
				gpGameData->m_StoredCharacters[who] = m_Character;
				gpGameData->m_LastSelectedCharacter[m_Player] = who + 8;
			}
		}
	}

	if (idx != -1) {
		cSoundVoice* sound = gTheGameManager.pSecondaryManager->pSounds[idx];
		if (sound) {
			sound->StartSound();
		}
	}

	return result;
}

// Starts the screen for player p_player: shows the sprites, builds the minifig, takes the menu's current
// selection and lays the texts out around the 3D view.
// FUNCTION: LEGORACERS2 0x4644d0
void cCharacterBuilderManager::Begin(int p_player)
{
	m_Step = eBuilderHead;
	m_Player = p_player;
	gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCharacterBuilder, -1.0f, p_player);
	m_Overlays.Show();
	SetUpCamera();
	SetUpLights();
	SetUpMiniFig();
	m_Menu.Show(m_PegTexture, 0);
	m_pPartOverlay->SetVisibility(1);
	m_SlideTimeLeft = 0;
	sScrollingMenuItem selection;
	m_Menu.GetCurrentSelection(selection);
	m_PartPage = selection.m_Texture;
	m_PreviousPartPage = -1;
	m_pPartOverlay->SetTexturePage(selection.m_Texture);
	DrawPartOverlays(0);
	m_pFirstPromptText->SetText(0x396, 10, 0);
	m_pFirstPromptShadow->SetText(0x396, 10, 0);
	m_pSecondPromptText->SetText(0x397, 10, 0);
	m_pSecondPromptShadow->SetText(0x397, 10, 0);
	float firstWidth = m_pFirstPromptText->StringWidth;
	float secondWidth = m_pSecondPromptText->StringWidth;
	float x = firstWidth * 0.5f + (k_secondPromptX - secondWidth);
	if (x > g_ScrollMaxX) {
		x = g_ScrollMaxX;
	}
	float minX = firstWidth + k_promptMargin;
	if (x < minX) {
		x = minX;
	}
	sPoint pos;
	pos.m_X = x;
	float y = k_firstPromptY;
	pos.m_Y = y;
	m_pFirstPromptText->SetPosition(pos, -1);
	pos.m_X = k_promptShadowOffset + x;
	pos.m_Y = k_promptShadowOffset + k_firstPromptY;
	m_pFirstPromptShadow->SetPosition(pos, -1);
	float posX = k_secondPromptX;
	pos.m_X = posX;
	float posY = k_secondPromptY;
	pos.m_Y = posY;
	m_pSecondPromptText->SetPosition(pos, -1);
	pos.m_X = k_promptShadowOffset + k_secondPromptX;
	pos.m_Y = k_secondPromptY + k_promptShadowOffset;
	m_pSecondPromptShadow->SetPosition(pos, -1);
	if (Lobby::ChoosingDriver()) { // PLUS
		m_pPlayerNameText->SetText((unsigned char*) Lobby::Mine().loadout.name, 9, 0);
		if (m_pPlayerNameText->StringWidth > 0.27f) { // as wide as the window behind it
			m_pPlayerNameText->SetScale(0.6857143f * 0.27f / m_pPlayerNameText->StringWidth);
		}
		m_pPlayerNameText->SetPosition(sPoint(0.225f, 0.9f), -1);
	}
	else {
		if (PlusSpecial::Kinds()) {
			m_pPlayerNameText->SetScale(0.6857143f);
			m_pPlayerNameText->SetPosition(sPoint(0.225f, 0.9f), -1);
		}
		m_pPlayerNameText->SetText(gpGameData->m_PlayerName[m_Player].Chars, 9, 0);
	}
	m_ApplyPending = 1;
}



// FUNCTION: LEGORACERS2 0x464700
void cCharacterBuilderManager::End()
{
	m_Step = eBuilderInactive;
	cNPCTextManager* mgr = gTheGameManager.pNPCTextManager;
	if (!mgr->m_Id) {
		mgr->RemoveNPCText(tNPCTypeSparky);
	}
	m_Overlays.Hide();
	m_Menu.Hide();
	ReturnMiniFig();
	ReturnLights();
	ReturnCamera();
	m_pPartOverlay->SetVisibility(0);
	m_pPreviousPartOverlay->SetVisibility(0);
	m_pFirstPromptText->SetText(-1, 0, 0);
	m_pFirstPromptShadow->SetText(-1, 0, 0);
	m_pSecondPromptText->SetText(-1, 0, 0);
	m_pSecondPromptShadow->SetText(-1, 0, 0);
	m_pPlayerNameText->SetText(-1, 0, 0);
	m_Step = eBuilderInactive;
}

// FUNCTION: LEGORACERS2 0x4647c0
void cCharacterBuilderManager::Destroy()
{
	m_pPlayerNameText->Free();
	m_pSecondPromptShadow->Free();
	m_pSecondPromptText->Free();
	m_pFirstPromptShadow->Free();
	m_pFirstPromptText->Free();
	m_Overlays.Destroy();
	m_Menu.Destroy();
	m_pPartOverlay->Free();
	m_pPreviousPartOverlay->Free();
	gpRenderer->UnloadTexture(m_PegTexture, 1);
}

// FUNCTION: LEGORACERS2 0x464840
void cCharacterBuilderManager::BuildScrollingMenu()
{
	m_Menu.BeginBuild();
	int i = 0;
	if (0 < NumCharacterBuilderMenuTiers) {
		sInitScrollingMenuTier* tier = CharacterBuilderMenuTiers;
		do {
			m_Menu.AddTier(*tier);
			i++;
			tier++;
		} while (i < NumCharacterBuilderMenuTiers);
	}
	i = 0;
	if (0 < NumCharacterBuilderMenuItems) {
		cScrollingMenu::sInitScrollingMenuItem* item = CharacterBuilderMenuItems;
		do {
			m_Menu.AddItem(*item, 1);
			i++;
			item++;
		} while (i < NumCharacterBuilderMenuItems);
	}
	m_Menu.SetFont(m_pFont);
	m_Menu.EndBuild();
}

// FUNCTION: LEGORACERS2 0x4648c0
void cCharacterBuilderManager::SetUpMiniFig()
{
	if (m_MiniFigSlot == -1) {
		m_MiniFigSlot = GetSecondaryManager()->GetMiniFig(m_pMiniFig);
	}
	cBodypartManager* db = gTheGameManager.pBodypartManager;
	m_FirstTorsoID = db->m_TorsoCount - 8;
	m_FirstLegsID = db->m_LegCount - 8;
	m_FirstHeadID = db->m_HeadCount - 8;
	m_FirstFaceID = db->m_FaceGroupCount - 8;
	sCharacterInfo* sel = &gpGameData->m_StoredCharacters[m_Player];
	sCharacterInfo entry = Lobby::ChoosingDriver() ? Lobby::Mine().loadout.character : *sel; // PLUS
	int head = entry.HeadID - m_FirstHeadID;
	int face = entry.FaceID - m_FirstFaceID;
	int selection2 = entry.TorsoID - m_FirstTorsoID;
	int selection3 = entry.LegsID - m_FirstLegsID;
	if (head < 0 || head >= 8) {
		head = 0;
	}
	if (face < 0 || face >= 8) {
		face = 0;
	}
	if (selection2 < 0 || selection2 >= 8) {
		selection2 = 0;
	}
	if (selection3 < 0 || selection3 >= 8) {
		selection3 = 0;
	}
	m_pMiniFig->PickHead(m_FirstHeadID - 1);
	m_pMiniFig->PickFace(m_FirstFaceID + face);
	m_pMiniFig->PickExpression(0);
	m_pMiniFig->PickTorso(m_FirstTorsoID - 1, 0);
	m_pMiniFig->PickLegs(m_FirstLegsID - 1);
	m_Menu.SetDefaultSelection(0, face, 0);
	m_Menu.SetDefaultSelection(1, head, 0);
	m_Menu.SetDefaultSelection(2, selection2, 0);
	m_Menu.SetDefaultSelection(3, selection3, 0);
	m_pMiniFig->ChangeMiniFigMode(3);
}

// FUNCTION: LEGORACERS2 0x464a60
void cCharacterBuilderManager::ReturnMiniFig()
{
	if (m_MiniFigSlot != -1) {
		GetSecondaryManager()->ReturnMiniFig(m_pMiniFig, m_MiniFigSlot);
		m_pMiniFig = 0;
		m_MiniFigSlot = -1;
	}
}

// FUNCTION: LEGORACERS2 0x464aa0
void cCharacterBuilderManager::SetUpLights()
{
	if (m_AmbientLightSlot == -1) {
		m_AmbientLightSlot = GetSecondaryManager()->GetAmbientLight(m_pAmbientLight);
	}
	m_pAmbientLight->Desc.Colour = CharacterBuilderAmbLightCol;
	m_pAmbientLight->SetLightInfo();
	for (int i = 0; i < 2; i++) {
		sLightInit* def = &CharacterBuilderDirLightInit[i];
		if (m_DirectionalLightSlots[i] == -1) {
			m_DirectionalLightSlots[i] = GetSecondaryManager()->GetDirectionalLight(m_DirectionalLights[i]);
			def->m_Direction.Normalise();
			cDirectionalLight* light = m_DirectionalLights[i];
			light->AmbientColour = def->m_Ambient;
			light->DiffuseColour = def->m_Diffuse;
			light->SpecularColour = def->m_Specular;
			light->Direction = def->m_Direction;
			light->SwitchLight(1);
			light->SetLightInfo();
		}
	}
}

// FUNCTION: LEGORACERS2 0x464bb0
void cCharacterBuilderManager::ReturnLights()
{
	for (int i = 1; i >= 0; i--) {
		if (m_DirectionalLightSlots[i] != -1) {
			GetSecondaryManager()->ReturnDirectionalLight(m_DirectionalLights[i], m_DirectionalLightSlots[i]);
			m_DirectionalLightSlots[i] = -1;
			m_DirectionalLights[i] = 0;
		}
	}
	if (m_AmbientLightSlot != -1) {
		GetSecondaryManager()->ReturnAmbientLight(m_pAmbientLight, m_AmbientLightSlot);
		m_AmbientLightSlot = -1;
		m_pAmbientLight = 0;
	}
}

// FUNCTION: LEGORACERS2 0x464c20
void cCharacterBuilderManager::SetUpCamera()
{
	m_CameraSlot = GetSecondaryManager()->GetCamera3D(m_pCamera);
	sDisplayOptions* display = gpDisplayChars;
	// The four factors must stay literals: a named constant would change the load order.
	float fw = (float) display->m_Width;
	float fh = (float) display->m_Height;
	int h = FloatToInt(fh * 0.634f);
	int w = FloatToInt(fw * 0.34f);
	int y = FloatToInt(fh * 0.338f);
	int x = FloatToInt(fw * 0.055f);
	ScreenShape::Window(m_pCamera, cRect(x, y, w, h)); // PLUS: widescreen
	m_pCamera->Zoom = 47.5f;
	m_pCamera->SetCameraActive();
	Vector up(0.0f, 1.0f, 0.0f);
	Vector target(0.0f, 0.5f, 0.0f);
	Vector eye(-0.8f, 1.3f, 2.4f);
	m_pCamera->PointAtThereFromHere(eye, target, up);
}

// FUNCTION: LEGORACERS2 0x464d30
void cCharacterBuilderManager::ReturnCamera()
{
	if (m_CameraSlot != -1) {
		GetSecondaryManager()->ReturnCamera3D(m_pCamera, m_CameraSlot);
		m_pCamera = 0;
		m_CameraSlot = -1;
	}
}

// Slides the outgoing and incoming part previews along m_slideDirection and clips them to the frame. When the
// delay of a waiting slide ends, the selected part becomes the new preview.
// FUNCTION: LEGORACERS2 0x464d70
void cCharacterBuilderManager::DrawPartOverlays(float p_time)
{
	sPoint posA;
	posA.m_X = 0.58f;
	posA.m_Y = 0.55f - CB_TILE_HEIGHT * 0.5f;
	sPoint posB = posA;
	if (m_SlideTimeLeft > p_time) {
		m_SlideTimeLeft = m_SlideTimeLeft - p_time;
		float slide = m_SlideTimeLeft * m_SlideRate;
		switch (m_SlideDirection) {
		case eSlideLeft:
			posA.m_X = 0.58f - slide * 0.245f;
			posB.m_X = (1.0f - slide) * 0.245f + posB.m_X;
			break;
		case eSlideRight:
			posA.m_X = slide * 0.245f + 0.58f;
			posB.m_X = posB.m_X - (1.0f - slide) * 0.245f;
			break;
		case eSlideDown: {
			float gap = CB_TILE_HEIGHT;
			float step = ((0.762f - gap) - (0.55f - gap * 0.5f)) + gap;
			posA.m_Y = step * slide + posA.m_Y;
			posB.m_Y = posB.m_Y - (1.0f - slide) * step;
			break;
		}
		case eSlideUp: {
			float gap = CB_TILE_HEIGHT;
			float step = ((0.762f - gap) - (0.55f - gap * 0.5f)) + gap;
			posA.m_Y = posA.m_Y - step * slide;
			posB.m_Y = (1.0f - slide) * step + posB.m_Y;
			break;
		}
		}
	}
	else {
		posB.m_X = 0.825f;
	}
	m_pPartOverlay->SetPosition(posA);
	m_pPreviousPartOverlay->SetPosition(posB);
	m_pPartOverlay->SetTexturePage(m_PartPage);
	m_pPreviousPartOverlay->SetTexturePage(m_PreviousPartPage);
	ClipOverlayToViewport(m_pPartOverlay);
	ClipOverlayToViewport(m_pPreviousPartOverlay);
	if (m_SlideDelayLeft > p_time) {
		m_SlideDelayLeft = m_SlideDelayLeft - p_time;
		if (m_SlideDelayLeft < p_time) {
			m_SlideDirection = m_NextSlideDirection;
			m_SlideTimeLeft = m_SlideDuration;
			m_PreviousPartPage = m_PartPage;
			m_SlideRate = 1.0f / m_SlideDuration;
			sScrollingMenuItem selection;
			m_Menu.GetCurrentSelection(selection);
			m_PartPage = selection.m_Texture;
		}
	}
}

// Fits one preview sprite into the frame: its position is clipped against the frame's edges (the
// texture coordinates follow) or the sprite is hidden when it is completely outside.
// FUNCTION: LEGORACERS2 0x464ff0
void cCharacterBuilderManager::ClipOverlayToViewport(cOverlay* p_sprite)
{
	cTextureUV uv0, uv1;
	sPoint pos, size;
	uv0.U = 0.0f;
	uv0.V = 1.0f;
	uv1.U = 1.0f;
	uv1.V = 0.0f;
	pos = p_sprite->GetPosition();
	size.m_X = 0.25f;
	size.m_Y = CB_TILE_HEIGHT;
	float d;
	if (pos.m_X < 0.585f) {
		d = 0.585f - pos.m_X;
		if (d > 0.25f) {
			p_sprite->SetVisibility(0);
			return;
		}
		uv0.U = d * 4.0f;
		size.m_X = (1.0f - uv0.U) * 0.25f;
		pos.m_X = pos.m_X + d;
	} else if (pos.m_X > 0.575f) {
		d = pos.m_X - 0.575f;
		if (d > 0.25f) {
			p_sprite->SetVisibility(0);
			return;
		}
		uv1.U = 1.0f - d * 4.0f;
		size.m_X = uv1.U * 0.25f;
	}
	if (pos.m_Y < 0.338f) {
		d = 0.338f - pos.m_Y;
		if (d > CB_TILE_HEIGHT) {
			p_sprite->SetVisibility(0);
			return;
		}
		uv0.V = 1.0f - (1.0f / CB_TILE_HEIGHT) * d;
		size.m_Y = size.m_Y * uv0.V;
		pos.m_Y = pos.m_Y + d;
	} else {
		float limit = 0.762f - CB_TILE_HEIGHT;
		if (pos.m_Y > limit) {
			d = pos.m_Y - limit;
			if (d > CB_TILE_HEIGHT) {
				p_sprite->SetVisibility(0);
				return;
			}
			uv1.V = (1.0f / CB_TILE_HEIGHT) * d;
			size.m_Y = (1.0f - uv1.V) * size.m_Y;
		}
	}
	p_sprite->SetPosition(pos);
	p_sprite->SetSize(size);
	p_sprite->SetTexture(uv0, uv1, -1);
	p_sprite->SetVisibility(1);
}
// FUNCTION: LEGORACERS2 0x465210
void cCharacterBuilderManager::InitScrollingState(int p_direction, float p_duration)
{
	m_SlideDelayLeft = k_slideDelay;
	m_NextSlideDirection = p_direction;
	m_SlideDuration = p_duration;
	m_ApplyPending = 1;
}


// FUNCTION: LEGORACERS2 0x465240
int cCharacterBuilderManager::SelectBodyPart(sScrollingMenuItem& p_item)
{
	int result = 5;
	switch (p_item.m_Row) {
	case eBuilderHead:
		m_pMiniFig->SetNextBuilderAnim("CB_HEAD", 1.0f, 0);
		m_Menu.MoveDown(-1);
		InitScrollingState(eSlideDown, cScrollingMenu::UP_DOWN_TIME);
		break;
	case eBuilderHat:
		m_pMiniFig->SetNextBuilderAnim("CB_HAT", 1.0f, 0);
		m_Menu.MoveDown(-1);
		InitScrollingState(eSlideDown, cScrollingMenu::UP_DOWN_TIME);
		break;
	case eBuilderTorso:
		m_pMiniFig->SetNextBuilderAnim("CB_TORSO", 1.0f, 0);
		m_Menu.MoveDown(-1);
		InitScrollingState(eSlideDown, cScrollingMenu::UP_DOWN_TIME);
		break;
	case eBuilderLegs:
		m_pMiniFig->SetNextBuilderAnim("CB_LEGS", 0.66f, 0);
		m_Menu.MoveDown(-1);
		InitScrollingState(eSlideDown, cScrollingMenu::UP_DOWN_TIME);
		break;
	case eBuilderConfirm:
		switch (p_item.m_Id) {
		case eConfirmAccept:
			result = 0;
			m_pMiniFig->SetNextBuilderAnim("CB_FINISHED", 1.0f, 0);
			m_FinishedTime = 0;
			break;
		case eConfirmRedo:
			result = 2;
			m_Menu.MoveDown(-1);
			InitScrollingState(eSlideDown, cScrollingMenu::UP_DOWN_TIME);
			m_Menu.SetDefaultSelection(4, 0, 0);
			m_Step = eBuilderHead;
			goto done;
		default:
			goto done;
		}
		break;
	default:
		goto done;
	}
	m_Step++;
done:
	gTheGameManager.pNPCTextManager->StartNPCText(tNPCTypeSparky, tNPCTextCharacterBuilder, -1.0f, m_Player);
	return result;
}

// FUNCTION: LEGORACERS2 0x4653b0
void cCharacterBuilderManager::ApplyBodyPart(sScrollingMenuItem& p_item)
{
	int part;
	switch (p_item.m_Row) {
	case eBuilderHead:
		part = m_FirstFaceID + p_item.m_Id;
		m_pMiniFig->PickFace(part);
		m_pMiniFig->PickExpression(0);
		m_Character.FaceID = part;
		m_Male = p_item.m_Id < 5;
		return;
	case eBuilderHat:
		part = m_FirstHeadID + p_item.m_Id;
		m_pMiniFig->PickHead(part);
		m_pMiniFig->PickFace(m_Character.FaceID);
		m_pMiniFig->PickExpression(0);
		m_Character.HeadID = part;
		return;
	case eBuilderTorso:
		part = m_FirstTorsoID + p_item.m_Id;
		m_pMiniFig->PickTorso(part, 0);
		m_Character.TorsoID = part;
		return;
	case eBuilderLegs:
		part = m_FirstLegsID + p_item.m_Id;
		m_pMiniFig->PickLegs(part);
		m_Character.LegsID = part;
	}
}
