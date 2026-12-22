#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Overlay/Loading Screens.h"
#include "Engine/Objects/Pause.h"
#include "Game Code/Effects/Sprite Description.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Engine/Core/Timing.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Screen Shape.h"

// Static initialisers: 0x4337b0/0x4337c0 (2 pi, from maths.h), 0x4337d0/0x4337e0, 0x433800/0x433810,
// 0x433830/0x433840, 0x433860/0x433870 and 0x433890/0x4338a0 (the layout constants below).

// Per-unit constants (loaded from this unit's .rdata, not folded).
// GLOBAL: LEGORACERS2 0x5309b8
const float g_loadingScreenOffsetY = 0.0f; // y offset of the loading screen rows. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5309bc
const float g_loadingBarLength = 0.68f; // full loading bar length. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5309c0
const float g_equaliserBrickTopHeight = 0.015625f; // height of an equaliser bar's top brick. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5309c4
const float g_equaliserBrickGap = 0.01171875f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5309c8
const float g_loadingBarY = 0.8489583f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x5309cc
const float g_equaliserBrickY = 0.6770833f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x56be80
const sPoint LoadingBarPosLeft(0.029296875f, g_loadingBarY + g_loadingScreenOffsetY);

// GLOBAL: LEGORACERS2 0x56be60
const sPoint LoadingBarSizeSides(0.044921875f, 0.125f);

// GLOBAL: LEGORACERS2 0x56be78
const sPoint FirstEqualiserBrickPosition(0.60546875f, g_equaliserBrickY + g_loadingScreenOffsetY);

// GLOBAL: LEGORACERS2 0x56be68
const sPoint EqualiserBrickSize(0.0625f, 50.0f / 768.0f);

// GLOBAL: LEGORACERS2 0x56be58
const sPoint LoadingWordSize(0.25f, 0.0416666679f);

