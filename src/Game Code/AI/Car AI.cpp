#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/AI/Car AI.h"

#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Core/maths.h"
#include <math.h>
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Weapons/Weapon Nemesis.h"

#include "Game Code/Front End/Secondary Controls.h"
#include "Game Code/Scripting/Scripted Event List.h"
#include "Game Code/Weapons/Lego Weapons.h"
#include "Engine/Core/Math Macros.h"
#include "Engine/Core/Random.h"
#include "Game Code/Game Objects/Lego Object Messages.h"
#include "Game Code/Game Control/Game Data.h"
#include "Engine/Objects/CheckPoint.h"
#include "Game Code/Game Control/Race Control.h"
#include "Game Code/Game Objects/Minifigs.h"
#include "Engine/Render/Camera.h"





// Unit 0x455ae0 - 0x4597b0. 0x455ae0 / 0x455af0 are the maths.h initialiser; 0x455b00 .. 0x455c50
// are the dynamic initialisers of the globals below.

// GLOBAL: LEGORACERS2 0x53205c
static const float k_pathOffsetBlend = 0.05f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532060
static const float k_pathOffsetSteerGain = 0.6f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532064
static const float k_powerslideMaxPathOffset = 10.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532068
static const float k_maxPathOffset = 0.9f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53206c
static const float k_avoidTurnDegrees = 50.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532070
static const float k_overtakePathOffset = 0.3f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532074
static const float k_recoveryDelay = 1.5f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532078
static const float k_avoidDuration = 0.21f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53207c
static const float k_stuckTimeLimit = 4.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532080
static const float k_reverseDuration = 0.6f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532084
static const float k_straightTimeForBoost = 1.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532088
static const float k_maxWeaponHoldTime = 10.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53208c
static const float k_powerDemandInterval = 10.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532090
static const float k_minCornerSpeed = 20.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532094
static const float k_maxCornerSpeed = 35.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x532098
static const float k_minCornerSpeedArctic = 15.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x53209c
static const float k_maxCornerSpeedArctic = 25.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5320a0
static const float k_baseTopSpeed = 60.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5320a4
static const float k_farClosingSpeed = 26.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5320a8
static const float k_minClosingSpeed = 10.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5320ac
static const float k_nearCarDistance = 6.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5320b0
static const float k_thunderballNearDistance = 4096.0f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5320b4
static const float k_fireDelay = 0.1f; // UNSURE-NAME

// GLOBAL: LEGORACERS2 0x5320b8
static const int PerceptPriority[6] = {tAIDataPickup, tAIDataCheckpoint, tAIDataRacerCar,
	tAIDataWeapon, tAIDataWalker, tAIDataObstacle};

// Per-car AI tuning: eight rows of five floats, indexed by the car's number.
// GLOBAL: LEGORACERS2 0x5320d0
static const float AIProfiles[8][5] = {
	{0.9f, 0.9f, 0.9f, 0.9f, 0.9f},
	{0.3f, 0.8f, 0.6f, 0.9f, 0.9f},
	{0.4f, 0.8f, 0.6f, 0.8f, 0.6f},
	{0.9f, 0.5f, 0.2f, 0.4f, 0.5f},
	{0.8f, 0.4f, 0.6f, 0.8f, 0.8f},
	{0.9f, 0.3f, 0.6f, 0.6f, 0.6f},
	{0.8f, 0.8f, 0.8f, 0.8f, 0.8f},
	{0.6f, 0.9f, 0.8f, 0.8f, 0.8f},
};

// UNSURE-NAME (NAME-FIT)
// GLOBAL: LEGORACERS2 0x56f7c8
static float g_nearCarDistanceSq = k_nearCarDistance * k_nearCarDistance;

// GLOBAL: LEGORACERS2 0x56f7dc
static float PickupMaxDotP = (float) cos((float) (g_pi * 0.0055555557f) * 20.0f);

// VTABLE: LEGORACERS2 0x532170
class cRegisterCarAIObject : public cObjectFactory {
public:
	cRegisterCarAIObject(const char* p_name) : cObjectFactory(p_name) {}
	// FUNCTION: LEGORACERS2 0x455c70
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cCarAIObject((sObjectDesc*) p_desc); }
};

// GLOBAL: LEGORACERS2 0x56f7e0
cRegisterCarAIObject RegisterCarAIObject = cRegisterCarAIObject("cCarAIObject");

// GLOBAL: LEGORACERS2 0x543590
cObjectFactory* pCarAIObj = &RegisterCarAIObject;

// GLOBAL: LEGORACERS2 0x56f818
int cCarAIObject::RefCount = 0;

// FUNCTION: LEGORACERS2 0x455ca0
cCarAIObject::cCarAIObject(sObjectDesc* p_desc) : cLegoAIObject(p_desc)
{
	m_CarNumber = ++RefCount;
}

// FUNCTION: LEGORACERS2 0x455d60 FOLDED
void cCarAIObject::InitialiseObject()
{
	cObject::InitialiseObject();
	ResetObject();
}

// The mobile that owns a physics body (the AI's targets are bodies). UNSURE-NAME: no PS2 symbol.
static inline cGeneralMobile* OwnerMobile(cAtomPhysics* p_body)
{
	return (cGeneralMobile*) p_body->pOwner;
}

// An object is a car when the type byte in its flags is 3.
static inline int IsCar(cObject* p_object)
{
	return (char) p_object->GetControl().GetAIData() == tAIDataRacerCar;
}

// The racer that drives a mobile: a car has it directly; otherwise the mobile is the on-foot figure's skeleton
// (cLegoSkeleton), whose minifig holds the racer.
static inline cLegoRacer* Driver(cGeneralMobile* p_car)
{
	if (!IsCar(p_car)) {
		return ((cLegoSkeleton*) p_car)->m_pMiniFig->m_pRacer;
	}
	return ((cLegoCar*) p_car)->m_pRacer;
}

// One value of a car's tuning row, read through a float-returning getter: the original copies the plain values
// with fld / fstp (a plain `row[1]` copy is an integer move) and indexes the table from the car number each time.
static inline float AIParam(int p_car, int p_i)
{
	return AIProfiles[p_car - 1][p_i];
}

// FUNCTION: LEGORACERS2 0x455d80
void cCarAIObject::ResetObject()
{
	if (IsCar(m_pCar)) {
		m_IsDinoBoss = ((cLegoCar*) m_pCar)->m_pRacer->m_RacerType == tRacerTypeDinoBoss;
	}
	m_RadiusSq = 2100.0f;
	if (m_pSupervisor->m_Count > 0) {
		m_pSection = m_pSupervisor->m_Sections[0];
		m_Quad = 0;
	}
	// the store order affects the emitted code
	float f = k_baseTopSpeed * 0.5f;
	float scaled = f * gpRaceData->CurrentDifficulty; // named: c2 folds f * x + f into (x + 1) * f
	m_maxSpeed = scaled + f;
	m_State = tCarAIStateWaiting;
	m_StateTimer = 10000.0f;
	m_Dir = Vector(0.0f, 0.0f, 1.0f);
	m_Forward = 1;
	m_TakeShortcuts = 0;
	m_Speed = 0.0f;
	m_Velocity = Vector(0.0f, 0.0f, 0.0f);
	m_StuckTime = 0.0f;
	m_FollowDist = 0.0f;
	m_StuckCount = 0;
	m_StraightTime = 0.0f;
	m_WrongWayTime = 0.0f;
	m_FireTimer = 0.0f;
	m_WeaponHeldTime = 0.0f;
	m_CheckpointTestTime = 0.0f;
	m_AvoidState = 0;
	m_Locked = 1;
	m_FireAfterState = 0;
	m_AiReachedTarget = 1;
	m_SaveTimer = 0.0f;
	m_LateralOffset = 0.0f;
	m_PathOffset = 10001.0f;
	m_TargetPathOffset = 0.0f;
	m_DemandTimer = 0;
	m_DemandInterval = 10000.0f;
	m_StuckRespawn = 0;
	m_HasSaved2 = 0;
	m_ReverseCount = 0;
	m_pTarget = 0;
	m_pTargetCar = 0;
	m_Tick = m_CarNumber;
	sAINear* entry = m_Near;
	for (; entry != m_Near + 32; entry++) {
		entry->m_Dist = 0;
		entry->m_Dot = 0;
		entry->m_pBody = 0;
	}
	m_NearCount = 0;
	int p = m_CarNumber;
	m_Skill = AIParam(p, 0) * gpRaceData->CurrentDifficulty;
	m_CorneringSkill = AIParam(p, 1);
	m_BrakingSkill = AIParam(p, 2);
	m_PowerSkill = AIParam(p, 3) * gpRaceData->CurrentDifficulty;
	m_AwarenessSkill = AIParam(p, 4);
	m_Input.SetAxis(0, 0.0f);
	m_Input.SetAxis(1, 0.0f);
	m_Input.SetBit0(0);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	Vector* position = m_pCar->GetPosition();
	m_SavedPos = *position;
	m_FallbackPos = *position;
	m_SavedRot = *m_pCar->GetQuaternion();
}

