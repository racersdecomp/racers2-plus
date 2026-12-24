#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Front End/Secondaries Background.h"
#include "Game Code/Front End/Menu.h"

#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Game View.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Engine/Terrain/Terrain.h"

// 0x4267a0 (jmp thunk) / 0x4267b0: dynamic initialiser of this unit's TWOPI (0x561a34), from
// maths.h. Not annotated.

// Duration of the fade, in seconds.
// GLOBAL: LEGORACERS2 0x5304bc
extern const float g_backdropFadeTime = 0.5f;

// FUNCTION: LEGORACERS2 0x4267c0
cSecondaryBackGroundManager::cSecondaryBackGroundManager()
{
	for (int i = 0; i < 8; i++) {
		m_pOverlays[i] = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4267e0
void cSecondaryBackGroundManager::Initialise()
{
	m_Mode = tBackGroundModeOff;
	m_FadeMode = 0;
	m_CurrBackGroundIndex = -1;
	m_NextBackGroundIndex = -1;
	m_OldBackGroundIndex = -1;
	m_TexturesLoaded = 0;
}

// FUNCTION: LEGORACERS2 0x426800
void cSecondaryBackGroundManager::ShutDown()
{
	if (m_TexturesLoaded) {
		gTheGameManager.pOverlayTextureManager->RemoveSecondaryBackGroundTextures();
		m_TexturesLoaded = 0;
	}
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cSecondaryBackGroundManager::DisplayBackground is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 8 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). The name and parameters are PS2's, the body is a reconstruction behind filler.
void cSecondaryBackGroundManager::DisplayBackground(int p_index)
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	ForceGameObjectLinking();
	fill++; fill++; fill++;

	if (p_index != m_CurrBackGroundIndex) {
		m_OldBackGroundIndex = m_CurrBackGroundIndex;
		m_CurrBackGroundIndex = p_index;
	}

	for (int i = 0; i < 4; i++) {
		m_pOverlays[i]->SetVisibility(p_index >= 0);
	}
}

// FUNCTION: LEGORACERS2 0x426820
void cSecondaryBackGroundManager::Update(float p_dt)
{
	if (m_Mode != tBackGroundModeOff && m_TexturesLoaded != 0) {
		if (m_Mode == tBackGroundModeFollowState) {
			m_NextBackGroundIndex = GetNextMenuBackGround();
		}
		cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
		if (m_NextBackGroundIndex != m_CurrBackGroundIndex) {
			m_OldBackGroundIndex = m_CurrBackGroundIndex;
			m_CurrBackGroundIndex = m_NextBackGroundIndex;
			m_FadeMode = 1;
			m_Timer = g_backdropFadeTime;
		}
		m_Timer = m_Timer - p_dt;
		if (m_FadeMode == 1) {
			if (m_Timer <= 0.0f) {
				m_Timer = 0.0f;
				m_FadeMode = 0;
			}
			if (m_OldBackGroundIndex != -1) {
				float fade = g_backdropFadeTime;
				if (!(fade >= m_Timer)) {
					p_dt = 1.0f;
				}
				else {
					p_dt = (1.0f / fade) * m_Timer;
				}
				p_dt = p_dt * 255.0f;
				int alpha = FloatToInt(p_dt);
				int base = m_OldBackGroundIndex * 4 + 0xe9;
				for (int i = 0; i < 4; i++) {
					m_pOverlays[i + 4]->SetTextureRect(*table->GetTextureRect(base + i));
					m_pOverlays[i + 4]->SetAlpha(alpha);
					m_pOverlays[i + 4]->SetVisibility(1);
				}
			}
			else {
				for (int i = 4; i < 8; i++) {
					m_pOverlays[i]->SetVisibility(0);
				}
			}
			if (m_CurrBackGroundIndex != -1) {
				if (m_Timer < 0.0f) {
					p_dt = 1.0f;
				}
				else {
					float fade = g_backdropFadeTime;
					// `x *= e` evaluates x before e on the FPU stack; `x = a * e` loads 1 / fade first.
					p_dt = g_backdropFadeTime - m_Timer;
					p_dt *= 1.0f / fade;
				}
				p_dt = p_dt * 255.0f;
				int alpha = FloatToInt(p_dt);
				int base = m_CurrBackGroundIndex * 4 + 0xe9;
				for (int i = 0; i < 4; i++) {
					m_pOverlays[i + 0]->SetTextureRect(*table->GetTextureRect(base + i));
					m_pOverlays[i + 0]->SetAlpha(alpha);
					m_pOverlays[i + 0]->SetVisibility(1);
				}
			}
			else {
				for (int i = 0; i < 4; i++) {
					m_pOverlays[i]->SetVisibility(0);
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x426a30
void cSecondaryBackGroundManager::Begin()
{
	if (m_TexturesLoaded == 0) {
		m_TexturesLoaded = 1;
		gTheGameManager.pOverlayTextureManager->LoadSecondaryBackGroundTextures();
		sOverlayProps desc;
		desc.Positions[0] = sPoint(0.0f, 0.0f);
		desc.Positions[1] = sPoint(0.5f, 0.5f);
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.Layer = 0;
		for (int i = 0; i < 8; i++) {
			m_pOverlays[i] = gOverlayManager.GetOverlay(desc);
			m_pOverlays[i]->SetVisibility(0);
			sPoint pos;
			pos.m_X = 0.5f;
			if ((i & 1) == 0) {
				pos.m_X = 0.0f;
			}
			pos.m_Y = 0.5f;
			if ((i & 2) == 0) {
				pos.m_Y = 0.0f;
			}
			m_pOverlays[i]->SetPosition(pos);
		}
	}
}

// FUNCTION: LEGORACERS2 0x426b60
void cSecondaryBackGroundManager::End()
{
	if (m_TexturesLoaded) {
		for (int i = 7; i >= 0; i--) {
			if (m_pOverlays[i]) {
				m_pOverlays[i]->Free();
				m_pOverlays[i] = 0;
			}
		}
		m_TexturesLoaded = 0;
		gTheGameManager.pOverlayTextureManager->RemoveSecondaryBackGroundTextures();
	}
}

// FUNCTION: LEGORACERS2 0x426bb0
void cSecondaryBackGroundManager::SetMode(int p_mode)
{
	m_Mode = p_mode;
	if (!p_mode) {
		ClearBackGround();
		m_FadeMode = 0;
	}
}

// FUNCTION: LEGORACERS2 0x426bd0
void cSecondaryBackGroundManager::ClearBackGround()
{
	for (int i = 0; i < 8; i++) {
		if (m_pOverlays[i]) {
			m_pOverlays[i]->SetVisibility(0);
		}
	}
	m_CurrBackGroundIndex = -1;
}

// FUNCTION: LEGORACERS2 0x426c00
int cSecondaryBackGroundManager::GetNextMenuBackGround()
{
	eMenuType state = gTheGameManager.pMenuManager->NextMenuType;
	if (gpRaceData->GameType != tGameTypeSplitScreen || state == tMenuMainMenu) {
		if (gpRaceData->AdventureMode != 0) {
			return 1;
		}
	} else {
		return 1;
	}
	switch (state) {
	case tMenuControlAnimationScripting:
		return 0;
	case tMenuOnePlayer:
		return 0;
	case tMenuPlusTour: // PLUS
		return gpRaceData->GameType == tGameTypeSplitScreen ? 1 : 0;
	case tMenuMultiPlayer:
		return 1;
	case tMenuBuilder:
		return 2;
	case tMenuChooseP1OrP2:
		return 2;
	case tMenuGameOptions:
		return 3;
	case tMenuLoadSave:
	case tMenuPlusSlots: // PLUS
	case tMenuPlusSlotTo:
		return 3;
	case tMenuBootLoadGame:
		return 3;
	case tMenuBootCheckSpace:
		return 3;
	case tMenuLoadSaveYesNo:
		return 3;
	case tMenuChooseMCSlot:
		return 3;
	case tMenuSound:
		return 3;
	case tMenuSFXAdjust:
		return 3;
	case tMenuMusicAdjust:
		return 3;
	case tMenuSoundQuality:
		return 3;
	case tMenuGraphics:
		return 3;
	case tMenuLanguage:
		return 3;
	case tMenuCatchUp:
		return 3;
	case tMenuControls:
		return 3;
	case tMenuConfigure:
		return 3;
	case tMenuChooseButtons:
		return 3;
	case tMenuButtonSymbols: // PLUS
	case tMenuPlusGraphics:
	case tMenuPlusCheats:
	case tMenuPlusSwitches:
	case tMenuPlusUnlock:
	case tMenuVibration:
		return 3;
	case tMenuSplitScreen:
		return 1;
	case tMenuNetwork:
		return 1;
	case tMenuHost:
		return 1;
	case tMenuChooseSession:
		return 1;
	case tMenuLobby:
		return 1;
	case tMenuAdventure:
		return 0;
	case tMenuLeague:
		return 0;
	case tMenuChooseWorld:
	case tMenuChooseTrack:
	case tMenuChooseNumberOfLaps:
	case tMenuChooseBonusGame:
	case tMenuEnterName:
	case tMenuChooseRacer:
	case tMenuChooseCar:
	case tMenuConfirm:
		switch (gpRaceData->RaceType) {
		case tRaceTypeArcade:
		case tRaceTypeLeague:
			return 0;
		case tRaceTypeTimeAttack:
		case tRaceTypeInvalid:
			return 2;
		case tRaceTypeBonusGame:
		case tRaceTypeBattle:
			return 3;
		}
		return -1;
	}
	return -1;
}
