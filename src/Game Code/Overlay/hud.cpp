#include "Game Code/Game Control/Tour Control.h" // PLUS
#include "port/orbit.h" // PLUS
#include "Engine/Render/Sub Frame.h" // PLUS
#include "gfx/Vr.h" // PLUS
#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Plus Settings.h" // PLUS
#include "Game Code/Overlay/hud.h"
#include "Engine/Render/Screen Shape.h"
#include "Game Code/Overlay/Font.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "Game Code/Game Control/Battle Control.h"

#include "Engine/Render/Camera.h"
#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Foyer/Hotspots.h"
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Game Code/Network/Network Helper.h"
#include "Game Code/Network/Network Control.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Overlay/HUD Widget.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Game Control/Game View.h"
#include "Engine/Objects/LapTimer.h"
#include "Game Code/Front End/Mouse Control.h"
#include "Game Code/Weapons/Weapons Manager.h"
#include "Game Code/Game Control/Race Start.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Random.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Core/Description Init.h"

#include <math.h>
#include <stdio.h>
#include "Game Code/Weapons/Lego Weapons.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Overlay/Overlay Textures.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Plus Plane.h" // PLUS
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Core/Vec2.h"
#include "Game Code/AI/Berg AI.h"

// match-only GUARD-PAD (rules D35, D37): 30 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16, s_pad17, s_pad18, s_pad19,
		s_pad20, s_pad21, s_pad22, s_pad23, s_pad24, s_pad25, s_pad26, s_pad27, s_pad28, s_pad29;
};


// 0x42dd50 / 0x42dd60: TWOPI initialiser from maths.h. The other compiler-generated initialiser
// thunks of this unit (0x42dd70 ... 0x42df70, each a 5-byte jmp followed by the initialiser) build
// the globals below in the order they are declared.

// GLOBAL: LEGORACERS2 0x56bb78
const Vector CPArrowCamOffsetSingle(0.0f, 11.0f, 20.0f);

// GLOBAL: LEGORACERS2 0x56bbd0
const Vector CPArrowCamOffsetVertical(0.0f, 15.0f, 20.0f);

// GLOBAL: LEGORACERS2 0x56bbe0
const Vector CPArrowCamOffsetHorizontal(0.0f, 5.0f, 20.0f);

// GLOBAL: LEGORACERS2 0x56bd18
const Vector CPArrowCPOffset(0.0f, 7.0f, -3.0f);

// GLOBAL: LEGORACERS2 0x56bbc0
const Vector CPArrowCPOffset2(0.0f, 8.0f, 0.0f);

// GLOBAL: LEGORACERS2 0x530744
const float g_arrowSpeed = 80.0f; // checkpoint arrow flight speed. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530748
const float g_arrowBobRate = 10.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53074c
const float g_arrowBobSizeAtCar = 0.5f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530750
const float g_arrowBobSizeAtTarget = 0.2f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530754
const float g_rageGaugeRate = 1.0f; // rage gauge change per second. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530758
const float g_timerPeriod = 1.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53075c
const float g_newRecordTime = 3.83f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530760
const float g_weaponCycleStartDelay = 0.1f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530764
const float g_weaponCycleMaxDelay = 0.3f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530768
const float g_weaponCycleAlpha = 0.7f; // weapon icon alpha while cycling. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53076c
const float g_weaponPulseTime = 0.3f; // shortest weapon count down / pulse time. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530770
const float g_weaponPulseAlpha = 0.7f; // weapon icon alpha while pulsing. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530774
const float g_weaponPulseScale = 1.1f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530778
const float g_stealIconMinDistance = 10.0f; // nearest distance used to scale a steal icon. UNSURE-NAME
// GLOBAL: LEGORACERS2 0x53077c
const float g_stealIconMaxDistance = 200.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530780
const float g_stealIconScale = 2.0f; // UNSURE-NAME
// GLOBAL: LEGORACERS2 0x530784
const float g_stealIconYOffset = 0.1f; // UNSURE-NAME

// UNSURE-NAME
// GLOBAL: LEGORACERS2 0x56bc70
float g_arrowTimerRate = 1.0f / g_arrowSpeed;

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x56bc78
float g_timerRate = 1.0f / g_timerPeriod;

// UNSURE-NAME: values of cHUD::m_arrowMode (int in the PS2 layout): where the 3D arrow is or is flying to.
enum eHUDArrowMode {
	tHUDArrowAtCar = 0,
	tHUDArrowToTarget = 1,
	tHUDArrowAtTarget = 2,
	tHUDArrowToCar = 3
};

// UNSURE-NAME: values of cHUD::m_weaponMode (int in the PS2 layout): the state of the weapon display.
enum eHUDWeaponMode {
	tHUDWeaponIdle = -1,
	tHUDWeaponCycling = 0,
	tHUDWeaponSelected = 1,
	tHUDWeaponCountDown = 2,
	tHUDWeaponFlash = 3
};

// UNSURE-NAME: what the racer's weapon is doing, as the weapon display sees it.
enum eHUDWeaponStatus {
	tHUDWeaponStatusNone = -1,
	tHUDWeaponStatusSelecting = 0,
	tHUDWeaponStatusReady = 1,
	tHUDWeaponStatusFired = 2
};

