#include "Engine/Core/Speed Conversion.h"
#include "Engine/Render/Sub Frame.h" // PLUS
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Engine/Animation/Anim Master.h"
#include "Engine/Core/Description Init.h"


#include "Game Code/Game Objects/cFlare.h"
#include "Game Code/Effects/Flame Trail.h"
#include "Engine/Core/maths.h"

#include <math.h>

#include "Game Code/Car Builder/Car Builder.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Front End/Secondary Manager.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Engine/Physics/Physical Surface Properties.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Game Objects/Minifig Bodyparts.h"
#include "Game Code/Bonus Games/Bonus Games Common.h"
#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Effects/Effects Manager.h"
#include "Game Code/Game Control/Race Control.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Engine/Collision/scInterface.h"
#include "Game Code/Front End/Secondaries.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/AI/Berg AI.h"
#include "Game Code/Game Objects/Plus Plane.h" // PLUS
#include "Game Code/Game Objects/Plus Chop.h" // PLUS
#include "Game Code/Game Objects/Plus Special.h" // PLUS
#include "Game Code/Front End/Plus Cheats.h" // PLUS
#include "Game Code/Game Control/Plus Settings.h" // PLUS

// match-only GUARD-PAD (rules D35, D37): 17 unused class-static declarations move the guard of this unit to the original
// .bss place. Likely stands in for class statics the original headers declared; remove when header work finds them.
struct sGuardPad {
	static int s_pad00, s_pad01, s_pad02, s_pad03, s_pad04, s_pad05, s_pad06, s_pad07, s_pad08, s_pad09,
		s_pad10, s_pad11, s_pad12, s_pad13, s_pad14, s_pad15, s_pad16;
};


// Static initialisers: 0x44e330 (2 pi, maths.h), 0x44e350 / 0x44e370 / 0x44e3a0 (Game Statics.h),
// 0x44e3d0 and 0x44e400 below, 0x44e4c0 / 0x44e6b0 / 0x44e850 / 0x44ea40 (model description
// statics, not reproduced), 0x4515c0 (the default cAtomPhysics at 0x56f638).

// GLOBAL: LEGORACERS2 0x531b30
const float cLegoMiniFig::m_FigRunSpeedDefault = 1.25f;

// GLOBAL: LEGORACERS2 0x531b34
const float cLegoMiniFig::m_FigRunSpeedHigh = 3.0f;

// GLOBAL: LEGORACERS2 0x531b38
const float cLegoMiniFig::m_FigRunSpeedHighest = 4.0f;

// GLOBAL: LEGORACERS2 0x531b3c
const float g_figRunSpeedBias = 1.75f; // UNSURE-NAME

// FUNCTION: LEGORACERS2 0x44e420
sInitLegoMiniFig::sInitLegoMiniFig(cLegoRacer* p_a, int p_b, int p_c, int p_d, int p_e, const String24& p_name)
	: sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
	  m_pRacer(p_a), m_Mode(p_b), m_HeadID(p_c), m_FaceID(0), m_TorsoID(p_d), m_LegsID(p_e), m_SkeletonName(p_name)
{
}

// Initialisers 0x44e4c0 (body), 0x44e6b0 (head), 0x44e850 (alien body) and 0x44ea40 (rama body). Built
// from by-value temporaries as the original does (Description Init.h).
// GLOBAL: LEGORACERS2 0x56f020
sInitSkeleton MyInitSkel = sInitSkeleton(
	sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
			0.5f, 0.2f, 0), 100.0f, MatDiag(0.01f, 0.01f, 0.01f)),
		"game data\\characters\\bodies\\models\\minifig body.md2", 1),
	"game data\\characters\\bodies\\models\\minifig body.bsb",
	"game data\\characters\\bodies\\models\\minifig body.skn");

// GLOBAL: LEGORACERS2 0x56f530
sInitGeneralMobile MyInitHeadGM = sInitGeneralMobile(sInitCObject(cObjectControl(1, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("MiniFigHead"), &String24("")),
	sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
		0.5f, 0.5f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f)),
	"game data\\characters\\heads\\models\\alexis.md2", 1, 0, 0);

// GLOBAL: LEGORACERS2 0x56ed10
sInitSkeleton MyMartianSkel = sInitSkeleton(
	sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
			0.5f, 0.2f, 0), 100.0f, MatDiag(0.01f, 0.01f, 0.01f)),
		"game data\\aliens\\alien bodies\\models\\alien body.md2", 1),
	"game data\\aliens\\alien bodies\\models\\alien body.bsb",
	"game data\\aliens\\alien bodies\\models\\alien body.skn");

// GLOBAL: LEGORACERS2 0x56f218
sInitSkeleton MyRamaSkel = sInitSkeleton(
	sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f), sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
			0.5f, 0.2f, 0), 100.0f, MatDiag(0.01f, 0.01f, 0.01f)),
		"game data\\ramas\\rama bodies\\models\\rama body.md2", 1),
	"game data\\ramas\\rama bodies\\models\\rama body.bsb",
	"game data\\ramas\\rama bodies\\models\\rama body.skn");

// FUNCTION: LEGORACERS2 0x44ec20
cLegoSkeleton::cLegoSkeleton(sInitSkeleton& p_desc) : cWalkerSkeleton(p_desc), m_pMiniFig(0)
{
}