// FUNCTION: LEGORACERS2 0x456010
void cCarAIObject::StartSequenceInitiated()
{
	float base = RS_PowerWindowTime + RS_PowerWindowTime;
	cRandom* random = cRandom::GetRandomWrapper();
	float roll = random->FUN_inline_RandFloat();
	if (roll < m_PowerSkill) {
		cRandom* random2 = cRandom::GetRandomWrapper();
		float jitter;
		if (random2->m_CriticalEnabled == 0) {
			jitter = -1.0f;
		}
		else {
			// `* 2.0f` (emitted as fadd st,st) rather than `g + g`: one arithmetic node less, which sets
			// the RNG imul operand tie (matching_rules X15).
			cRandqfloat* stream = &random2->m_Float0;
			jitter = stream->GetScaledRand(2.0f) - 1.0f;
		}
		m_StateTimer = RS_PowerStepTime * jitter + base;
		m_DemandInterval = k_powerDemandInterval;
		return;
	}
	m_StateTimer = RS_PowerStepTime + base;
	m_DemandInterval = k_powerDemandInterval;
}

// Whether the car's driver is not computer controlled. The compare is written in each arm to match the code.
static inline int NotDriven(cGeneralMobile* p_car)
{
	if (IsCar(p_car)) {
		return ((cLegoCar*) p_car)->m_pRacer->GetRacerControl() != tRacerControlComputer;
	}
	return ((cLegoSkeleton*) p_car)->m_pMiniFig->m_pRacer->GetRacerControl() != tRacerControlComputer;
}