// FUNCTION: LEGORACERS2 0x42dfa0
cHUD::cHUD(sInitHUD* p_desc)
	: cObject(tGeneral, p_desc, 0), HudState(HUDStateInactive), Timer(0), m_manager(p_desc->m_pOwner),
	  pRacer(0), pCPObjectInfo(0), pCamera(0), pCPArrow(0), ArrowTimer(0), ArrowMode(tHUDArrowAtCar), ArrowCPIndex(0),
	  RageValue(0), WeaponTimer(0), WeaponCountDownTimer(0), WeaponTimerCount(0), m_pSFXPowerSpin(0), WeaponMode(tHUDWeaponIdle)
{
	int i;
	for (i = 0; i < 0x11; i++) {
		pStrings[i] = 0;
	}
	for (i = 0; i < 0x3b; i++) {
		pOverlays[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x42e040
// cHUD::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x42e060
cHUD::~cHUD()
{
}


// GLOBAL: LEGORACERS2 0x53fc4c
const char* BonusMapTexture = "Game Data\\HUD\\Bonus Games\\map.tga";

// The description of the HUD's 3D arrow, built from temporaries (Description Init.h sInitGeneralMobile).
// The placement temporary is an sPlacementDesc (PS2 sInitAtomPhysics): its int SurfaceIndex is why the last
// field is stored from the cached zero register, not as an immediate.


// SIZE 0x38


// FUNCTION: LEGORACERS2 0x42e070
void cHUD::InitialiseObject()
{
	cObject::InitialiseObject();
	eHUDMode owner = m_manager->HUDMode;
	if (owner == HUDModeRace || owner == HUDModeNeitherRaceNorBonusGame) {
		char name[0x20]; // orig: the String24 temporary sits 0x20 above this buffer
		sprintf(name, "%s CPArrow", Name.Name);
		// the model file name is an implicit conversion (C7: built first, lives to the end of the declaration);
		// the two names are explicit temporaries, left to right inside the nested header
		sInitGeneralMobile desc(
			sInitCObject(cObjectControl(1, 1, 1, 0, 0, 0, 0, 0, 0, 0), &String24(name), &String24("")),
			sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.0f, 0.0f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
			"game data\\HUD\\3D arrow\\3d arrow.md2", 0, 0, 0);
		desc.State.SetAIData(tAIDataIgnored); // PS2: AIData = 1, a bitfield store into the built head
		pCPArrow = new cGreenHudArrowThing(9, &desc);
		pCPArrow->InitialiseObject();
		cObjectControl& flags = pCPArrow->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetNoAutoDelete(1);
	}

	sTextStringProps textDesc;
	textDesc.m_font = gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal];
	textDesc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
	int i;
	for (i = 0; i < 0x11; i++) {
		pStrings[i] = gOverlayManager.GetTextString(textDesc, -1);
	}

	cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
	sOverlayProps desc;
	desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(0);
	desc.Positions[1] += *m_manager->GetHUDPosition(1);
	desc.Texture = *table->GetTextureRect(1);
	desc.Transparency = tAdditiveAlphaOptimised;
	desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
	desc.Angle = 0;
	desc.OverlayFlags = 0;
	pOverlays[0] = gOverlayManager.GetOverlay(desc);
	pOverlays[0]->SetVisibility(0);
	pOverlays[0]->SetLayer(2);

	desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(2);
	desc.Positions[1] += *m_manager->GetHUDPosition(3);
	desc.Texture = *table->GetTextureRect(3);
	desc.Transparency = tAdditiveAlphaOptimised;
	desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
	desc.Angle = 0;
	desc.OverlayFlags = 0;
	pOverlays[1] = gOverlayManager.GetOverlay(desc);
	pOverlays[1]->SetVisibility(0);
	pOverlays[1]->SetLayer(2);

	desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(4);
	desc.Positions[1] += *m_manager->GetHUDPosition(5);
	desc.Texture = *table->GetTextureRect(5);
	desc.Transparency = tAdditiveAlphaOptimised;
	desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
	desc.Angle = 0;
	desc.OverlayFlags = 0;
	pOverlays[2] = gOverlayManager.GetOverlay(desc);
	pOverlays[2]->SetVisibility(0);
	pOverlays[2]->SetLayer(2);

	// Six speedometer digits.
	sPoint size = *m_manager->GetHUDPosition(7);
	size.m_X *= 0.2f;
	desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(6);
	sPoint& max = desc.Positions[1]; // UNSURE-REF: reference local reproduces original order; author intent unverified
	max.m_X += size.m_X;
	max.m_Y += size.m_Y;
	desc.Texture = *table->GetTextureRect(21);
	desc.Transparency = tAdditiveAlphaOptimised;
	desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
	desc.Angle = 0;
	desc.OverlayFlags = 0;
	for (i = 0; i < 6; i++) {
		pOverlays[3 + i] = gOverlayManager.GetOverlay(desc);
		pOverlays[3 + i]->SetVisibility(0);
		pOverlays[3 + i]->SetLayer(2);
		desc.Positions[0].m_X += size.m_X;
		desc.Positions[1].m_X += size.m_X;
	}
	CurrentSpeed = 0.0f;
	SchmittTimer = 1.0f;

	// Three digits (m_sprites[10 - 12]).
	// A second size variable (not `size` reused): its later symbol id gives the original's operand order in the
	// x sums below (orig loads size.x first here, rect.x first in the six-digit loop; X16).
	sPoint size3 = *m_manager->GetHUDPosition(0x13);
	size3.m_X *= (1.0f / 3.0f);
	desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(0x12);
	desc.Positions[1].m_X += size3.m_X;
	desc.Positions[1].m_Y += size3.m_Y;
	desc.Texture = *table->GetTextureRect(30);
	for (i = 0; i < 3; i++) {
		pOverlays[10 + i] = gOverlayManager.GetOverlay(desc);
		pOverlays[10 + i]->SetVisibility(0);
		pOverlays[10 + i]->SetLayer(1);
		desc.Positions[0].m_X += size3.m_X;
		desc.Positions[1].m_X += size3.m_X;
	}

	if (gpRaceData->AdventureMode) {
		desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(8);
		desc.Positions[1] += *m_manager->GetHUDPosition(9);
		desc.Texture = *table->GetTextureRect(6);
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
		desc.Angle = 0;
		desc.OverlayFlags = 0;
		pOverlays[9] = gOverlayManager.GetOverlay(desc);
		pOverlays[9]->SetVisibility(0);
		pOverlays[9]->SetLayer(2);
	}

	if (m_manager->HUDMode == HUDModeRace) {
		int position = gpRaceData->RaceType != tRaceTypeBattle ? 0x14 : 0x3b;
		desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(position);
		desc.Positions[1] += *m_manager->GetHUDPosition(0x15);
		desc.Texture = *table->GetTextureRect(31);
		pOverlays[13] = gOverlayManager.GetOverlay(desc);
		pOverlays[13]->SetVisibility(0);
		pOverlays[13]->SetLayer(1);

		desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(0xc);
		desc.Positions[1] += *m_manager->GetHUDPosition(0xd);
		desc.Texture = *table->GetTextureRect(7);
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
		desc.Angle = 0;
		desc.OverlayFlags = tOverlayFlagCentred;
		pOverlays[14] = gOverlayManager.GetOverlay(desc);
		pOverlays[14]->SetVisibility(0);
		pOverlays[14]->SetLayer(2);
		pOverlays[15] = gOverlayManager.GetOverlay(desc);
		pOverlays[15]->SetVisibility(0);
		pOverlays[15]->SetLayer(2);

		desc.Positions[1] = desc.Positions[0] = sPoint(0.0f, 0.0f);
		desc.Positions[1] += *m_manager->GetHUDPosition(0x11);
		desc.Texture = *table->GetTextureRect(27);
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.OverlayFlags = tOverlayFlagCentred;
		pOverlays[16] = gOverlayManager.GetOverlay(desc);
		pOverlays[16]->SetVisibility(0);
		pOverlays[16]->SetLayer(2);

		if (gpRaceData->RaceType != tRaceTypeBattle) {
			desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(0xe);
			desc.Positions[1] += *m_manager->GetHUDPosition(0xf);
		}
		else {
			desc.Positions[1] = desc.Positions[0] = *m_manager->GetHUDPosition(0x41);
			desc.Positions[1] += *m_manager->GetHUDPosition(0x42);
		}
		desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
		desc.Texture = *table->GetTextureRect(28);
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.Angle = 0;
		desc.OverlayFlags = tOverlayFlagCentred;
		pOverlays[17] = gOverlayManager.GetOverlay(desc);
		pOverlays[17]->SetVisibility(0);
		pOverlays[17]->SetLayer(2);

		desc.Positions[1] = desc.Positions[0] = sPoint(0.0f, 0.0f);
		desc.Positions[1] += *m_manager->GetHUDPosition(0x10);
		desc.Texture = *table->GetTextureRect(29);
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.Colour = cBGRA(0xff, 0xff, 0xff, 0);
		desc.Angle = 0;
		desc.OverlayFlags = tOverlayFlagCentred;
		for (i = 0; i < 8; i++) {
			pOverlays[18 + i] = gOverlayManager.GetOverlay(desc);
			pOverlays[18 + i]->SetVisibility(0);
			pOverlays[18 + i]->SetLayer(3);
		}
		desc.Transparency = tAdditiveAlphaOptimised;
		desc.OverlayFlags = tOverlayFlagCentred;
		for (i = 0; i < 8; i++) {
			pOverlays[26 + i] = gOverlayManager.GetOverlay(desc);
			pOverlays[26 + i]->SetVisibility(0);
			pOverlays[26 + i]->SetLayer(2);
		}
	}

	if (m_manager->HUDMode == HUDModeBonusGame) {
		sOverlayProps map;
		sBonusGameHUDItems bonus;
		map.Positions[1] = map.Positions[0] = *m_manager->GetHUDPosition(0x41);
		map.Positions[1] += *m_manager->GetHUDPosition(0x42);
		map.OverlayFlags = 0;
		map.Texture.Uv[0].U = 0.0f;
		map.Texture.Uv[0].V = 1.0f;
		map.Texture.Uv[1].U = 1.0f;
		map.Texture.Uv[1].V = 0.0f;
		int texture = gpRenderer->LoadTexture(BonusMapTexture, tMapTypeBase, -1, 1, 1);
		map.Texture.Page = texture;
		map.Transparency = tAdditiveAlphaOptimised;
		map.Colour = cBGRA(0xff, 0xff, 0xff, 0);
		bonus.m_pMapOverlay = pOverlays[34] = gOverlayManager.GetOverlay(map);
		pOverlays[34]->SetVisibility(0);
		map.Transparency = tNotTransparent;
		map.Colour = 0xffffffff;
		for (i = 0; i < 0x18; i++) {
			pOverlays[35 + i] = gOverlayManager.GetOverlay(map);
			pOverlays[35 + i]->SetLayer(2);
			pOverlays[35 + i]->SetVisibility(0);
		}
		pOverlays[57]->SetLayer(3);
		bonus.m_ppCarriedOverlays = &pOverlays[36];
		bonus.m_ppPickupOverlays = &pOverlays[41];
		bonus.m_pPlayerOverlay = pOverlays[57];
		bonus.m_pTargetOverlay = pOverlays[58];
		bonus.m_pScoreOverlay = pOverlays[35];
		bonus.m_pScoreString = pStrings[6];
		bonus.m_MapTexture = texture;
		gTheGameManager.pBonusGameManager->SetUpHUD(bonus);
	}

	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	String24 sample("Power spin");

	// static local at 0x56bc98 (not a reccmp GLOBAL: D8)
	// ?SFXFileSpin@?1??InitialiseObject@cHUD@@QAEXXZ@4VsFileName@@A
	static sFileName SFXFileSpin("Game Data\\sounds\\front end\\Powrspin.vag");

	// static local at 0x56bd38 (not a reccmp GLOBAL: D8)
	// ?SFXSpin@?1??InitialiseObject@cHUD@@QAEXXZ@4VsSoundDesc@@A
	// Built with m_Positional = 0, like the start-light sounds (0x40f7e0).
	static sInitSoundEffect SFXSpin(sample, SFXFileSpin, Name, 0);

	sound->SfxAddSound(&SFXSpin, this, 0);
	m_pSFXPowerSpin = sound->SfxGetSound(this, &sample);
}

// 0x42f3a0: scalar deleting destructor of cGeneralMobileFadable (the inline destructor is part of it).

// FUNCTION: LEGORACERS2 0x42f3f0
void cHUD::ShutDownObject()
{
	Vr::Forget(); // PLUS
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	if (m_pSFXPowerSpin) {
		sound->SfxRemoveSound(m_pSFXPowerSpin);
		m_pSFXPowerSpin = 0;
	}
	cOverlay** sprite = &pOverlays[0x3a];
	int i = 0x3b;
	do {
		if (*sprite) {
			(*sprite)->Free();
			*sprite = 0;
		}
		sprite--;
		i--;
	} while (i != 0);
	cTextString** text = &pStrings[0x10];
	i = 0x11;
	do {
		(*text)->Free();
		*text = 0;
		text--;
		i--;
	} while (i != 0);
	if (pCPArrow) {
		pCPArrow->ShutDownObject();
		if (pCPArrow) {
			delete pCPArrow;
		}
	}
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x42f490
void cHUD::StartHUD(cLegoRacer* p_car)
{
	cCheckPointSupervisor* table;
	float height;
	if (m_manager->HUDMode == HUDModeRace && gTheGameManager.GetGameState() == tGSRace) {
		table = gTheGameManager.pRaceManager->m_pCheckPointSupervisor;
		if (!table) {
			return;
		}
		cGeneralMobile* racer = p_car->GetCurrentMobile();
		pCPObjectInfo = table->FindRacer(racer);
	}
	pRacer = p_car;
	pCamera = p_car->m_pCamera;
	SetOverlayCameraType(pCamera->ViewOverlaysType);
	if (pCPArrow) {
		SetArrowCamera(pCPArrow, 0, pCamera);
	}
	CurrentSpeed = 0.0f;
	SchmittTimer = 1.0f;
	m_ScreenProjectionScaleX = 0.5f / tanf(pCamera->HorizFOV * 0.5f);
	m_ScreenProjectionScaleY = 0.5f / tanf(pCamera->VertFOV * 0.5f);
	HudState = HUDStateOff;
	Timer = 0;
	height = pRacer->m_Rage;
	RageValue = height;
	ArrowTimer = 0;
	ArrowMode = tHUDArrowAtCar;
	if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
		sBestTime* record = gpGameData->m_BestTimes.GetBestLapTime(gpRaceData->WorldID, gpRaceData->TrackID, cBestTimes::Apart()); // PLUS: Apart
		RecordTime = record->Time;
		NewRecordTimer = -1.0f;
	}
	WeaponMode = tHUDWeaponIdle;
	GetControl().SetUpdateSleep(0);
}

// FUNCTION: LEGORACERS2 0x42f600
void cHUD::EndHUD()
{
	ClearHUD();
	HudState = HUDStateInactive;
}

// PLUS: widescreen. Which edge of the screen a 2D element moves out to: the one it is near on the 4:3 screen, for
// the race HUD's elements (0 for all others). What is placed from the 3D picture (the target, the steal icons) stays, and
// the dots go with their map. p_rise: the same for the top and bottom edges (the UI offset).
int HudSide(const void* p_element, float p_x, float p_y, int& p_rise)
{
	p_rise = 0;
	cHUDManager* manager = gTheGameManager.pHUDManager;
	if (!manager) {
		return 0;
	}
	for (int i = 0; i < manager->NumHUDs; i++) {
		cHUD* hud = manager->pHUDs[i];
		if (!hud || hud->HudState == HUDStateInactive || hud->HudState == HUDStateFinished
			|| hud->HudState == HUDStateWaitForPress) { // the results stay together, in the 4:3 part
			continue;
		}
		int element = -1;
		for (int j = 0; j < 0x3b; j++) {
			if (hud->pOverlays[j] == p_element) {
				element = j;
			}
		}
		if (element < 0) {
			int string = 0;
			for (int k = 0; k < 0x11; k++) {
				string |= hud->pStrings[k] == p_element;
			}
			if (!string) {
				continue;
			}
		}
		else if (element == 16 || (element >= 26 && element < 34 && manager->HUDMode == HUDModeRace)) {
			return 0;
		}
		else {
			cOverlay* map = 0;
			if (manager->HUDMode == HUDModeBonusGame) {
				if (element >= 41) { // the map's dots; the score and carried items (35-40) go by their own place
					map = hud->pOverlays[34];
				}
			}
			else if (element >= 18 && element < 26) {
				map = hud->pOverlays[17];
			}
			if (map) {
				p_x = (map->Desc.Positions[0].m_X + map->Desc.Positions[1].m_X) * 0.5f;
				p_y = (map->Desc.Positions[0].m_Y + map->Desc.Positions[1].m_Y) * 0.5f;
			}
		}
		p_rise = p_y < 0.4f ? -1 : p_y > 0.6f ? 1 : 0;
		return p_x < 0.4f ? -1 : p_x > 0.6f ? 1 : 0;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x42f620
void cHUD::SetUpHUD()
{
	// PS2 hud.cpp TextBuffer$2580: an unused text buffer (dead on PS2; 0x80 bytes of the original's hud .bss between
	// CPArrowCamOffsetHorizontal and MF_FromBuilderAnimBlend). UNSURE-SCOPE UNSURE-SIZE: only the total is known.
	static unsigned char TextBuffer[4][0x20];
	int i;
	float scale;
	switch (HudState) {
	case HUDStateFinished: {
		if (m_manager->HUDMode != HUDModeRace || gTheGameManager.GetGameState() != tGSRace || gTheGameManager.pRaceManager->m_IsReplay != 0) {
			return;
		}
		cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal];
		int place = pCPObjectInfo->GetRacePosition();
		int placeText = place + 0x2b;
		int message;
		if (place > 3 || place == gpRaceData->NumberOfRacers) {
			message = 0x24;
		}
		else if (place == 1) {
			message = 0x21;
		}
		else if (place == 2) {
			message = 0x22;
		}
		else if (place == 3) {
			message = 0x23;
		}
		else {
			message = -1;
		}
		if (message != -1) {
			pStrings[0]->SetFont(*font);
			pStrings[0]->SetText(message, 1, 0);
			pStrings[0]->SetScale(m_manager->GetHUDPosition(0x32)->m_X);
			pStrings[0]->SetPosition(*m_manager->GetHUDPosition(0x31), -1);
			pStrings[0]->SetLayer(4);
		}
		if (placeText != -1) {
			pStrings[1]->SetFont(*font);
			pStrings[1]->SetText(placeText, 1, 0);
			pStrings[1]->SetPosition(*m_manager->GetHUDPosition(0x33), -1);
			pStrings[1]->SetLayer(4);
		}
		if (gpRaceData->GameType != tGameTypeNetwork) {
			pStrings[3]->SetFont(*font);
			pStrings[3]->SetText(0x25, 1, 0);
			pStrings[3]->SetPosition(*m_manager->GetHUDPosition(0x34), -1);
			pStrings[3]->SetLayer(4);
			pStrings[4]->SetFont(*font);
			pStrings[4]->SetText(0x26, 1, 0);
			pStrings[4]->SetPosition(*m_manager->GetHUDPosition(0x36), -1);
			pStrings[4]->SetLayer(4);
			scale = 0.8f;
			if (gpRaceData->GameType != tGameTypeSplitScreen || NetLocalRacer() >= 0) { // PLUS
				scale = 1.0f;
			}
			cLapTimer* stats = pCPObjectInfo->pTimer;
			cTimerText time(stats->RaceTime.Frac + stats->RaceTime.Sec, 0x3a);
			pStrings[5]->SetFont(*font);
			pStrings[5]->SetScale(scale);
			pStrings[5]->SetText((unsigned char*) time.m_Text, 0xd, 0);
			pStrings[5]->SetPosition(*m_manager->GetHUDPosition(0x35), -1);
			pStrings[5]->SetLayer(4);
			float* lapTimes = stats->pLapTimes;
			int laps = stats->NumLapTimes;
			if (laps > 9) {
				laps = 9;
			}
			sPoint pos = *m_manager->GetHUDPosition(0x37);
			float step = 0.055f;
			if (gpRaceData->GameType != tGameTypeSplitScreen || NetLocalRacer() >= 0) { // PLUS
				step = 0.04f;
			}
			for (i = 0; i < laps; i++) {
				float lap = lapTimes[i];
				cTextString* text = pStrings[6 + i];
				time.ConvertTimeToText(lap);
				text->SetFont(*font);
				text->SetScale(scale);
				text->SetText((unsigned char*) time.m_Text, 0xd, 0);
				text->SetPosition(pos, -1);
				text->SetLayer(4);
				pos.m_Y += step;
			}
		}
		else {
			UpdateNetworkRaceResultsText();
		}
		break;
	}
	case HUDStateFadeUp: {
			cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal];
			pStrings[0]->SetFont(*font);
			pStrings[0]->SetLayer(4);
			pStrings[0]->SetText(0x20, 0, 0);
			pStrings[0]->SetPosition(*m_manager->GetHUDPosition(0x27), -1);
			pStrings[0]->SetScale(m_manager->GetHUDPosition(0x28)->m_X);
			UpdateSpeedo();
			scale = m_manager->GetHUDPosition(0x2c)->m_X;
			pStrings[1]->SetScale(scale);
			pStrings[2]->SetScale(scale);
			pStrings[3]->SetScale(scale);
			SetUpCarUpgrades();
			if (m_manager->HUDMode != HUDModeBonusGame && gpRaceData->RaceType != tRaceTypeTimeAttack) {
				for (i = 0; i < 5; i++) {
					pOverlays[3 + i]->SetVisibility(1);
				}
				UpdateRageGauge(0);
			}
			if (gpRaceData->AdventureMode) {
				pOverlays[9]->SetVisibility(1);
				pStrings[16]->SetFont(*font);
				pStrings[16]->SetLayer(4);
				sPoint pos = *m_manager->GetHUDPosition(8);
				pos += *m_manager->GetHUDPosition(0x2d);
				pStrings[16]->SetPosition(pos, -1);
				pStrings[16]->SetScale(m_manager->GetHUDPosition(0x2e)->m_X);
				UpdateGoldenBrick();
			}
			if (m_manager->HUDMode == HUDModeRace && gTheGameManager.GetGameState() == tGSRace) {
				pStrings[4]->SetFont(*font);
				pStrings[5]->SetFont(*font);
				pStrings[6]->SetFont(*font);
				pStrings[7]->SetFont(*font);
				pStrings[8]->SetFont(*font);
				pStrings[9]->SetFont(*font);
				pStrings[4]->SetLayer(4);
				pStrings[5]->SetLayer(4);
				pStrings[6]->SetLayer(4);
				pStrings[7]->SetLayer(4);
				pStrings[8]->SetLayer(4);
				pStrings[9]->SetLayer(4);
				pStrings[4]->SetText(0x1d, 0, 0);
				pStrings[6]->SetText(0x1e, 0, 0);
				pStrings[8]->SetText(0x1f, 0, 0);
				pStrings[4]->SetPosition(*m_manager->GetHUDPosition(0x18), -1);
				pStrings[5]->SetPosition(*m_manager->GetHUDPosition(0x19), -1);
				pStrings[6]->SetPosition(*m_manager->GetHUDPosition(0x1a), -1);
				pStrings[7]->SetPosition(*m_manager->GetHUDPosition(0x1b), -1);
				pStrings[8]->SetPosition(*m_manager->GetHUDPosition(0x1c), -1);
				pStrings[9]->SetPosition(*m_manager->GetHUDPosition(0x1d), -1);
				scale = m_manager->GetHUDPosition(0x1e)->m_X;
				pStrings[4]->SetScale(scale);
				pStrings[5]->SetScale(scale);
				pStrings[6]->SetScale(scale);
				pStrings[7]->SetScale(scale);
				pStrings[8]->SetScale(scale);
				pStrings[9]->SetScale(scale);
				UpdateRaceTimes();
				SetRecordText();
				float placeScale = m_manager->GetHUDPosition(0x20)->m_X;
				cTextString* last = pStrings[6];
				float gap = placeScale * (font->SpaceWidth * font->XScale); // plain: the accessor adds an inline site the original lacks (99.08)
				sPoint pos = last->Desc.Position;
				float lastWidth = last->StringWidth;
				pos.m_X = (gap + gap) + (lastWidth + pos.m_X);
				pStrings[10]->SetFont(*font);
				pStrings[10]->SetLayer(4);
				pStrings[10]->SetPosition(pos, -1);
				pStrings[10]->SetScale(placeScale);
				UpdateLap();
				pStrings[11]->SetFont(*font);
				pStrings[11]->SetLayer(4);
				pStrings[11]->SetPosition(*m_manager->GetHUDPosition(0x21), -1);
				pStrings[11]->SetScale(m_manager->GetHUDPosition(0x22)->m_X);
				UpdateRacePosition();
				pOverlays[17]->SetPosition(*m_manager->GetHUDPosition(0xe));
				pOverlays[17]->SetSize(m_manager->MapSize);
				pOverlays[17]->SetVisibility(1);
				UpdateMap();
				for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
					pOverlays[18 + i]->SetAlpha(0);
				}
				if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
					return;
				}
				pOverlays[14]->SetVisibility(1);
				pOverlays[14]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(7));
				pOverlays[14]->SetAlpha(0xff);
				pOverlays[15]->SetVisibility(1);
				pOverlays[15]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(7));
				pOverlays[15]->SetAlpha(0);
				return;
			}
			if (gTheGameManager.GetGameState() == tGSBattle) {
				pOverlays[17]->SetPosition(*m_manager->GetHUDPosition(0x3a));
				pOverlays[17]->SetSize(m_manager->MapSize);
				pOverlays[17]->SetVisibility(1);
				UpdateMap();
				for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
					pOverlays[18 + i]->SetVisibility(1);
					pOverlays[18 + i]->SetAlpha(0);
				}
				pOverlays[14]->SetVisibility(1);
				pOverlays[14]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(7));
				pOverlays[14]->SetAlpha(0xff);
				pOverlays[15]->SetVisibility(1);
				pOverlays[15]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(7));
				pOverlays[15]->SetAlpha(0);
				pStrings[11]->SetFont(*font);
				pStrings[11]->SetLayer(4);
				pStrings[11]->SetPosition(*m_manager->GetHUDPosition(0x3c), -1);
				pStrings[11]->SetScale(m_manager->GetHUDPosition(0x22)->m_X);
				UpdateRacePosition();
				return;
			}
			if (gTheGameManager.GetGameState() == tGSBonus) {
				pStrings[4]->SetFont(*font);
				pStrings[5]->SetFont(*font);
				pStrings[4]->SetLayer(4);
				pStrings[5]->SetLayer(4);
				pStrings[4]->SetText(0x89, 0, 0);
				pStrings[4]->SetPosition(*m_manager->GetHUDPosition(0x3f), -1);
				pStrings[5]->SetPosition(*m_manager->GetHUDPosition(0x3d), -1);
				pStrings[4]->SetScale(m_manager->GetHUDPosition(0x40)->m_X);
				pStrings[5]->SetScale(m_manager->GetHUDPosition(0x3e)->m_X);
				UpdateBonusTimer();
			}
		break;
	}
	}
}

