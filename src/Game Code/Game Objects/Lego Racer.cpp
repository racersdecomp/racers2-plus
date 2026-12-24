#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Engine/Core/maths.h"
#include "Engine/Core/Net Play.h" // PLUS

#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Front End/Secondaries.h"
#include "Game Code/Front End/Lego Cheats.h"
#include "Game Code/Cinematics/CinematicDirector.h"
#include "Game Code/Network/Network Control.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Game Objects/Lego Berg Racer.h"
#include "Game Code/Weapons/Weapons Manager.h" // PLUS
#include "Engine/Terrain/Terrain Generic.h" // PLUS
#include "Engine/Terrain/Terrain.h" // PLUS
#include "Game Code/Game Objects/Plus Plane.h" // PLUS
#include "Game Code/Game Objects/Plus Walker.h" // PLUS
#include "Game Code/Game Control/Tour Control.h" // PLUS

#include <math.h>
#include <stdio.h>

#include "Engine/Core/Asm Memory.h"
#include "Engine/Render/Camera.h"
#include "Game Code/AI/Car AI.h"
#include "Engine/Objects/CheckPoint.h"
#include "Engine/Input/Control Generic.h"
#include "Game Code/Ensure Objects Linked.h"
#include "Engine/Core/maths.h"
#include "Game Code/Game Objects/cReverbArea.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Control/Battle Control.h"
#include "Engine/Render/Models.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"

#include "Game Code/Game Control/Story Control.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Weapons/Lego Weapons.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Game Code/Bricks/Unique Blocks.h"

// match-only GUARD-PAD (rules D35, D37): 1 unused class-static declaration moves the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00;
};

// The concrete class made for kinds 1, 3, 5, 6 (constructor 0x4472c0).
typedef cLegoNormalRacer cAIObject0x4472c0;

// The active-cheat mask (cLegoCheatDetector::m_active, via the Secondary Manager). UNSURE-NAME: an inline
// helper here, not a direct read: written out, the original calls it, so the original read it
// through one inline at each site. Other units read m_active directly.
inline unsigned int GetActiveCheats()
{
	return gTheGameManager.pSecondaryManager->m_pCheatDetector->m_CheatsActivated;
}


// Unit 0x4483b0 - 0x44b0d0. 0x4483b0 / 0x4483c0 are the maths.h initialiser; 0x4483d0 .. 0x448490
// are the dynamic initialisers of the globals below (a String24, three divisions and 0.8 * 3 - 0.8),
// not reproduced here.

// GLOBAL: LEGORACERS2 0x56ec44
float cLegoRacer::m_CDMutedForFanfare = 0.0f;

// GLOBAL: LEGORACERS2 0x56ec48
float cLegoRacer::m_CDOrigVolBeforeMute = 0.0f;

// GLOBAL: LEGORACERS2 0x56ec4c
cLegoRacer* cLegoRacer::m_pCDMuteLastRacer = 0;

// The class name given to an AI object until a supervisor is attached: a char array in this unit's .data, ahead of
// the pointer table of LoadSounds (the original keeps it before every string literal of the unit).
// GLOBAL: LEGORACERS2 0x542c84
char g_invalidAIObjectClass[] = "cINVALIDAIObject";

// FUNCTION: LEGORACERS2 0x4484b0
cLegoRacer::cLegoRacer(sInitLegoRacer* p_desc)
	: cObject(tGeneral, p_desc, 0), m_RacerID(p_desc->m_RacerID), m_NetworkID(p_desc->m_NetworkID),
	  m_RacerType(p_desc->m_RacerType), m_RacerControl(p_desc->m_ControlType),
	  m_ControlType(p_desc->m_ControlType), m_FadeValue(0), m_WheelUpgrade(p_desc->m_WheelUpgrade),
	  m_ShieldUpgrade(p_desc->m_ShieldUpgrade), m_EngineUpgrade(p_desc->m_EngineUpgrade), m_RenderInAllCameras(1),
	  m_pRenderCamera(0), m_pAiSupervisor(0), m_pAiObject(0), m_pCamera((cCamera*) p_desc->m_pCamera), m_SnapCamera(0),
	  m_RacerFlags(0), m_GripLoss(0), m_pRaceProgress(0), m_StartBoost(0), m_TorqueScale(1.0f), m_PositionOffset(0.0f, 0.0f, 0.0f),
	  m_Tilt(Vector(0.0f, 0.0f, 0.0f), 1.0f), m_Position(0.0f, 0.0f, 0.0f), m_Orientation(Vector(0.0f, 0.0f, 0.0f), 1.0f),
	  m_Rage(0.0f), m_RageBoost(0.0f), m_RageRequested(0.0f), m_ShieldTexture(-1), m_TopDownView(1), m_TopDownSwitchCount(0)
{
	m_Tilt.Normalise();
	m_PhysicsGroup = (m_RacerID + 8) * 0x80;
	m_AiObjectClass = g_invalidAIObjectClass;
	for (int i = 0; i < 6; i++) {
		m_Sounds[i] = 0;
	}
}
// FUNCTION: LEGORACERS2 0x4487b0
cLegoRacer* cLegoRacer::CreateARacer(int p_player)
{
	sInitRacerData* slot = &gpRaceData->RacerData[p_player];
	char name[24];
	sprintf(name, "Player %d", p_player);
	cObject* player = 0;
	if (slot->Camera != -1) {
		player = GetCameraObjects()[slot->Camera];
	}
	sInitLegoRacer* desc = gTheGameManager.pRacerInitData[slot->RacerID];
	String24 objName(name);
	desc->ObjName = objName;
	desc->m_pCamera = player;
	desc->m_ControlType = slot->ControlType;
	desc->m_RacerType = slot->RacerType;
	desc->m_RacerID = slot->RacerID;
	desc->m_NetworkID = slot->NetworkID;
	desc->m_GhostMode = slot->GhostMode;
	desc->m_ForceFeedback = slot->ForceFeedback;
	desc->m_WheelUpgrade = slot->WheelUpgrade;
	desc->m_ShieldUpgrade = slot->ShieldUpgrade;
	desc->m_EngineUpgrade = slot->EngineUpgrade;
	cLegoRacer* object;
	switch (desc->m_RacerType) {
	case tRacerTypeNormal:
	case tRacerTypeBonusGame:
	case tRacerTypeDinoBoss:
	case tRacerTypeXalaxBoss:
		object = new cAIObject0x4472c0(desc);
		break;
	case tRacerTypeMarsBoss:
		object = new cLegoMechRacer(desc);
		break;
	case tRacerTypeArcticBoss:
		object = new cLegoBergRacer(desc);
		break;
	default:
		object = 0;
		break;
	}
	object->m_pGhostCar = 0;
	if (desc->m_GhostMode != 0) {
		cRacerGhostCar* replay = new cRacerGhostCar(desc->m_GhostMode);
		object->m_pGhostCar = replay;
		if (replay != 0) {
			object->m_PartnerPlayer = replay->m_PartnerPlayer;
			object->m_GhostMode = replay->m_GhostMode;
			if ((desc->m_GhostMode & 0x18) == 0x10) {
				int value = gpRaceData->m_pRacer[desc->m_GhostMode & 3]->m_PhysicsGroup;
				object->m_PhysicsGroup = value;
				object->m_FadeValue = 1.0f;
			}
		}
	}
	object->InitialiseObject();
	return object;
}