// FUNCTION: LEGORACERS2 0x4338c0
cLoadingScreensManager::cLoadingScreensManager() : m_Active(0), m_WorldLoading(-1), m_LoadProgress(0), m_ScrollTimer(0)
{
	for (int i = 0; i < 18; i++) {
		m_pOverlays[i] = 0;
	}
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cLoadingScreensManager::~cLoadingScreensManager()
{
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLoadingScreensManager::Initialise()
{
}

// Empty on PC (PS2 name; the Game Manager calls it, 0x407250 / 0x407f40); shared with the other empty functions.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cLoadingScreensManager::ShutDown()
{
}

// FUNCTION: LEGORACERS2 0x4338f0
void cLoadingScreensManager::Begin(int LoadingSecondaries)
{
	m_Active = 1;
	if (LoadingSecondaries) {
		m_WorldLoading = -1;
	}
	else {
		m_WorldLoading = gpRaceData->WorldID;
	}
	gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->ScreenFade(0, 0);
	m_LoadProgress = 0;
	m_ScrollTimer = 0;
	int i = 5;
	float* p = &m_BrickCurrSize[0];
	do {
		cRandqfloat* r = &cRandom::GetRandomWrapper()->m_Float1;
		float f = r->FUN_inline_Next01();
		p[-5] = f;
		p[0] = f;
		p++;
		p[4] = 0;
		i--;
	} while (i != 0);
	gTheGameManager.pOverlayTextureManager->LoadLoadingScreenTextures(m_WorldLoading);
	InitialiseOverlays();
}

// FUNCTION: LEGORACERS2 0x4339a0
void cLoadingScreensManager::End()
{
	m_Active = 0;
	cOverlay** p = &m_pOverlays[17];
	int i = 18;
	do {
		if (*p) {
			(*p)->Free();
			*p = 0;
		}
		p--;
		i--;
	} while (i != 0);
	gTheGameManager.pOverlayTextureManager->RemoveLoadingScreenTextures(m_WorldLoading);
}

// FUNCTION: LEGORACERS2 0x4339e0
void cLoadingScreensManager::Update(int Begin)
{
	if (m_Active) {
		float CurrentTime = GetCurrentTimeInSeconds();
		float DeltaTime;
		if (Begin) {
			DeltaTime = 0;
		}
		else {
			DeltaTime = CurrentTime - m_TimeOfLastRender;
			if (DeltaTime <= 0.033333335f) {
				return;
			}
		}
		m_TimeOfLastRender = CurrentTime;
		m_ScrollTimer = DeltaTime + m_ScrollTimer;
		UpdateBricks(DeltaTime);
		SetOverlayPositions();
		if (gpRenderer->BeginRendering() == 1) {
			gTheGameManager.pSecondaryManager->pCamera->Use();
			ScreenShape::HoldEdges() = 1; // PLUS: widescreen
			gOverlayManager.RenderOverlay(0);
			ScreenShape::HoldEdges() = 0;
			gpRenderer->FinishRendering();
			gpRenderer->DisplayBackSurface();
			gpRenderer->EraseBackSurface(7);
		}
	}
}

// FUNCTION: LEGORACERS2 0x433aa0
void cLoadingScreensManager::UpdateBricks(float DeltaTime)
{
	for (int i = 0; i < 5; i++) {
		if (m_BrickCurrSize[i] == m_BrickTargetSize[i]) {
			float TargetDelta = cRandom::GetRandomWrapper()->m_Float1.FUN_inline_Range(0.05f, 0.2f);
			float Dir;
			if (m_BrickTargetSize[i] > 0.99f) {
				Dir = -1.0f;
			}
			else if (m_BrickTargetSize[i] < 0.01f) {
				Dir = 1.0f;
			}
			else {
				cRandomInt* r = &cRandom::GetRandomWrapper()->m_Int1;
				if (r->FUN_inline_Next() & 0x1000000) {
					Dir = -1.0f;
				}
				else {
					Dir = 1.0f;
				}
			}
			TargetDelta *= Dir;
			m_BrickTargetSize[i] += TargetDelta;
			if (m_BrickTargetSize[i] > 1.0f) {
				float over = 1.0f - m_BrickTargetSize[i];
				m_BrickTargetSize[i] = 1.0f;
				TargetDelta += over;
			}
			else if (m_BrickTargetSize[i] < 0.0f) {
				TargetDelta -= m_BrickTargetSize[i];
				m_BrickTargetSize[i] = 0;
			}
			cRandqfloat* r = &cRandom::GetRandomWrapper()->m_Float1;
			m_BrickVel[i] = TargetDelta / r->FUN_inline_Range(0.05f, 0.2f);
		}
		float DeltaSize = DeltaTime * m_BrickVel[i];
		float diff = m_BrickTargetSize[i] - m_BrickCurrSize[i];
		if (AbsBits(diff) < AbsBits(DeltaSize)) {
			m_BrickCurrSize[i] = m_BrickTargetSize[i];
		}
		else {
			m_BrickCurrSize[i] += DeltaSize;
		}
	}
}

// The loading progress (0..1) the bars move towards. Its body is the same as cVizBatch::SetBuffer's (one store at
// +8), so the original link folded the two into 0x502a10 (ICF).
// FUNCTION: LEGORACERS2 0x502a10 FOLDED
void cLoadingScreensManager::SetLoadingProgress(float p_a)
{
	m_LoadProgress = p_a;
}

// FUNCTION: LEGORACERS2 0x433c50
void cLoadingScreensManager::InitialiseOverlays()
{
	cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
	cOverlay** ppOverlay;
	sPoint Pos;
	sOverlayProps OverlayProps;
	int i;

	// The four corner tiles of the background.
	OverlayProps.Layer = 6;
	sPoint Size(0.5f, 0.5f);
	ppOverlay = m_pOverlays;
	for (i = 0; i < 4; i++, ppOverlay++) {
		*ppOverlay = gOverlayManager.GetOverlay(OverlayProps);
		cOverlay* pOverlay = *ppOverlay;
		pOverlay->SetTextureRect(*table->FUN_inline_Entry(0x10e + i));
		Pos.m_X = (float) (i & 1) * Size.m_X;
		Pos.m_Y = (float) ((i >> 1) & 1) * Size.m_Y;
		pOverlay->SetPosition(Pos);
		pOverlay->SetSize(Size);
		pOverlay->SetVisibility(1);
	}

	// The frame, its fill and its end.
	OverlayProps.Layer = 7;
	ppOverlay = &m_pOverlays[4];
	for (i = 0; i < 3; i++, ppOverlay++) {
		*ppOverlay = gOverlayManager.GetOverlay(OverlayProps);
		cOverlay* pOverlay = *ppOverlay;
		pOverlay->SetTextureRect(*table->FUN_inline_Entry(0x10e + 4 + i));
		pOverlay->SetPosition(sPoint(0.0f, 0.0f));
		pOverlay->SetSize(LoadingBarSizeSides);
		pOverlay->SetVisibility(1);
	}

	OverlayProps.Layer = 8;
	m_pOverlays[7] = gOverlayManager.GetOverlay(OverlayProps);
	cOverlay* pOverlay = m_pOverlays[7];
	pOverlay->SetTextureRect(*table->FUN_inline_Entry(0x10e + 7));
	Pos = LoadingBarPosLeft;
	// A named half bar length (one more x87 value entry on the product) lets the Pos copy stores issue first.
	float HalfBarLen = g_loadingBarLength * 0.5f;
	Pos.m_X = LoadingBarPosLeft.m_X + (HalfBarLen + LoadingBarSizeSides.m_X);
	Pos.m_Y += LoadingBarSizeSides.m_Y * 0.5f;
	Pos.m_X -= LoadingWordSize.m_X * 0.5f;
	Pos.m_Y -= LoadingWordSize.m_Y * 0.5f;
	pOverlay->SetPosition(Pos);
	pOverlay->SetSize(LoadingWordSize);
	pOverlay->SetVisibility(1);

	// The five bars, each a body and a cap.
	OverlayProps.Layer = 7;
	ppOverlay = &m_pOverlays[8];
	for (i = 0; i < 5; i++) {
		*ppOverlay = gOverlayManager.GetOverlay(OverlayProps);
		cOverlay* pOverlay = *ppOverlay;
		pOverlay->SetTextureRect(*table->FUN_inline_Entry(0x10e + 8));
		pOverlay->SetVisibility(1);
		ppOverlay++;

		*ppOverlay = gOverlayManager.GetOverlay(OverlayProps);
		pOverlay = *ppOverlay;
		pOverlay->SetTextureRect(*table->FUN_inline_Entry(0x10e + 9));
		pOverlay->SetVisibility(1);
		ppOverlay++;

		SetBrickPositionAndSize(i, m_BrickCurrSize[i]);
	}
}

// FUNCTION: LEGORACERS2 0x433fc0
void cLoadingScreensManager::SetOverlayPositions()
{
	sPoint Pos(LoadingBarPosLeft);
	m_pOverlays[4]->SetPosition(Pos);
	Pos.m_X = LoadingBarSizeSides.m_X + Pos.m_X;
	sPoint Size(g_loadingBarLength * m_LoadProgress, LoadingBarSizeSides.m_Y);
	m_pOverlays[5]->SetPosition(Pos);
	m_pOverlays[5]->SetSize(Size);
	Pos.m_X = Size.m_X + Pos.m_X;
	m_pOverlays[6]->SetPosition(Pos);
	for (int i = 0; i < 5; i++) {
		SetBrickPositionAndSize(i, m_BrickCurrSize[i]);
	}
}

// FUNCTION: LEGORACERS2 0x434060
void cLoadingScreensManager::SetBrickPositionAndSize(int BrickIndex, float Val)
{
	sPoint Size(EqualiserBrickSize);
	Size.m_Y = (EqualiserBrickSize.m_Y - g_equaliserBrickTopHeight) * Val;
	sPoint Pos(FirstEqualiserBrickPosition);
	Pos.m_X = (g_equaliserBrickGap + EqualiserBrickSize.m_X) * BrickIndex + FirstEqualiserBrickPosition.m_X;
	Pos.m_Y = Pos.m_Y - Size.m_Y;
	int Index = BrickIndex * 2 + 9;
	cOverlay* pOverlay = m_pOverlays[Index];
	pOverlay->SetPosition(Pos);
	pOverlay->SetSize(Size);
	sPoint TopSize(EqualiserBrickSize.m_X, g_equaliserBrickTopHeight);
	sPoint TopPos(Pos);
	TopPos.m_Y = TopPos.m_Y - TopSize.m_Y;
	pOverlay = m_pOverlays[Index - 1];
	pOverlay->SetPosition(TopPos);
	pOverlay->SetSize(TopSize);
}

// The current time. cPauseMode and cLegoCheatDetector have the same function; the linker keeps this copy.
// FUNCTION: LEGORACERS2 0x434150 FOLDED
float cLoadingScreensManager::GetCurrentTimeInSeconds()
{
	unsigned int sec;
	unsigned int usec;
	gpTimer()->GetTimeInMicroSeconds(&sec, &usec);
	return (float) ((double) (int) (sec * 1000000 + usec) * (1.0f / 1000000.0f)); // PORT: rounded once, after the multiply (x87 loads the int exactly)
}