// FUNCTION: LEGORACERS2 0x4560f0
int cCarAIObject::UpdateObject(float p_time)
{
	cLegoCar* car = (cLegoCar*) m_pCar;
	m_Input.m_D[0] = 0;
	m_Input.m_D[1] = 0;
	m_Input.m_Buttons[1] = 0;
	m_Input.m_Buttons[0] = 0;
	int other = NotDriven(car);
	if (m_IsDinoBoss != 0) {
		m_DemandTimer += p_time;
		if (m_DemandTimer > m_DemandInterval) {
			MrHatesHatesYouAll();
		}
	}
	m_CheckpointTestTime += p_time;
	m_SaveTimer = m_SaveTimer - p_time;
	if (m_SaveTimer < 0.0f) {
		unsigned int flags = 0;
		int mode = 0;
		if (IsCar(m_pCar)) {
			mode = ((cLegoCar*) m_pCar)->m_WheelsOnGround;
			flags = ((cLegoCar*) m_pCar)->m_pRacer->m_RacerFlags & 4;
		}
		if (mode == 4 && !flags) {
			if (gTheGameManager.GetGameState() != tGSRace) {
				Matrix* matrix = m_pCar->GetRotationMat();
				// matrix column 1, copied element by element
				Vector up;
				float ux = matrix->m[0][1];
				up.x = ux;
				float uy = matrix->m[1][1];
				up.y = uy;
				float uz = matrix->m[2][1];
				up.z = uz;
				up.Normalise();
				if (up.DotXYZ(Vector(0.0f, 1.0f, 0.0f)) > 0.95f) { // PORT: grouped as the original
					m_SavedPos = *m_pCar->GetPosition();
					m_SavedRot = *m_pCar->GetQuaternion();
				}
			}
			else {
				sAIQuadRec* node = &m_pSection->m_Quads[m_Quad];
				m_SavedPos = node->m_Pos;
				Vector dir = node->m_Dir;
				if (m_Forward == 0) {
					dir.x = -dir.x;
					dir.y = -dir.y;
					dir.z = -dir.z;
				}
				m_SavedRot.CreateLineOfSightOri(dir, Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 1.0f, 0.0f), 0);
			}
			m_SaveTimer = 2.0f;
		}
	}
	if (++m_Tick & 1) {
		Matrix* matrix = m_pCar->GetRotationMat();
		Vector facing;
		float fx = matrix->m[0][2];
		facing.x = fx;
		float fy = matrix->m[1][2];
		facing.y = fy;
		float fz = matrix->m[2][2];
		facing.z = fz;
		Vector& velocity = m_Velocity; // UNSURE-REF: reference local reproduces original order; author intent unverified
		velocity = m_pCar->GetVel();
		if (velocity.DotXYZ(velocity) < 0.0001f) { // PORT: grouped as the original
			m_Speed = 0.0f;
		}
		else {
			float speed = velocity.Normalise();
			facing = velocity;
			m_Speed = speed;
		}
		if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
			m_pLastSection = m_pSection;
			m_LastQuad = m_Quad;
			((cAISupervisor*) m_pSupervisor)->FindNextPoint(&m_pSection, &m_Quad,
													 *m_pCar->GetPosition(), facing,
													 m_Forward, m_TakeShortcuts, m_pTargetCar);
		}
	}
	if (m_Tick == 25) {
		m_Tick = 0;
	}
	if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		float limit = m_pSection->m_SpeedLimit;
		if (m_pCar->GetPosition()->y < limit) {
			m_pLastSection = m_pSection;
			m_LastQuad = m_Quad;
			((cAISupervisor*) m_pSupervisor)->FindWhereIAm(&m_pSection, &m_Quad,
													 *m_pCar->GetPosition());
			limit = m_pSection->m_SpeedLimit;
			if (m_pCar->GetPosition()->y < limit - 100.0f) {
				PinkMe();
			}
		}
	}
	if (gpRaceData->RaceType == tRaceTypeBattle || other) {
		return 1;
	}
	if (m_Tick == 1) {
		PerceiveEnvironment();
	}
	if (m_Tick == 9) {
		if (gTheGameManager.GetGameState() == tGSRace) {
			CheckpointTest(m_CheckpointTestTime);
		}
		m_CheckpointTestTime = 0.0f;
	}
	if (m_Tick == 17) {
		if (IsCar(m_pCar) && m_Locked == 0) {
			cLegoWeapon* entity = FUN_inline_AIEvents()->DoesRacerHaveAWeapon(((cLegoCar*) m_pCar)->m_pRacer);
			if (entity != 0) {
				DoWeaponUsage(entity);
			}
			DoRageUsage();
		}
		cLegoCar* c = (cLegoCar*) m_pCar;
		if (!IsCar(c)) {
			m_TakeShortcuts = 1;
		}
		else if (c->m_Health / c->m_maxHealth < m_CorneringSkill * 0.5f) {
			m_TakeShortcuts = 1;
		}
		else {
			m_TakeShortcuts = 0;
		}
		if (m_Locked == 0) {
			ExaminePerception();
		}
		else {
			UpdateLockedState();
		}
	}
	switch (m_State) {
	case tCarAIStateRecovering:
		Recovering();
		break;
	case tCarAIStateStopping:
		m_StateTimer = m_StateTimer - p_time;
		if (m_StateTimer < 0.0f) {
			m_StuckTime = k_stuckTimeLimit + 1.0f;
			if (IsTrackAIIsCrapAt() != 0) {
				IAmStuckHelpMe();
			}
		}
		break;
	case tCarAIStateAvoiding:
	case tCarAIStateReversing:
		m_StateTimer = m_StateTimer - p_time;
		if (m_StateTimer < 0.0f) {
			m_State = tCarAIStateDriving;
			m_Locked = 0;
		}
		break;
	case tCarAIStateAvoidingToPoint:
		m_StateTimer = m_StateTimer - p_time;
		if (m_StateTimer < 0.0f) {
			m_State = tCarAIStateMovingToPoint;
		}
		break;
	case tCarAIStateFollowing:
		Following(p_time);
		break;
	case tCarAIStateMovingToPoint:
		DoMoveToPoint(p_time);
		break;
	}
	if (m_ReverseCount >= 2) {
		IAmStuckHelpMe();
		m_ReverseCount = 0;
	}
	int state = m_State;
	if (state == tCarAIStateStopping) {
		m_StuckTime += p_time;
	}
	if (m_State == tCarAIStateWaiting) {
		m_StateTimer = m_StateTimer - p_time;
		if (m_StateTimer < 0.0f) {
			m_State = tCarAIStateDriving;
			m_Locked = 0;
			DecideWhereToGo(p_time);
		}
	}
	else if (m_StuckTime > k_stuckTimeLimit) {
		switch (state) {
		case tCarAIStateReversing:
			IAmStuckHelpMe();
			break;
		case tCarAIStateStopping:
			m_Input.m_D[0] = 0;
			m_Input.SetBit0(0);
			m_Input.SetBit1(0);
			m_Input.SetBit2(1);
			m_State = tCarAIStateReversing;
			m_ReverseCount = m_ReverseCount + 1;
			m_StateTimer = k_reverseDuration;
			m_Locked = 1;
			m_StuckTime = 0.0f;
			break;
		default:
			m_Input.m_D[0] = 0;
			m_Input.SetBit1(1);
			m_Input.SetBit0(0);
			m_Input.SetBit2(1);
			m_State = tCarAIStateStopping;
			m_StateTimer = 1.0f;
			m_Locked = 1;
			m_StuckTime = 0.0f;
			break;
		}
	}
	else {
		DecideWhereToGo(p_time);
	}
	if (m_State != tCarAIStateWaiting && m_State != tCarAIStateRecovering && m_pSupervisor->m_Count > 0 && m_pSection != 0) {
		if (m_pLastSection == m_pSection && m_LastQuad == m_Quad) {
			m_StuckTime += p_time;
		}
		else {
			m_StuckTime = 0.0f;
		}
	}
	cLegoCar* racerCar = (cLegoCar*) m_pCar;
	cWeaponsManager* weapons = FUN_inline_AIEvents();
	cLegoWeapon* entity = weapons->DoesRacerHaveAWeapon(racerCar->m_pRacer);
	if (entity != 0 && m_FireTimer <= 0.0f) {
		m_WeaponHeldTime += p_time;
	}
	else {
		m_WeaponHeldTime = 0.0f;
	}
	if (m_WeaponHeldTime > k_maxWeaponHoldTime) {
		m_WeaponHeldTime = 0.0f;
		m_FireTimer = k_fireDelay;
		m_Input.SetBit3(1);
	}
	if (m_FireTimer > 0.0f) {
		m_FireTimer = m_FireTimer - p_time;
	}
	else {
		m_Input.SetBit3(0);
	}
	if (gTheGameManager.GetGameState() == tGSRace && gTheGameManager.pRaceManager->m_pCheckPointSupervisor != 0) {
		cCheckPointObjectInfo* record = gTheGameManager.pRaceManager->m_pCheckPointSupervisor->FUN_inline_Find(m_pCar);
		if (record != 0 && record->GetLap() > record->GetNumLaps()) {
			m_HasSaved2 = 0;
			m_Input.SetBit4(0);
			m_Input.SetBit3(0);
		}
	}
	cLegoRacer* owner = Driver(m_pCar);
	if (((owner->m_RacerFlags & 1) == 1 && m_State != tCarAIStateWaiting) || cEventList::m_bAnyScriptActive != 0) {
		m_Input.m_D[0] = 0;
		m_Input.m_D[1] = 0;
		m_Input.m_Buttons[0] = 0;
		m_Input.m_Buttons[1] = 0;
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x456a00
void cCarAIObject::DecideWhereToGo(float p_time)
{
	sAIQuadRec* node = 0;
	if (0 < m_pSupervisor->m_Count && m_pSection != 0) {
		node = &m_pSection->m_Quads[m_Quad];
	}
	Vector target;
	if (m_State == tCarAIStateDriving) {
		Vector ref;
		if (m_Velocity.x == 0.0f && m_Velocity.z == 0.0f) {
			Matrix* matrix = m_pCar->GetRotationMat();
			ref.x = cAIObject::FUN_inline_MGet(matrix, 0, 2);
			ref.y = cAIObject::FUN_inline_MGet(matrix, 1, 2);
			ref.z = cAIObject::FUN_inline_MGet(matrix, 2, 2);
		}
		else {
			ref = m_Velocity;
		}
		if (m_pSupervisor->m_Count > 0 && m_pSection != 0) {
			((cAISupervisor*) m_pSupervisor)->GetAverageCurve(&m_pSection, &m_Quad, *m_pCar->GetPosition(), m_Forward,
									target, m_TakeShortcuts, ref);
		}
		else {
			target = m_Dir;
		}
	}
	else {
		target = m_Dir;
	}
	// The parens round the x products below are paren layers: they set the x87 term order (SUMWALK).
	// axis is reused for the facing column, the right column and the offset to the node
	Vector axis;
	cMobilePhysics* body = m_pCar->FUN_inline_MobileBody();
	Matrix* matrix = body->GetRotationMat();
	axis.x = cAIObject::FUN_inline_MGet(matrix, 0, 2);
	axis.y = cAIObject::FUN_inline_MGet(matrix, 1, 2);
	axis.z = cAIObject::FUN_inline_MGet(matrix, 2, 2);
	if (target.DotXZY(target) < 0.001f) { // PORT: grouped as the original
		target = Vector(0.0f, 0.0f, 1.0f);
	}
	if (axis.DotXZY(axis) < 0.001f) { // PORT: grouped as the original
		axis = Vector(0.0f, 0.0f, 1.0f);
	}
	axis.Normalise();
	target.Normalise();
	float dot = axis.DotXZY(target); // PORT: grouped as the original
	if (dot > 1.0f) {
		dot = 1.0f;
	}
	else if (dot < -1.0f) {
		dot = -1.0f;
	}
	float steer = (float) sqrt(1.0f - dot);
	body = m_pCar->FUN_inline_MobileBody();
	matrix = body->GetRotationMat();
	axis.x = cAIObject::FUN_inline_MGet(matrix, 0, 0);
	axis.y = cAIObject::FUN_inline_MGet(matrix, 1, 0);
	axis.z = cAIObject::FUN_inline_MGet(matrix, 2, 0);
	if (axis.DotXZY(axis) < 0.001f) { // PORT: grouped as the original
		axis = Vector(1.0f, 0.0f, 0.0f);
	}
	axis.Normalise();
	float side = axis.DotXZY(target); // PORT: grouped as the original
	if (steer < 0.2f) {
		m_StraightTime += p_time;
	}
	else {
		m_StraightTime = 0.0f;
	}
	if (side < 0.0f) {
		steer = -steer;
	}
	if (m_State == tCarAIStateDriving && node != 0) {
		axis = node->m_Pos;
		axis -= *m_pCar->GetPosition();
		matrix = m_pCar->GetRotationMat();
		Vector up(matrix->m[0][1], matrix->m[1][1], matrix->m[2][1]);
		Vector dir = node->m_Dir;
		if (m_Forward == 0) {
			dir.x = -dir.x;
			dir.z = -dir.z;
		}
		Vector cross;
		cross.Cross(up, dir);
		if (cross.DotXZY(cross) < 0.001f) { // PORT: grouped as the original
			cross = Vector(0.0f, 1.0f, 0.0f);
		}
		else {
			cross.Normalise();
		}
		float lat = axis.DotXZY(cross); // PORT: grouped as the original
		float right18 = node->m_Width0;
		float right1c = node->m_Width1;
		float absLat;
		if (lat >= 0.0f) {
			absLat = lat;
			if (m_Forward == 0) {
				lat = lat / right1c;
			}
			else {
				lat = lat / right18;
			}
		}
		else {
			absLat = -lat;
			if (m_Forward != 0) {
				lat = lat / right1c;
			}
			else {
				lat = lat / right18;
			}
		}
		m_LateralOffset = lat;
		if (m_PathOffset > 5.0f) {
			body = m_pCar->FUN_inline_MobileBody();
			m_FallbackPos = *body->GetPosition();
			m_PathOffset = m_LateralOffset;
		}
		steer = steer - (m_PathOffset - m_LateralOffset) * k_pathOffsetSteerGain;
		UpdateDesiredPathOffset();
		lat = m_LateralOffset;
		if (lat < 0.0f) {
			lat = -lat;
		}
		if (absLat < k_powerslideMaxPathOffset && lat > k_maxPathOffset && m_Speed > k_minCornerSpeed) {
			m_Input.m_Buttons[1] = m_Input.m_Buttons[1] | 2;
			steer = (m_CorneringSkill + 1.0f) * steer;
			m_StateTimer += p_time;
		}
		else if (lat > 1.0f) {
			// releases accelerate only: bit 1 (brake) is not set here
			m_Input.SetBit0(0);
			steer = (m_CorneringSkill + 1.0f) * steer;
			m_StateTimer += p_time;
		}
		else {
			m_Input.SetBit1(0);
			m_Input.SetBit0(1);
			m_Input.SetBit2(0);
			m_StateTimer = 0.0f;
		}
		if (lat > 0.5f) {
			m_StraightTime = 0.0f;
		}
		unsigned short extra = node->m_SlowDown;
		float speedScale = (float) extra * (1.0f / 100.0f); // PORT: times the reciprocal, as VC6 compiled the division
		if (IsCar(m_pCar)) {
			speedScale = (((cLegoCar*) m_pCar)->m_pRacer->m_EngineUpgrade + 1.0f) * speedScale;
		}
		speedScale = 1.0f - speedScale;
		float low;
		float high;
		if (gpRaceData->WorldID == tWorldArctic) {
			low = (k_baseTopSpeed - k_minCornerSpeedArctic) * speedScale + k_minCornerSpeedArctic;
			high = (k_baseTopSpeed - k_maxCornerSpeedArctic) * speedScale + k_maxCornerSpeedArctic;
		}
		else {
			low = (k_baseTopSpeed - k_minCornerSpeed) * speedScale + k_minCornerSpeed;
			high = (k_baseTopSpeed - k_maxCornerSpeed) * speedScale + k_maxCornerSpeed;
		}
		if (extra > 0) {
			if (extra > 0x32) {
				m_StraightTime = 0.0f;
			}
			if (high < m_Speed) {
				m_Input.SetBit1(1);
			}
			else if (low < m_Speed) {
				m_Input.SetBit0(0);
			}
		}
		if (IsCar(m_pCar) && low < m_Speed && ((cLegoCar*) m_pCar)->m_SndWheelSlip > 4.0f) {
			m_Input.SetBit0(0);
		}
		if ((m_Input.m_Buttons[1] & 0x10) == 0 && m_Speed > m_maxSpeed) {
			m_Input.SetBit0(0);
		}
		if (m_StateTimer > k_recoveryDelay) {
			m_pLastSection = m_pSection;
			m_LastQuad = m_Quad;
			((cAISupervisor*) m_pSupervisor)->FindWhereIAm(&m_pSection, &m_Quad, *m_pCar->GetPosition());
			m_State = tCarAIStateRecovering;
		}
	}
	if (!IsCar(m_pCar)) {
		if (steer > 0.1f) {
			steer = 1.0f;
		}
		else if (steer < -0.1f) {
			steer = -1.0f;
		}
		m_Input.SetBit1(0);
		m_Input.SetBit0(1);
		m_TargetPathOffset = 0.0f;
	}
	float out = steer;
	if (steer < -1.0f) {
		out = -1.0f;
	}
	else if (steer > 1.0f) {
		out = 1.0f;
	}
	m_Input.m_D[0] = (char) (int) (out * 127.0f);
}

// FUNCTION: LEGORACERS2 0x457260
void cCarAIObject::UpdateDesiredPathOffset()
{
	int found = 0;
	if (m_TargetPathOffset > k_maxPathOffset) {
		m_TargetPathOffset = k_maxPathOffset;
	}
	else if (-k_maxPathOffset > m_TargetPathOffset) {
		m_TargetPathOffset = -k_maxPathOffset;
	}

	float diff = m_TargetPathOffset - m_PathOffset;
	if (diff > 0.05f || diff < -0.05f) {
		int left;
		if (m_TargetPathOffset < m_PathOffset) {
			left = 1;
		}
		else {
			left = 0;
		}

		Matrix* matrix = m_pCar->GetRotationMat();
		Vector right;
		right.x = matrix->Get(2);
		right.y = matrix->Get(5);
		right.z = matrix->Get(8);
		matrix = m_pCar->GetRotationMat();
		Vector up;
		up.x = matrix->Get(1);
		up.y = matrix->Get(4);
		up.z = matrix->Get(7);
		for (int i = 0; i < m_NearCount && !found; i++) {
			if (IsCar(m_Near[i].m_pBody->pOwner) && m_Near[i].m_Dist < g_nearCarDistanceSq) {
				Vector toOther = *m_Near[i].m_pBody->GetPosition();
				toOther -= *m_pCar->GetPosition();
				int quadrant = FindQuadrant(right, toOther, up);
				if ((left && quadrant == tAIQuadrantRight) || (!left && quadrant == tAIQuadrantLeft)) {
					found = 1;
				}
			}
		}

		if (found) {
			return;
		}
	}

	// PORT: the offset decays to about 1e-37, where this step is below the smallest normal float. x87 keeps its 24
	// bits (wider exponent) and rounds again on the store: both roundings done scaled up, as there.
	float diffNow = m_PathOffset - m_TargetPathOffset;
	double step = (double) (float) ((double) diffNow * k_pathOffsetBlend * 0x1p64) * 0x1p-64;
	double eased = (double) (float) (((double) m_PathOffset - step) * 0x1p64) * 0x1p-64;
	m_PathOffset = (float) eased;
}

// FUNCTION: LEGORACERS2 0x457430
void cCarAIObject::Recovering()
{
	m_StuckTime = cMobilePhysics::DeltaTime * 0.3f + m_StuckTime;
	if (0 < m_pSupervisor->m_Count && m_pSection != 0) {
		sAIQuadRec* node = &m_pSection->m_Quads[m_Quad];
		float* n = (float*) node;
		m_Dir = node->m_Pos;
		m_Dir -= *m_pCar->GetPosition();
		const Vector& tv = m_Dir; // UNSURE-REF: reference local reproduces original order; author intent unverified
		if (tv.DotXYZ(tv) < 0.001f) { // PORT: grouped as the original
			m_Dir = Vector(0.0f, 0.0f, 1.0f);
		}
		float dist = m_Dir.Normalise();
		float smaller = __min(n[6], n[7]);
		if (dist < smaller) {
			m_State = tCarAIStateDriving;
			m_StuckTime = 0;
		}
		else if (smaller * 4.0f > dist) {
			{
				float t = (dist - smaller) / (smaller * 3.0f);
				Matrix* matrix = m_pCar->GetRotationMat();
				Vector out;
				((cAISupervisor*) m_pSupervisor)->GetAverageCurve(&m_pSection, &m_Quad, *m_pCar->GetPosition(), m_Forward, out, 0,
										Vector(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]));
				float rest;
				out.x *= (rest = 1.0f - t);
				out.y *= rest;
				out.z *= rest;
				m_Dir *= t;
				m_Dir += out;
			}
		}
	}
	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
}