// FUNCTION: LEGORACERS2 0x430090
void cHUD::SetUpCarUpgrades()
{
	// PLUS: a tour's car has the three too, each with the level bought: the same pictures in the same place.
	const int tour = Tour::Active() ? Tour::Player(pRacer) : -1;
	if (gpRaceData->AdventureMode || tour >= 0) {
		cCarUpgradeAwards count = gTheGameManager.pStoryManager->m_Medals;
		cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal];
		pStrings[1]->SetFont(*font);
		pStrings[2]->SetFont(*font);
		pStrings[3]->SetFont(*font);
		pStrings[1]->SetLayer(4);
		pStrings[2]->SetLayer(4);
		pStrings[3]->SetLayer(4);
		int i;
		for (i = 0; i < 3; i++) {
			int index;
			int key;
			switch (i) {
			case 1:
				index = 2;
				key = 1;
				break;
			case 2:
				index = 3;
				key = 2;
				break;
			default:
				index = 1;
				key = 0;
				break;
			}
			char buffer[16];
			// by eCarUpgradeType: wheels, shield, engine
			static const int c_tourStats[3] = {tTourStatGrip, tTourStatShield, tTourStatPower};
			sprintf(buffer, "%d", tour >= 0 ? Tour::Cards(c_tourStats[key], tour) : count.GetNumCarBonuses((eCarUpgradeType) key));
			pStrings[index]->SetText((unsigned char*) buffer, 4, 0);
		}
		cHUDManager* m1 = m_manager;
		sPoint pos = *m1->HUDPositions.GetHUDPosition(0);
		cHUDManager* m2 = m_manager;
		pos += *m2->HUDPositions.GetHUDPosition(0x29);
		pStrings[1]->SetPosition(pos, -1);
		cHUDManager* m3 = m_manager;
		pos = *m3->HUDPositions.GetHUDPosition(2);
		cHUDManager* m4 = m_manager;
		pos += *m4->HUDPositions.GetHUDPosition(0x2a);
		pStrings[2]->SetPosition(pos, -1);
		cHUDManager* m5 = m_manager;
		pos = *m5->HUDPositions.GetHUDPosition(4);
		cHUDManager* m6 = m_manager;
		pos += *m6->HUDPositions.GetHUDPosition(0x2b);
		pStrings[3]->SetPosition(pos, -1);
		for (int j = 0; j < 3; j++) {
			int sprite;
			int rect;
			int key;
			switch (j) {
			case 1:
				sprite = 1;
				rect = 2;
				key = 1;
				break;
			case 2:
				sprite = 2;
				rect = 4;
				key = 2;
				break;
			default:
				rect = 0;
				sprite = 0;
				key = 0;
				break;
			}
			static const int c_tourStats[3] = {tTourStatGrip, tTourStatShield, tTourStatPower};
			if (tour >= 0 ? !Tour::Cards(c_tourStats[key], tour) : count.HasCarUpgrade((eCarUpgradeType) key) == 0) {
				rect++;
			}
			pOverlays[sprite]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(rect));
			pOverlays[sprite]->SetVisibility(1);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4302c0
void cHUD::SetOverlayCameraType(int p_value)
{
	int i;
	for (i = 0; i < 0x3b; i++) {
		if (pOverlays[i]) {
			pOverlays[i]->Desc.OverlayCamera = (eOverlayCamera) p_value;
		}
	}
	for (i = 0; i < 0x11; i++) {
		if (pStrings[i]) {
			pStrings[i]->Desc.OverlayCamera = (eOverlayCamera) p_value;
		}
	}
}


// FUNCTION: LEGORACERS2 0x430300
int cHUD::UpdateObject(float p_time)
{
	cLocalView view; // PLUS
	// PS2 hud.cpp TextBuffer$2977: an unused text buffer (dead on PS2; 52 bytes of the original's hud .bss after
	// CPArrowCamOffsetSingle). The owner is one of UpdateObject / SetUpHUD (same D10 window). UNSURE-SCOPE UNSURE-SIZE
	static char TextBuffer[50];
	int result = 0;
	int i;
	switch (HudState) {
	case HUDStateOff: {
		cRaceManager* race = gTheGameManager.pRaceManager;
		int show = 0;
		if (gTheGameManager.GetGameState() != tGSRace) {
			show = 1;
		}
		else if (race->m_State == tRaceManagerStateCountdown) {
			if (race->m_pStartOfRace->m_State > tStartOfRaceStateScript) {
				show = 1;
			}
		}
		else if (race->m_State == tRaceManagerStateRacing) {
			show = 1;
		}
		if (show) {
			Timer = 0;
			if (race != 0 && race->m_IsReplay != 0) {
				HudState = HUDStateReplay;
			}
			else {
				HudState = HUDStateFadeUp;
			}
			SetUpHUD();
		}
		break;
	}
	case HUDStateFadeUp:
		Timer = p_time + Timer;
		p_time = Timer * g_timerRate;
		if (p_time >= 1.0f) {
			cGreenHudArrowThing* arrow = pCPArrow;
			p_time = 1.0f;
			Timer = 0;
			HudState = HUDStateStartRace;
			if (arrow) {
				SetObjectVisible(arrow, 1);
			}
		}
		for (i = 0; i < 0x11; i++) {
			if (pStrings[i]) {
				pStrings[i]->SetAlpha(FloatToInt(p_time * 255.0f));
			}
		}
		for (i = 0; i < 0x3b; i++) {
			if (pOverlays[i]) {
				if (i != 0x22) {
					pOverlays[i]->SetAlpha(FloatToInt(p_time * 255.0f));
				}
				else {
					pOverlays[i]->SetAlpha(FloatToInt(p_time * 128.0f));
				}
			}
		}
		break;
	case HUDStateStartRace:
		Timer = p_time + Timer;
		if (m_manager->HUDMode == HUDModeRace && gTheGameManager.GetGameState() == tGSRace) {
			eStartOfRaceState state = gTheGameManager.pRaceManager->m_pStartOfRace->m_State;
			if (state > tStartOfRaceStateScript && state < tStartOfRaceStateGo) {
				UpdateCPArrow(p_time);
			}
			else if (state == tStartOfRaceStateGo) {
				HudState = HUDStateNormal;
				Timer = 0;
			}
		}
		else {
			HudState = HUDStateNormal;
			Timer = 0;
		}
		result = 1;
		break;
	case HUDStateNormal:
		Timer = p_time + Timer;
		if (m_manager->HUDMode == HUDModeRace && gTheGameManager.GetGameState() == tGSRace) {
			int place = UpdateLap();
			// PLUS: online the race can end before this player is in
			if (place <= gpRaceData->NumberOfLaps && !(NetLocalRacer() >= 0 && gTheGameManager.pRaceManager->m_State >= tRaceManagerStateFinishing)) {
				UpdateRaceTimes();
				UpdateRacePosition();
				UpdateSpeedo();
				UpdateCPArrow(p_time);
				UpdateMap();
				UpdateRageGauge(p_time);
				UpdateGoldenBrick();
				UpdateWeaponIcon(p_time);
				UpdateStealWeaponIcons();
				UpdateTarget();
				UpdateRecordLapDisplay(p_time);
			}
			else {
				ClearHUD();
				Vr::Forget(); // PLUS: VR: the race's docked and shrunk texts are the results' next, all of them on the panel
				HudState = HUDStateFinished;
				Timer = 0;
				SetUpHUD();
			}
		}
		else if (gTheGameManager.GetGameState() == tGSBattle) {
			if (gTheGameManager.pBattleManager->m_State < tBattleStateResult) {
				if (gpRaceData->NumberOfRacers == 2) {
					UpdateCPArrow(p_time);
				}
				UpdateMap();
				UpdateSpeedo();
				UpdateRageGauge(p_time);
				UpdateWeaponIcon(p_time);
				UpdateRacePosition();
			}
			else {
				ClearHUD();
				Vr::Forget(); // PLUS: VR: the race's docked and shrunk texts are the results' next, all of them on the panel
				HudState = HUDStateFinished;
			}
		}
		else if (gTheGameManager.GetGameState() == tGSBonus) {
			UpdateSpeedo();
			UpdateBonusTimer();
			UpdateGoldenBrick();
			gTheGameManager.pBonusGameManager->UpdateHUD();
		}
		else {
			UpdateSpeedo();
			UpdateRageGauge(p_time);
			UpdateGoldenBrick();
			UpdateCPArrow(p_time);
		}
		result = 1;
		break;
	case HUDStateReplay:
		if (m_manager->HUDMode != HUDModeRace) {
			break;
		}
		if (pCPObjectInfo->GetLap() <= gpRaceData->NumberOfLaps) {
			break;
		}
		ClearHUD();
		Vr::Forget(); // PLUS: VR: the race's docked and shrunk texts are the results' next, all of them on the panel
		HudState = HUDStateFinished;
		Timer = 0;
		SetUpHUD();
		for (i = 0; i < 0x11; i++) {
			if (pStrings[i]) {
				pStrings[i]->SetAlpha(0xff);
			}
		}
		result = 1;
		break;
	case HUDStateFinished:
		Timer = p_time + Timer;
		if (m_manager->HUDMode == HUDModeRace) {
			int done;
			if (gpRaceData->GameType == tGameTypeNetwork && gTheGameManager.GetGameState() == tGSRace) {
				UpdateNetworkRaceResultsText();
			}
			if (gTheGameManager.GetGameState() == tGSRace) {
				cRaceManager* race = gTheGameManager.pRaceManager;
				done = race->m_State == tRaceManagerStatePostRaceWait;
				if (race->m_IsReplay != 0) {
					done = 0;
				}
			}
			else {
				done = gTheGameManager.pBattleManager->m_State == tBattleStateWaitButton;
			}
			if (done) {
				pStrings[2]->SetFont(*gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal]);
				pStrings[2]->SetText(0x2b, 1, 0);
				cHUDManager* mgr = m_manager;
				pStrings[2]->SetScale(mgr->HUDPositions.GetHUDPosition(0x39)->m_X);
				cHUDManager* mgr2 = m_manager;
				pStrings[2]->SetPosition(*mgr2->HUDPositions.GetHUDPosition(0x38), -1);
				pStrings[2]->SetLayer(4);
				HudState = HUDStateWaitForPress;
				Timer = 0;
			}
		}
		result = 1;
		break;
	default:
		break;
	}
	return result;
}