// FUNCTION: LEGORACERS2 0x448980
void cLegoRacer::InitialiseObject()
{
	if (!GetControl().GetMemAlloced()) {
		m_pAiSupervisor = 0;
		if (gTheGameManager.GetGameState() == tGSRace) {
			m_pAiSupervisor = gTheGameManager.pRaceManager->m_pAiSupervisor;
		}
		else if (gTheGameManager.GetGameState() == tGSBattle) {
			m_pAiSupervisor = (cAISupervisor*) cObject::GetcObject(String24("AI Supervisor Battle"), 1, 0);
		}
		else if (gTheGameManager.GetGameState() == tGSBonus) {
			m_pAiSupervisor = (cAISupervisor*) cObject::GetcObject(String24("AI Supervisor Bonus"), 1, 0);
		}
		else if (gTheGameManager.GetGameState() == tGSFoyer) {
			m_pAiSupervisor = (cAISupervisor*) cObject::GetcObject(String24("AI Supervisor Explore"), 0, 0);
			if (m_pAiSupervisor == 0) {
				m_pAiSupervisor = (cAISupervisor*) cObject::GetcObject(String24("AI Supervisor Foyer"), 1, 0);
			}
		}
		gTheGameManager.AssignController(this);
		cController* record = gpControlInterface->GetController(this, 0, 0, 1);
		if (record) {
			cInputDevice* device = record->GetRealDevice();
			if (device) {
				device->SwitchForceFeedBack(1);
			}
		}
		if (gTheGameManager.pNetControl->m_Mode != eNetControlModeNone) {
			gpNetworkManager->RegisterController(m_NetworkID, gpControlInterface->GetController(this, 0, 0, 1));
		}
		if (m_pAiSupervisor != 0) {
			m_pAiObject = m_pAiSupervisor->RegisterObject(GetCurrentMobile(), m_AiObjectClass, 1);
		}
		LoadSounds();
		InitialiseShield();
	}
	cObject::InitialiseObject();
	m_ShieldTime = 0.0f;
	m_ShieldDuration = 0.0f;
	m_ShieldFade = 1.0f;
	ResetForcedTexture();
	ResetForcedMaterial();
	if (m_pAiSupervisor != 0) {
		m_pAiObject->InitialiseObject();
		cObjectControl& flags = m_pAiObject->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetNoAutoDelete(1);
		m_pAiSupervisor->SetAIObjectSleeping((cGeneralMobile*) m_pCurrentMobile, 1);
	}
	if (m_pCamera != 0) {
		m_pCamera->pTarget = m_pCurrentMobile;
	}
	int idx = m_RacerID;
	m_RacerFlags = 0;
	m_CameraFov = 90.0f;
	m_StartBoost = 0;
	sInitRacerData* setup = &gpRaceData->RacerData[idx];
	m_RacerType = setup->RacerType;
	SetRacerControl(setup->ControlType);
	m_ControlType = setup->ControlType;
	m_Surface.m_Drag = 0;
	m_Surface.m_Grip = 1.0f;
	m_Surface.m_EffectScale = 0;
	unsigned char zero = (unsigned char) FloatToInt(0.0f);
	m_Surface.m_Colour.Red = zero;
	m_Surface.m_Colour.Green = zero;
	m_Surface.m_Colour.Blue = zero;
	m_Surface.m_Colour.Alpha = zero;
	m_Surface.m_Type = 0;
	m_GripLoss = 0;
	m_MagnaTrack.Reset();
	m_MagnaTrack.m_pOwner = this;
	m_Rage = 0.0f;
	m_TorqueScale = 1.0f;
	m_RageBoost = 0.0f;
	m_RageRequested = 0.0f;
	m_HitTimer = 0.0f;
	m_WeaponFiredTimer = 0.0f;
	m_PitTimer = 0.0f;
	if (m_RacerControl != tRacerControlCopy) {
		m_FadeValue = 0;
	}
	m_RenderInAllCameras = 1;
	m_ControlData = cControlData();
	m_AiControlData = cControlData();
	m_EdgeControlData.Clear();
	m_AiEdgeControlData.Clear();
	m_PositionOffset = Vector(0.0f, 0.0f, 0.0f);
	m_Tilt = sAIQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	eGameStateType mode = gTheGameManager.GetGameState();
	if (mode == tGSRace) {
		FreezePlayer(1);
	}
	if (mode != tGSFoyer) {
		char name[24];
		if (gTheGameManager.GetGameState() == tGSRace) {
			sprintf(name, "Track %d Pos %d", gpRaceData->TrackID, setup->StartGridPos);
		}
		else if (gTheGameManager.GetGameState() == tGSBattle) {
			sprintf(name, "Battle Pos %d", setup->StartGridPos);
		}
		else if (m_RacerID == 0) {
			sprintf(name, "Bonus Start");
		}
		else {
			sprintf(name, "Guard Pos %i", m_RacerID);
		}
		if (HasCommandLineSwitch("/startpos") != 0) {
			GetCommandLineSwitchString("/startpos", name, 0x17);
		}
		cRaceStartPos* start = (cRaceStartPos*) cObject::GetcObject(String24(name), 1, 0);
		Vector position = start->m_Pos;
		if (m_RacerType == tRacerTypeMarsBoss) {
			position.y = position.y + 10.0f;
		}
		SetPosition(position, 1);
		SetOrientation(start->m_Rot, 1);
		if (mode == tGSRace) {
			cGeneralMobile* driver = (cGeneralMobile*) m_pCurrentMobile;
			m_pRaceProgress = gTheGameManager.pRaceManager->m_pCheckPointSupervisor->RegisterObject(driver, 1);
		}
	}
	else {
		SetRacerControl(tRacerControlHuman);
		if (m_pCamera != 0) {
			m_SnapCamera = 1;
		}
		FreezePlayer(0);
	}
	sBrickCreationInfo* brick = setup->Bricks.GetLastBrick();
	gTheGameManager.pUniqueBlocksManager->FindSeatPosition(brick->UniqueID, brick->UniqueRotation, setup->SeatPos, 0);
	m_FollowCamera.m_Eye = Vector(0.0f, 200.0f, 0.0f);
	m_TopDownSwitchCount = 0;
	m_TopDownView = 1;
	cLegoRacer::m_CDMutedForFanfare = 0.0f;
	cLegoRacer::m_CDOrigVolBeforeMute = 0.0f;
	cLegoRacer::m_pCDMuteLastRacer = 0;
	if (m_pGhostCar != 0) {
		m_pGhostCar->ResetGhostCar(this);
	}
	if (m_RacerControl != tRacerControlHuman) {
		m_ForceFeedback.m_pDevice = 0;
		return;
	}
	cController* record = gpControlInterface->GetController(this, 0, 0, 1);
	if (record == 0) {
		m_ForceFeedback.m_pDevice = 0;
		return;
	}
	cInputDevice* device = record->GetRealDevice();
	if (device == 0) {
		m_ForceFeedback.m_pDevice = 0;
		return;
	}
	m_ForceFeedback.m_pDevice = device->IsAForceFeedbackDevice() ? device : 0;
}