// FUNCTION: LEGORACERS2 0x44ec50
void cLegoMiniFig::InitialiseObject()
{
	cBodypartManager* db = gTheGameManager.pBodypartManager;
	int created = 0;
	if (!(GetControl().GetMemAlloced())) {
		created = 1;
		if (m_pRacer) {
			int idx = m_pRacer->m_RacerID;
			const sCharacterInfo& looks = PlusCheats::Alien(idx) ? PlusCheats::AlienCharacter() : gpRaceData->RacerData[idx].Character; // PLUS
			m_HeadID = looks.HeadID;
			m_FaceID = looks.FaceID;
			m_TorsoID = looks.TorsoID;
			m_LegsID = looks.LegsID;
		}
		else {
			m_HeadID = m_DescHeadID;
			m_FaceID = m_DescFaceID;
			m_TorsoID = m_DescTorsoID;
			m_LegsID = m_DescLegsID;
		}

		sInitSkeleton* desc;
		if (m_FaceID == -1) {
			desc = &MyMartianSkel;
			m_RaceType = tRaceAlien;
			m_FaceID = 0;
		}
		else if (m_FaceID == -2) {
			desc = &MyRamaSkel;
			m_RaceType = tRaceRama;
			m_FaceID = 0;
		}
		else {
			desc = &MyInitSkel;
			m_RaceType = tRaceHuman;
		}

		desc->ObjName = m_SkeletonName;
		m_pBody = new cLegoSkeleton(*desc);
		m_pBody->GetControl().SetNoAutoDelete(1);
		sFileName model = *db->GetHeadModelName(m_HeadID, m_RaceType);
		MyInitHeadGM.m_Model = model;
		m_pHead = (cLegoSkeleton*) new cGeneralMobileFadable(8, &MyInitHeadGM);
		m_pHead->GetControl().SetNoAutoDelete(1);
		m_pBody->SetHeadMaxViewAngle(70.0f);
		m_DefaultBodyTexture = -1;
		m_DefaultFaceTexture = -1;
		m_DefaultLegsTexture = -1;
		switch (m_RaceType) {
		case tRaceAlien:
			m_DefaultBodyTexture = gpRenderer->LoadTexture("game data\\Aliens\\alien bodies\\textures\\default body.tga", tMapTypeBase, -1, 1, 1);
			break;
		case tRaceRama:
			m_DefaultBodyTexture = gpRenderer->LoadTexture("game data\\ramas\\rama bodies\\textures\\default body.tga", tMapTypeBase, -1, 1, 1);
			break;
		default:
			m_DefaultBodyTexture = gpRenderer->LoadTexture("game data\\characters\\bodies\\textures\\default grey torso.tga", tMapTypeBase, -1, 1, 1);
			m_DefaultFaceTexture = gpRenderer->LoadTexture("game data\\characters\\heads\\textures\\null face.tga", tMapTypeBase, -1, 1, 1);
			m_DefaultLegsTexture = gpRenderer->LoadTexture("game data\\characters\\bodies\\textures\\default grey legs.tga", tMapTypeBase, -1, 1, 1);
		}

		db->CacheTorso(m_TorsoID, m_RaceType, 1);
		if (m_RaceType == tRaceHuman) {
			db->CacheLegs(m_LegsID, 1);
			db->CacheFace(m_FaceID, 0, 1);
		}

		SetupLegodudeFootsteps();
	}

	cObject::InitialiseObject();
	cObjectControl& flags = GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	flags.SetAIData(tAIDataWalker);
	m_IsHeadSwapped = 0;
	m_pOriginalHeadModel = 0;
	m_pBody->InitialiseObject();
	if (created == 1) {
		cModel* model = m_pBody->pRenderObject->pModel;
		m_pBody->pRenderObject->SetShadowable(1, "game data\\common\\effects\\shadow\\mini_shadow.tga", 0);
		model->pShadowFaceInfo->SetDimensions(*model->pBoundingBox, 1.75f, 3.5f);
		InitialiseShield();
	}

	m_ShieldTime = 0;
	ResetForcedTexture();
	ResetForcedMaterial();
	m_pBody->GetControl().SetAIData(tAIDataWalker);
	m_pBody->m_pMiniFig = this;
	m_pBody->SetPosition(m_StartPos);
	m_pBody->SetOrientation(m_StartRot);
	m_pBody->InitialiseWalkingValues(m_pRacer, 0);
	m_pHead->InitialiseObject();
	m_pHead->GetControl().SetAIData(tAIDataIgnored);
	if (m_RaceType == tRaceHuman) {
		m_TorsoTexture = m_DefaultBodyTexture;
		m_FaceTexture = m_DefaultFaceTexture;
		m_LegsTexture = m_DefaultLegsTexture;
		PickFace(m_FaceID);
		PickExpression(0);
		PickTorso(m_TorsoID, 0);
		PickLegs(m_LegsID);
	}
	else {
		if (m_DescFaceID == -1) {
			m_TorsoTexture = m_DefaultBodyTexture;
			PickTorso(m_TorsoID, m_RaceType);
		}
		else {
			m_TorsoTexture = m_DefaultBodyTexture;
			PickTorso(m_TorsoID, m_RaceType);
		}
	}

	if (m_pRacer) {
		m_pBody->PhysicsGroup = m_pRacer->m_PhysicsGroup;
	}

	m_PreviousState = 0;
	ChangeMiniFigMode(m_State);
	m_FootContactPos = Vector(0.0f, 0.0f, 0.0f);
}

// FUNCTION: LEGORACERS2 0x44f0d0
void cLegoMiniFig::ShutDownObject()
{
	if (m_pOriginalHeadModel) {
		m_pHead->pRenderObject->pModel = m_pOriginalHeadModel;
	}

	m_pHead->ShutDownObject();
	ShutdownShield();
	m_pBody->pRenderObject->SetShadowable(0, 0, 1);
	m_pBody->ShutDownObject();
	cObject::ShutDownObject();
	ShutdownFootsteps();
	if (m_RaceType <= tRaceHuman || m_RaceType > tRaceRama) {
		gpRenderer->UnloadTexture(m_DefaultLegsTexture, 1);
		gpRenderer->UnloadTexture(m_DefaultFaceTexture, 1);
	}

	gpRenderer->UnloadTexture(m_DefaultBodyTexture, 1);
	cBodypartManager* db = gTheGameManager.pBodypartManager;
	if (db) {
		if (m_pRacer) {
			int index = m_pRacer->m_RacerID;
			if (m_RaceType == tRaceHuman) {
				db->CacheFace(gpRaceData->RacerData[index].Character.FaceID, 0, 0);
				db->CacheLegs(gpRaceData->RacerData[index].Character.LegsID, 0);
			}

			db->CacheTorso(PlusCheats::Alien(index) ? PlusCheats::AlienCharacter().TorsoID : gpRaceData->RacerData[index].Character.TorsoID, // PLUS
				m_RaceType, 0);
		}
		else {
			if (m_RaceType == tRaceHuman) {
				db->CacheFace(m_DescFaceID, 0, 0);
				db->CacheLegs(m_DescLegsID, 0);
			}

			db->CacheTorso(m_DescTorsoID, m_RaceType, 0);
		}
	}

	if (m_pHead) {
		delete m_pHead;
	}

	if (m_pBody) {
		delete m_pBody;
	}
}

// FUNCTION: LEGORACERS2 0x44f250
int cLegoMiniFig::UpdateObject(float p_time)
{
	float speed = 0.0f;
	int shadowFlag = 1;
	cCamera* camera = 0;
	int active = shadowFlag;
	if (m_pRacer) {
		if (cEventList::m_bAnyScriptActive == 0) {
			speed = m_pRacer->GetFadeValue();
		}

		int mode = m_pRacer->m_Mode;
		camera = m_pRacer->m_pRenderCamera;
		active = m_pRacer->m_RenderInAllCameras;
		if (mode == 1) {
			shadowFlag = 0;
		}
	}

	m_pBody->pRenderObject->pModel->pShadowFaceInfo->Visible = shadowFlag;
	m_pHead->m_FadeValue = speed;
	m_pBody->m_FadeValue = speed;
	m_pHead->pRenderObject->SetForcedMaterial(m_ForcedMaterial);
	m_pHead->pRenderObject->SetForcedTexture(m_ForcedTexture);
	m_pHead->pRenderObject->SetOverrideType(1);
	m_pBody->pRenderObject->SetForcedMaterial(m_ForcedMaterial);
	m_pBody->pRenderObject->SetForcedTexture(m_ForcedTexture);
	m_pBody->pRenderObject->SetOverrideType(1);
	UpdateShield();
	if (active != 0) {
		m_pHead->m_RenderInAllCameras = 1;
		m_pBody->m_RenderInAllCameras = 1;
	}
	else {
		m_pHead->SetRenderCamera(camera);
		m_pBody->SetRenderCamera(camera);
	}

	switch (m_State) {
	case tMiniFigModeDriving:
		ModeDriving(p_time);
		return 1;
	case tMiniFigModeBuilder:
		ModeBuilder(p_time);
		return 1;
	case tMiniFigModeCarBuilder:
		ModeCarBuilder(p_time);
		return 1;
	case tMiniFigModeOnFoot:
		ModeOnFoot(p_time);
		return 1;
	case tMiniFigModeStanding:
		ModeStanding(p_time);
		return 1;
	case tMiniFigModeNoAnimation:
	default:
		ModeNoAnimation(p_time);
		return 1;
	}
}