// Seconds on a lap clock (the fraction added to the whole seconds).
inline float GetClockSeconds(const sLapTime* p_clock)
{
	return p_clock->Frac + p_clock->Sec;
}

// FUNCTION: LEGORACERS2 0x4307a0
void cHUD::UpdateNetworkRaceResultsText()
{
	int count = gpRaceData->NumberOfRacers;
	sPoint namePos = *m_manager->GetHUDPosition(0x35);
	sPoint timePos = *m_manager->GetHUDPosition(0x37);
	cCheckPointSupervisor* table = gTheGameManager.pRaceManager->m_pCheckPointSupervisor;
	cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal];
	// The matching racer and player persist across places (the original leaves them stale when nobody
	// finished in a given place, and never initialises them - as here).
	sHudRacer* finisher;
	unsigned short* name;
	for (int i = 0; i < count; i++) {
		for (int n = 0; n < count; n++) {
			cLegoRacer* car = gpRaceData->m_pRacer[n];
			cGeneralMobile* mob = (cGeneralMobile*) car->GetCurrentMobile();
			sHudRacer* racer = table->FindRacer(mob);
			if (racer->GetRacePosition() == i + 1) {
				finisher = racer;
				name = (unsigned short*) gTheGameManager.pNetControl->GetPlayerNameUnchecked( /* PORT: wchar_t */ gTheGameManager.pNetControl->FindPlayerIndex(car->m_NetworkID))->Chars;
			}
		}
		pStrings[3 + i]->SetFont(*font);
		pStrings[3 + i]->SetText((wchar_t*) name, 1, 0);
		pStrings[3 + i]->SetPosition(namePos, -1);
		pStrings[3 + i]->SetLayer(4);
		namePos.m_Y += 0.05f;
		cTimerText time(GetClockSeconds(&finisher->pTimer->RaceTime), 0x3a);
		pStrings[11 + i]->SetFont(*font);
		pStrings[11 + i]->SetText((unsigned char*) time.m_Text, 5, 0);
		pStrings[11 + i]->SetPosition(timePos, -1);
		pStrings[11 + i]->SetLayer(4);
		timePos.m_Y += 0.05f;
	}
}

