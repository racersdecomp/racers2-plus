#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Screen Shape.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Front End/Select Racer.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Render/Lighting.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Render/Camera.h"
#include "Engine/Core/Vec2.h"
#include "Game Code/Front End/Plus Cheats.h" // PLUS


// 0x42c0a0 (jmp thunk) / 0x42c0b0: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x56ba80), from maths.h. Not annotated. The thunks at 0x42c0c0 - 0x42c3e0 and the
// initialisers behind them build the globals below, in this order.

// GLOBAL: LEGORACERS2 0x53066c
const float g_racerSelectFov = 50.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x56ba58
const sPoint MiniFigViewPortSize = sPoint(0.3f, 0.5f);
// GLOBAL: LEGORACERS2 0x56ba60
const Vector MiniFigPos = Vector(-100.0f, 0.0f, 0.0f);
// GLOBAL: LEGORACERS2 0x56ba48
const Vector MiniFigCameraPos = Vector(-99.6f, 1.5f, 3.0f);
// GLOBAL: LEGORACERS2 0x56ba70
const Vector MiniFigCameraDir = Vector(-0.4f, -0.9f, -3.0f);
// GLOBAL: LEGORACERS2 0x56ba7c
cRGBA MiniFigAmbLightCol(150, 150, 150, 255);
// GLOBAL: LEGORACERS2 0x56bab0
const sColour MiniFigDirLightColAmb(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56bac0
const sColour MiniFigDirLightColDiff(1.0f, 1.0f, 1.0f, 1.0f);
// GLOBAL: LEGORACERS2 0x56bae0
const sColour MiniFigDirLightColSpec(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56baf0
const Vector MiniFigDirLightDir(0.0f, -0.707f, -0.707f);
// GLOBAL: LEGORACERS2 0x56baa0
const sColour MiniFigDirLight2ColAmb(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56ba38
const sColour MiniFigDirLight2ColDiff(1.0f, 1.0f, 1.0f, 1.0f);
// GLOBAL: LEGORACERS2 0x56ba28
const sColour MiniFigDirLight2ColSpec(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56bad0
const Vector MiniFigDirLight2Dir = Vector(-0.707f, 0.0f, -0.707f);

// FUNCTION: LEGORACERS2 0x42c410
cMiniFigSelect::cMiniFigSelect()
	: cHudWidget(-1), m_HideArrows(0), m_Count(0), m_Current(0), m_pCamera(0), m_CameraHandle(-1),
	  m_pSprite(0), m_SpriteHandle(-1), m_pScene(0), m_SceneHandle(-1), m_Size(0.0f, 0.0f),
	  m_Pos(0.0f, 0.0f)
{
	for (int i = 0; i < 2; i++) {
		m_Lights[i] = 0;
		m_LightHandles[i] = -1;
	}
}

// FUNCTION: LEGORACERS2 0x416b80 FOLDED
void cMiniFigSelect::Initialise(cFont* p_font)
{
	pFont = p_font;
}

// FUNCTION: LEGORACERS2 0x42c4b0
void cMiniFigSelect::ShutDown()
{
	if (m_CameraHandle != -1) {
		gTheGameManager.pSecondaryManager->ReturnCamera3D(m_pCamera, m_CameraHandle);
		m_CameraHandle = -1;
	}

	if (m_SpriteHandle != -1) {
		gTheGameManager.pSecondaryManager->ReturnMiniFig(m_pSprite, m_SpriteHandle);
		m_SpriteHandle = -1;
	}

	RemoveLights();
}

// FUNCTION: LEGORACERS2 0x42c510
void cMiniFigSelect::Begin(int p_id, const sPoint& p_pos, float p_scale, int p_flag, int p_build, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	m_HideArrows = p_flag;
	m_Count = 0;
	m_Current = 0;
	cSecondaryManager* figs = gTheGameManager.pSecondaryManager;
	m_SpriteHandle = figs->GetMiniFig(m_pSprite);
	cSecondaryManager* cams = gTheGameManager.pSecondaryManager;
	m_CameraHandle = cams->GetCamera3D(m_pCamera);
	m_Size = MiniFigViewPortSize;
	m_Size *= p_scale;
	float halfHeight = m_Size.m_Y * 0.5f;
	m_Pos = p_pos;
	m_Pos.m_Y = halfHeight + m_Pos.m_Y;
	if (p_build) {
		SetUpLights();
	}

	SetUpViewPort(m_Pos, m_Size);
	m_pSprite->ChangeMiniFigMode(6);
	m_pSprite->m_pBody->SetPosition(MiniFigPos);
	if (!m_HideArrows) {
		FindMenuItemBounds();
		sPoint centre = HudMin();
		centre += HudMax();
		centre *= 0.5f;
		SetUpArrowOverlays(centre, centre.m_X - HudMin().m_X, -1, 1.0f);
	}

	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x42c670
void cMiniFigSelect::AddMiniFig(const sCharacterInfo& p_entry)
{
	m_Entries[m_Count] = p_entry;
	m_Count = m_Count + 1;
}

// FUNCTION: LEGORACERS2 0x42c6b0
void cMiniFigSelect::SetCurrMiniFig(int p_index)
{
	m_Current = p_index;
	PickMiniFigParts(p_index);
}

// FUNCTION: LEGORACERS2 0x42c6d0
int cMiniFigSelect::Update(int& p_out, const sEdgeControlData& p_input)
{
	p_out = -1;
	if (!m_HideArrows) {
		int step = UpdateArrows(p_input, 1);
		if (step) {
			int cur = m_Current;
			int start = cur;
			sCharacterInfo* entry;
			do {
				m_Current = cur + step;
				cur = m_Current;
				if (cur < 0) {
					if (Wrap) {
						cur = m_Count - 1;
						m_Current = cur;
					}
					else {
						m_Current = 0;
					}
				}
				else {
					int last = m_Count - 1;
					if (cur > last) {
						cur = Wrap ? 0 : last;
						m_Current = cur;
					}
				}
				cur = m_Current;
				entry = &m_Entries[cur];
			} while ((entry->HeadID < 0 || entry->FaceID < 0 || entry->TorsoID < 0 || entry->LegsID < 0) && cur != start);

			if (m_Current != start) {
				PickMiniFigParts(m_Current);
				p_out = 3;
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x42c7a0
void cMiniFigSelect::End()
{
	if (!m_HideArrows) {
		RemoveArrowOverlays();
	}

	cMenuItem::End();
	if (m_CameraHandle != -1) {
		gTheGameManager.pSecondaryManager->ReturnCamera3D(m_pCamera, m_CameraHandle);
		m_CameraHandle = -1;
	}

	if (m_SpriteHandle != -1) {
		gTheGameManager.pSecondaryManager->ReturnMiniFig(m_pSprite, m_SpriteHandle);
		m_SpriteHandle = -1;
	}

	RemoveLights();
}

// FUNCTION: LEGORACERS2 0x42c810
void cMiniFigSelect::PickMiniFigParts(int p_index)
{
	cLegoMiniFig* alien = PlusCheats::Figure(); // PLUS
	if (alien) {
		const sCharacterInfo& looks = PlusCheats::AlienCharacter();
		const sCharacterInfo& entry = m_Entries[p_index];
		int isAlien = entry.FaceID == looks.FaceID && entry.HeadID == looks.HeadID && entry.TorsoID == looks.TorsoID;
		cLegoMiniFig* figure = isAlien ? alien : gTheGameManager.pSecondaryManager->pMiniFig;
		if (figure != m_pSprite) {
			m_pSprite->ChangeMiniFigMode(5);
			m_pSprite = figure;
			m_pSprite->ChangeMiniFigMode(6);
			m_pSprite->m_pBody->SetPosition(MiniFigPos);
		}
		if (isAlien) {
			return;
		}
	}
	m_pSprite->PickHead(m_Entries[p_index].HeadID);
	m_pSprite->PickFace(m_Entries[p_index].FaceID);
	m_pSprite->PickExpression(0);
	m_pSprite->PickTorso(m_Entries[p_index].TorsoID, 0);
	m_pSprite->PickLegs(m_Entries[p_index].LegsID);
}

// FUNCTION: LEGORACERS2 0x42c880
void cMiniFigSelect::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
{
	cMenuItem::SetClipWindow(p_min, p_max);
	sPoint size = p_max;
	size.m_X = size.m_X - p_min.m_X;
	size.m_Y = size.m_Y - p_min.m_Y;
	if (size.m_X > m_Size.m_X) {
		size.m_X = m_Size.m_X;
	}

	if (size.m_Y > m_Size.m_Y) {
		size.m_Y = m_Size.m_Y;
	}

	SetUpViewPort(m_Pos, size);
}

// FUNCTION: LEGORACERS2 0x42c910
void cMiniFigSelect::FindMenuItemBounds()
{
	sPoint min;
	sPoint max;
	cMenuItem::FindMenuItemBounds();
	min.m_X = (float) gpDisplayChars->m_Width;
	max.m_X = (float) gpDisplayChars->m_Height;
	if (min.m_X >= 0.001f && max.m_X >= 0.001f) {
		float invW = 1.0f / min.m_X;
		max.m_X = 1.0f / max.m_X;
		cRect window = ScreenShape::Unplace(m_pCamera->WindowCoords); // PLUS: widescreen
		min.m_X = window.X * invW;
		min.m_Y = window.Y * max.m_X;
		sPoint size(invW * window.Width, window.Height * max.m_X);
		size += min;
		if (min.m_X < HudMin().m_X) {
			HudMin().m_X = min.m_X;
		}

		if (min.m_Y < HudMin().m_Y) {
			HudMin().m_Y = min.m_Y;
		}

		if (size.m_X > HudMax().m_X) {
			HudMax().m_X = size.m_X;
		}

		if (size.m_Y > HudMax().m_Y) {
			HudMax().m_Y = size.m_Y;
		}
	}
}

// FUNCTION: LEGORACERS2 0x42ca10
int cMiniFigSelect::GetMiniFigInfo(sCharacterInfo& p_out)
{
	p_out = m_Entries[m_Current];
	return m_Current;
}

// FUNCTION: LEGORACERS2 0x42ca50
void cMiniFigSelect::SetUpLights()
{
	if (m_SceneHandle == -1) {
		m_SceneHandle = gTheGameManager.pSecondaryManager->GetAmbientLight(m_pScene);
	}

	for (int i = 0; i < 2; i++) {
		if (m_LightHandles[i] == -1) {
			cSecondaryManager* res = gTheGameManager.pSecondaryManager;
			m_LightHandles[i] = res->GetDirectionalLight(m_Lights[i]);
		}
	}

	m_pScene->Desc.Colour = MiniFigAmbLightCol;
	m_pScene->SetLightInfo();
	m_Lights[0]->AmbientColour = MiniFigDirLightColAmb;
	m_Lights[0]->DiffuseColour = MiniFigDirLightColDiff;
	m_Lights[0]->SpecularColour = MiniFigDirLightColSpec;
	m_Lights[0]->Direction = MiniFigDirLightDir;
	m_Lights[0]->SwitchLight(1);
	m_Lights[0]->SetLightInfo();
	m_Lights[1]->AmbientColour = MiniFigDirLight2ColAmb;
	m_Lights[1]->DiffuseColour = MiniFigDirLight2ColDiff;
	m_Lights[1]->SpecularColour = MiniFigDirLight2ColSpec;
	m_Lights[1]->Direction = MiniFigDirLight2Dir;
	m_Lights[1]->SwitchLight(1);
	m_Lights[1]->SetLightInfo();
}

// FUNCTION: LEGORACERS2 0x42cc40
void cMiniFigSelect::RemoveLights()
{
	if (m_SceneHandle != -1) {
		gTheGameManager.pSecondaryManager->ReturnAmbientLight(m_pScene, m_SceneHandle);
		m_SceneHandle = -1;
	}

	for (int i = 0; i < 2; i++) {
		if (m_LightHandles[i] != -1) {
			gTheGameManager.pSecondaryManager->ReturnDirectionalLight(m_Lights[i], m_LightHandles[i]);
			m_LightHandles[i] = -1;
		}
	}
}

// FUNCTION: LEGORACERS2 0x42cca0
void cMiniFigSelect::SetUpViewPort(const sPoint& p_pos, const sPoint& p_size)
{
	Vector target;
	Vector eye;
	if (m_pCamera) {
		if (p_size.m_X >= 0.01f && p_size.m_Y >= 0.01f) {
			{
				sPoint corner = p_size;
				corner *= -0.5f;
				corner += p_pos;
				float screenWidth = (float) gpDisplayChars->m_Width;
				float screenHeight = (float) gpDisplayChars->m_Height;
				ScreenShape::Window(m_pCamera, cRect(FloatToInt(corner.m_X * screenWidth), // PLUS: widescreen
					FloatToInt(corner.m_Y * screenHeight), FloatToInt(screenWidth * p_size.m_X), FloatToInt(screenHeight * p_size.m_Y)));
			}
			float fov = g_racerSelectFov;
			m_pCamera->Zoom = fov;
			m_pCamera->SetCameraActive();
			target = MiniFigCameraPos;
			target += MiniFigCameraDir;
			eye = MiniFigCameraPos;
			{
				Vector up;
				up.x = 0.0f;
				up.y = 1.0f;
				up.z = 0.0f;
				m_pCamera->PointAtThereFromHere(eye, target, up);
			}
		}
		else {
			m_pCamera->CameraIsActive = 0;
		}
	}
}
