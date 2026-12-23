#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Screen Shape.h"
#include "Game Code/Front End/Select Car.h"
#include "Game Code/Car Builder/Car Display.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Render/RGBA.h"
#include "Engine/Render/Lighting.h"
#include "Engine/Render/Camera.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Core/Vec2.h"


// 0x42b3a0 (jmp thunk) / 0x42b3b0: compiler-generated dynamic initialiser of this unit's copy of
// TWOPI (0x56b9b8), from maths.h. Not annotated. The thunks at 0x42b3c0 - 0x42b660 and the
// initialisers behind them build the globals below, in this order.

// GLOBAL: LEGORACERS2 0x53063c
const float g_carSelectFov = 25.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x56b990
const sPoint CarSelectViewPortSize(0.4f, 0.5f);
// GLOBAL: LEGORACERS2 0x56b9d0
const Vector CarSelectPos(100.0f, 0.0f, 0.0f);
// GLOBAL: LEGORACERS2 0x56b9c0
const Vector CarSelectCameraPos = Vector(116.0f, 8.4f, 10.0f);
// GLOBAL: LEGORACERS2 0x56ba10
const Vector CarSelectCameraDir = Vector((-16.2f), -6.0f, -10.0f);
// GLOBAL: LEGORACERS2 0x56b968
cRGBA CarSelectAmbLightCol(150, 150, 150, 255);
// GLOBAL: LEGORACERS2 0x56b998
const sColour CarSelectDirLightColAmb(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56b980
const sColour CarSelectDirLightColDiff(1.0f, 1.0f, 1.0f, 1.0f);
// GLOBAL: LEGORACERS2 0x56b970
const sColour CarSelectDirLightColSpec(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56b9e0
const Vector CarSelectDirLightDir(0.0f, -0.707f, -0.707f);
// GLOBAL: LEGORACERS2 0x56b958
const sColour CarSelectDirLight2ColAmb(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56b9f0
const sColour CarSelectDirLight2ColDiff(1.0f, 1.0f, 1.0f, 1.0f);
// GLOBAL: LEGORACERS2 0x56b9a8
const sColour CarSelectDirLight2ColSpec(0.5f, 0.5f, 0.5f, 1.0f);
// GLOBAL: LEGORACERS2 0x56ba00
const Vector CarSelectDirLight2Dir = Vector(-0.707f, 0.0f, -0.707f);

// FUNCTION: LEGORACERS2 0x42b690
cCarSelect::cCarSelect()
	: cHudWidget(-1), m_CameraHandle(-1), m_HideArrows(0), m_Count(0), m_Current(0), m_pCamera(0),
	  m_pView(0), m_pScene(0), m_SceneHandle(-1), m_Size(0.0f, 0.0f), m_Pos(0.0f, 0.0f)
{
	for (int i = 0; i < 2; i++) {
		m_Lights[i] = 0;
		m_LightHandles[i] = -1;
	}
}

// FUNCTION: LEGORACERS2 0x42b710
void cCarSelect::Initialise(cFont* p_font)
{
	pFont = p_font;
	cCarDisplay* view = new cCarDisplay;
	m_pView = view;
	view->Initialise();
}

// FUNCTION: LEGORACERS2 0x42b770
void cCarSelect::ShutDown()
{
	if (m_CameraHandle != -1) {
		gTheGameManager.pSecondaryManager->ReturnCamera3D(m_pCamera, m_CameraHandle);
		m_CameraHandle = -1;
	}

	RemoveLights();
	m_pView->ShutDown();
	delete m_pView;
}

// FUNCTION: LEGORACERS2 0x42b7c0
void cCarSelect::Begin(int p_id, const sPoint& p_pos, float p_scale, int p_flag, int p_build, int p_wrap)
{
	cMenuItem::Begin();
	Id = p_id;
	Wrap = p_wrap;
	m_HideArrows = p_flag;
	m_Count = 0;
	m_Current = 0;
	m_CameraHandle = gTheGameManager.pSecondaryManager->GetCamera3D(m_pCamera);
	m_Size = CarSelectViewPortSize;
	m_Size *= p_scale;
	float halfHeight = m_Size.m_Y * 0.5f;
	m_Pos = p_pos;
	m_Pos.m_Y = halfHeight + m_Pos.m_Y;
	if (p_build) {
		SetUpLights();
	}

	m_pView->m_pUniqueBricks = (char*) gTheGameManager.pSecondaryManager->pUniqueBlocksManager;
	SetUpViewPort(m_Pos, m_Size);
	if (!m_HideArrows) {
		FindMenuItemBounds();
		sPoint centre = HudMin();
		centre += HudMax();
		centre *= 0.5f;
		SetUpArrowOverlays(centre, centre.m_X - HudMin().m_X, -1, 1.0f);
	}

	FindMenuItemBounds();
}

// FUNCTION: LEGORACERS2 0x42b900
void cCarSelect::AddCar(sBrickCreationWrapper* p_model, int p_category)
{
	if (m_Count == 0) { // PLUS
		for (int i = 0; i < 6; i++) {
			m_Last[i] = -1;
		}
	}
	m_Models[m_Count] = p_model;
	m_Categories[m_Count] = PlusSpecial::Kinds() ? p_category : 0; // PLUS: the original goes through all
	m_Count = m_Count + 1;
}

// FUNCTION: LEGORACERS2 0x42b920
void cCarSelect::SetCurrCar(int p_index)
{
	m_Current = p_index;
	Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	m_pView->SetNewCar(m_Models[m_Current], CarSelectPos, rot, 1);
	m_Last[m_Categories[m_Current]] = m_Current; // PLUS
}

// PLUS
void cCarSelect::SetCategory(int p_category)
{
	int car = m_Last[p_category];
	for (int i = 0; car < 0 && i < m_Count; i++) {
		if (m_Categories[i] == p_category && m_Models[i]->ActiveBricks) {
			car = i;
		}
	}
	if (car >= 0) {
		SetCurrCar(car);
	}
}

// FUNCTION: LEGORACERS2 0x42b990
int cCarSelect::Update(int& p_out, const sEdgeControlData& p_input)
{
	p_out = -1;
	if (!m_HideArrows) {
		int step = UpdateArrows(p_input, 1);
		if (step) {
			int cur = m_Current;
			int start = cur;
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
			} while ((m_Models[cur]->ActiveBricks == 0 || m_Categories[cur] != m_Categories[start]) && cur != start); // PLUS: or another world's

			if (m_Current != start) {
				Quaternion rot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
				m_pView->SetNewCar(m_Models[m_Current], CarSelectPos, rot, 1);
				m_Last[m_Categories[m_Current]] = m_Current; // PLUS
				p_out = 3;
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x42baa0
void cCarSelect::End()
{
	if (!m_HideArrows) {
		RemoveArrowOverlays();
	}

	cMenuItem::End();
	if (m_CameraHandle != -1) {
		gTheGameManager.pSecondaryManager->ReturnCamera3D(m_pCamera, m_CameraHandle);
		m_CameraHandle = -1;
	}

	RemoveLights();
	m_pView->DestroyCar();
}

// FUNCTION: LEGORACERS2 0x42bb00
void cCarSelect::SetClipWindow(const sPoint& p_min, const sPoint& p_max)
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

// FUNCTION: LEGORACERS2 0x42bb90
void cCarSelect::FindMenuItemBounds()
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

// FUNCTION: LEGORACERS2 0x42bc90
int cCarSelect::GetCCData(sBrickCreationWrapper*& p_out)
{
	p_out = m_Models[m_Current];
	return m_Current;
}

// FUNCTION: LEGORACERS2 0x42bcb0
void cCarSelect::SetUpLights()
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

	m_pScene->Desc.Colour = CarSelectAmbLightCol;
	m_pScene->SetLightInfo();
	m_Lights[0]->AmbientColour = CarSelectDirLightColAmb;
	m_Lights[0]->DiffuseColour = CarSelectDirLightColDiff;
	m_Lights[0]->SpecularColour = CarSelectDirLightColSpec;
	m_Lights[0]->Direction = CarSelectDirLightDir;
	m_Lights[0]->SwitchLight(1);
	m_Lights[0]->SetLightInfo();
	m_Lights[1]->AmbientColour = CarSelectDirLight2ColAmb;
	m_Lights[1]->DiffuseColour = CarSelectDirLight2ColDiff;
	m_Lights[1]->SpecularColour = CarSelectDirLight2ColSpec;
	m_Lights[1]->Direction = CarSelectDirLight2Dir;
	m_Lights[1]->SwitchLight(1);
	m_Lights[1]->SetLightInfo();
}

// FUNCTION: LEGORACERS2 0x42bea0
void cCarSelect::RemoveLights()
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

// FUNCTION: LEGORACERS2 0x42bf00
void cCarSelect::SetUpViewPort(const sPoint& p_pos, const sPoint& p_size)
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
			float fov = g_carSelectFov;
			m_pCamera->Zoom = fov;
			m_pCamera->SetCameraActive();
			target = CarSelectCameraPos;
			target += CarSelectCameraDir;
			eye = CarSelectCameraPos;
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