// FUNCTION: LEGORACERS2 0x4309c0
int cHUD::UpdateLap()
{
	static char TextBuffer[12];

	int place = pCPObjectInfo->GetLap();
	char* out = TextBuffer;
	int count = 2;
	if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
		count = 1;
	}
	for (int part = 0; part < count; part++) {
		if (part != 0) {
			*out++ = '/';
		}
		int value;
		if (part == 0) {
			value = place;
		}
		else {
			value = gpRaceData->NumberOfLaps;
		}
		int digits[3];
		digits[0] = 0;
		digits[1] = 0;
		digits[2] = 0;
		for (int n = 0; n < 3; n++) {
			digits[n] = value % 10;
			value /= 10;
			if (value == 0) {
				break;
			}
		}
		int started = 0;
		for (int j = 2; j >= 0; j--) {
			if (digits[j] != 0 || started != 0 || j == 0) {
				started = 1;
				*out++ = (char) digits[j] + '0';
			}
		}
	}
	*out = 0;
	pStrings[10]->SetText((unsigned char*) TextBuffer, 0xc, 0);
	return place;
}

// FUNCTION: LEGORACERS2 0x430ad0
void cHUD::UpdateRaceTimes()
{
	cLapTimer* stats = pCPObjectInfo->pTimer;
	cTimerText time(0.0f, 0x3a);
	m_manager->HUDPositions.GetHUDPosition(0x1e);
	for (int i = 0; i < 3; i++) {
		float value;
		int index;
		switch (i) {
		case 1:
			value = stats->CurrentLapTime.Frac + stats->CurrentLapTime.Sec;
			index = 7;
			break;
		case 2:
			if (stats->NumBestLapTimes == 0) {
				value = 0.0f;
			}
			else {
				value = *stats->pBestLapTimes;
			}
			index = 9;
			break;
		default:
			value = stats->RaceTime.Frac + stats->RaceTime.Sec;
			index = 5;
			break;
		}
		time.ConvertTimeToText(value);
		pStrings[index]->SetText((unsigned char*) time.m_Text, 0xc, 0);
	}
}

// FUNCTION: LEGORACERS2 0x430b80
void cHUD::UpdateBonusTimer()
{
	cTimerText time(0.0f, 0x3a);
	time.ConvertTimeToText(PassFloat(gTheGameManager.pBonusGameManager->m_GameTimer));
	pStrings[5]->SetText((unsigned char*) time.m_Text, 4, 0);
	cHUDManager* mgr = m_manager;
	pStrings[5]->SetScale(PassFloat(mgr->HUDPositions.GetHUDPosition(0x3e)->m_X));
}

// FUNCTION: LEGORACERS2 0x430bf0
void cHUD::UpdateRecordLapDisplay(float p_time)
{
	if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
		if (NewRecordTimer < 0.0f) {
			sHudRacer* racer = pRacer->m_pRaceProgress;
			unsigned int flags = racer->GetStateFlags();
			if ((flags & 4) && (flags & 8)) {
				float best = racer->pTimer->PreviousLapTime;
				if (RecordTime < 0.0f || best < RecordTime) {
					RecordTime = best;
					NewRecordTimer = g_newRecordTime;
					cTextString* text = pStrings[14];
					text->SetFont(*gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal]);
					text->SetLayer(4);
					cHUDManager* m1 = m_manager;
					text->SetScale(m1->HUDPositions.GetHUDPosition(0x26)->m_X);
					text->SetText(0x140, 0x49, 0);
					cHUDManager* m2 = m_manager;
					text->SetPosition(*m2->HUDPositions.GetHUDPosition(0x25), -1);
				}
			}
		}
		else {
			p_time = NewRecordTimer - p_time;
			NewRecordTimer = p_time;
			if (p_time < 0.0f) {
				pStrings[14]->SetText(-1, 0, 0);
				SetRecordText();
				return;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x430d20
void cHUD::SetRecordText()
{
	if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
		cFont* font = gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal];
		pStrings[12]->SetFont(*font);
		pStrings[13]->SetFont(*font);
		pStrings[12]->SetLayer(4);
		pStrings[13]->SetLayer(4);
		cHUDManager* m1 = m_manager;
		sPoint start = *m1->HUDPositions.GetHUDPosition(0x23);
		cHUDManager* m2 = m_manager;
		sPoint end = *m2->HUDPositions.GetHUDPosition(0x24);
		pStrings[12]->SetPosition(start, -1);
		pStrings[13]->SetPosition(end, -1);
		cHUDManager* m3 = m_manager;
		float scale = m3->HUDPositions.GetHUDPosition(0x1e)->m_X;
		pStrings[12]->SetScale(scale);
		pStrings[13]->SetScale(scale);
		sBestTime record = *gpGameData->m_BestTimes.GetBestLapTime(gpRaceData->WorldID, gpRaceData->TrackID, cBestTimes::Apart()); // PLUS: Apart
		cTimerText time(record.Time, 0x3a);
		pStrings[13]->SetText((unsigned char*) time.m_Text, 0xc, 0);
		pStrings[12]->SetText(record.PlayerName.Chars, 8, 0);
		float width = pStrings[12]->StringWidth;
		float available = (end.m_X - start.m_X) - 0.01f;
		if (width > available) {
			scale = (available / width) * scale;
		}
		pStrings[12]->SetScale(scale);
		pStrings[12]->SetText(-1, 0, 0);
		if (!(record.Time < 0.0f)) {
			pStrings[12]->SetText(record.PlayerName.Chars, 8, 0);
		}
	}
}

// FUNCTION: LEGORACERS2 0x430ee0
void cHUD::UpdateRacePosition()
{
	if (gpRaceData->RaceType != tRaceTypeTimeAttack) {
		int index;
		if (gpRaceData->RaceType == tRaceTypeBattle) {
			cBattleManager* bm = gTheGameManager.pBattleManager;
			index = bm->GetFightPosition(pRacer);
		}
		else {
			index = pCPObjectInfo->GetRacePosition();
		}
		cTextureRect* rect = gTheGameManager.pOverlayTextureManager->GetTextureRect(30 + index);
		pOverlays[13]->SetTextureRect(*rect);
		pOverlays[13]->SetVisibility(1);
		int id = GetSTNDTHTextID(index);
		pStrings[11]->SetText(id, 8, 0);
	}
}

// FUNCTION: LEGORACERS2 0x430f60
void cHUD::UpdateSpeedo()
{
	Vector* velocity = &pRacer->GetCurrentMobile()->GetVel();
	float speed = SquareRoot(velocity->DotXYZ(*velocity)) * g_mpsToMph; // PORT: grouped as the original
	speed = PlusPlane::Flying() ? PlusPlane::Speed() * g_mpsToMph : speed; // PLUS
	if (speed < CurrentSpeed) {
		SchmittTimer = cMobilePhysics::DeltaTime + SchmittTimer;
	}
	else if (speed > CurrentSpeed) {
		SchmittTimer = cMobilePhysics::DeltaTime + SchmittTimer;
	}
	else {
		SchmittTimer = 0.0f;
	}
	if (SchmittTimer > 0.15f) {
		CurrentSpeed = speed;
		SchmittTimer = 0.0f;
	}
	int value;
	if (pRacer->m_Mode < 4) {
		value = FloatToInt(CurrentSpeed);
	}
	else {
		value = 0;
	}
	cOverlayTextureManager* table = gTheGameManager.pOverlayTextureManager;
	for (int digit = 2; digit >= 0; digit--) {
		cOverlay** sprite = &pOverlays[10 + digit];
		(*sprite)->SetTextureRect(*table->GetTextureRect(30 + value % 10));
		(*sprite)->SetVisibility(1);
		if (digit <= 0) {
			break;
		}
		value /= 10;
	}
}


// The chase offset of the arrow in front of the camera for the three camera settings.
static inline void ChaseOffset(Vector& p_offset, eViewportSetup p_setting)
{
	switch (p_setting) {
	case tViewportVertical:
		p_offset = CPArrowCamOffsetVertical;
		break;
	case tViewportHorizontal:
		p_offset = CPArrowCamOffsetHorizontal;
		break;
	case tViewportSingle:
		p_offset = CPArrowCamOffsetSingle;
		break;
	}
}