// FUNCTION: LEGORACERS2 0x457670
void cCarAIObject::Following(float p_time)
{
	Vector* target = &m_Dir;
	*target = *m_pTarget->GetPosition();
	Vector* position = m_pCar->GetPosition();
	target->x = target->x - position->x;
	target->y = target->y - position->y;
	target->z = target->z - position->z;
	if (m_Dir.DotXYZ(m_Dir) < 0.001f) { // PORT: grouped as the original
		*target = Vector(0.0f, 0.0f, 1.0f);
	}
	float len = target->Normalise();
	if (len > m_FollowDist || m_FireAfterState != 0) {
		m_StateTimer = m_StateTimer - p_time;
	}
	m_FollowDist = len;
	if (m_StateTimer < 0.0f) {
		m_State = tCarAIStateDriving;
		m_Locked = 0;
		if (m_FireAfterState != 0) {
			m_Input.SetBit3(1);
			m_FireTimer = k_fireDelay;
			m_FireAfterState = 0;
		}
	}
	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
}

// FUNCTION: LEGORACERS2 0x4577b0
void cCarAIObject::ExaminePerception()
{
	if (!IsCar(m_pCar) || m_NearCount == 0) {
		return;
	}
	if (m_NearCount > 1) {
		m_TargetAhead = 0;
		int swapped;
		do {
			swapped = 0;
			for (int i = 0; i < m_NearCount - 1; i++) {
				if (m_Near[i].m_Dot < m_Near[i + 1].m_Dot) {
					swapped = 1;
					sAINear tmp = m_Near[i + 1];
					m_Near[i + 1] = m_Near[i];
					m_Near[i] = tmp;
				}
			}
		} while (swapped);
	}
	cAtomPhysics* saved = m_pTarget;
	int selected = -1;
	int found = 0;
	for (int j = 0; j < 6;) {
		found = 0;
		for (int i = 0; i < m_NearCount;) {
			cAtomPhysics* body = m_Near[i].m_pBody;
			char type = (char) body->pOwner->GetControl().GetAIData();
			m_pTarget = body;
			if (type == PerceptPriority[j]) {
				switch (type) {
				case tAIDataWeapon: {
					float r = gRandom()->FUN_inline_RandFloat();
					if (r >= m_AwarenessSkill) {
						break;
					}
				}
				case tAIDataObstacle:
					if (m_RadiusSq * 0.5f > m_Near[i].m_Dist) {
						found = DoObstacleAvoid();
					}
					break;
				case tAIDataRacerCar:
					if (m_RadiusSq * 0.5f > m_Near[i].m_Dist) {
						found = DoCarInteraction();
					}
					break;
				case tAIDataCheckpoint:
					if (m_RadiusSq * 0.5f > m_Near[i].m_Dist) {
						found = DoCheckpointInteraction();
					}
					break;
				case tAIDataPickup:
					if (m_Near[i].m_Dot > PickupMaxDotP) {
						found = DoPowerupCollect();
					}
					break;
				case tAIDataWalker:
					if (m_State == tCarAIStateMovingToPoint && m_RadiusSq * 0.5f > m_Near[i].m_Dist) {
						DoObstacleAvoid();
					}
					found = 0;
					break;
				default:
					found = 0;
					break;
				}
			}
			if (found != 0) {
				selected = i;
				i = m_NearCount;
			}
			else {
				i++;
			}
		}
		if (found) {
			j = 6;
		}
		else {
			j++;
		}
	}
	if (!found) {
		m_pTarget = saved;
		return;
	}
	if (m_pTarget != saved) {
		m_pTargetCar = 0;
		char type = (char) m_Near[selected].m_pBody->pOwner->GetControl().GetAIData();
		if (type == tAIDataRacerCar) {
			float r = gRandom()->FUN_inline_RandFloat();
			if (r < m_AwarenessSkill) {
				m_pTargetCar = OwnerMobile(m_pTarget);
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x457ab0
int cCarAIObject::DoObstacleAvoid()
{
	if (m_Speed < k_minClosingSpeed) {
		return 0;
	}
	Vector position = *m_pTarget->GetPosition();
	// one local serves as the radius argument and, later, the closeness
	float closeness = m_pTarget->pOwner->Radius;
	float hitFrac = ApproxCollisionPredict(position, closeness);
	if (hitFrac > 1.0f) {
		return 0;
	}
	closeness = 1.0f - hitFrac;
	position = *m_pTarget->GetPosition();
	Vector* own = m_pCar->GetPosition();
	position.x = position.x - own->x;
	position.y = position.y - own->y;
	position.z = position.z - own->z;
	Vector aim;
	{
		Matrix* matrix = m_pCar->GetRotationMat();
		Vector forward;
		{ float t = matrix->m[0][2]; forward.x = t; }
		{ float t = matrix->m[1][2]; forward.y = t; }
		{ float t = matrix->m[2][2]; forward.z = t; }
		if (m_State == tCarAIStateDriving && m_pSupervisor->m_Count > 0 && m_pSection != 0) {
			((cAISupervisor*) m_pSupervisor)->GetAverageCurve(&m_pSection, &m_Quad, *m_pCar->GetPosition(), m_Forward, aim, 0, forward);
		}
		else {
			aim = forward;
		}
	}
	Vector side;
	Vector axis;
	axis.x = 0.0f;
	axis.y = 1.0f;
	axis.z = 0.0f;
	side.Cross(axis, position);
	if (side.GetLengthSquared() < 0.001f) {
		side = Vector(0.0f, 1.0f, 0.0f);
	}
	else {
		side.Normalise();
	}
	float angle;
	if (side.Dot(aim) < 0.0f) {
		angle = -((g_pi * 0.0055555557f) * k_avoidTurnDegrees);
	}
	else {
		angle = (g_pi * 0.0055555557f) * k_avoidTurnDegrees;
	}
	RotVectorAroundAnAxis(aim, axis, ((closeness * 0.5f) + 0.5f) * angle, 0);
	m_Dir = aim;
	m_State = (m_State != tCarAIStateMovingToPoint) ? tCarAIStateAvoiding : tCarAIStateAvoidingToPoint;
	m_StateTimer = k_avoidDuration;
	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	if (m_Speed > k_maxCornerSpeed) {
		if (closeness > 0.5f) {
			m_Input.SetBit0(0);
		}
		if (closeness > 0.8f) {
			m_Input.SetBit1(1);
		}
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x457dd0
int cCarAIObject::DoCarInteraction()
{
	int result = 0;
	float diff = m_TargetPathOffset - m_PathOffset;
	if (diff > 0.05f || diff < -0.05f
		|| (IsCar(m_pCar) && ((cLegoCar*) OwnerMobile(m_pTarget))->m_pRacer->m_RenderInAllCameras == 0)) {
		return 0;
	}
	Vector other = *m_pTarget->GetPosition();
	float r = m_pTarget->pOwner->pRenderObject->pModel->Radius;
	r = ApproxCollisionPredict(other, r);
	Vector* velocity = &m_pCar->GetVel();
	m_Velocity = *velocity;
	Vector own = *velocity;
	if (own.GetLengthSquared() > 0.001f) {
		own.Normalise();
	}
	Vector theirs = OwnerMobile(m_pTarget)->GetVel();
	// The closing speed uses the other car's velocity before it is normalised; the normalised copy is unused.
	float relative = m_Speed - own.Dot(theirs);
	if (theirs.GetLengthSquared() >= 0.001f) {
		theirs.Normalise();
	}
	if (r < 1.0) {
		Vector position = *m_pCar->GetPosition();
		other -= position;
		float dist = other.Normalise();
		cRandom* rnd = cRandom::GetRandomWrapper();
		if (rnd->FUN_inline_RandFloat() >= m_Skill) {
			if ((relative > k_farClosingSpeed && dist < 20.0f) || (relative > k_minClosingSpeed && dist < 5.0f)) {
				result = DoObstacleAvoid();
			}
			else if (relative > 0.0f && relative < k_minClosingSpeed && dist < k_nearCarDistance) {
				if (m_TargetPathOffset > 0.05f) {
					m_TargetPathOffset = k_overtakePathOffset;
				}
				else if (m_TargetPathOffset < -0.05f) {
					m_TargetPathOffset = -k_overtakePathOffset;
				}
				else {
					cRandom* r2 = cRandom::GetRandomWrapper();
					if (r2->m_CriticalEnabled != 0 && r2->FUN_inline_RandFloat() > 0.5f) {
						m_TargetPathOffset = k_overtakePathOffset;
					}
					else {
						m_TargetPathOffset = -k_overtakePathOffset;
					}
				}
			}
		}
	}
	else {
		m_TargetPathOffset = 0.0f;
	}
	if (result != 0) {
		m_TargetAhead = 1;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x458160
int cCarAIObject::DoCheckpointInteraction()
{
	int result = 0;
	Matrix* matrix = m_pCar->GetRotationMat();
	Vector right;
	{ float t = matrix->m[0][2]; right.x = t; }
	{ float t = matrix->m[1][2]; right.y = t; }
	{ float t = matrix->m[2][2]; right.z = t; }
	matrix = m_pCar->GetRotationMat();
	Vector up;
	{ float t = matrix->m[0][1]; up.x = t; }
	{ float t = matrix->m[1][1]; up.y = t; }
	{ float t = matrix->m[2][1]; up.z = t; }
	Vector toTarget = *m_pTarget->GetPosition();
	Vector* position = m_pCar->GetPosition();
	toTarget.x = toTarget.x - position->x;
	toTarget.y = toTarget.y - position->y;
	toTarget.z = toTarget.z - position->z;
	if (FindQuadrant(right, toTarget, up) == tAIQuadrantAhead) {
		matrix = m_pTarget->GetRotationMat();
		Vector right2;
		{ float t = matrix->m[0][2]; right2.x = t; }
		{ float t = matrix->m[1][2]; right2.y = t; }
		{ float t = matrix->m[2][2]; right2.z = t; }
		matrix = m_pTarget->GetRotationMat();
		{ float t = matrix->m[0][1]; up.x = t; }
		{ float t = matrix->m[1][1]; up.y = t; }
		{ float t = matrix->m[2][1]; up.z = t; }
		if (m_Forward != 0) {
			right2.x = -right2.x;
			right2.y = -right2.y;
			right2.z = -right2.z;
		}
		Vector back;
		back.x = -toTarget.x;
		back.y = -toTarget.y;
		back.z = -toTarget.z;
		if (FindQuadrant(right2, back, up) == tAIQuadrantAhead) {
			Vector other = *m_pTarget->GetPosition();
			float distance = m_pTarget->pOwner->pRenderObject->pModel->Radius;
			distance = ApproxCollisionPredict(other, distance);
			if (distance <= 1.0f && distance < 0.8f) {
				return 0;
			}
			result = 1;
			m_TargetPathOffset = 0.0f;
			m_TargetAhead = 1;
		}
	}
	return result;
}

// UNSURE-NAME file-local cross product; writing it out at the site does not give the same code.
static inline void CrossInPlace(Vector& p_t, const Vector& p_a, const Vector& p_b) // HELPER-FIT
{
	float z = p_b.z;
	p_t.y = (p_a.z * p_b.x) - (p_a.x * p_b.z);
	p_t.z = (p_a.x * p_b.y) - (p_a.y * p_b.x);
	p_t.x = (p_a.y * z) - (p_a.z * p_b.y);
}

// FUNCTION: LEGORACERS2 0x458340
int cCarAIObject::DoPowerupCollect()
{
	cLegoCar* car = (cLegoCar*) m_pCar;
	cWeaponsManager* weapons = FUN_inline_AIEvents();
	if (weapons->DoesRacerHaveAWeapon(car->m_pRacer) != 0) {
		return 0;
	}
	int result = 0;
	cAISection* track = m_pSection;
	int index = m_Quad;
	Vector position = *m_pTarget->GetPosition();
	((cAISupervisor*) m_pSupervisor)->FindWhereIAm(&track, &index, position);
	if (((cAISupervisor*) m_pSupervisor)->IsPointInFront((cAISection*) m_pSection, m_Quad, (cAISection*) track, index, m_Forward, 1) != 0) {
		sAIQuadRec* node = &track->m_Quads[index];
		Vector d = node->m_Pos;
		d.x = d.x - position.x;
		d.z = d.z - position.z;
		Vector t = node->m_Dir;
		if (m_Forward == 0) {
			t.x = -t.x;
			t.z = -t.z;
		}
		CrossInPlace(t, Vector(0.0f, 1.0f, 0.0f), t);
		float zz = t.z * t.z;
		if ((zz + t.y * t.y) + t.x * t.x < 0.001f) {
			t = Vector(0.0f, 1.0f, 0.0f);
		}
		else {
			t.Normalise();
		}
		float vz = t.z * d.z;
		float v = vz + t.x * d.x;
		float k18 = node->m_Width0;
		float k1c = node->m_Width1;
		if (v >= 0.0f) {
			if (m_Forward == 0) {
				v = v / k1c;
			}
			else {
				v = v / k18;
			}
		}
		else {
			if (m_Forward != 0) {
				v = v / k1c;
			}
			else {
				v = v / k18;
			}
		}
		m_TargetPathOffset = v;
		result = 1;
		m_Locked = 1;
	}
	return result;
}

// FUNCTION: LEGORACERS2 0x458540
void cCarAIObject::IAmStuckHelpMe()
{
	int mode = gTheGameManager.pRaceManager->m_State;
	if (gTheGameManager.GetGameState() == tGSRace && m_pSupervisor->m_Count > 0 && m_pSection != 0 && mode >= tRaceManagerStateRacing && mode <= tRaceManagerStatePostRaceWait) {
		sAIQuadRec* node = &m_pSection->m_Quads[m_Quad];
		m_SavedPos = node->m_Pos;
		m_SavedPos.y += 2.0f;
		Vector dir = node->m_Dir;
		if (m_Forward == 0) {
			dir.x = -dir.x;
			dir.y = -dir.y;
			dir.z = -dir.z;
		}
		Vector up;
		Vector none;
		up.x = 0.0f;
		up.y = 1.0f;
		up.z = 0.0f;
		none.x = 0.0f;
		none.y = 0.0f;
		none.z = 0.0f;
		m_SavedRot.CreateLineOfSightOri(dir, none, up, 0);
		m_StuckRespawn = 1;
		PinkMe();
		m_State = tCarAIStateDriving;
		m_StuckTime = 0;
	}
}

// FUNCTION: LEGORACERS2 0x458680
int cCarAIObject::IsTrackAIIsCrapAt()
{
	if (gpRaceData->RaceType != tRaceTypeAdventureRace) {
		return 0;
	}

	if (gpRaceData->WorldID == tWorldDino || gpRaceData->WorldID == tWorldXalax) {
		return gpRaceData->TrackID == 5;
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4586b0
void cCarAIObject::PinkMe()
{
	Vector position;
	Quaternion rotation;
	if (gTheGameManager.GetGameState() == tGSRace && m_StuckRespawn == 0) {
		if (m_HasSaved2 != 0) {
			position = m_SavedPos2;
			rotation = m_SavedRot2;
		}
		else {
			position = m_SavedPos;
			rotation = m_SavedRot;
		}
	}
	else {
		m_StuckRespawn = 0;
		position = m_SavedPos;
		rotation = m_SavedRot;
	}
	float radius = m_pCar->cObject::Radius;
	// move a respawn position that is too close to the car out to the car's radius
	float lenSq = position.DistanceSquared(*m_pCar->GetPosition());
	if (radius < 100.0f && lenSq < radius * radius) {
		Vector d = position;
		d -= *m_pCar->GetPosition();
		d.Normalise();
		d *= radius;
		position += d;
	}
	cAIWorld* world = ((cAIWorld*) gTheGameManager.pKillSphereSupervisor);
	if (world != 0 && world->TestPosition(&position) != 0) {
		position = m_FallbackPos;
	}
	if (m_HasSaved2 == 0) {
		position.y = position.y + 2.0f;
		if (world != 0 && world->TestPosition(&position) != 0) {
			position.y = position.y - 2.0f;
		}
	}
	cLegoCar* car = (cLegoCar*) m_pCar;
	cLegoRacer* driver;
	if (!IsCar(car)) {
		m_pCar->FUN_inline_MobileBody()->SetPosition(position);
		m_pCar->FUN_inline_MobileBody()->SetOrientation(rotation);
		m_pCar->FUN_inline_MobileBody()->ZeroKineticEnergy();
		driver = ((cLegoSkeleton*) m_pCar)->m_pMiniFig->m_pRacer;
	}
	else {
		cLegoRacer* ai = car->m_pRacer;
		driver = ai;
		ai->SetPosition(position, 0);
		ai->SetOrientation(rotation, 0);
		car->FUN_inline_MobileBody()->SetPosition(position);
		car->FUN_inline_MobileBody()->SetOrientation(rotation);
		car->RequestKillMotion(cAtomPhysics::PhysicsDeltaTime * 4.0f);
		car->PinkEffectRepair();
	}
	if (gTheGameManager.GetGameState() == tGSRace && 0 < m_pSupervisor->m_Count) {
		if (m_pSection != 0) {
			m_LastQuad = m_Quad;
			m_pLastSection = m_pSection;
			((cAISupervisor*) m_pSupervisor)->FindWhereIAm(&m_pSection, &m_Quad, *m_pCar->GetPosition());
		}
	}
	m_State = tCarAIStateDriving;
	m_Locked = 0;
	m_Input.SetBit0(0);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	if (driver->m_pCamera != 0) {
		driver->m_pCamera->JustTeleported = 2;
	}
}

// FUNCTION: LEGORACERS2 0x458a70
void cCarAIObject::CheckpointTest(float p_time)
{
	if (m_pSupervisor->m_Count <= 0) {
		return;
	}
	if (m_pSection == 0) {
		return;
	}
	cCheckPointSupervisor* supervisor = gTheGameManager.pRaceManager->m_pCheckPointSupervisor;
	if (supervisor == 0) {
		return;
	}
	cCheckPointObjectInfo* record = supervisor->FUN_inline_Find(m_pCar);
	if (record == 0) {
		return;
	}
	if (record->GetLap() > record->GetNumLaps()) {
		m_Forward = 1;
		return;
	}
	int slot = record->NearestCPIndex;
	if (slot == 0) {
		return;
	}
	cAISection* track = m_pSection;
	int index = m_Quad;
	cCheckPoint* ahead = supervisor->m_CheckPoints[slot - 1];
	Vector position = *ahead->GetPosition();
	((cAISupervisor*) m_pSupervisor)->FindWhereIAm(&track, &index, position);
	int inFront = ((cAISupervisor*) m_pSupervisor)->IsPointInFront((cAISection*) m_pSection, m_Quad, (cAISection*) track, index, m_Forward, 0);
	if ((m_Forward != 0 && inFront == 0) || (m_Forward == 0 && inFront != 0)) {
		m_WrongWayTime = p_time + m_WrongWayTime;
	}
	else {
		m_WrongWayTime = 0.0f;
	}
	if (m_WrongWayTime > k_recoveryDelay) {
		m_Forward = (m_Forward == 0);
		m_WrongWayTime = 0.0f;
	}
}

// FUNCTION: LEGORACERS2 0x458be0
void cCarAIObject::DoRageUsage()
{
	cLegoCar* car = (cLegoCar*) m_pCar;
	cLegoRacer* racer = car->m_pRacer;
	cWeaponsManager* weapons = FUN_inline_AIEvents();
	cLegoWeapon* aux = weapons->DoesRacerHaveAWeapon(racer);
	if (aux && aux->m_Kind == tWeaponCorkscrew && (m_Input.m_Buttons[1] & 8)) {
		// The count of named locals sets the RNG imul operand tie (matching_rules X15).
		float roll = cRandom::GetRandomWrapper()->FUN_inline_RandFloat();
		if (roll < 0.2f) {
			m_Input.SetBit3(0);
		}
	}
	if (m_UsingRage != 0) {
		if (m_StraightTime < k_straightTimeForBoost) {
			m_UsingRage = 0;
		}
	}
	else {
		float scaled = k_straightTimeForBoost * m_CorneringSkill;
		if (scaled + k_straightTimeForBoost * 0.5f < m_StraightTime
			&& ((cLegoCar*) m_pCar)->m_pRacer->GetRage() > m_PowerSkill * 0.5f) {
			m_UsingRage = 1;
		}
	}
	if (m_UsingRage != 0) {
		m_Input.SetBit4(1);
	}
	else {
		m_Input.SetBit4(0);
	}
}

// FUNCTION: LEGORACERS2 0x458cf0
void cCarAIObject::SwitchingToAIControl()
{
	if (m_pSupervisor->m_Count > 0) {
		if (m_pSection != 0) {
			m_pLastSection = m_pSection;
			m_LastQuad = m_Quad;
			((cAISupervisor*) m_pSupervisor)->FindWhereIAm(&m_pSection, &m_Quad, *m_pCar->GetPosition());
		}
	}
	m_State = tCarAIStateDriving;
	m_Forward = 1;
	m_Locked = 0;
	sAINear* entry = m_Near;
	for (; entry != m_Near + 32; entry++) {
		entry->m_Dist = 0;
		entry->m_Dot = 0;
		entry->m_pBody = 0;
	}
	m_NearCount = 0;
}

// FUNCTION: LEGORACERS2 0x458d70
void cCarAIObject::UpdateLockedState()
{
	int ok = 1;
	if (m_State == tCarAIStateDriving || m_State == tCarAIStateFollowing) {
		int n = m_NearCount - 1;
		if (n > 0) {
			sAINear* entry = m_Near;
			do {
				if (entry->m_pBody == m_pTarget) {
					ok = 0;
				}
				entry++;
				n--;
			} while (n != 0);
			if (!ok) {
				m_Locked = 0;
				m_State = tCarAIStateDriving;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x458dc0
void cCarAIObject::DoWeaponUsage(cLegoWeapon* p_aux)
{
	if (!(m_Input.m_Buttons[1] & 8)) {
		int big = m_PowerSkill > 0.6f;
		switch (p_aux->m_Kind) {
		case tWeaponTornado:
			UseNemesis(big);
			return;
		case tWeaponShockwave:
			UseShockwave(big);
			return;
		case tWeaponBloodhound:
			UseBloodhound(big);
			return;
		case tWeaponCorkscrew:
			UseCorkscrew(big);
			return;
		case tWeaponSlizerDisk:
			UseSlizer(big);
			return;
		case tWeaponThunderBall:
			UseThunderball(big);
			return;
		case tWeaponStealth:
			UseStealth(big);
		}
	}
}

// FUNCTION: LEGORACERS2 0x458e60
void cCarAIObject::UseSlizer(int p_flag)
{
	StandardProjectileUsage();
}

// FUNCTION: LEGORACERS2 0x458e70
void cCarAIObject::UseThunderball(int p_flag)
{
	float near2 = 0.0f;
	float far2 = 0.0f;
	if (m_NearCount > 0) {
		sAINear* entry = m_Near;
		int n = m_NearCount;
		do {
			if ((char) entry->m_pBody->pOwner->GetControl().GetAIData() == tAIDataRacerCar) {
				if (entry->m_Dist < k_thunderballNearDistance) {
					near2 = near2 + 1.0f;
				}
				else {
					far2 = far2 + 1.0f;
				}
			}
			entry++;
			n--;
		} while (n != 0);
	}
	float quarter = m_AwarenessSkill * 0.25f;
	float limit = quarter + m_Skill * 0.25f;
	if ((near2 * 10.0f + far2 * 5.0f) * (1.0f / 70.0f) > limit) {
		m_Input.SetBit3(1);
		if (p_flag != 0) {
			cRandom* rand = cRandom::GetRandomWrapper();
			if (rand->m_CriticalEnabled != 0 && rand->FUN_inline_RandFloat() >= 0.3f) {
				// held for 1 to 2 seconds
				m_FireTimer = cRandom::GetRandomWrapper()->FUN_inline_RandFloat() + 1.0f;
				return;
			}
		}
		m_FireTimer = k_fireDelay;
	}
}

// FUNCTION: LEGORACERS2 0x458fc0
void cCarAIObject::UseBloodhound(int p_flag)
{
	m_Input.SetBit3(1);
	m_FireTimer = k_fireDelay;
}

// FUNCTION: LEGORACERS2 0x458fe0
void cCarAIObject::UseCorkscrew(int p_flag)
{
	StandardProjectileUsage();
	float scaled = k_straightTimeForBoost * m_CorneringSkill;
	if (p_flag && !(m_Input.m_Buttons[1] & 8) && scaled + k_straightTimeForBoost * 0.75f < m_StraightTime) {
		m_Input.SetBit3(1);
		m_FireTimer = 1.0f;
	}
}

// FUNCTION: LEGORACERS2 0x459040
void cCarAIObject::UseStealth(int p_flag)
{
	if (p_flag == 0) {
		m_Input.SetBit3(1);
		m_FireTimer = k_fireDelay;
		return;
	}
	int n = m_NearCount;
	int i = 0;
	if (0 < n) {
		do {
			unsigned int type = m_Near[i].m_pBody->pOwner->GetControl().GetAIData() & 0xff;
			if (type == tAIDataRacerCar || type == tAIDataWeapon) {
				m_Input.SetBit3(1);
				n = m_NearCount;
				m_FireTimer = k_fireDelay;
				i = n;
			}
			i++;
		} while (i < n);
	}
}

// FUNCTION: LEGORACERS2 0x4590b0
void cCarAIObject::UseNemesis(int p_flag)
{
	if (m_TargetAhead != 0) {
		m_Input.SetBit3(1);
		if (p_flag == 0) {
			m_FireTimer = k_fireDelay;
			return;
		}
		float f = 1.0f - m_PowerSkill;
		cRandom* r = cRandom::GetRandomWrapper();
		float lo = -f;
		if (r->m_CriticalEnabled != 0) {
			lo = r->m_Float0.FUN_inline_Range(lo, f);
		}
		float t = lo * 4.0f;
		t += cWeaponNemesis::m_ReleaseTime - 1.0f;
		m_FireTimer = t;
	}
}

// FUNCTION: LEGORACERS2 0x459160
void cCarAIObject::UseShockwave(int p_flag)
{
	m_Input.SetBit3(1);
	m_FireTimer = k_fireDelay;
}

// FUNCTION: LEGORACERS2 0x459180
void cCarAIObject::StandardProjectileUsage()
{
	int count = 0;
	int i;
	cGeneralMobile* others[8];
	Vector forward;
	Vector unit; // one variable for both fallback directions (they share a frame slot in the original)
	Vector up;
	Matrix* matrix = m_pCar->GetRotationMat();
	forward.x = matrix->Get(2);
	forward.y = matrix->Get(5);
	forward.z = matrix->Get(8);
	matrix = m_pCar->GetRotationMat();
	up.x = matrix->Get(1);
	up.y = matrix->Get(4);
	up.z = matrix->Get(7);

	// The live cars in front of this one.
	for (i = 0; i < gpRaceData->NumberOfRacers; i++) {
		cGeneralMobile* car = gpRaceData->m_pRacer[i]->m_pCurrentMobile;
		Vector position = *car->GetPosition();
		int blocked = FindQuadrant(forward, position, up);
		int alive = 1;
		cLegoRacer* player = gpRaceData->m_pRacer[i];
		int type = player->m_RacerType;
		if (type != tRacerTypeArcticBoss && type != tRacerTypeMarsBoss) {
			alive = player->m_RenderInAllCameras;
		}
		if (blocked == tAIQuadrantAhead && car != m_pCar && alive != 0) {
			others[count] = car;
			count++;
		}
	}

	if (count != 0) {
		matrix = m_pCar->GetRotationMat();
		forward.x = matrix->Get(2);
		forward.y = matrix->Get(5);
		forward.z = matrix->Get(8);
		forward.y = 0.0f;
		if (forward.x * forward.x + forward.z * forward.z < 0.001f) {
			unit.Set(0.0f, 0.0f, 1.0f);
			forward = unit;
		}
		else {
			forward.Normalise();
		}

		// Is one of them nearly straight ahead?
		for (i = 0; i < count; i++) {
			Vector toOther = *others[i]->GetPosition();
			toOther -= *m_pCar->GetPosition();
			if (toOther.x * toOther.x + (toOther.y * toOther.y + toOther.z * toOther.z) < 0.001f) {
				unit.Set(0.0f, 0.0f, 1.0f);
				toOther = unit;
			}
			else {
				toOther.Normalise();
			}
			float dot = toOther.x * forward.x + (toOther.y * forward.y + toOther.z * forward.z);
			if (dot > 1.0f) {
				dot = 1.0f;
			}
			else if (dot < -1.0f) {
				dot = -1.0f;
			}
			if (dot > PickupMaxDotP) {
				m_Input.m_Buttons[1] = m_Input.m_Buttons[1] | 8;
				m_FireTimer = k_fireDelay;
				return;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x459460
void cCarAIObject::MrHatesHatesYouAll()
{
	if ((char) m_pCar->GetControl().GetAIData() == tAIDataRacerCar) {
		sCarAIEventRecord rec;
		rec.m_pRacer = ((cLegoCar*) m_pCar)->m_pRacer;
		rec.m_WeaponType = 8;
		FUN_inline_AIEvents()->ProcessMessage(LRMSG_PlayerDemandsWeapon, &rec);
		FUN_inline_AIEvents()->ProcessMessage(LRMSG_PlayerFiresWeapon, ((cLegoCar*) m_pCar)->m_pRacer);
	}
	float scale = m_DemandInterval - 0.05f;
	m_DemandTimer = 0;
	m_DemandInterval = scale;
	if (scale < 1.0f) {
		m_DemandInterval = 1.0f;
	}
}

// FUNCTION: LEGORACERS2 0x4594f0
void cCarAIObject::BeginCutScene(Vector& p_pos, Vector& p_dir)
{
	Vector dir = p_dir;
	m_CutSceneApproachPoint = p_pos;
	m_CutScenePoint = p_pos;
	m_CutSceneApproachPoint.y = 0.0f;
	m_CutScenePoint.y = 0.0f;
	dir.Normalise();
	dir.x *= 15.0f;
	dir.z *= 15.0f;
	m_CutSceneApproachPoint -= dir;
	m_ToApproachPoint = 1;
	m_Locked = 1;
	m_State = tCarAIStateMovingToPoint;
	m_AiReachedTarget = 0;
}

// FUNCTION: LEGORACERS2 0x4595c0
void cCarAIObject::DoMoveToPoint(float p_time)
{
	float low;
	float high;
	Vector* target = &m_Dir;
	if (m_ToApproachPoint != 0) {
		low = 12.0f;
		high = 17.0f;
		*target = m_CutSceneApproachPoint;
	}
	else {
		low = 7.0f;
		high = 12.0f;
		*target = m_CutScenePoint;
	}
	Vector position = *m_pCar->GetPosition();
	position.y = 0.0f;
	*target -= position;
	if (m_Dir.DotXYZ(m_Dir) < 0.001f) { // PORT: grouped as the original
		*target = Vector(0.0f, 0.0f, 1.0f);
	}
	float dist = target->Normalise();
	m_Input.SetBit0(1);
	m_Input.SetBit1(0);
	m_Input.SetBit2(0);
	int i = 0;
	if (0 < m_NearCount) {
		sAINear* entry = m_Near;
		do {
			if (entry->m_Dot > PickupMaxDotP && entry->m_Dist < dist) {
				m_pTarget = entry->m_pBody;
				DoObstacleAvoid();
			}
			i++;
			entry++;
		} while (i < m_NearCount);
	}
	if (m_Speed > high) {
		m_Input.m_Buttons[1] = m_Input.m_Buttons[1] | 2;
	}
	else if (m_Speed > low) {
		m_Input.m_Buttons[1] = m_Input.m_Buttons[1] & 0xfe;
	}
	if (m_ToApproachPoint != 0) {
		if (dist < 8.0f) {
			m_ToApproachPoint = 0;
		}
	}
	else {
		if (dist < 4.0f) {
			m_Input.SetBit1(1);
			m_AiReachedTarget = 1;
		}
	}
}

// SYNTHETIC: LEGORACERS2 0x455d20
// cCarAIObject::`scalar deleting destructor'

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cCarAIObject::DumpAIStateToDebug is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (48 bytes, 3 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cCarAIObject::DumpAIStateToDebug()
{
	volatile int fill;

	ForceGameObjectLinking(); ForceGameObjectLinking(); ForceGameObjectLinking();
	fill++; fill++;
}