// FUNCTION: LEGORACERS2 0x44f450
cLegoMiniFig::cLegoMiniFig(sInitLegoMiniFig& p_desc)
	: cObject(tGeneralP1, &p_desc, 0), m_State(p_desc.m_Mode), m_pRacer(p_desc.m_pRacer),
	  m_DescHeadID(p_desc.m_HeadID), m_DescFaceID(p_desc.m_FaceID), m_DescTorsoID(p_desc.m_TorsoID),
	  m_DescLegsID(p_desc.m_LegsID), m_SkeletonName(p_desc.m_SkeletonName)
{
}

// SYNTHETIC: LEGORACERS2 0x44f540
// cLegoMiniFig::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x44f560
cLegoMiniFig::~cLegoMiniFig()
{
}

// FUNCTION: LEGORACERS2 0x44f570
void cLegoMiniFig::PickHead(int p_head)
{
	cBodypartManager* db = gTheGameManager.pBodypartManager;
	if (!m_pOriginalHeadModel) {
		m_pOriginalHeadModel = m_pHead->pRenderObject->pModel;
	}

	m_pHead->pRenderObject->pModel->ReplaceTexture(m_FaceTexture, m_DefaultFaceTexture);
	m_pHead->pRenderObject->pModel = db->GetHeadModel(p_head);
	m_FaceTexture = m_DefaultFaceTexture;
}

// FUNCTION: LEGORACERS2 0x44f5d0
void cLegoMiniFig::PickTorso(int p_torso, int p_variant)
{
	cBodypartManager* db = gTheGameManager.pBodypartManager;
	int texture = db->GetTorsoTextureID(p_torso, p_variant);
	cModel* model = m_pBody->pRenderObject->pModel;
	model->ReplaceTexture(m_TorsoTexture, texture);
	m_TorsoTexture = texture;
}

// FUNCTION: LEGORACERS2 0x44f610
void cLegoMiniFig::PickLegs(int p_legs)
{
	int texture = gTheGameManager.pBodypartManager->GetLegTextureID(p_legs);
	m_pBody->pRenderObject->pModel->ReplaceTexture(m_LegsTexture, texture);
	m_LegsTexture = texture;
}

// FUNCTION: LEGORACERS2 0x44f650
void cLegoMiniFig::PickExpression(int p_expression)
{
	if (m_RaceType != tRaceHuman && !PlusSettings::Original()) {
		return; // PLUS: only the human heads have faces to change
	}
	cBodypartManager* db = gTheGameManager.pBodypartManager;
	int texture = db->GetFaceTextureID(m_FaceID, p_expression);
	cModel* model = m_pHead->pRenderObject->pModel;
	model->ReplaceTexture(m_FaceTexture, texture);
	m_FaceTexture = texture;
}

// FUNCTION: LEGORACERS2 0x44f690
void cLegoMiniFig::PickFace(int p_face)
{
	int texture = gTheGameManager.pBodypartManager->GetFaceTextureID(p_face, 0);
	m_pHead->pRenderObject->pModel->ReplaceTexture(m_FaceTexture, texture);
	m_FaceTexture = texture;
	m_FaceID = p_face;
}

// FUNCTION: LEGORACERS2 0x44f6e0
void cLegoMiniFig::ChangeMiniFigMode(int p_state)
{
	if (p_state == tMiniFigModeNoAnimation) {
		m_pBody->SetSkeletonDisplayOff(1);
		m_pHead->GetControl().SetRenderSleep(1);

		m_pBody->SetPathedMobile(0);
	}
	else {
		m_pBody->SetSkeletonDisplayOff(0);
		m_pHead->GetControl().SetRenderSleep(0);

		m_pBody->SetPathedMobile(0);
	}

	switch (p_state) {
	case tMiniFigModeDriving:
		ModeInitDriving();
		return;
	case tMiniFigModeOnFoot:
		ModeInitOnFoot();
		return;
	case tMiniFigModeBuilder:
		ModeInitBuilder();
		return;
	case tMiniFigModeCarBuilder:
		ModeInitCarBuilder();
		return;
	case tMiniFigModeStanding:
		ModeInitStanding();
		return;
	case tMiniFigModeNoAnimation:
	default:
		ModeInitNoAnimation();
		return;
	}
}

// FUNCTION: LEGORACERS2 0x44f7c0
void cLegoMiniFig::ForceMinifigPosition(const Vector& p_pos)
{
	Vector pos = p_pos;
	if (m_State == tMiniFigModeDriving) {
		DoSeatPositionThing(&pos);
		PositionFigHead();
	}
	else {
		m_pBody->SetPosition(p_pos);
		PositionFigHead();
	}
}

// FUNCTION: LEGORACERS2 0x44f820
void cLegoMiniFig::DoSeatPositionThing(Vector* p_pos)
{
	Vector seat; // PLUS: GetSeat, for cockpit.h
	Quaternion rot;
	GetSeat(p_pos, seat, rot);
	m_pBody->SetPosition(seat);
	m_pBody->SetOrientation(rot);
}

void cLegoMiniFig::GetSeat(const Vector* p_base, Vector& p_pos, Quaternion& p_rot)
{
	Quaternion rot = *m_pRacer->GetOrientation();
	Vector seat;
	if (PlusPlane::Seat(m_pRacer, seat, rot)) { // PLUS
		p_pos = seat;
		p_rot = rot;
		return;
	}
	sInitRacerData* entry = &gpRaceData->RacerData[m_pRacer->m_RacerID];
	Vector pos = entry->SeatPos;
	Vector off;
	off.Set(0.0f, 0.2f, -0.1f);
	pos += off;
	Matrix matrix;
	matrix = rot;
	Quaternion turn;
	if (PlusSpecial::Seat(m_pRacer, pos, turn)) {
		rot *= turn; // PLUS
	}
	pos *= matrix;
	if (!p_base) {
		p_base = m_pRacer->GetPosition();
	}

	pos += *p_base;
	p_pos = pos;
	p_rot = rot;
}

// FUNCTION: LEGORACERS2 0x44f920
void cLegoMiniFig::PositionFigHead()
{
	Vector pos;
	Quaternion rot;
	m_pBody->GetHeadPosAndOrient(pos, rot);
	m_pHead->SetPosition(pos);
	m_pHead->SetOrientation(rot);
}