// FUNCTION: LEGORACERS2 0x4310a0
void cHUD::UpdateCPArrow(float p_time)
{
	Matrix camMatrix;
	Vector camPos;
	if (gTheGameManager.pSecondaryManager->m_pCheatDetector->IsCheatActive(tLegoCheatTopDown)) {
		camMatrix = *pRacer->GetCurrentMobile()->GetRotationMat();
		camPos = *pRacer->GetCurrentMobile()->GetPosition();
	}
	else {
		camMatrix = *pCamera->GetRotationMat();
		camPos = *pCamera->GetPosition();
	}

	// What the arrow points at: delta is the vector to it, targetPos / targetMatrix its placement.
	Vector delta;
	Vector targetPos;
	Matrix targetMatrix;
	float dist;
	int targetIndex;
	float threshold;
	cFoyerManager* foyer;
	switch (gpRaceData->RaceType) {
	case tRaceTypeFoyer:
		foyer = gTheGameManager.pFoyerManager;
		if (foyer->GetTargetPos(targetPos)) {
			delta = targetPos;
			delta -= *pRacer->GetCurrentMobile()->GetPosition();
			dist = delta.GetLength();
			targetIndex = 1;
			targetMatrix = *pRacer->GetCurrentMobile()->cObject::pPhysicsObject->GetRotationMat();
			threshold = 0.0f;
			pCPArrow->GetControl().SetRenderSleep(0);
			break;
		}
		pCPArrow->GetControl().SetRenderSleep(1);
		return;
	case tRaceTypeBattle: {
		cLegoRacer* target = gTheGameManager.pBattleManager->GetOpponent(pRacer);
		delta = *target->GetCurrentMobile()->GetPosition();
		delta -= *pRacer->GetCurrentMobile()->GetPosition();
		Vector direction = delta;
		dist = direction.Normalise();
		targetIndex = 1;
		targetPos = *target->GetCurrentMobile()->GetPosition();
		targetMatrix = *target->GetCurrentMobile()->cObject::pPhysicsObject->GetRotationMat();
		threshold = target->GetCurrentMobile()->pRenderObject->pModel->Radius;
		break;
	}
	default: {
		delta = *pCPObjectInfo->GetCPDir();
		dist = pCPObjectInfo->NearestCPDist;
		targetIndex = pCPObjectInfo->NearestCPIndex;
		cCheckPoint* checkPoint = gTheGameManager.pRaceManager->m_pCheckPointSupervisor->m_CheckPoints[targetIndex - 1];
		targetMatrix = *checkPoint->GetRotationMat();
		targetPos = checkPoint->m_Gate.m_Centre;
		threshold = checkPoint->m_Radius;
		break;
	}
	}

	// Which state the arrow should be in: 2 if it is to hang at the target, 0 if next to the car.
	Vector view;
	int changed = 0;
	int wanted;
	if (gTheGameManager.GetGameState() == tGSRace && gTheGameManager.pRaceManager->m_State != tRaceManagerStateRacing) {
		wanted = tHUDArrowAtCar;
	}
	else if (gTheGameManager.pSecondaryManager->m_pCheatDetector->IsCheatActive(tLegoCheatTopDown)) {
		wanted = tHUDArrowAtCar;
	}
	else if (dist > 100.0f) {
		wanted = tHUDArrowAtCar;
	}
	else {
		camMatrix.Column(2, view);
		float limit;
		float alignment;
		if (dist < threshold) {
			limit = 0.0f;
			Vector axis;
			targetMatrix.Column(2, axis);
			if (delta.Dot(axis) < 0.0f) {
				axis.x = -axis.x;
				axis.y = -axis.y;
				axis.z = -axis.z;
			}
			alignment = view.Dot(axis);
		}
		else {
			limit = 0.65f;
			alignment = delta.Dot(view);
		}
		if (alignment < limit) {
			wanted = tHUDArrowAtCar;
		}
		else {
			wanted = tHUDArrowAtTarget;
		}
	}

	if (ArrowCPIndex != targetIndex) {
		ArrowCPIndex = targetIndex;
		if (ArrowMode == tHUDArrowAtTarget && wanted == tHUDArrowAtTarget) {
			wanted = tHUDArrowToTarget;
		}
	}
	if (ArrowMode != wanted) {
		changed = 1;
		ArrowMode = wanted != tHUDArrowAtCar ? tHUDArrowToTarget : tHUDArrowToCar;
	}

	// The new position of the arrow in arrowPos, its axes in right / up / forward.
	Vector arrowPos;
	Vector right;
	Vector up;
	Vector forward;
	int bob = 1;
	float bobSize = 0.0f;
	if (ArrowMode == tHUDArrowAtCar) {
		bobSize = g_arrowBobSizeAtCar;
		ChaseOffset(arrowPos, gpRaceData->ViewportSetup);
		if (gTheGameManager.pSecondaryManager->m_pCheatDetector->IsCheatActive(tLegoCheatTopDown)) {
			camMatrix.Column(2, arrowPos);
			arrowPos.y = 0.0f;
			if (gpRaceData->GameType == tGameTypeSplitScreen && NetLocalRacer() < 0) { // PLUS
				arrowPos *= 12.0f;
			}
			else {
				arrowPos *= 25.0f;
			}
			arrowPos += camPos;
		}
		else {
			arrowPos *= camMatrix;
			arrowPos += camPos;
		}

		if (gTheGameManager.pSecondaryManager->m_pCheatDetector->IsCheatActive(tLegoCheatTopDown)) {
			up = Vector(0.0f, 1.0f, 0.0f);
		}
		else {
			camMatrix.Column(1, up);
		}
		float along = up.Dot(delta);
		Vector offset = up;
		forward = delta;
		offset *= along;
		forward -= offset;
		if (forward.GetLengthSquared() > 0.001f) {
			forward.Normalise();
		}
		else {
			camMatrix.Column(2, forward);
		}
		right.Cross(up, forward);
	}
	else if (ArrowMode == tHUDArrowAtTarget) {
		bobSize = g_arrowBobSizeAtTarget;
		if (gTheGameManager.GetGameState() == tGSRace) {
			arrowPos = *pCPArrow->GetPosition();
		}
		else {
			arrowPos = CPArrowCPOffset2;
			arrowPos *= targetMatrix;
			arrowPos.x = arrowPos.x + targetPos.x;
			arrowPos.y = arrowPos.y + targetPos.y;
			arrowPos.z = arrowPos.z + targetPos.z;
		}
		camMatrix.Column(2, up);
		up.y = 0.0f;
		if (up.GetLengthSquared() > 0.001f) {
			up.Normalise();
		}
		else {
			up = Vector(0.0f, 0.0f, 1.0f);
		}
		forward = Vector(0.0f, -1.0f, 0.0f);
		right = Vector(up.z, 0.0f, -up.x);
	}
	else {
		bob = 0;
		Vector goal = targetPos;
		if (ArrowMode == tHUDArrowToTarget) {
			if (gTheGameManager.GetGameState() == tGSRace) {
				view = CPArrowCPOffset;
			}
			else {
				view = CPArrowCPOffset2;
			}
			view *= targetMatrix;
			view += goal;
		}
		else {
			ChaseOffset(view, gpRaceData->ViewportSetup);
			view *= camMatrix;
			view += camPos;
		}
		arrowPos = *pCPArrow->GetPosition();
		if (changed) {
			Vector flight;
			flight.x = flight.y = flight.z = 0.0f; // UNSURE-INIT: never read; it orders the terms of the length below
			flight = view;
			flight -= arrowPos;
			// PORT: summed x, z, y as the original (ArrowTimer differed in the last bits)
			float length = sqrtf(flight.x * flight.x + flight.z * flight.z + flight.y * flight.y);
			if (length > 0.001f) {
				flight.Normalise();
			}
			else {
				flight = Vector(0.0f, 0.0f, 0.0f);
			}
			ArrowVel = flight;
			ArrowVel *= g_arrowSpeed;
			ArrowTimer = length * g_arrowTimerRate;
		}
		Vector step = ArrowVel;
		step *= p_time;
		arrowPos += step;
		ArrowTimer = ArrowTimer - p_time;
		if (ArrowTimer <= 0.0f) {
			ArrowTimer = 0.0f;
			ArrowMode = ArrowMode != tHUDArrowToTarget ? tHUDArrowAtCar : tHUDArrowAtTarget;
		}
		up = Vector(0.0f, 1.0f, 0.0f);
		forward = goal;
		forward -= *pCPArrow->GetPosition();
		forward.y = 0.0f;
		if (forward.GetLengthSquared() > 0.001f) {
			forward.Normalise();
		}
		else {
			forward = Vector(0.0f, 0.0f, 1.0f);
		}
		right = Vector(forward.z, 0.0f, -forward.x);
	}

	Matrix orientation;
	orientation.SetColumn(0, right);
	orientation.SetColumn(1, up);
	orientation.SetColumn(2, forward);
	Quaternion rotation;
	rotation = orientation;
	Quaternion current = *pCPArrow->GetQuaternion();
	rotation.LinearInterpolatation(current, rotation, 0.9f);
	if (bob) {
		ArrowTimer = g_arrowBobRate * p_time + ArrowTimer;
		Vector offset(0.0f, 0.0f, sinf(ArrowTimer) * bobSize);
		Matrix bobMatrix;
		bobMatrix = rotation;
		offset *= bobMatrix;
		arrowPos += offset;
	}
	pCPArrow->SetPosition(arrowPos);
	pCPArrow->SetOrientation(rotation);
	pCPArrow->OnTop = ArrowMode == tHUDArrowAtCar;
}

// FUNCTION: LEGORACERS2 0x431f10
void cHUD::UpdateRageGauge(float p_time)
{
	if (gpRaceData->RaceType != tRaceTypeTimeAttack) {
		float target = pRacer->m_Rage;
		if (target > RageValue) {
			float value = g_rageGaugeRate * p_time + RageValue;
			RageValue = value;
			if (value > target) {
				RageValue = target;
			}
		}
		else if (target < RageValue) {
			float value = RageValue - g_rageGaugeRate * p_time;
			RageValue = value;
			if (value < target) {
				RageValue = target;
			}
		}
		float fill = RageValue;
		cHUDManager* mgr = m_manager;
		sPoint pos = *mgr->HUDPositions.GetHUDPosition(6);
		mgr = m_manager;
		sPoint size = *mgr->HUDPositions.GetHUDPosition(7);
		size.m_X *= 0.2f;
		pOverlays[8]->SetVisibility(0);
		// PLUS: a part a hair wide or a hair short is none or all: the level often ends a rounding error past a brick, and
		// a quad without width came out as a smear.
		const float sliver = 0.01f;
		for (int i = 0; i < 5; i++) {
			if (fill >= 0.2f - sliver) {
				pOverlays[3 + i]->SetSize(size);
				pOverlays[3 + i]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(22 + i));
			}
			else if (fill <= sliver) {
				pOverlays[3 + i]->SetSize(size);
				pOverlays[3 + i]->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(21));
			}
			else {
				float frac = fill * 5.0f;
				sPoint part = size;
				part.m_X = frac * size.m_X;
				pOverlays[3 + i]->SetSize(part);
				cTextureRect rect = *gTheGameManager.pOverlayTextureManager->GetTextureRect(22 + i);
				rect.Uv[1].U = (rect.Uv[1].U - rect.Uv[0].U) * frac;
				rect.Uv[1].U += rect.Uv[0].U;
				pOverlays[3 + i]->SetTextureRect(rect);
				sPoint rest = pos;
				float partWidth = frac * size.m_X;
				rest.m_X = partWidth + pos.m_X;
				pOverlays[8]->SetPosition(rest);
				sPoint restSize = size;
				restSize.m_X = size.m_X - part.m_X;
				pOverlays[8]->SetSize(restSize);
				rect = *gTheGameManager.pOverlayTextureManager->GetTextureRect(21);
				rect.Uv[0].U = (rect.Uv[1].U - rect.Uv[0].U) * frac + rect.Uv[0].U;
				pOverlays[8]->SetTextureRect(rect);
				pOverlays[8]->SetVisibility(1);
			}
			pOverlays[3 + i]->SetVisibility(1);
			pos.m_X += size.m_X;
			fill -= 0.2f;
		}
		// PLUS: nothing to draw between two ticks (port/sub_frame.cpp): as a brick empties its quad goes from a sliver to the
		// whole width with another picture, and the empty part's quad goes on to the next brick. Half way it flickered.
		for (int i = 3; i <= 8; i++) {
			SubFrame::Fresh(pOverlays[i]);
		}
	}
}

// FUNCTION: LEGORACERS2 0x4321f0
void cHUD::UpdateGoldenBrick()
{
	if (gpRaceData->AdventureMode) {
		cGoldenBrickAwards pair = gTheGameManager.pStoryManager->m_Unlocks;
		int count = pair.GetNumGoldenBricks();
		String24 buffer;
		sprintf(buffer.Name, "%d/%d", count, 0x23);
		pStrings[0x10]->SetText((unsigned char*) buffer.Name, 0xc, 0);
	}
}

