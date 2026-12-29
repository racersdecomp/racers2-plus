#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "gfx/Vr.h" // PLUS
#include "Engine/Core/Net Play.h"
#include "port/input.h"
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Core/maths.h"

#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Game Control/Pause Mode.h"
#include "Game Code/Network/Network Control.h"
#include "Game Code/Game Control/Battle Control.h"

#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Objects/cReverbArea.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Collision/scPartitionerList.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Effects/Secondary Effects Manager.h"
#include "Game Code/Effects/Screen Fades.h"
#include "port/touch.h" // PORT

// The unit starts with maths.h's TWOPI initialiser, followed by compiler-generated initialisers of
// derived constants (not reproduced).

// FUNCTION: LEGORACERS2 0x40b4e0
int cPauseDetector::UpdateObject(float p_dt)
{
	if (gpRaceData->GameType == tGameTypeNetwork || (gpNetplay && gpNetplay->Active())) { // PLUS
		return 0;
	}

	if (gPauseMode.m_Paused != 0) {
		return 0;
	}

	if (gPauseMode.IsPauseTimeBlockOn() != 0) {
		return 0;
	}

	int pause = 0;
	int result = 0;
	switch (gTheGameManager.GetGameState()) {
	case tGSRace:
		if (gTheGameManager.pRaceManager->m_IsReplay == 0 && gTheGameManager.pRaceManager->m_State >= tRaceManagerStateCountdown && gTheGameManager.pRaceManager->m_State <= tRaceManagerStateRacing &&
			gpRaceData->RaceType != tRaceTypeDemo) {
			pause = 1;
		}
		break;
	case tGSBattle:
		if (gTheGameManager.pBattleManager->m_State == tBattleStatePlaying) {
			pause = 1;
		}
		break;
	case tGSBonus:
		if (gTheGameManager.pBonusGameManager->m_State == tBonusStateActive) {
			pause = 1;
		}
		break;
	case tGSFoyer:
		if (gTheGameManager.pFoyerManager->m_State == tFoyerStateIdle && gTheGameManager.pSecondaryManager->SecState != tSSMenu) {
			pause = 1;
		}
		break;
	}
	if (cEventList::m_bAnyScriptActive != 0) {
		pause = 0;
	}

	if (gTheGameManager.pSecondaryEffectsManager->m_pScreenFades->m_State != 0) {
		pause = 0;
	}

	if (gTheGameManager.pSecondaryManager->SecState == tSSSleep && pause) {
		int found = 0;
		cLegoRacer* player = 0;
		pause = 0;
		int i;
		for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
			cLegoRacer* candidate = gpRaceData->m_pRacer[i];
			if (candidate != 0 && candidate->m_ControlType == 1) {
				if ((candidate->GetEdgeControlData(0)->EdgeButtons & 0x200) != 0) {
					found = 1;
					player = candidate;
					break;
				}
			}
		}

		cLegoRacer* local = (cLegoRacer*) gTheGameManager.pSecondaryManager;
		int interrupted = Input::Interrupted(); // PLUS
		int touched = Touch::Pause(); // PORT
		if (gTheGameManager.pSecondaryManager->pControls->KeyboardPauseButtonPressed() != 0 || interrupted || touched) {
			player = local;
		}
		else if (!found) {
			goto done;
		}

		gPauseMode.PauseGame((cObject*) player);
		result = 1;
	}
done:
	return result;
}

// FUNCTION: LEGORACERS2 0x40b670
void cLegoPauseController::Initialise()
{
	cPauseModeController::Initialise();
}

// FUNCTION: LEGORACERS2 0x40b680
void cLegoPauseController::ShutDown()
{
	if (m_pSprite != 0) {
		m_pSprite->Free();
		m_pSprite = 0;
	}
	cPauseModeController::ShutDown();
}

// The secondary manager is in one of the load / save states.
static inline int IsLoadSaveState(cSecondaryManager* p_mgr)
{
	return p_mgr->SecState == tSSLoad || p_mgr->SecState == tSSSave;
}

// FUNCTION: LEGORACERS2 0x40b6a0
void cLegoPauseController::UpdatePauseMode(float p_dt)
{
	cPauseModeController::UpdatePauseMode(p_dt);
	if (gTheGameManager.pNetControl->m_Mode != eNetControlModeNone) {
		gTheGameManager.pNetControl->UpdateObject(p_dt);
		return;
	}

	if (IsLoadSaveState(gTheGameManager.pSecondaryManager)) {
		gTheGameManager.pSecondaryManager->UpdateLoadSave(p_dt);
	}
	else {
		gTheGameManager.pSecondaryManager->UpdateMenu(0, p_dt);
	}
}

// FUNCTION: LEGORACERS2 0x40b6f0
void cLegoPauseController::BeginPauseMode(cObject* p_a)
{
	cPauseModeController::BeginPauseMode(p_a);
	m_unused0x14 = 0;
	m_unused0x10 = 0;
	m_unused0x0c = 0;
	m_unused0x08 = 0;
	gTheGameManager.pSecondaryManager->StartMenu(gTheGameManager.GetGameState() == tGSFoyer ? tMenuFoyerPause : tMenuRacePause);
	if (m_pSprite == 0) {
		sOverlayProps desc;
		desc.Positions[0] = sPoint(0.0f, 0.0f);
		desc.Positions[1] = sPoint(1.0f, 1.0f);
		desc.Texture.Page = -1;
		desc.Texture.Uv[0].Set(0.0f, 1.0f);
		desc.Texture.Uv[1].Set(1.0f, 0.0f);
		desc.Colour = cBGRA(0xff, 0xff, 0xff, 0x80);
		desc.Transparency = tSubtractiveAlpha;
		m_pSprite = gOverlayManager.GetOverlay(desc);
		if (Vr::Wanted()) {
			const Vr::sPlacing whole = {-1.0f, 0, {0, 0}, {0, 0}, 1.0f}; // PLUS: the world dims all round
			Vr::Place(&m_pSprite->Desc, whole);
		}
		m_pSprite->SetLayer(0);
	}
	gTheGameManager.pReverbAreaManager->EnterPauseMode();
	gpControlInterface->m_MirrorSteering = 0;
}

// cTextureRect's constructor (Overlay.h) has its out-of-line COMDAT copy here, 0x40b840.

// FUNCTION: LEGORACERS2 0x40b850
void cLegoPauseController::EndPauseMode()
{
	Vr::Forget(); // PLUS
	gTheGameManager.pReverbAreaManager->ExitPauseMode();
	if (m_pSprite != 0) {
		m_pSprite->Free();
		m_pSprite = 0;
	}
	gPauseMode.SetTimeBlock(0.3f);
	unsigned int bit = Tour::Mirrored(); // PLUS
	cRenderer::Instance()->SetMirrored(bit);
	gpControlInterface->m_MirrorSteering = bit;
	cPauseModeController::EndPauseMode(); // 0x5075d0, folded with scListPtr::Init
}