// FUNCTION: LEGORACERS2 0x44f960
void cLegoMiniFig::ModeInitDriving()
{
	m_State = tMiniFigModeDriving;
	m_DrivingAnimState = 0;
	m_SteerBlend = 0.0f;
	m_CrashBlend = 0.0f;
	m_CrashTime = 0.0f;
	m_CrashBlendStep = 0.0f;
	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	anim->m_Mode = 1;
	m_CrashFrontAnim = anim->FindAnimationID("CRASH_FRONT", 1);
	m_CrashRearAnim = anim->FindAnimationID("CRASH_REAR", 1);
	m_DriveLeftAnim = anim->FindAnimationID("DRIVE_LEFT", 1);
	m_DriveRightAnim = anim->FindAnimationID("DRIVE_RIGHT", 1);
	m_RunLoopAnim = anim->FindAnimationID("RUN_LOOP", 1);
	m_RunLeftAnim = anim->FindAnimationID("RUN_LEFTTURN_LOOP", 1);
	m_RunRightAnim = anim->FindAnimationID("RUN_RIGHTTURN_LOOP", 1);
	anim->InitAnimIntoSlot("DRIVE_CENTRE", 0);
	anim->InitAnimIDIntoSlot(m_DriveRightAnim, 1);
	anim->InitAnimIDIntoSlot(m_CrashFrontAnim, 2);
	anim->SetManualParameters(0, 1.0f, 1.0f, 0);
	anim->SetManualParameters(1, 1.0f, 0.0f, 0);
	anim->SetManualParameters(2, 1.0f, 0.0f, 0);
	anim->SetManualParameters(3, 1.0f, 0.0f, 0);
	m_SteerSlotAnim = 1;
	m_CrashSlotAnim = 1;
	m_pBody->PhysicsGroup = m_pRacer->m_PhysicsGroup;
	cCollisionSystem::DisableCollisions(m_pBody->GetCollisionObject());
}

// FUNCTION: LEGORACERS2 0x44fac0
void cLegoMiniFig::ModeDriving(float p_time)
{
	DoSeatPositionThing(0);
	PositionFigHead();
	MakeTheMiniFigLookSomewhereInteresting();
	if (PlusChop::Count && PlusChop::RunOnTop(this, p_time)) {
		return; // PLUS
	}
	cControlData input = *m_pRacer->GetControlData(0);
	float axis = (float) input.m_D[0] * (1.0f / 127.0f);
	if (axis < 0.0f) {
		m_SteerBlend = m_SteerBlend - p_time * 4.0f;
		if (m_SteerBlend < -1.0f) {
			m_SteerBlend = -1.0f;
		}
	}
	else if (axis > 0.0f) {
		m_SteerBlend = p_time * 4.0f + m_SteerBlend;
		if (m_SteerBlend > 1.0f) {
			m_SteerBlend = 1.0f;
		}
	}

	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	if (m_SteerBlend < 0.0f) {
		if (m_SteerSlotAnim != 0) {
			anim->InitAnimIDIntoSlot(m_DriveLeftAnim, 1);
			m_SteerSlotAnim = 0;
		}

		m_SteerBlend = p_time + m_SteerBlend;
		if (m_SteerBlend > 0.0f) {
			m_SteerBlend = 0.0f;
			anim->StopAnim(1);
			m_SteerSlotAnim = -1;
		}
	}
	else if (m_SteerBlend > 0.0f) {
		if (m_SteerSlotAnim != 1) {
			anim->InitAnimIDIntoSlot(m_DriveRightAnim, 1);
			m_SteerSlotAnim = 1;
		}

		m_SteerBlend = m_SteerBlend - p_time;
		if (m_SteerBlend < 0.0f) {
			m_SteerBlend = 0.0f;
			anim->StopAnim(1);
			m_SteerSlotAnim = -1;
		}
	}

	if (m_CrashTime > 0.0f) {
		m_CrashTime = m_CrashTime - p_time;
		if (m_CrashTime < 0.0f) {
			m_CrashTime = 0.0f;
		}

		m_CrashBlend = m_CrashBlendStep + m_CrashBlend;
		if (m_CrashBlend < -1.0f) {
			m_CrashBlend = -1.0f;
		}
		else if (m_CrashBlend > 1.0f) {
			m_CrashBlend = 1.0f;
		}
	}

	if (m_CrashBlend < 0.0f) {
		if (m_CrashSlotAnim != 0) {
			anim->InitAnimIDIntoSlot(m_CrashRearAnim, 2);
			m_CrashSlotAnim = 0;
		}

		m_CrashBlend = p_time * 4.0f + m_CrashBlend;
		if (m_CrashBlend > 0.0f) {
			m_CrashBlend = 0.0f;
			anim->StopAnim(2);
			m_CrashSlotAnim = -1;
		}
	}
	else if (m_CrashBlend > 0.0f) {
		if (m_CrashSlotAnim != 1) {
			anim->InitAnimIDIntoSlot(m_CrashFrontAnim, 2);
			m_CrashSlotAnim = 1;
		}

		m_CrashBlend = m_CrashBlend - p_time * 4.0f;
		if (m_CrashBlend < 0.0f) {
			m_CrashBlend = 0.0f;
			anim->StopAnim(2);
			m_CrashSlotAnim = -1;
		}
	}

	float blend = m_SteerBlend;
	if (blend < 0.0f) {
		blend = -blend;
	}

	anim->SetAnimBlend(1.0f - blend, 0);
	anim->SetAnimBlend(blend, 1);
	blend = m_CrashBlend;
	if (blend < 0.0f) {
		blend = -blend;
	}

	if (blend > 0.0f) {
		float weight0 = anim->GetAnimBlend(0);
		float rest = 1.0f - blend;
		float weight1 = anim->GetAnimBlend(1) * rest;
		anim->SetAnimBlend(rest * weight0, 0);
		anim->SetAnimBlend(weight1, 1);
	}

	anim->SetAnimBlend(blend, 2);
}

// FUNCTION: LEGORACERS2 0x44fe60
void cLegoMiniFig::TellMiniFigAboutCarHit(Vector* p_vec)
{
	Vector dir = *p_vec;
	if (dir.z > 0.0f) {
		m_CrashBlendStep = 0.2f;
		m_CrashTime = 0.2f;
	}
	else {
		m_CrashBlendStep = -0.2f;
		m_CrashTime = 0.2f;
	}
}

// FUNCTION: LEGORACERS2 0x44fec0
void cLegoMiniFig::ModeInitBuilder()
{
	m_State = tMiniFigModeBuilder;
	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	anim->m_Mode = 1;
	anim->InitAnimIntoSlot("IDLE_LOOP", 0);
	anim->SetManualParameters(0, 1.0f, 0.0f, 0);
	anim->SetManualParameters(1, 1.0f, 1.0f, 0);
	anim->SetManualBlend(0.0f);
	m_pBody->SetPosition(Vector(0.0f, 0.0f, 0.0f));
	PositionFigHead();
	m_BuilderAnimState = 0;
	m_pQueuedBuilderAnim = 0;
	m_BuilderAnimSlot = 1;
	m_BuilderAnimTime = 100.0f;
	m_HeadOverride = 0;
	SetNextBuilderAnim("IDLE_LOOP", 1.0f, 1);
	m_Expression = 0;
	m_ExpressionTime = 0;
	m_ExpressionDelay = 1.0f;
	m_LookTime = 0;
	m_LookDelay = 1.3f;
	float lookY = cRandom::GetRandomWrapper()->GetNonCriticalNext12();
	float lookX = cRandom::GetRandomWrapper()->GetNonCriticalNext12();

	Vector target;
	target.x = (lookX - 1.0f) * 0.5f - 0.25f;
	target.y = (lookY - 1.0f) * 0.3f - 0.25f;
	target.z = 1.0f;
	m_pBody->SetHeadTarget(target);
	cCollisionObject* collision = m_pBody->GetCollisionObject();
	cCollisionSystem::DisableCollisions(collision);
}

