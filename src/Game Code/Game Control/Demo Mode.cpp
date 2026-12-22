#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Control/Demo Mode.h"
#include "Game Code/Overlay/Font.h"
#include "Engine/Core/maths.h"
#include "Game Code/Front End/Menu.h"
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Core/Timing.h"
#include "Engine/Terrain/Terrain.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Game Control/Game Data.h"

// The unit starts with maths.h's TWOPI initialiser (0x4069c0 jmp -> 0x4069d0, not annotated),
// followed by compiler-generated initialisers of derived constants (0x4069e0 / 0x4069f0,
// 0x406a10 / 0x406a20, not reproduced) and of init (0x406a40 jmp -> 0x406a50).

// Derived constants (loaded from this unit's .rdata, not folded).

// GLOBAL: LEGORACERS2 0x52f4bc
const float g_attractDelay = 45.0f;

// PS2 name: the file-local object `init` of Demo Mode.cpp. Its name puts it first in the unit's .bss, ahead of the
// start-line constants and TWOPI, as in the original.
// GLOBAL: LEGORACERS2 0x554280
static sInitCObject init = sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));

// The idle demo table (see Game View.h sIdleDemo).
// GLOBAL: LEGORACERS2 0x53e390
sIdleDemo Demos[5] = { { 0, 1 }, { 1, 1 }, { 2, 1 }, { 3, 1 }, { 4, 1 } };

// FUNCTION: LEGORACERS2 0x406ab0
cDemoManager::cDemoManager()
	: cObject(tGeneral, &init, 0), m_State(tDemoStateAsleep), m_pText(0)
{
	m_DemoIndex = (int) gpTimer()->GetTimeInMilliSeconds() % 5;
}

// SYNTHETIC: LEGORACERS2 0x406b00
// cDemoManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x406b20
cDemoManager::~cDemoManager()
{
}

// Out of line in the original: the slots point at the shared extern thunk groups (D39).
// FUNCTION: LEGORACERS2 0x43a3c0 FOLDED
void cDemoManager::InitialiseObject()
{
	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x4ba270 FOLDED
void cDemoManager::ShutDownObject()
{
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x406b30
int cDemoManager::UpdateObject(float p_dt)
{
	switch (m_State) {
	case tDemoStateCountdown:
		return StateCountdown(p_dt);
	case tDemoStateMenu:
		return StateMenu(p_dt);
	case tDemoStateActive:
		return StateActive(p_dt);
	case tDemoStateAsleep:
		return 0;
	default:
		return 0;
	}
}

// FUNCTION: LEGORACERS2 0x406b80
int cDemoManager::StateCountdown(float p_dt)
{
	m_Timer = m_Timer - p_dt;
	if (m_Timer < 0.0f) {
		StartDemoRace();
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x406bb0
int cDemoManager::StateActive(float p_dt)
{
	if (gTheGameManager.GetGameState() != tGSRace) {
		return 0;
	}

	int active = gTheGameManager.pRaceManager->m_State == tRaceManagerStateDemo;
	if (m_pText == 0 && active) {
		sTextStringProps desc;
		desc.Layer = 9;
		desc.Position = sPoint(0.5f, 0.8f);
		desc.Scale = 0.5f;
		desc.m_font = gTheGameManager.pFontManager->m_pFonts[FontHandleMenuTitle];
		m_pText = gOverlayManager.GetTextString(desc, -1);
		m_pText->SetText(0x2b, 9, 0);
		m_pText->SetVisibility(1);
		return 1;
	}

	if (m_pText != 0 && !active) {
		m_pText->SetVisibility(0);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x406cd0 FOLDED
int cDemoManager::StateMenu(float p_dt)
{
	return 1;
}

// FUNCTION: LEGORACERS2 0x406cd0 FOLDED
int cDemoManager::StateMenu(int p_a)
{
	return 1;
}

// FUNCTION: LEGORACERS2 0x406ce0
void cDemoManager::StartDemoRace()
{
	sIdleDemo* demo = &Demos[m_DemoIndex];
	gpRaceData->WorldID = demo->m_WorldID;
	gpRaceData->TrackID = demo->m_TrackID;
	gpRaceData->RaceType = tRaceTypeDemo;
	gpRaceData->GameType = tGameTypeOnePlayer;
	gTheGameManager.pSecondaryManager->StartTheRace(1);
	gTheGameManager.pMenuManager->FinishMenu(1);
	m_State = tDemoStateActive;
	m_Timer = 0;
	m_DemoIndex = (m_DemoIndex + 1) % 5;
}

// FUNCTION: LEGORACERS2 0x406d60
void cDemoManager::Sleep()
{
	m_Timer = g_attractDelay;
	if (m_pText != 0) {
		m_pText->Free();
		m_pText = 0;
	}
	m_State = tDemoStateAsleep;
}

// FUNCTION: LEGORACERS2 0x406d90
void cDemoManager::StartTimer()
{
	m_Timer = g_attractDelay;
	m_State = tDemoStateCountdown;
	if (m_pText != 0) {
		m_pText->Free();
		m_pText = 0;
	}
}

// FUNCTION: LEGORACERS2 0x406dc0
void cDemoManager::ResetTimer()
{
	m_Timer = g_attractDelay;
}