// FUNCTION: LEGORACERS2 0x448f40
void cLegoRacer::ShutDownObject()
{
	if (m_pAiObject) {
		m_pAiObject->ShutDownObject();
	}
	ShutdownShield();
	cObject::ShutDownObject();
	RemoveSounds();
	cController* record = gpControlInterface->GetController(this, 0, 0, 1);
	if (record) {
		cInputDevice* device = record->GetRealDevice();
		if (device) {
			device->RemoveAllForces();
			device->SwitchForceFeedBack(0);
		}
	}
	gTheGameManager.UnassignController(this);
	if (m_pAiObject) {
		delete m_pAiObject;
	}
}

// FUNCTION: LEGORACERS2 0x448fc0
int cLegoRacer::UpdateObject(float p_time)
{
	int i;
	if (m_ForceFeedback.m_pDevice == 0 && m_RacerControl == tRacerControlHuman) { // PLUS: a pad that came during the race
		cController* record = gpControlInterface->GetController(this, 0, 0, 1);
		cInputDevice* device = record ? record->GetRealDevice() : 0;
		if (device && device->IsAForceFeedbackDevice()) {
			device->SwitchForceFeedBack(1);
			m_ForceFeedback.m_pDevice = device;
		}
	}
	if (m_RacerControl != tRacerControlHuman && m_RacerControl != tRacerControlNetwork) {
		if (m_ControlType == tRacerControlHuman) {
			cControlData state;
			gpControlInterface->ReadController(this, state, 0, 1);
			m_EdgeControlData.CalculateEdgeValues(state);
			m_ControlData = state;
		}
		else {
			m_EdgeControlData.Clear();
			m_ControlData = cControlData();
		}
	}
	else {
		cControlData state;
		gpControlInterface->ReadController(this, state, 0, 0);
		m_EdgeControlData.CalculateEdgeValues(state);
		m_ControlData = state;
	}
	int mode = m_RacerControl;
	if (mode != tRacerControlHuman && mode != tRacerControlNetwork && mode != tRacerControlCopy) {
		cControlData state;
		cAIObject* agent = m_pAiSupervisor->GetAIObject(GetCurrentMobile());
		state = agent->m_Input;
		m_AiEdgeControlData.CalculateEdgeValues(state);
		m_AiControlData = state;
	}
	else {
		m_AiEdgeControlData.Clear();
		m_AiControlData = cControlData();
		cRacerGhostCar* replay = m_pGhostCar;
		if (replay != 0) {
			if (replay->m_GhostMode == tGhostModePlayback) {
				if (replay->m_Playing == 1) {
					replay->OverlayGhostDataForFrame(this);
					SetPosition(m_pGhostCar->m_Pos, 1);
					SetOrientation(m_pGhostCar->m_Rot, 1);
				}
			}
			else {
				Vector* position = GetPosition();
				m_pGhostCar->m_Pos = *position;
				Quaternion* rotation = GetOrientation();
				m_pGhostCar->m_Rot = *rotation;
				m_pGhostCar->GenerateGhostDataForFrame();
				unsigned int flags = m_pRaceProgress->GetStateFlags();
				if ((flags & 4) != 0) {
					// char copy + if/else (as 0x410d70): keeps the original's `movsx; and 8; shr 3`
					char c = flags;
					int lap;
					if (c & 8) {
						lap = 1;
					}
					else {
						lap = 0;
					}
					m_pGhostCar->GhostLapChecker(lap);
				}
			}
		}
	}
	UpdateShield();
	m_MagnaTrack.Update();
	Tour::UpdateRacer(this, p_time); // PLUS
	CheckRage(p_time);
	if (m_HitTimer > 0.0f) {
		m_HitTimer = m_HitTimer - p_time;
		if (m_HitTimer < 0.0f) {
			m_HitTimer = 0.0f;
			m_RacerFlags = m_RacerFlags & 0xfffffffd;
		}
	}
	CountDown(m_WeaponFiredTimer, p_time);
	CountDown(m_PitTimer, p_time);
	if (m_GripLoss > 0.0f) {
		m_GripLoss -= p_time * 0.4f;
		if (m_GripLoss < 0.0f) {
			m_GripLoss = 0;
		}
	}
	unsigned int flags;
	if (m_RacerControl == tRacerControlHuman && (GetControlData(0)->m_Buttons[1] & 0x40) != 0) {
		flags = m_RacerFlags | 0x100;
	}
	else {
		flags = m_RacerFlags & 0xfffffeff;
	}
	m_RacerFlags = flags;
	if (cLegoRacer::m_CDMutedForFanfare > 0.0f && this == cLegoRacer::m_pCDMuteLastRacer) {
		cLegoRacer::m_CDMutedForFanfare = cLegoRacer::m_CDMutedForFanfare - p_time;
		if (cLegoRacer::m_CDMutedForFanfare <= 0.0f) {
			cLegoRacer::m_CDMutedForFanfare = 0.0f;
			cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
			sound->CdSetVol(cLegoRacer::m_CDOrigVolBeforeMute, cLegoRacer::m_CDOrigVolBeforeMute);
			cLegoRacer::m_CDOrigVolBeforeMute = 0.0f;
			cLegoRacer::m_pCDMuteLastRacer = 0;
		}
	}
	unsigned int bits;
	if (m_pRaceProgress != 0 && ((bits = m_pRaceProgress->GetStateFlags()) & 1) != 0) {
		char c = bits;
		int bit2;
		if (c & 4) {
			bit2 = 1;
		}
		else {
			bit2 = 0;
		}
		cLegoAIObject* ai = (cLegoAIObject*) m_pAiSupervisor->GetAIObject(GetCurrentMobile());
		// UNSURE-FORM: one pointer per call, both read after GetAIObject.
		cGeneralMobile* car = GetCurrentMobile();
		cGeneralMobile* body = GetCurrentMobile();
		Quaternion* rotation = car->GetQuaternion();
		Vector* position = body->GetPosition();
		ai->m_SavedPos2 = *position;
		ai->m_SavedRot2 = *rotation;
		cAISection** track = &ai->m_pSection;
		if (*track != 0) {
			ai->m_pLastSection = *track;
			ai->m_LastQuad = ai->m_Quad;
			ai->m_pSupervisor->FindWhereIAm(track, &ai->m_Quad, *ai->m_pCar->GetPosition());
			Matrix* matrix = ai->m_pCar->GetRotationMat();
			int index = ai->m_Quad;
			cAISection* t = *track;
			Vector forward = Vector(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
			if (forward.Dot(t->m_Quads[index].m_Dir) < 0.9f) {
				Vector none;
				Vector up;
				// Vector::Set at both (cln1): the 2 inline sites the INLINE-PADs stood for (record 5 calls SetAxis).
				up.Set(0.0f, 1.0f, 0.0f);
				none.Set(0.0f, 0.0f, 0.0f);
				ai->m_SavedPos2 = t->m_Quads[index].m_Pos;
				ai->m_SavedPos2.y = ai->m_SavedPos2.y + 0.5f;
				ai->m_SavedRot2.CreateLineOfSightOri(t->m_Quads[index].m_Dir, none, up, 0);
			}
		}
		ai->m_ReverseCount = 0;
		ai->m_HasSaved2 = 1;
		// One PlaySound call (PS2: a single call after an `s0 != -1` test). c2 threads the -1 test on every edge
		// where `sound` is a constant (THREAD-1), so each arm reaches the call directly and the 20-byte
		// call + epilogue tail is copied into each arm (TAIL-DUP); the 2/3 arms are if/else of constants so the
		// threading sees them before c2 if-converts them to `setne; add 2` (a `(x != 1) + 2` keeps the -1 test).
		int sound = -1;
		if (m_RacerControl != tRacerControlHuman) {
			if (m_ControlType == tRacerControlHuman && m_pRaceProgress->GetLap() > m_pRaceProgress->GetNumLaps() && bit2 != 0) {
				if (m_pRaceProgress->GetRacePosition() == 1) {
					sound = cLegoRacer::tSoundWin;
				}
				else {
					sound = cLegoRacer::tSoundLose;
				}
			}
		}
		else {
			if (bit2 != 0) {
				cCheckPointObjectInfo* progress = m_pRaceProgress;
				if (progress->GetLap() == progress->GetNumLaps()) {
					sound = cLegoRacer::tSoundFinalLap;
				}
				else if (m_pRaceProgress->GetLap() > m_pRaceProgress->GetNumLaps()) {
					if (m_pRaceProgress->GetRacePosition() == 1) {
						sound = cLegoRacer::tSoundWin;
					}
					else {
						sound = cLegoRacer::tSoundLose;
					}
				}
			}
			if (sound == -1 && (m_pRaceProgress->GetStateFlags() & 2) == 0) {
				sound = cLegoRacer::tSoundCheckpoint;
			}
		}
		if (sound != -1) {
			PlaySound((eRacerSounds) sound);
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x449640
void cLegoRacer::SetRacerControl(int p_mode)
{
	if (m_RacerControl != tRacerControlComputer && p_mode == tRacerControlComputer) {
		cLegoAIObject* driver = (cLegoAIObject*) m_pAiSupervisor->GetAIObject(GetCurrentMobile());
		driver->SwitchingToAIControl();
	}
	m_RacerControl = p_mode;
	if (gTheGameManager.GetGameState() != tGSFoyer) {
		m_pAiSupervisor->SetAIObjectSleeping((cGeneralMobile*) m_pCurrentMobile, 0);
	}
}

// PLUS: online: the player has left during the race, so the car goes too. The racer stays in all tables, last in the order;
// everything that looks for racers asks HasLeftRace or finds nothing here.
void cLegoRacer::LeaveRace()
{
	cWeaponsManager* weapons = GetWeaponsManager();
	cLegoWeapon* held;
	while ((held = weapons->DoesRacerHaveAWeapon(this)) != 0) { // what he has fired already goes on
		held->DeactivateWeapon();
	}
	SetRacerControl(tRacerControlComputer);
	m_RacerFlags |= 0x10000;
	SetIgnoreControllerInputs(1); // his computer driver sleeps
	m_Rage = m_RageBoost = m_RageRequested = 0.0f;
	m_ShieldDuration = 0.0f;
	m_HitTimer = 0.0f;
	gTheGameManager.pRaceManager->m_pCheckPointSupervisor->WithdrawRacer(m_pRaceProgress);
}

// PLUS
void cLegoRacer::TakeCamera(cLegoRacer* p_from)
{
	cCamera* camera = p_from->m_pCamera;
	if (camera == 0 || p_from == this) {
		return;
	}
	p_from->m_pCamera = 0;
	m_pCamera = camera;
	camera->pTarget = m_pCurrentMobile;
	camera->JustTeleported = 2;
	m_SnapCamera = 1;
	cHUDManager* huds = gTheGameManager.pHUDManager;
	for (int i = 0; huds && i < huds->NumHUDs; i++) {
		cHUD* hud = huds->pHUDs[i];
		if (hud && hud->pRacer == p_from) {
			hud->pRacer = this;
			hud->pCPObjectInfo = m_pRaceProgress;
			hud->RageValue = m_Rage;
			hud->ArrowMode = 0; // at the car (hud.cpp)
			hud->ArrowTimer = 0;
		}
	}
}

// FUNCTION: LEGORACERS2 0x4496a0
void cLegoRacer::FreezePlayer(int p_flag)
{
	if (p_flag) {
		KillPlayerMotion();
	}
	SetIgnorePlayerInputs(p_flag);
	StopPlayerMoving(p_flag);
}

// FUNCTION: LEGORACERS2 0x4496d0
void cLegoRacer::ChangeCurrentMobile(cGeneralMobile* p_a, cGeneralMobile* p_b)
{
	if (gTheGameManager.GetGameState() != tGSFoyer) {
		m_pAiSupervisor->ChangeRegisteredObject(p_a, p_b);
		if (gTheGameManager.GetGameState() == tGSRace) {
			gTheGameManager.pRaceManager->m_pCheckPointSupervisor->ChangeRegisteredObject(p_a, p_b);
		}
	}
	m_pCurrentMobile = p_b;
}

// FUNCTION: LEGORACERS2 0x449730
void cLegoRacer::StartSequenceInitiated()
{
	cLegoAIObject* driver = (cLegoAIObject*) m_pAiSupervisor->GetAIObject(GetCurrentMobile());
	driver->StartSequenceInitiated();
}

// FUNCTION: LEGORACERS2 0x449750
int cLegoRacer::ProcessNormalRacerCamera(cCamera* p_camera, int& p_result, float p_distance, float p_height, float p_lookUp, float p_eyeUp)
{
	if (cCinematicDirector::Instance()->GetViewportState(NetLocalRacer() < 0 ? m_RacerID : 0) == tViewportDirected) {
		return 0;
	}
	if (PlusPlane::Camera(this, p_camera)) { // PLUS
		p_result = 1;
		return 1;
	}
	float raise;		// also the sideways offset below: one variable in the original
	// The car (m_currentMobile) is re-read at every use in the original.
	if ((GetActiveCheats() & (1 << tLegoCheatTopDown)) != 0) {
		Vector position = *((cGeneralMobile*) m_pCurrentMobile)->GetPosition();
		cReverbAreaManager* reverb = gTheGameManager.pReverbAreaManager;
		intptr_t blocked = (intptr_t) reverb->GetReverbArea(position); // PORT
		int cond = 0 == blocked && 0 == (m_RacerFlags & 4);
		if (cond != m_TopDownView) {
			if (++m_TopDownSwitchCount >= 5) {
				m_TopDownSwitchCount = 0;
				m_TopDownView = m_TopDownView == 0;
				m_SnapCamera = 1;
			}
		}
		else if (0 < m_TopDownSwitchCount) {
			m_TopDownSwitchCount = m_TopDownSwitchCount - 1;
		}
		if (m_TopDownView != 0) {
			Vector dir;
			dir.x = -1.0f;
			dir.y = 0.0f;
			dir.z = 0.0f;
			if (gpRaceData->RaceType != tRaceTypeBonusGame && gpRaceData->RaceType != tRaceTypeBattle) {
				int track = gpRaceData->WorldID;
				if (track == tWorldMars) {
					dir.x = 1.0f;
				}
				else if (track == tWorldArctic || track == tWorldDino || track == tWorldXalax) {
					dir.x = 0.0f;
					dir.z = 1.0f;
				}
			}
			Vector target = position;
			Vector* vel = &((cGeneralMobile*) m_pCurrentMobile)->GetVel();
			p_distance = ((vel->GetLength() * g_mpsToMph) * 0.4f) + 24.0f;
			if (gpRaceData->WorldID == tWorldDino && p_distance > 32.0f) {
				p_distance = 32.0f;
			}
			target.y = target.y + p_distance;
			p_camera->PointAtThereFromHere(target, position, dir);
			Matrix* matrix = ((cGeneralMobile*) m_pCurrentMobile)->GetRotationMat();
			Vector right;
			right.Set(matrix->m[0][0], matrix->m[1][0], matrix->m[2][0]);
			raise = (right.z * p_distance) * 0.5f;
			right.x = (right.x * p_distance) * 0.66666f;
			if (gpRaceData->GameType == tGameTypeSplitScreen && NetLocalRacer() < 0) { // PLUS
				raise = raise * 0.5f;
				right.x = right.x * 0.5f;
			}
			if ((m_RacerFlags & 0x100) == 0) {
				target.x = target.x - raise;
				target.z = target.z + right.x;
			}
			else {
				target.x = target.x + raise;
				target.z = target.z - right.x;
			}
			if (m_SnapCamera != 0) {
				m_SnapCamera = 0;
			}
			else {
				target *= 0.1f;
				m_FollowCamera.m_Eye *= 0.9f;
				target += m_FollowCamera.m_Eye;
			}
			p_camera->SetPosition(target);
			Vector* prev = &m_FollowCamera.m_Eye;
			*prev = target;
			const Vector* eye = p_camera->GetPosition();
			prev->x = eye->x;
			prev->y = eye->y;
			prev->z = eye->z;
			Vector* delta = &m_FollowCamera.m_Delta;
			*delta = target;
			*delta -= position;
			p_result = 1;
			return 1;
		}
	}
	if (gpRaceData->GameType == tGameTypeSplitScreen && NetLocalRacer() < 0) { // PLUS
		p_height = p_height * 0.7f;
	}
	switch (gTheGameManager.GetGameState()) {
	case tGSRace:
		if (gTheGameManager.pRaceManager->m_State < tRaceManagerStateRacing) {
			p_distance = p_distance * 1.5f;
			p_height = 0.0f;
		}
		break;
	case tGSBattle:
		if (gTheGameManager.pBattleManager->m_State < tBattleStatePlaying) {
			p_distance = p_distance * 1.5f;
			p_height = 0.0f;
		}
		break;
	}
	Vector pos = *((cGeneralMobile*) m_pCurrentMobile)->GetPosition();
	Matrix* matrix = ((cGeneralMobile*) m_pCurrentMobile)->GetRotationMat();
	Vector forward;
	forward.Set(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
	Vector up;
	up.Set(matrix->m[0][1], matrix->m[1][1], matrix->m[2][1]);
	Vector lift;
	lift.x = 0.0f;
	lift.y = 1.0f;
	lift.z = 0.0f;
	if ((m_RacerFlags & 4) != 0) {
		float s = m_MagnaTrack.m_Fade;
		if (s == 1.0f) {
			lift = up;
		}
		else {
			lift *= 1.0f - s;
			lift.AddScaled(up, s);
			lift.Normalise();
		}
	}
	if (forward == lift) {
		forward = Vector(0.0f, 0.0f, -1.0f);
	}
	else {
		m_FollowCamera.m_Forward = forward;
	}
	pos.x = lift.x * 3.0f + pos.x;
	pos.y = lift.y * 3.0f + pos.y;
	pos.z = lift.z * 3.0f + pos.z;
	Vector* prev = &m_FollowCamera.m_Eye;
	int snap = m_SnapCamera;
	Vector current = *prev;
	if (p_lookUp != 0.0f || p_eyeUp != 0.0f) { // PLUS: the eye follows as a car's, then goes up
		pos.AddScaled(lift, p_lookUp);
		current.AddScaled(lift, -p_eyeUp);
	}
	raise = (p_distance * p_height) * 0.5f;
	Vector want;
	want.SetScaled(forward, -p_distance);
	want.AddScaled(up, raise);
	want += pos;
	Vector offset = want;
	// Snap puts the eye at the wanted place; otherwise the eye follows it and is kept within range of the target.
	if (snap != 0) {
		m_SnapCamera = 0;
		current = want;
	}
	else {
		offset -= current;
		Vector* vel = &((cGeneralMobile*) m_pCurrentMobile)->GetVel();
		float blend = 0.04f;
		float along = forward.Dot(*vel);
		if (along < 0.0f) {
			blend = along * -0.01f;
			if (blend > 0.4f) {
				blend = 0.4f;
			}
			blend = blend + 0.04f;
		}
		offset *= blend;
		current += offset;
		Vector rel = current;
		rel -= pos;
		float length = sqrtf(rel.DotXYZ(rel)); // PORT: grouped as the original (x + y + z), not as GetLength
		if (length > p_distance * 1.5f) {
			rel *= (p_distance * 1.5f) / length;
		}
		current = pos;
		current += rel;
	}
	want = current;
	if (p_eyeUp != 0.0f) {
		want.AddScaled(lift, p_eyeUp); // PLUS
	}
	p_camera->PointAtThereFromHere(want, pos, lift);
	*prev = *p_camera->GetPosition();
	if ((m_RacerFlags & 0x100) != 0) {
		// the original overwrites want with the eye and pos with the look-at point, and the final
		// offset below is taken from the overwritten values
		want = pos;
		pos = want;
		want.AddScaled(lift, 3.0f);
		pos.AddScaled(forward, -10.0f);
		p_camera->PointAtThereFromHere(want, pos, lift);
	}
	unsigned int cheats = GetActiveCheats();
	if ((cheats & (1 << tLegoCheatWideAngleCam)) != 0 && (cheats & (1 << tLegoCheatTopDown)) == 0) {
		Vector* v = &((cGeneralMobile*) m_pCurrentMobile)->GetVel();
		float speed = (SquareRoot(v->DotXYZ(*v)) * g_mpsToMph) * 0.0076923077f; // PORT: grouped as the original
		if (1.0f < speed) {
			speed = 1.0f;
		}
		float fov = (speed * 50.0f + 90.0f) * 0.25f + m_CameraFov * 0.75f;
		m_CameraFov = fov;
		p_camera->Zoom = fov;
		Vector* delta = &m_FollowCamera.m_Delta;
		*delta = want;
		*delta -= pos;
		p_result = 1;
		return 1;
	}
	p_camera->Zoom = 90.0f;
	Vector* delta = &m_FollowCamera.m_Delta;
	*delta = want;
	*delta -= pos;
	p_result = 1;
	return 1;
}

// FUNCTION: LEGORACERS2 0x44a160
void cLegoRacer::UpdateRage(float p_time)
{
	p_time = p_time + m_Rage;
	m_Rage = p_time;
	if (p_time > 1.0f) {
		m_Rage = 1.0f;
		return;
	}
	if (p_time < 0.0f) {
		m_Rage = 0.0f;
	}
}

// FUNCTION: LEGORACERS2 0x44a1b0
void cLegoRacer::CheckRage(float p_time)
{
	if (m_RageRequested != 0.0f) {
		if (m_Rage != 0.0f && m_RageBoost == 0.0f) {
			if (m_Rage == 1.0f) {
				m_RageBoost = 0.5f;
			}
			else {
				m_RageBoost = 0.25f;
			}
		}
		if (m_Rage > 0.0f) {
			m_Rage = m_Rage - p_time * Tour::BoostDrain(this); // PLUS: 0.2 without the NITRO card
			if (m_Rage <= 0.0f) {
				m_Rage = 0.0f;
				m_RageBoost = 0.0f;
			}
		}
	}
	else {
		m_RageBoost = 0.0f;
	}
	m_RageRequested = 0.0f;
}

// FUNCTION: LEGORACERS2 0x44a280
void cLegoRacer::ProcessMessage(String24& p_name, void* p_data)
{
	const String24* name = &p_name;
	if (*name == LRMSG_HitPickup) {
		if (m_pGhostCar == 0 || m_pGhostCar->m_GhostMode != tGhostModePlayback) {
			sAIMessage message;
			message.m_pRacer = this;
			message.m_pPickup = (void*) p_data;
			GetWeaponsManager()->ProcessMessage(LRMSG_PlayerWantsWeapon, &message);
		}
	}
	if (*name == LRMSG_HitRacer) {
		if (gTheGameManager.GetGameState() == tGSBonus) {
			// PORT: called by name. A slot number counted in the original's table is one short in clang's.
			gTheGameManager.pBonusGameManager->DropAllPickups();
			return;
		}
		cLegoWeapon* entity = GetWeaponsManager()->DoesRacerHaveAWeapon(this);
		if (entity == 0) {
			return;
		}
		entity->ProcessMessage(LRMSG_HitRacer, (void*) p_data);
		return;
	}
	if (*name == LRMSG_HitGoldenBrick) {
		if (m_RacerControl == tRacerControlHuman) {
			PlaySound(tSoundGold);
			gTheGameManager.pStoryManager->GoldenBrickCollected((cGoldenBrick*) p_data);
		}
	}
	if (*name == LRMSG_HitBonusVortex) {
		if (m_RacerControl == tRacerControlHuman) {
			gTheGameManager.pStoryManager->BonusVortexActivated((cBonusVortex*) p_data);
		}
	}
	if (*name == LRMSG_HitByCorkScrew) {
		HitRacerWithWeapon(4, 255.0f, 0);
	}
	if (*name == LRMSG_HitBySlizer) {
		HitRacerWithWeapon(5, 0.0f, 0);
		((cLegoAIObject*) p_data)->PinkMe();
	}
	if (*name == LRMSG_HitByBloodhound) {
		HitRacerWithWeapon(3, 170.0f, 0);
	}
	if (*name == LRMSG_HitIceSpike) {
		HitRacerWithWeapon(9, 200.0f, 0);
	}
	if (*name == LRMSG_HitBonusPickup) {
		if (m_RacerControl == tRacerControlHuman) {
			gTheGameManager.pBonusGameManager->ProcessPickup((void*) p_data);
		}
	}
}

// FUNCTION: LEGORACERS2 0x44a4c0
void cLegoRacer::BeginCutScene()
{
	int old = m_Mode;
	m_Mode = 5;
	m_ModeBeforeCutScene = old;
}

// FUNCTION: LEGORACERS2 0x44a4e0
void cLegoRacer::EndCutScene()
{
	m_Mode = m_ModeBeforeCutScene;
}

// PLUS: a car is held through its control flags (StopPlayerMoving) and its steering reads the ignore flag; a walker has
// neither, so a played one gets no input while either is set.
cControlData cLegoRacer::GetWalkerInput()
{
	cControlData input = *GetControlData(0);
	if (m_RacerControl == tRacerControlHuman && (m_RacerFlags & 0x201) != 0) {
		input = cControlData();
	}
	return input;
}

// PLUS: called every frame by the walker classes for a played walker.
void cLegoRacer::UpdatePlayedWalker()
{
	PlusWalker::Body = (cGeneralMobile*) m_pCurrentMobile;
	// Back on the track when off the world, as cLegoNormalRacer::UpdateObject does for a car.
	cLegoAIObject* driver = (cLegoAIObject*) m_pAiSupervisor->GetAIObject(GetCurrentMobile());
	cKillSphereSupervisor* world = gTheGameManager.pKillSphereSupervisor;
	if (world && world->TestPosition(*m_pCurrentMobile->GetPosition())) {
		driver->PinkMe();
	}
	cTerrain2* terrain = gpRaceData->m_pBaseTerrain;
	if (terrain) {
		int xMin;
		int zMin;
		int xMax;
		int zMax;
		if (!terrain->GetTerrainCoverage(*(m_pCurrentMobile->GetPosition()), 6.0f, xMin, zMin, xMax, zMax)) {
			driver->PinkMe();
		}
	}

	// The fire button: the weapon from a pickup.
	if (m_RacerControl != tRacerControlHuman || (m_RacerFlags & 0x201) != 0
		|| !(GetEdgeControlData(0)->EdgeButtons & 8)) {
		return;
	}
	cWeaponsManager* weapons = gTheGameManager.pWeaponsManager;
	if (weapons->DoesRacerHaveAWeapon(this)) {
		weapons->ProcessMessage(LRMSG_PlayerFiresWeapon, this);
	}
}

// FUNCTION: LEGORACERS2 0x44a4f0
cControlData* cLegoRacer::GetControlData(int p_flag)
{
	if (p_flag || m_RacerControl == tRacerControlHuman || m_RacerControl == tRacerControlNetwork) {
		return &m_ControlData;
	}
	return &m_AiControlData;
}

// FUNCTION: LEGORACERS2 0x44a520
sEdgeControlData* cLegoRacer::GetEdgeControlData(int p_flag)
{
	if (p_flag || m_RacerControl == tRacerControlHuman || m_RacerControl == tRacerControlNetwork) {
		return &m_EdgeControlData;
	}
	return &m_AiEdgeControlData;
}

// FUNCTION: LEGORACERS2 0x44a550
void cLegoRacer::SetIgnoreControllerInputs(int p_flag)
{
	p_flag |= HasLeftRace(); // PLUS
	if (p_flag != 0) {
		m_RacerFlags = m_RacerFlags | 1;
	}
	else {
		m_RacerFlags = m_RacerFlags & 0xfffffffe;
	}
	if (gTheGameManager.GetGameState() != tGSFoyer) {
		m_pAiSupervisor->SetAIObjectSleeping((cGeneralMobile*) m_pCurrentMobile, p_flag);
	}
}

// FUNCTION: LEGORACERS2 0x44a590
cRacerGhostCar::cRacerGhostCar(unsigned int p_flags)
{
	m_Playing = 0;
	m_GhostMode = (p_flags >> 3) & 3;
	m_PartnerPlayer = p_flags & 3;
	m_Frame = 0;
	m_EntryIndex = 0;
	m_numRecorded = 0;
}

// FUNCTION: LEGORACERS2 0x44a5c0
void cRacerGhostCar::ResetGhostCar(cLegoRacer* p_object)
{
	m_Playing = 0;
	m_Frame = 0;
	m_EntryIndex = 0;
	m_numRecorded = 0;
	if (m_GhostMode == tGhostModePlayback) {
		p_object->m_FadeValue = 1.0f;
	}
}

// FUNCTION: LEGORACERS2 0x44a5f0
void cRacerGhostCar::OverlayGhostDataForFrame(cLegoRacer* p_object)
{
	unsigned int count = m_EntryIndex;
	if (count == m_numRecorded) {
		m_Playing = 0;
		p_object->m_FadeValue = 1.0f;
	}
	else {
		unsigned int step = count >= m_numRecorded - 1 ? m_LastStep : 3;
		if (m_Frame % step == 0) {
			Vector* position = &m_Entries[count].m_Pos;
			m_Pos = *position;
			m_Rot = m_Entries[count].m_Rot;
			m_EntryIndex = m_EntryIndex + 1;
		}
		else {
			Quaternion current;
			current = m_Entries[count].m_Rot;
			Quaternion previous;
			previous = m_Entries[m_EntryIndex - 1].m_Rot;
			float t = (float) (int) (m_Frame % step) / (float) (int) step;
			m_Pos.LinearInterpolation(m_Entries[m_EntryIndex].m_Pos, m_Entries[m_EntryIndex - 1].m_Pos, t);
			m_Rot.LinearInterpolatation(current, previous, t);
			p_object->m_FadeValue = 0.75f;
		}
		m_Frame = m_Frame + 1;
	}
}

// FUNCTION: LEGORACERS2 0x44a710
void cRacerGhostCar::GenerateGhostDataForFrame()
{
	if (gTheGameManager.pRaceManager->m_State == tRaceManagerStateRacing && m_EntryIndex < 18000) {
		if (m_Frame % 3 == 0) {
			m_Entries[m_EntryIndex].m_Pos = m_Pos;
			cCompressedQuat* packed = &m_Entries[m_EntryIndex].m_Rot;
			m_EntryIndex = m_EntryIndex + 1;
			*packed = m_Rot;
		}
		m_Frame = m_Frame + 1;
	}
}

// FUNCTION: LEGORACERS2 0x44a780
void cRacerGhostCar::GhostLapChecker(int p_save)
{
	cRacerGhostCar* target;
	char* copyDestination;
	if (m_GhostMode == tGhostModeRecord) {
		m_LastStep = m_Frame % 3;
		if (m_LastStep == 0) {
			m_LastStep = 3;
		}
		target = gpRaceData->m_pRacer[m_PartnerPlayer]->m_pGhostCar;
		if (m_EntryIndex < 18000) {
			m_numRecorded = m_EntryIndex;
			m_Entries[m_EntryIndex].m_Pos = m_Pos;
			cCompressedQuat* packed = &m_Entries[m_EntryIndex].m_Rot;
			*packed = m_Rot;
			if (p_save == 1) {
				intptr_t source = (intptr_t) &m_Entries; // PORT: the original reuses p_save
				copyDestination = (char*) &target->m_Entries;
				COPY_VARS(copyDestination, source, 0x46500, copyReplay);
				target->m_numRecorded = m_numRecorded;
				target->m_LastStep = m_LastStep;
			}
		}
		target->m_Playing = 1;
		target->m_Frame = 0;
		target->m_EntryIndex = 0;
		m_numRecorded = 0;
		m_Frame = 0;
		m_EntryIndex = 0;
	}
}

// FUNCTION: LEGORACERS2 0x44a870
int cLegoRacer::GetCinematicInterestRating()
{
	if (HasLeftRace()) { // PLUS
		return -1;
	}
	cLegoWeapon* entity = GetWeaponsManager()->DoesRacerHaveAWeapon(this);
	if (entity != 0 && entity->m_Kind == tWeaponStealth) {
		return 0;
	}
	if (m_HitTimer > 0.0f) {
		return 10;
	}
	if (m_WeaponFiredTimer > 0.0f) {
		return 9;
	}
	if (m_RageRequested != 0.0f) {
		return 6;
	}
	if (m_PitTimer > 0.0f) {
		return 5;
	}
	if (m_Mode != tRacerModeOnFoot) {
		return m_pRaceProgress->GetRacePosition() != 1 ? 4 : 7;
	}
	return 3;
}

// FUNCTION: LEGORACERS2 0x44a920
void cLegoRacer::LoadSounds()
{
	static String24 RacerSoundNames[6] = {
		String24("RacerSoundCheckPoint"), String24("RacerSoundFinalLap"),    String24("RacerSoundWin"),
		String24("RacerSoundLose"),       String24("RacerSoundGoldenBrick"), String24("RacerSoundCarBonus"),
	};
	static const char* s_files[6] = {
		"Game Data\\sounds\\common\\Checkpt.vag",
		"Game Data\\sounds\\fanfare\\ff_flap.vag",
		"Game Data\\sounds\\fanfare\\ff_win.vag",
		"Game Data\\sounds\\fanfare\\ff_lose.vag",
		"Game Data\\sounds\\fanfare\\ff_gold.vag",
		"Game Data\\sounds\\fanfare\\ff_carbo.vag",
	};
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	for (int i = 0; i < 6; i++) {
		bool silent = m_ControlType != tRacerControlHuman || (i == 4 && gpRaceData->AdventureMode == 0);
		if (silent) {
			m_Sounds[i] = 0;
		}
		else {
			sFileName file(s_files[i]);
			sInitSoundEffect desc(RacerSoundNames[i], file, GetName());
			sound->SfxAddSound(&desc, this, 0);
			cSoundVoice* voice = sound->SfxGetSound(this, &RacerSoundNames[i]);
			m_Sounds[i] = voice;
			float volume = 0.75f;
			if (i != 0) {
				volume = 1.0f;
			}
			voice->SetPriority(6);
			m_Sounds[i]->SetVol(volume, volume);
			m_Sounds[i]->SetFlags(0x100);
		}
	}
}

// FUNCTION: LEGORACERS2 0x44ab90
void cLegoRacer::RemoveSounds()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	cSoundVoice** voice = &m_Sounds[5];
	int i = 6;
	do {
		if (*voice != 0) {
			sound->SfxRemoveSound(*voice);
			*voice = 0;
		}
		voice--;
		i--;
	} while (i != 0);
}

// FUNCTION: LEGORACERS2 0x44abd0
void cLegoRacer::PlaySound(eRacerSounds p_index) const
{
	cSoundVoice* voice = m_Sounds[p_index];
	if (voice != 0) {
		voice->StartSound();
	}
	float level;
	switch (p_index) {
	case tSoundWin:
		level = 3.9f;
		break;
	case tSoundLose:
		level = 3.6f;
		break;
	case tSoundFinalLap:
		level = 1.4f;
		break;
	case tSoundGold:
		level = 5.0f;
		break;
	case tSoundCarBonus:
		level = 2.55f;
		break;
	default:
		return;
	}
	if (cLegoRacer::m_CDMutedForFanfare == 0.0f) {
		cLegoRacer::m_CDMutedForFanfare = level;
		cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
		float left;
		sound->CdGetVol(&left, &left);
		float volume = 0.11f;
		cLegoRacer::m_CDOrigVolBeforeMute = left;
		if (left < 0.11f) {
			volume = left;
		}
		cLegoRacer::m_pCDMuteLastRacer = (cLegoRacer*) this;
		sound->CdSetVol(volume, volume);
		return;
	}
	if (level > cLegoRacer::m_CDMutedForFanfare) {
		cLegoRacer::m_CDMutedForFanfare = level;
		cLegoRacer::m_pCDMuteLastRacer = (cLegoRacer*) this;
	}
}

// FUNCTION: LEGORACERS2 0x44ace0
void cLegoRacer::SetForcedTexture(const cTextureBlend* p_texture)
{
	m_ForcedTexture = *p_texture;
}

// FUNCTION: LEGORACERS2 0x44ad00
void cLegoRacer::SetForcedMaterial(int p_value)
{
	m_ForcedMaterial = p_value;
}

// FUNCTION: LEGORACERS2 0x44ad10
void cLegoRacer::ResetForcedTexture()
{
	m_ForcedTexture.Effect = -1;
	m_ForcedTexture.TextureIndex = -1;
}

// FUNCTION: LEGORACERS2 0x44ad30
void cLegoRacer::ResetForcedMaterial()
{
	m_ForcedMaterial = -1;
}

// A colour value of the shield material, built as a temporary and copied as one block.

// FUNCTION: LEGORACERS2 0x44ad40
void cLegoRacer::InitialiseShield()
{
	if (CanHaveShield() == 1) {
		cMaterialProps desc;
		desc.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		desc.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		desc.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
		desc.m_Emissive = sColour(2.0f, 2.0f, 0.0f, 1.0f);
		desc.m_Power = 0.0f;
		desc.m_Transparency = 0.5f;
		desc.m_TransparencyType = tAdditiveAlpha;
		desc.SetAnimName("MSHIELD");
		m_ShieldMaterial = gpRenderer->LoadMaterial(desc, 1);
		int texture = gpRenderer->LoadTexture("game data\\common\\textures\\shield\\shield.tga", tMapTypeSpecular, -1, 1, 1);
		m_ShieldTime = 0.0f;
		m_ShieldDuration = 0.0f;
		m_ShieldTexture = texture;
		m_ShieldFade = 1.0f;
		return;
	}
	m_ShieldTexture = -1;
}

// FUNCTION: LEGORACERS2 0x44ae80
void cLegoRacer::ShutdownShield()
{
	if (CanHaveShield() == 1) {
		gpRenderer->UnloadTexture(m_ShieldTexture, 1);
		gpRenderer->UnloadMaterial(m_ShieldMaterial);
	}
}

// FUNCTION: LEGORACERS2 0x44aec0
void cLegoRacer::UpdateShield()
{
	if (m_ShieldTexture != -1 && m_ShieldTime > 0.0f) {
		if (m_ShieldDuration - 0.2f < m_ShieldTime) {
			m_ShieldFade = 1.0f - (m_ShieldDuration - m_ShieldTime) * 5.0f;
		}
		else {
			float limit = m_ShieldDuration - 2.0f;
			if (limit < m_ShieldTime) {
				m_ShieldFade = 0.0f;
			}
			else {
				m_ShieldFade = (limit - m_ShieldTime) / limit;
			}
		}
		gTheGameManager.SetShieldAnimator(pRenderObject, m_ShieldFade);
		m_ShieldTime = m_ShieldTime - cAtomPhysics::PhysicsDeltaTime;
		if (m_ShieldTime < 0.0f) {
			m_ShieldTime = 0.0f;
			ResetForcedTexture();
			ResetForcedMaterial();
		}
	}
}

// FUNCTION: LEGORACERS2 0x44afb0
void cLegoRacer::TriggerShield(float p_unused)
{
	// PLUS: the mech's shield also outside adventure when a human drives it
	// PLUS: in a tour it shows for the ARMOUR card, and while MARS SHIELD blocks
	if (m_ShieldTexture != -1 && (gpRaceData->AdventureMode != 0 || IsPlayedWalker()
			|| (Tour::Active() && (m_ShieldUpgrade > 0.0f || Tour::Blocking(this))))) {
		if (m_RacerType != tRacerTypeMarsBoss && !Tour::Active()) {
			cStoryManager* save = gTheGameManager.pStoryManager;
			if (save->m_Medals.HasCarUpgrade(tCarUpgradeShield) == 0) {
				return;
			}
		}
		if (m_ShieldTime <= 0.0f) {
			cTextureBlend record;
			record.TextureIndex = (short) m_ShieldTexture;
			record.Effect = 1;
			record.CoordIndex = 0;
			record.TilingInfo = 0;
			SetForcedTexture(&record);
			SetForcedMaterial(m_ShieldMaterial);
			UpdateShield();
			m_ShieldTime = 2.5f;
			m_ShieldDuration = 2.5f;
		}
	}
}

// FUNCTION: LEGORACERS2 0x44b060
int cLegoRacer::CanHaveShield()
{
	// PLUS: every tour race loads the player's shield, whatever the cards: ShutdownShield asks again after the next
	// card has been picked
	if (m_ControlType == tRacerControlHuman && Tour::Active()) {
		return 1;
	}
	// PLUS: the played mech has its ability in every race
	if (m_RacerType == tRacerTypeMarsBoss && m_ControlType == tRacerControlHuman) {
		return 1;
	}
	if (gpRaceData->AdventureMode != 0) {
		if (m_RacerType == tRacerTypeMarsBoss) {
			return 1;
		}
		if (m_ShieldUpgrade > 0.0f) {
			return 1;
		}
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x44b0a0
int cLegoRacer::IsStealthy()
{
	cWeaponsManager* weapons = GetWeaponsManager();
	cLegoWeapon* entity = weapons->DoesRacerHaveAWeapon(this);
	if (entity == 0) {
		return 0;
	}
	if (entity->m_Kind != tWeaponStealth) {
		return 0;
	}
	return entity->m_State == tWeaponStateInUse;
}

// 90.0f that Bonusgame AI.cpp reads from memory (0x531938, this unit's .rdata; defined after any use here).

// STAND-IN, size fitted: PS2 cLegoRacer::HasAIReachedTarget is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 1 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cLegoRacer::HasAIReachedTarget()
{
	volatile int fill;

	ForceGameObjectLinking();
	fill++;

	return 0;
}