// FUNCTION: LEGORACERS2 0x450070
void cLegoMiniFig::ModeBuilder(float p_time)
{
	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	m_BuilderAnimTime = p_time + m_BuilderAnimTime;
	if (m_BuilderAnimTime <= MF_BuilderAnimTime) {
		float blend = m_BuilderAnimTime * MF_FromBuilderAnimBlend;
		float weight;
		if (m_BuilderAnimSlot == 1) {
			weight = blend;
		}
		else {
			weight = 1.0f - blend;
		}
		anim->SetManualBlend(weight);
	}
	else if (m_BuilderAnimTime < m_BuilderAnimEnd) {
		char* name = m_pQueuedBuilderAnim;
		if (name) {
			m_pQueuedBuilderAnim = 0;
			SetNextBuilderAnim(name, 1.0f, 0);
		}
	}
	else {
		SetNextBuilderAnim("IDLE_LOOP", 1.0f, 1);
	}

	m_ExpressionTime = p_time + m_ExpressionTime;
	if (m_ExpressionTime > m_ExpressionDelay) {
		m_ExpressionTime = 0;
		m_Expression = m_Expression == 0;
		PickExpression(m_Expression);
		float delay;
		if (m_Expression == 1) {
			delay = (cRandom::GetRandomWrapper()->m_Float1.Next12ViaLocals() - 1.0f) * 0.5f + 0.25f;
		}
		else {
			delay = cRandom::GetRandomWrapper()->m_Float1.Next12ViaLocals() - 1.0f;
			delay = delay + delay + 1.0f;
		}

		m_ExpressionDelay = delay;
	}

	m_LookTime = p_time + m_LookTime;
	if (m_LookTime > m_LookDelay) {
		m_LookTime = 0;
		float lookY = cRandom::GetRandomWrapper()->m_Float1.Next12ViaLocals();
		float lookX = cRandom::GetRandomWrapper()->m_Float1.Next12ViaLocals();
		Vector target;
		target.x = (lookX - 1.0f) * 0.5f - 0.25f;
		target.y = (lookY - 1.0f) * 0.3f - 0.25f;
		target.z = 1.0f;
		m_pBody->SetHeadTarget(target);
		m_LookDelay = (cRandom::GetRandomWrapper()->m_Float1.Next12ViaLocals() - 1.0f) * 1.5f + 0.5f;
	}

	PositionFigHead();
}

// FUNCTION: LEGORACERS2 0x450300
void cLegoMiniFig::SetNextBuilderAnim(char* p_name, float p_speed, int p_headMode)
{
	if (m_BuilderAnimTime <= MF_BuilderAnimTime) {
		m_pQueuedBuilderAnim = p_name;
		return;
	}

	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	anim->InitAnimIntoSlot(p_name, m_BuilderAnimSlot);
	float on = 1.0f;
	if (m_BuilderAnimSlot != 1) {
		on = 0.0f;
	}

	anim->SetManualBlend(on);
	m_BuilderAnimTime = 0.0f;
	m_BuilderAnimEnd = anim->m_Tracks[m_BuilderAnimSlot]->m_pEntry->m_Duration / p_speed - MF_BuilderAnimTime;
	anim->SetManualSpeed(m_BuilderAnimSlot, p_speed);
	m_BuilderAnimSlot = m_BuilderAnimSlot == 0;
	if (p_headMode != m_HeadOverride) {
		m_pBody->HeadOverride(p_headMode);
		m_HeadOverride = p_headMode;
	}
}

// FUNCTION: LEGORACERS2 0x4503e0
void cLegoMiniFig::ModeInitCarBuilder()
{
	m_State = tMiniFigModeCarBuilder;
	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	anim->m_Mode = 1;
	anim->InitAnimIntoSlot("DRIVE_CENTRE", 0);
	anim->SetManualParameters(0, 1.0f, 1.0f, 0);
	anim->SetManualParameters(1, 1.0f, 0.0f, 0);
	anim->SetManualParameters(2, 1.0f, 0.0f, 0);
	anim->SetManualParameters(3, 1.0f, 0.0f, 0);
	Vector pos;
	pos.x = 0.0f;
	pos.y = 0.0f;
	pos.z = 0.0f;
	m_pBody->SetPosition(pos);
	PositionFigHead();
	cCollisionSystem::DisableCollisions(m_pBody->GetCollisionObject());
}

// FUNCTION: LEGORACERS2 0x4504a0
void cLegoMiniFig::ModeCarBuilder(float p_time)
{
	Vector driverPos;
	GetSecondaryManager()->pCarBuilder->GetDriverPos(driverPos);
	driverPos += Vector(0.0f, 0.16f, 0.0f);
	driverPos.z -= 0.1f;
	Vector was = *m_pBody->GetPosition(); // PLUS
	m_pBody->SetPosition(driverPos);
	PositionFigHead();
	if (SubFrame::On() && (was.x != driverPos.x || was.y != driverPos.y || was.z != driverPos.z)) { // PLUS: in the new car at once
		if (m_pBody->pPhysicsObject) {
			m_pBody->pPhysicsObject->StoreOldPQ();
		}
		if (m_pHead->pPhysicsObject) {
			m_pHead->pPhysicsObject->StoreOldPQ();
		}
	}
}

// FUNCTION: LEGORACERS2 0x450500
void cLegoMiniFig::ModeInitOnFoot()
{
	m_State = tMiniFigModeOnFoot;
	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	anim->m_Mode = 1;
	anim->InitAnimIntoSlot("IDLE_LOOP", 0);
	anim->InitAnimIntoSlot("INAIR_LOOP", 1);
	anim->SetManualParameters(0, 1.0f, 1.0f, 0);
	anim->SetManualParameters(1, 1.0f, 0.0f, 0);
	anim->SetManualBlend(0.0f);
	m_RunState = tMiniFigRunInAir;
	m_RunBlend = 0;
	m_TurnAmount = 0;
	Vector pos = *m_pRacer->GetPosition();
	pos.y += 1.0f;
	m_pBody->SetPosition(pos);
	Quaternion rot = *m_pRacer->GetOrientation();
	Matrix matrix;
	matrix = rot;
	Vector dir;
	dir.Set(matrix.m[0][2], 0.0f, matrix.m[2][2]);
	if (dir.x == 0.0f && dir.z == 0.0f) {
		dir.z = 1.0f;
	}

	dir.Normalise();
	m_pBody->m_ForwardDir = dir;
	m_pBody->m_SkeletonDisplayOff |= 0x60000;
	Vector up;
	up.x = 0.0f;
	up.y = 20000.0f;
	up.z = 0.0f;
	m_pBody->SetExternalForce(up);
	m_pBody->GetVel() = Vector(0.0f, 0.0f, 0.0f);
	m_pBody->P = Vector(0.0f, 0.0f, 0.0f);
	cCollisionSystem::EnableCollisions(m_pBody->GetCollisionObject());
}