// FUNCTION: LEGORACERS2 0x432260
float cHUD::CalcCountDownTimeForWeapon(cLegoWeapon* p_weapon)
{
	float value = 0.0f;
	if (p_weapon) {
		value = p_weapon->GetTotalWeaponEffectTime();
	}
	if (value < g_weaponPulseTime) {
		value = g_weaponPulseTime;
	}
	return value * 0.16666667f;
}

// FUNCTION: LEGORACERS2 0x4322a0
float cHUD::CalcPulseTimeForWeapon(cLegoWeapon* p_weapon)
{
	float twice = g_weaponPulseTime + g_weaponPulseTime;
	float value = CalcCountDownTimeForWeapon(p_weapon);
	float count = (float) FloatToInt((1.0f / twice) * value);
	if (count < 0.00001f) {
		return 0.0f;
	}
	return (((value - (count * twice)) / count) + twice) * 0.5f;
}


// FUNCTION: LEGORACERS2 0x432310
void cHUD::UpdateWeaponIcon(float p_time)
{
	if (gpRaceData->RaceType == tRaceTypeTimeAttack) {
		return;
	}
	cWeaponsManager* table = gTheGameManager.pWeaponsManager;
	cLegoWeapon* player = table->DoesRacerHaveAWeapon(pRacer);
	int icon = 0;
	int flag;
	int kind = tHUDWeaponStatusNone;
	if (player) {
		icon = player->m_Kind;
		switch (player->m_State) {
		case tWeaponStateSelecting:
			kind = tHUDWeaponStatusSelecting;
			break;
		case tWeaponStateReady:
			kind = tHUDWeaponStatusReady;
			break;
		case tWeaponStateInUse:
			kind = tHUDWeaponStatusFired;
			break;
		case tWeaponStateReleased:
			kind = tHUDWeaponStatusNone;
			break;
		}
	}
	// The two sprites of the place display: the rectangle of each (-1: unchanged), its alpha and scale.
	int rectA = -1;
	int rectB = -1;
	float alphaA;
	float alphaB = 0.0f;
	float scaleA = 1.0f;
	float scaleB = 1.0f;
	int matched;
	switch (WeaponMode) {
	case tHUDWeaponCycling:
		if (NumWeaponsCycled > 10) {
			WeaponsCycleChangeTime = p_time * 0.1f + WeaponsCycleChangeTime;
			if (WeaponsCycleChangeTime > g_weaponCycleMaxDelay) {
				WeaponsCycleChangeTime = g_weaponCycleMaxDelay;
			}
		}
		flag = 0;
		matched = 0;
		if (kind != tHUDWeaponStatusSelecting && WeaponTimer > WeaponsCycleChangeTime) {
			if (LastWeaponID == icon) {
				matched = 1;
			}
			else {
				flag = 1;
			}
		}
		if (!matched) {
			if (WeaponTimer > WeaponsCycleChangeTime) {
				WeaponTimer = 0.0f;
				NumWeaponsCycled = NumWeaponsCycled + 1;
				rectB = LastWeaponID + 7;
				alphaB = g_weaponCycleAlpha;
				if (flag) {
					LastWeaponID = icon;
				}
				else {
					int limit = 7;
					if (LastWeaponID != 0) {
						limit = 6;
					}
					unsigned int next = cRandom::GetRandomWrapper()->m_Int1.Next();
					int value = (int) ((next >> 8) * limit) >> 0x18;
					value = value + 1;
					if (!(value < LastWeaponID) && LastWeaponID != 0) {
						value = value + 1;
					}
					LastWeaponID = value;
				}
				rectA = LastWeaponID + 7;
				alphaA = 0.0f;
				p_time = 0.0f;
				if (m_pSFXPowerSpin) {
					m_pSFXPowerSpin->StopSound();
					m_pSFXPowerSpin->StartSound();
				}
			}
			else {
				float alphaFrac = g_weaponCycleAlpha / WeaponsCycleChangeTime * WeaponTimer;
				alphaA = alphaFrac;
				alphaB = g_weaponCycleAlpha - alphaFrac;
				WeaponTimer = p_time + WeaponTimer;
			}
		}
		else {
			alphaA = 1.0f;
			rectA = icon + 7;
			WeaponMode = tHUDWeaponSelected;
			WeaponTimer = 0.0f;
		}
		break;
	case tHUDWeaponSelected:
		if (kind != tHUDWeaponStatusReady) {
			WeaponMode = tHUDWeaponCountDown;
			WeaponTimer = 0.0f;
			WeaponTimerCount = 0;
			WeaponCountDownTimer = 0.0f;
			CountDownTime = CalcCountDownTimeForWeapon(player);
			float step = CalcPulseTimeForWeapon(player);
			PulseTime = step;
			if (step > 0.0f) {
				InvPulseTime = 1.0f / step;
			}
		}
		alphaA = 1.0f;
		break;
	case tHUDWeaponCountDown: {
		int wrapped = 0;
		if (PulseTime + PulseTime < WeaponTimer) {
			WeaponTimer = 0.0f;
			wrapped = 1;
			PulseCount = PulseCount + 1;
			if (kind != tHUDWeaponStatusFired) {
				WeaponCountDownTimer = 0.0f;
				CountDownTime = g_weaponPulseTime;
				PulseTime = g_weaponPulseTime;
				InvPulseTime = 1.0f / g_weaponPulseTime;
			}
		}
		if (WeaponCountDownTimer <= 0.0f) {
			int number = WeaponTimerCount;
			if (number <= 6) {
				rectA = 7;
				if (number != 6) {
					rectA = number + 0xf;
				}
				if (number == 0) {
					rectB = LastWeaponID + 7;
				}
				else {
					rectB = number + 0xe;
				}
				WeaponCountDownTimer = CountDownTime;
				WeaponTimerCount = number + 1;
				PulseCount = 0;
			}
		}
		float phase = InvPulseTime * WeaponTimer * 0.5f;
		float wave = phase + phase;
		if (wave > 1.0f) {
			wave = 2.0f - wave;
		}
		scaleB = scaleA = (g_weaponPulseScale - 1.0f) * wave + 1.0f;
		if (PulseCount == 0) {
			alphaA = g_weaponPulseAlpha * phase;
			alphaB = (1.0f - phase) * g_weaponPulseAlpha;
		}
		else {
			alphaA = g_weaponPulseAlpha;
			alphaB = 0.0f;
		}
		WeaponCountDownTimer = WeaponCountDownTimer - p_time;
		WeaponTimer = p_time + WeaponTimer;
		if (WeaponTimerCount > 6 && wrapped) {
			WeaponMode = tHUDWeaponFlash;
			WeaponTimer = 0.0f;
			WeaponCountDownTimer = 0.0f;
		}
		break;
	}
	case tHUDWeaponFlash:
		if (WeaponTimer > 0.2f) {
			WeaponMode = tHUDWeaponIdle;
			WeaponTimer = 0.0f;
			alphaA = 1.0f;
		}
		else {
			float pulse = WeaponTimer * (1.0f / 0.2f); // PORT: times the reciprocal, as VC6 compiled the division
			alphaA = pulse * (1.0f - g_weaponPulseAlpha) + g_weaponPulseAlpha;
			WeaponTimer = p_time + WeaponTimer;
		}
		break;
	default:
		alphaA = 1.0f;
		rectA = 7;
		if (kind != tHUDWeaponStatusNone) {
			WeaponMode = tHUDWeaponCycling;
			WeaponTimer = 100.0f;
			LastWeaponID = 0;
			NumWeaponsCycled = 0;
			WeaponsCycleChangeTime = g_weaponCycleStartDelay;
		}
		break;
	}

	if (rectA != -1) {
		cTextureRect* entry = gTheGameManager.pOverlayTextureManager->GetTextureRect(rectA);
		pOverlays[14]->SetTextureRect(*entry);
	}
	if (rectB != -1) {
		cTextureRect* entry = gTheGameManager.pOverlayTextureManager->GetTextureRect(rectB);
		pOverlays[15]->SetTextureRect(*entry);
	}
	pOverlays[14]->SetAlpha((int) (alphaA * 255.0f));
	pOverlays[15]->SetAlpha((int) (alphaB * 255.0f));
	cHUDManager* mgr = m_manager;
	sPoint sizeA = *mgr->HUDPositions.GetHUDPosition(0xd);
	sPoint sizeB = sizeA;
	sizeA *= scaleA;
	sizeB *= scaleB;
	pOverlays[14]->SetSize(sizeA);
	pOverlays[15]->SetSize(sizeB);
}

// FUNCTION: LEGORACERS2 0x4328d0
void cHUD::UpdateStealWeaponIcons()
{
	int hide = 0;
	cWeaponsManager* table = gTheGameManager.pWeaponsManager;
	cLegoWeapon* me = table->DoesRacerHaveAWeapon(pRacer);
	if (me == 0) {
		hide = 1;
	}
	else {
		if (me->m_Kind != tWeaponStealth) {
			hide = 1;
		}
		if (me->m_State != tWeaponStateInUse || me->m_SubState != 1) {
			hide = 1;
		}
	}
	for (int i = 0; i < gpRaceData->NumberOfRacers; i++) {
		cLegoRacer* car = gpRaceData->m_pRacer[i];
		if (car != pRacer) {
			int show = 0;
			cOverlay* sprite = pOverlays[26 + i];
			cLegoWeapon* player;
			sPoint pos;
			float distance;
			if (!hide && (player = table->DoesRacerHaveAWeapon(car)) != 0 && player->m_State == tWeaponStateReady) {
				cObject* body = car->GetCurrentMobile();
				if (CalcScreenPosOfObject(body, pos, distance) != 0) {
					float clamped = distance;
					if (distance < g_stealIconMinDistance) {
						clamped = g_stealIconMinDistance;
					}
					else if (distance > g_stealIconMaxDistance) {
						clamped = g_stealIconMaxDistance;
					}
					float scale = (g_stealIconScale * g_stealIconMinDistance) / clamped;
					pos.m_Y = pos.m_Y - g_stealIconYOffset * scale;
					sprite->SetPosition(pos);
					cHUDManager* mgr = m_manager;
					sPoint size = *mgr->HUDPositions.GetHUDPosition(0xd);
					size *= scale;
					if (Vr::Wanted()) {
						Vr::Place(&sprite->Desc, distance); // PLUS
					}
					sprite->SetSize(size);
					sprite->SetTextureRect(*gTheGameManager.pOverlayTextureManager->GetTextureRect(7 + player->m_Kind));
					sprite->SetAlpha(0x7f);
					show = 1;
				}
			}
			sprite->SetVisibility(show);
		}
	}
}