// FUNCTION: LEGORACERS2 0x450720
void cLegoMiniFig::ModeOnFoot(float p_time)
{
	float steer = 0.0f;
	cControlData input = *m_pRacer->GetControlData(0);
	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	switch (m_RunState) {
	default:
		if (m_pBody->m_ContactFlags & 4) {
			m_RunState = tMiniFigRunBlend;
			m_RunAmount = 0.0f;
			m_RunBlend = 0.0f;
			m_RunAnimSpeed = cLegoMiniFig::m_FigRunSpeedDefault;
		}
		break;
	case tMiniFigRunRunning: {
		if (input.m_Bit0) {
			m_RunAmount = m_RunAmount + 0.05f;
			if (m_RunAmount > 1.0f) {
				m_RunAmount = 1.0f;
			}
		}
		else {
			m_RunAmount = m_RunAmount - 0.03f;
			if (m_RunAmount < 0.0f) {
				m_RunAmount = 0.0f;
			}
		}

		float axis = (float) input.m_D[0] * (1.0f / 127.0f);
		float step = p_time * 3.0f;
		if (axis > 0.1f) {
			m_TurnAmount = m_TurnAmount - step;
			steer = 100.0f;
			if (m_TurnAmount < -1.0f) {
				m_TurnAmount = -1.0f;
			}
		}
		else if (axis < -0.1f) {
			m_TurnAmount = step + m_TurnAmount;
			steer = -100.0f;
			if (m_TurnAmount > 1.0f) {
				m_TurnAmount = 1.0f;
			}
		}
		else if (m_TurnAmount < 0.0f) {
			m_TurnAmount = step + m_TurnAmount;
			if (m_TurnAmount > 0.0f) {
				m_TurnAmount = 0.0f;
			}
		}
		else if (m_TurnAmount > 0.0f) {
			m_TurnAmount = m_TurnAmount - step;
			if (m_TurnAmount < 0.0f) {
				m_TurnAmount = 0.0f;
			}
		}

		float left = m_RunAmount * m_TurnAmount;
		float right = -left;
		if (left < 0.0f) {
			left = 0.0f;
		}

		if (right < 0.0f) {
			right = 0.0f;
		}

		anim->SetAnimBlend(left, 2);
		anim->SetAnimBlend(right, 3);
		anim->SetManualBlend(1.0f - m_RunAmount);
		if (steer != 0.0f) {
			m_pBody->SteerWalkerSkeletonByAngle(steer);
		}

		float speed = m_pRacer->m_RageBoost;
		if (speed != 0.0f) {
			m_RunAnimSpeed = (p_time + p_time) + m_RunAnimSpeed;
			if (speed == 0.25f) {
				if (m_RunAnimSpeed > cLegoMiniFig::m_FigRunSpeedHigh) {
					m_RunAnimSpeed = cLegoMiniFig::m_FigRunSpeedHigh;
				}
			}
			else if (m_RunAnimSpeed > cLegoMiniFig::m_FigRunSpeedHighest) {
				m_RunAnimSpeed = cLegoMiniFig::m_FigRunSpeedHighest;
			}

			Matrix matrix;
			matrix = m_pBody->pRenderObject->Rot;
			Vector dir;
			dir.Set(matrix.m[0][1], matrix.m[1][1], matrix.m[2][1]);
			if (dir.y > 0.25f) {
				Vector pos = m_FootContactPos;
				pos.y += 0.2f;
				gTheGameManager.pEffectsManager->m_pFlameTrails->DropTrail(pos, dir, pPhysicsObject, 1);
			}
		}
		else {
			m_RunAnimSpeed = m_RunAnimSpeed - p_time * 5.0f;
			if (m_RunAnimSpeed < cLegoMiniFig::m_FigRunSpeedDefault) {
				m_RunAnimSpeed = cLegoMiniFig::m_FigRunSpeedDefault;
			}
		}

		anim->SetManualSpeed(1, m_RunAnimSpeed);
		anim->SetManualSpeed(2, m_RunAnimSpeed);
		anim->SetManualSpeed(3, m_RunAnimSpeed);
		m_pBody->MoveWalkerSkeleton(((g_figRunSpeedBias + cLegoMiniFig::m_FigRunSpeedDefault) / (g_figRunSpeedBias + m_RunAnimSpeed)) * 5.0f, 1);
		if (m_RunAmount > 0.05f) {
			m_pBody->ProcessFootsteps(1);
		}
		break;
	}
	case tMiniFigRunBlend:
		m_RunBlend = p_time * 3.0f + m_RunBlend;
		anim->SetManualBlend(m_RunBlend);
		if (m_RunBlend > 1.0f) {
			anim->InitAnimIDIntoSlot(m_RunLoopAnim, 1);
			anim->InitAnimIDIntoSlot(m_RunLeftAnim, 2);
			anim->InitAnimIDIntoSlot(m_RunRightAnim, 3);
			anim->SetManualParameters(1, cLegoMiniFig::m_FigRunSpeedDefault, 0.0f, 0);
			anim->SetManualParameters(2, cLegoMiniFig::m_FigRunSpeedDefault, 0.0f, 0);
			anim->SetManualParameters(3, cLegoMiniFig::m_FigRunSpeedDefault, 0.0f, 0);
			anim->SetManualBlend(1.0f);
			m_RunState = tMiniFigRunRunning;
			m_RunBlend = 0.0f;
			m_pBody->PhysicsGroup = m_pRacer->m_PhysicsGroup + 1;
		}
		break;
	}

	PositionFigHead();
	MakeTheMiniFigLookSomewhereInteresting();
}

// FUNCTION: LEGORACERS2 0x450c10
void cLegoMiniFig::ModeInitNoAnimation()
{
	m_State = tMiniFigModeNoAnimation;
	cCollisionSystem::DisableCollisions(m_pBody->GetCollisionObject());
}

// Empty on PC (PS2 has a body); the linker shared it with the other empty `ret 4` functions.
// FUNCTION: LEGORACERS2 0x4ef550 FOLDED
void cLegoMiniFig::ModeNoAnimation(float)
{
}

// FUNCTION: LEGORACERS2 0x450c30
void cLegoMiniFig::ModeInitStanding()
{
	m_State = tMiniFigModeStanding;
	cAnimMaster* anim = m_pBody->m_pAnimMaster;
	anim->m_Mode = 1;
	anim->InitAnimIntoSlot("IDLE_LOOP", 0);
	anim->InitAnimIntoSlot("IDLE_LOOP", 1);
	anim->InitAnimIntoSlot("IDLE_LOOP", 2);
	anim->SetManualParameters(0, 1.0f, 0.0f, 0);
	anim->SetManualParameters(1, 1.0f, 1.0f, 0);
	anim->SetManualBlend(1.0f);
	cCollisionSystem::EnableCollisions(m_pBody->GetCollisionObject());
	m_pBody->SyncPathedMobile();
	m_pBody->GetControl().SetPhysicsSleep(1);
	m_pBody->SetForwardDirFromQuat(m_StartRot);
}

// FUNCTION: LEGORACERS2 0x450d10
void cLegoMiniFig::ModeStanding(float p_time)
{
	PositionFigHead();
	if (gTheGameManager.GetGameState() == tGSBonus) {
		int value = gTheGameManager.pBonusGameManager->m_State;
		if (gpRaceData->WorldID == tWorldSandyBay && m_pRacer == 0) {
			if (value == tBonusStatePressWhenReady || value == tBonusStateActive) {
				m_pBody->MoveWalkerSkeleton(1.0f, 1);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x450d60
void cLegoMiniFig::MakeTheMiniFigLookSomewhereInteresting()
{
	m_pBody->HeadOverride(0);
	if (gTheGameManager.GetGameState() == tGSFoyer) {
		Vector target;
		if (gTheGameManager.pFoyerManager->GetTargetPos(target)) {
			m_pBody->SetHeadTarget(target);
			m_pBody->HeadOverride(1);
		}
	}
	else if (gTheGameManager.GetGameState() == tGSRace) {
		cCheckPointObjectInfo* link = m_pRacer->m_pRaceProgress;
		if (link) {
			int index = link->NearestCPIndex;
			cRaceManager* tracks = gTheGameManager.pRaceManager;
			if (!index) {
				index = tracks->m_pCheckPointSupervisor->m_Start;
			}

			Vector* trackPos = &tracks->m_pCheckPointSupervisor->m_CheckPoints[index - 1]->GetGateCentre();
			Vector target = *trackPos;
			m_pBody->HeadOverride(1);
			m_pBody->SetHeadTarget(target);
		}
	}
}

// FUNCTION: LEGORACERS2 0x450e40
int cLegoMiniFig::SpecialCameraControl(cCamera* p_camera, int& p_result)
{
	m_pRacer->ProcessNormalRacerCamera(p_camera, p_result, 6.0f, 1.0f);
	return 1;
}

// FUNCTION: LEGORACERS2 0x450e70
void cLegoMiniFig::SetupLegodudeFootsteps()
{
	cLegoSkeleton* body = m_pBody;
	float volume = 0.5f;
	sSkelFootsteps* steps = &body->m_Footsteps;
	steps->m_On = 1;
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	String24* owner = &m_pBody->Name;
	static sInitSoundEffect Step1("MFStep1", "game data\\sounds\\footstep\\grass04.vag", *owner);
	static sInitSoundEffect Step2("MFStep2", "game data\\sounds\\footstep\\grass05.vag", *owner);
	sound->SfxAddSound(&Step1, m_pBody, 0);
	sound->SfxAddSound(&Step2, m_pBody, 0);
	steps->m_Voices[0] = sound->SfxGetSound(m_pBody, &String24("MFStep1"));
	steps->m_Voices[1] = sound->SfxGetSound(m_pBody, &String24("MFStep2"));
	steps->m_Voices[0]->SetVol(volume, volume);
	steps->m_Voices[0]->SetPitch(1.0f);
	steps->m_Voices[0]->SetFlags(0x80);
	steps->m_Voices[0]->StopSound();
	steps->m_Voices[1]->SetVol(volume, volume);
	steps->m_Voices[1]->SetPitch(1.0f);
	steps->m_Voices[1]->SetFlags(0x80);
	steps->m_Voices[1]->StopSound();
	steps->m_numVoices = 2;
	steps->m_numSteps = 2;
	steps->m_Steps[0].m_Frame = 6.0f;
	steps->m_Steps[0].m_Dust = 0;
	steps->m_Steps[0].m_VoiceIndex = 0;
	steps->m_Steps[1].m_Frame = 16.0f;
	steps->m_Steps[1].m_Dust = 0;
	steps->m_Steps[1].m_VoiceIndex = 1;
}

// FUNCTION: LEGORACERS2 0x451210
void cLegoMiniFig::ShutdownFootsteps()
{
	cPS2SoundInterface* sound = cSoundInterface::GetSoundSystem(1);
	sSkelFootsteps* steps = &m_pBody->m_Footsteps;
	sound->SfxRemoveSound(steps->m_Voices[1]);
	sound->SfxRemoveSound(steps->m_Voices[0]);
}

// FUNCTION: LEGORACERS2 0x451250
void cLegoMiniFig::SetForcedTexture(cTextureBlend& p_texture)
{
	m_ForcedTexture = p_texture;
}

// FUNCTION: LEGORACERS2 0x451270
void cLegoMiniFig::SetForcedMaterial(int p_material)
{
	m_ForcedMaterial = p_material;
}

// FUNCTION: LEGORACERS2 0x451280
void cLegoMiniFig::ResetForcedTexture()
{
	m_ForcedTexture.Effect = -1;
}

// FUNCTION: LEGORACERS2 0x451290
void cLegoMiniFig::ResetForcedMaterial()
{
	m_ForcedMaterial = -1;
}

struct sShCol {
	float m_r;
	float m_g;
	float m_b;
	float m_a;
	sShCol()
	{
		m_r = 0.0f;
		m_g = 0.0f;
		m_b = 0.0f;
		m_a = 0.0f;
	}
};

struct sShMat {
	sShCol m_diffuse;
	sShCol m_ambient;
	sShCol m_specular;
	sShCol m_emissive;
	float m_power;
	float m_Transparency; // UNSURE-NAME
	int m_TransparencyType; // UNSURE-NAME
	char m_name[8];
	void* m_cb;
	sShMat()
	{
		m_power = 0.0f;
		m_Transparency = 0.0f;
		m_TransparencyType = 0;
		m_name[0] = 0;
		m_cb = 0;
	}
	void SetAnimName(const char* p_name) { ((sAIShieldName*) this)->SetAnimName(p_name); }
};

// FUNCTION: LEGORACERS2 0x4512a0
void cLegoMiniFig::InitialiseShield()
{
	cMaterialProps desc;
	desc.m_Diffuse = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	desc.m_Emissive = sColour(1.0f, 1.0f, 1.0f, 1.0f);
	desc.m_Ambient = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	desc.m_Specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
	desc.m_Power = 0.0f;
	desc.m_Transparency = 0.5f;
	desc.m_TransparencyType = tAdditiveAlpha;
	desc.SetAnimName("SHIELD");
	m_ShieldMaterial = gpRenderer->LoadMaterial(desc, 1);
	m_ShieldTexture = gpRenderer->LoadTexture("game data\\common\\textures\\shield\\shield.tga", tMapTypeSpecular, -1, 1, 1);
	m_ShieldTime = 0.0f;
	m_ShieldDuration = 0.0f;
	gTheGameManager.AddToShieldAnimator(m_pHead->pRenderObject, 0);
	gTheGameManager.AddToShieldAnimator(m_pBody->pRenderObject, 0);
}

// FUNCTION: LEGORACERS2 0x4513f0
void cLegoMiniFig::ShutdownShield()
{
	gTheGameManager.RemoveFromShieldAnimator(m_pBody->pRenderObject);
	gTheGameManager.RemoveFromShieldAnimator(m_pHead->pRenderObject);
	gpRenderer->UnloadTexture(m_ShieldTexture, 1);
	gpRenderer->UnloadMaterial(m_ShieldMaterial);
}

// FUNCTION: LEGORACERS2 0x451440
void cLegoMiniFig::UpdateShield()
{
	if (m_ShieldTime > 0.0f) {
		if (cEventList::m_bAnyScriptActive != 1) {
			float alpha;
			if (m_ShieldDuration - 0.2f < m_ShieldTime) {
				alpha = 1.0f - (m_ShieldDuration - m_ShieldTime) * 5.0f;
			}
			else {
				float fadeStart = m_ShieldDuration - 2.0f;
				if (fadeStart < m_ShieldTime) {
					alpha = 0.0f;
				}
				else {
					alpha = (fadeStart - m_ShieldTime) / fadeStart;
				}
			}

			gTheGameManager.SetShieldAnimator(m_pHead->pRenderObject, alpha);
			gTheGameManager.SetShieldAnimator(m_pBody->pRenderObject, alpha);
			m_ShieldTime = m_ShieldTime - cAtomPhysics::Physics30FPSRatio * 0.033333335f;
			if (m_ShieldTime >= 0.0f) {
				return;
			}

			m_ShieldTime = 0.0f;
		}

		ResetForcedTexture();
		ResetForcedMaterial();
	}
}

// FUNCTION: LEGORACERS2 0x451540
void cLegoMiniFig::TriggerShield(float p_duration)
{
	if (cEventList::m_bAnyScriptActive != 1 && m_ShieldTime <= 0.0f) {
		cTextureBlend id;
		id.Effect = 1;
		id.TextureIndex = (short) m_ShieldTexture;
		id.CoordIndex = 0;
		id.TilingInfo = 0;
		SetForcedTexture(id);
		SetForcedMaterial(m_ShieldMaterial);
		UpdateShield();
		m_ShieldTime = p_duration;
		m_ShieldDuration = p_duration;
	}
}

// cAtomPhysics::`scalar deleting destructor' (0x451600) is an ICF fold group: paired through the fold pin in
// third_party/strmbase/library_folds.txt, whichever copy the linker keeps.

// The sparks spawner and the pointer the callbacks use. Its cAtomPhysics is initialised by 0x4515c0 and destroyed
// by 0x451630.
// GLOBAL: LEGORACERS2 0x56f638
cLegoCollisionEffects gLegoCollisionEffects;

// GLOBAL: LEGORACERS2 0x5430f8
cLegoCollisionEffects* gpLegoCollisionEffects = &gLegoCollisionEffects;

// FUNCTION: LEGORACERS2 0x451640
void cLegoSkeleton::CollisionEffectCallBack(cCollisionInfo* p_contact_arg)
{
	sMiniFigContact* contact = (sMiniFigContact*) p_contact_arg;
	if (cEventList::m_bAnyScriptActive == 0) {
		cMobilePhysics* mine = contact->m_pMobileA;
		sPhysicalSurfaceProps params;
		cMobilePhysics* other = contact->m_pMobileB;
		if (other == (cMobilePhysics*) cObject::pPhysicsObject) {
			mine = other;
			other = contact->m_pMobileA;
		}

		Vector point = contact->m_RelPos;
		Vector* pos = mine->GetPosition();
		point.x = point.x + pos->x;
		point.y = point.y + pos->y;
		point.z = point.z + pos->z;
		other->GetSurfacePropsAtPos(params, point, 1.0f);
		Vector* normal = &contact->m_Impact;
		// PORT: the original calls the out-of-line GetLength (0x4403a0), which sums x, y, z
		gpLegoCollisionEffects->SpawnSparks(&point, sqrtf(normal->DotXYZ(*normal)), params.m_Colour, params.m_EffectScale);
		if (m_pMiniFig) {
			if (other->IsMobile(0)
				&& normal->z * contact->m_Normal.z + normal->y * contact->m_Normal.y + contact->m_Normal.x * normal->x
					< -10.0f) {
				m_pMiniFig->TriggerShield(5.0f);
			}

			if (contact->m_RelPos.y < -0.4f) {
				Vector contactPos = *contact->m_pMobileA->GetPosition();
				cLegoMiniFig* owner = m_pMiniFig;
				contactPos.x += contact->m_RelPos.x;
				contactPos.y += contact->m_RelPos.y;
				contactPos.z += contact->m_RelPos.z;
				owner->m_FootContactPos = contactPos;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x451800
void cLegoSkeleton::SetFeedback(float p_speed)
{
	if (m_pMiniFig) {
		cLegoRacer* car = m_pMiniFig->m_pRacer;
		if (car && car->GetRacerControl() == tRacerControlHuman) {
			cController* record = gpControlInterface->GetController(car, 0, 0, 1);
			if (record) {
				cInputDevice* device = record->GetRealDevice();
				if (device && device->IsAForceFeedbackDevice()) {
					device->ApplySpring(0.5f);
					device->ApplyFriction(0.0f);
					cLegoRacer* owner = m_pMiniFig->m_pRacer;
					cInputDevice* effect = owner->m_ForceFeedback.m_pDevice;
					if (effect) {
						if (owner->m_RageBoost <= 0.0f) {
							effect->RemoveSinePeriodic();
							owner->m_ForceFeedback.m_SinePlaying = 0;
							return;
						}

						if (!owner->m_ForceFeedback.m_SinePlaying) {
							effect->ApplySinePeriodic(100.0f, 0.5f);
							owner->m_ForceFeedback.m_SinePlaying = 1;
						}
					}
				}
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4518d0
int cLegoSkeleton::UpdatePhysics()
{
	if (!m_ContactObject) {
		cLegoRacer* car = m_pMiniFig->m_pRacer;
		if (car && m_pMiniFig->m_State == tMiniFigModeOnFoot) {
			car->m_Surface.ResetGrip();
			car = m_pMiniFig->m_pRacer;
			if (car) {
				Vector* velocity = &((cGeneralMobile*) car->GetCurrentMobile())->GetVel();
				float speed = velocity->GetLength();
				SetFeedback(speed * g_mpsToMph);
			}
		}
	}

	return cWalkerSkeleton::UpdatePhysics();
}

// FUNCTION: LEGORACERS2 0x451960
void cLegoSkeleton::ProcessMessage(String24& p_name, void* p_value_arg)
{
	int* p_value = (int*) p_value_arg;
	if (p_name == LRMSG_HitPits) {
		m_pMiniFig->m_pRacer->HitThePits(*(float*) p_value);
	}
	else if (p_name == LRMSG_HitPickup) {
	}
	else if (p_name == LRMSG_HitRacer) {
		cLegoRacer* car = m_pMiniFig->m_pRacer;
		if (car) {
			car->ProcessMessage(LRMSG_HitRacer, p_value);
		}
	}
	else if (p_name == LRMSG_HitGoldenBrick) {
		m_pMiniFig->m_pRacer->ProcessMessage(LRMSG_HitGoldenBrick, p_value);
	}
	else if (p_name == LRMSG_HitBonusVortex) {
		m_pMiniFig->m_pRacer->ProcessMessage(LRMSG_HitBonusVortex, p_value);
	}
}