// FUNCTION: LEGORACERS2 0x432ae0
void cHUD::UpdateTarget()
{
	int shown = 0;
	cOverlay* sprite = pOverlays[16];
	cLegoWeapon* player = gTheGameManager.pWeaponsManager->DoesRacerHaveAWeapon(pRacer);
	pStrings[15]->SetText(-1, 0, 0);
	if (player) {
		cLegoRacer* car;
		if (player->GetWeaponTarget(car)) {
			sPoint pos;
			float distance;
			cObject* target = car->GetCurrentMobile();
			if (CalcScreenPosOfObject(target, pos, distance)) {
				sprite->SetPosition(pos);
				if (Vr::Wanted()) {
					Vr::Place(&sprite->Desc, distance); // PLUS
				}
				shown = 1;
			}
			int place = car->m_pRaceProgress->GetRacePosition();
			if (place >= 1 && place <= 8) {
				char buffer[8];
				sprintf(buffer, ": %d", place);
				int id = GetSTNDTHTextID(place);
				cTextString* text = pStrings[15];
				text->SetFont(*gTheGameManager.pFontManager->m_pFonts[FontHandleHUDNormal]);
				text->SetLayer(4);
				cHUDManager* mgr = m_manager;
				text->SetScale(mgr->HUDPositions.GetHUDPosition(0x30)->m_X);
				text->SetText(0x347, 8, 0);
				text->CatText((unsigned char*) buffer, 0);
				text->CatText(id, 0);
				mgr = m_manager;
				text->SetPosition(*mgr->HUDPositions.GetHUDPosition(0x2f), -1);
			}
		}
	}
	sprite->SetVisibility(shown);
}

// FUNCTION: LEGORACERS2 0x432c30
int cHUD::CalcScreenPosOfObject(cObject* p_object, sPoint& p_screen, float& p_distance)
{
	pCamera->Use();
	if (p_object->IsVisible() != 0 && p_object->pPhysicsObject != 0) {
		Vector delta = *p_object->pPhysicsObject->GetPosition();
		const int orbiting = Orbit::Turned(pCamera); // PLUS: swung round by the right stick
		Vector* camPos = orbiting ? &pCamera->RenderPos : (*pCamera).GetPosition();
		delta -= *camPos;
		Matrix turned;
		turned = pCamera->RenderOri;
		Matrix transposed;
		transposed.Transpose(orbiting ? turned : *(*pCamera).GetRotationMat());
		Vector local = delta;
		local *= transposed;
		// PLUS: VR: what is behind the camera would be drawn mirrored ahead of it
		if (fabs(local.z) >= 0.001f && !(Vr::Wanted() && local.z < 0.0f)) {
			float inverse = 1.0f / local.z;
			float x = Tour::Mirrored() ? local.x * -1.0f : local.x; // PLUS
			// PLUS: VR widens the view after the HUD has measured it
			const float scaleX = Vr::Wanted() ? 0.5f / tanf(pCamera->HorizFOV * 0.5f) : m_ScreenProjectionScaleX;
			const float scaleY = Vr::Wanted() ? 0.5f / tanf(pCamera->VertFOV * 0.5f) : m_ScreenProjectionScaleY;
			p_screen.m_X = x * scaleX * inverse + 0.5f;
			p_screen.m_Y = 0.5f - local.y * scaleY * inverse;
			if (ScreenShape::Get() && ScreenShape::Tiles(pCamera->WindowCoords.Width)) {
				// PLUS: fractions of the 4:3 part, where 2D is drawn, from the angles of the whole viewport
				float left = 0.0f;
				float top = 0.0f;
				float width = (float) pCamera->WindowCoords.Width;
				float height = (float) pCamera->WindowCoords.Height;
				ScreenShape::Fit(left, top, width, height);
				float marginX = left / width;
				float marginY = top / height;
				p_screen.m_X = (x * (0.5f / tanf(pCamera->HorizFOV * 0.5f)) * inverse + 0.5f) * (1.0f + 2.0f * marginX) - marginX;
				p_screen.m_Y = (0.5f - local.y * (0.5f / tanf(pCamera->VertFOV * 0.5f)) * inverse) * (1.0f + 2.0f * marginY) - marginY;
				// and what is out there is not cut off
				sPoint from(-marginX, -marginY);
				sPoint to(1.0f + marginX, 1.0f + marginY);
				pOverlays[16]->Desc.ClipWindow[0] = from;
				pOverlays[16]->Desc.ClipWindow[1] = to;
				for (int i = 26; i < 34; i++) {
					if (m_manager->HUDMode == HUDModeRace && pOverlays[i]) {
						pOverlays[i]->Desc.ClipWindow[0] = from;
						pOverlays[i]->Desc.ClipWindow[1] = to;
					}
				}
			}
			float dist = delta.GetLength();
			p_distance = dist;
			return 1;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x432d90
void cHUD::ClearHUD()
{
	int i;
	for (i = 0; i < 0x11; i++) {
		if (pStrings[i]) {
			pStrings[i]->SetText(-1, 0, 0);
		}
	}
	for (i = 0; i < 0x3b; i++) {
		if (pOverlays[i]) {
			pOverlays[i]->SetVisibility(0);
		}
	}
	if (pCPArrow) {
		SetObjectVisible(pCPArrow, 0);
	}
}

// FUNCTION: LEGORACERS2 0x432e00
int cHUD::GetSTNDTHTextID(int p_place)
{
	int result = -1;
	if (p_place > 3) {
		return 0x27;
	}
	if (p_place == 3) {
		return 0x2a;
	}
	if (p_place == 2) {
		return 0x29;
	}
	if (p_place == 1) {
		result = 0x28;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x432e40
cHUDManager::cHUDManager(sInitHUDManager* p_desc)
	: cObject(tGeneral, p_desc, 0), HUDMode((eHUDMode) p_desc->m_Mode)
{
	for (int i = 0; i < 2; i++) {
		pHUDs[i] = 0;
	}
}

// SYNTHETIC: LEGORACERS2 0x432e90
// cHUDManager::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x432eb0
cHUDManager::~cHUDManager()
{
}

// FUNCTION: LEGORACERS2 0x432ec0
void cHUDManager::InitialiseObject()
{
	cObject::InitialiseObject();
	HUDPositions.InitialiseHUDPositions();
	gTheGameManager.pOverlayTextureManager->LoadHUDTextures(HUDMode);
	if (!PlusSettings::Original()) {
		gTheGameManager.pOverlayTextureManager->LoadMouseCursorTextures(); // PLUS: cMouseControl::InRace; later it would stay blank
	}
	if (HUDMode == HUDModeRace) {
		CalcMapParameters();
	}

	sInitCObject head(cObjectControl(1, 0, 1, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24(""));
	sInitHUD desc(head, this);
	if (gpRaceData->GameType == tGameTypeSplitScreen && NetLocalRacer() < 0) { // PLUS
		NumHUDs = 2;
	}
	else {
		NumHUDs = 1;
	}

	for (int i = 0; i < NumHUDs; i++) {
		char name[0x10];
		sprintf(name, "HUD %d", i);
		desc.ObjName = String24(name);
		cHUD* hud = new cHUD(&desc);
		pHUDs[i] = hud;
		hud->InitialiseObject();
		cObjectControl& flags = pHUDs[i]->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetNoAutoDelete(1);
	}
}

// FUNCTION: LEGORACERS2 0x433000
void cHUDManager::ShutDownObject()
{
	for (int i = NumHUDs - 1; i >= 0; i--) {
		pHUDs[i]->ShutDownObject();
		delete pHUDs[i];
	}
	gTheGameManager.pOverlayTextureManager->RemoveHUDTextures(HUDMode);
	if (!PlusSettings::Original()) {
		gTheGameManager.pOverlayTextureManager->RemoveMouseCursorTextures(); // PLUS
	}
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x433050
void cHUDManager::GetHUDForRacer(cLegoRacer* p_car)
{
	for (int i = 0; i < NumHUDs; i++) {
		if (pHUDs[i]->HudState == HUDStateInactive) {
			pHUDs[i]->StartHUD(p_car);
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x433090
void cHUDManager::ClearAllHUDs()
{
	for (int i = 0; i < NumHUDs; i++) {
		if (pHUDs[i]->HudState != HUDStateInactive) {
			pHUDs[i]->EndHUD();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4330c0
void cHUDManager::SetHUDArrowEnabled(cLegoRacer* p_car, int p_flag)
{
	for (int i = 0; i < NumHUDs; i++) {
		if (pHUDs[i]->pRacer == p_car) {
			cGreenHudArrowThing* arrow = pHUDs[i]->pCPArrow;
			if (arrow) {
				SetObjectVisible(arrow, p_flag);
			}
			return;
		}
	}
}

// FUNCTION: LEGORACERS2 0x433130
void cHUDManager::NotifyBonusHasBeenAwarded()
{
	for (int i = 0; i < NumHUDs; i++) {
		if (pHUDs[i]->HudState != HUDStateInactive) {
			pHUDs[i]->SetUpCarUpgrades();
		}
	}
}

// A material colour built from four floats (the arrow's material description).

// FUNCTION: LEGORACERS2 0x433160
void cGreenHudArrowThing::InitialiseObject()
{
	cMaterialProps material;
	cGeneralMobile::InitialiseObject();
	material.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	material.m_Ambient = sColour(2.0f, 2.0f, 2.0f, 2.0f);
	material.m_Specular = sColour(0.5f, 0.5f, 0.5f, 0.5f);
	material.m_Emissive = sColour(0.75f, 0.75f, 0.75f, 0.75f);
	material.m_Power = 10.0f;
	material.m_Transparency = 0.0f;
	material.m_TransparencyType = tAdditiveAlphaOptimised;
	MaterialIndex = gpRenderer->LoadMaterial(material, 1);
}

// FUNCTION: LEGORACERS2 0x4332b0
void cGreenHudArrowThing::ShutDownObject()
{
	gpRenderer->UnloadMaterial(MaterialIndex);
	cGeneralMobile::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4332d0
void cGreenHudArrowThing::Render()
{
	if (m_RenderInAllCameras || gpCurrentCamera == m_pRenderCam) {
		if (IsVisible() == 1) {
			if (OnTop == 1) {
				SetZTesting(0);
				Vector* centre = &pRenderObject->pBounds->Centre;
				Vector saved = *centre;
				Matrix matrix;
				matrix = gpCurrentCamera->RenderOri;
				Vector dir = Vector(matrix.m[0][2], matrix.m[1][2], matrix.m[2][2]);
				Vector pos = gpCurrentCamera->RenderPos;
				pos += dir;
				pRenderObject->pBounds->Centre = pos;
				pRenderObject->Render();
				centre = &pRenderObject->pBounds->Centre;
				*centre = saved;
				return;
			}
			SetZTesting(1);
			pRenderObject->Render();
		}
	}
}

// FUNCTION: LEGORACERS2 0x433400
void cGreenHudArrowThing::SetZTesting(int p_a)
{
	cModel* model = pRenderObject->pModel;
	int groups = model->NumDetailLevels;
	for (int i = 0; i < groups; i++) {
		sModelGroup* group = &model->pDetailLevels[i];
		cRenderGroup* meshes = group->pRenderGroups;
		int numMeshes = group->NumRenderGroups;
		for (int j = 0; j < numMeshes; j++) {
			meshes[j].Effects.m_Effects.NoZTesting = (p_a == 0);
			meshes[j].SetMaterial(MaterialIndex);
		}
	}
}

// Documented stubs: the bodies are not decompiled yet.

// cBoulderObject::`scalar deleting destructor' (0x473b10) is an ICF fold group: paired through the fold pin in
// third_party/strmbase/library_folds.txt (tools/foldsyms.py), whichever copy the linker keeps.
