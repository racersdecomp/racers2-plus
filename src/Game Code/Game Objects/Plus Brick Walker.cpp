// PLUS prototype: a walker of real bricks (Plus Brick Walker.h).

#include "Game Code/Game Objects/Plus Brick Walker.h"

#include "Engine/Animation/Anim Master.h"
#include "Engine/Animation/skeleton.h"
#include "Engine/Collision/scInterface.h"
#include "Engine/Core/Text Case.h"
#include "Engine/Core/maths.h"
#include "Engine/Render/Camera.h"
#include "Engine/Render/Models.h"
#include "Engine/Render/Render Object.h"
#include "Engine/Render/Sub Frame.h"
#include "Engine/Windows/Window Setup.h"
#include "Game Code/Bricks/Unique Blocks.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Objects/Lego Car.h"
#include "Game Code/Game Objects/Lego Normal Racer.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Game Code/Game Objects/Lego Wheel.h"
#include "Game Code/Game Objects/Plus Walker.h"
#include "Game Code/Weapons/Lego Weapons.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

cLegoCar* PlusBrickWalker::Car = 0;

namespace
{
// The red mech's bones that carry something.
enum eBone {
	Hips = 0,
	Waist = 2,
	Chest = 3,
	ShoulderR = 7, // x < 0
	ForearmR = 8,
	ShoulderL = 11,
	ForearmL = 12,
	ThighR = 14,
	ShinR = 15,
	AnkleR = 16,
	FootR = 17,
	ThighL = 19,
	ShinL = 20,
	AnkleL = 21,
	FootL = 22
};

struct sPiece {
	short m_Brick;   // number in the game's list of bricks, as in a saved car
	short m_Bone;
	Vector m_At;     // the piece's middle from the bone, as the mech stands in its rest pose; +z ahead, +x left
	short m_Quarter; // quarter turns about the vertical, as a car's bricks
	short m_Pitch;   // then degrees about x: the shins lean
};

const int ChassisBrick = 24;
const int ChassisIndex = 24;

#include "Game Code/Game Objects/Plus Brick Walker Layout.h"

const int NumPieces = sizeof(s_Pieces) / sizeof(s_Pieces[0]);
const int NumFrame = sizeof(s_Frame) / sizeof(s_Frame[0]);

struct sPlace {
	Vector m_Pos;
	Quaternion m_Rot;
};

cSkeleton* s_Skeleton;
Quaternion s_RestRot[32]; // conjugates
Vector s_RestPos[32];
Quaternion s_Turn[32]; // each bone's turn from rest, in the car's frame
Vector s_BonePos[32];  // in the car's frame, scaled and set on the ground
sPlace s_FramePlace[NumFrame];
cRenderObject* s_FrameObject[NumFrame];
int s_Walk, s_Run;
float s_Blend;

void Turn(Vector& p_v, const Quaternion& p_q)
{
	Matrix m;
	m = p_q;
	p_v *= m;
}

Quaternion PieceTurn(const sPiece& p_piece)
{
	float half = p_piece.m_Pitch * g_pi / 360.0f;
	Quaternion rot(Vector(sinf(half), 0.0f, 0.0f), cosf(half));
	float yaw = p_piece.m_Quarter * g_pi / 4.0f;
	rot *= Quaternion(Vector(0.0f, sinf(yaw), 0.0f), cosf(yaw));
	return rot;
}

// The piece in the car's frame, in the pose of this tick.
void InCar(const sPiece& p_piece, sPlace& p_place)
{
	// Some models have their origin in the middle, some at the top.
	Vector min, max;
	gTheGameManager.pUniqueBlocksManager->GetUniqueModel(p_piece.m_Brick, 0)->pBoundingBox->GetExtents(min, max);
	min += max;
	min *= -0.5f;
	Turn(min, PieceTurn(p_piece));
	min += p_piece.m_At;
	p_place.m_Pos = min;
	Turn(p_place.m_Pos, s_Turn[p_piece.m_Bone]);
	p_place.m_Pos += s_BonePos[p_piece.m_Bone];
	p_place.m_Rot = s_Turn[p_piece.m_Bone];
	p_place.m_Rot *= PieceTurn(p_piece);
}

void InWorld(const cLegoCar* p_car, sPlace& p_place)
{
	cLegoRacer* racer = p_car->m_pRacer;
	Quaternion rot = *((cLegoCar*) p_car)->GetQuaternion();
	rot *= racer->GetTilt();
	Turn(p_place.m_Pos, rot);
	p_place.m_Pos += *((cLegoCar*) p_car)->GetPosition();
	p_place.m_Pos += racer->m_PositionOffset;
	rot *= p_place.m_Rot;
	p_place.m_Rot = rot;
}

void ReadPose()
{
	const cBone* bones = s_Skeleton->m_pBones;
	int count = s_Skeleton->m_numBones;
	float low = 1000.0f;
	for (int i = 0; i < count; i++) {
		s_Turn[i] = bones[i].m_WorldRot;
		s_Turn[i] *= s_RestRot[i];
		s_BonePos[i] = bones[i].m_WorldPos;
		s_BonePos[i] *= Scale;
	}
	// The lower foot stands on the ground.
	low = s_BonePos[FootL].y < s_BonePos[FootR].y ? s_BonePos[FootL].y : s_BonePos[FootR].y;
	for (int j = 0; j < count; j++) {
		s_BonePos[j].y += GroundY + FootHeight - low;
	}
}
} // namespace

int PlusBrickWalker::Chosen()
{
	char name[8];
	return HasCommandLineSwitch("/playas") && GetCommandLineSwitchString("/playas", name, sizeof(name))
		&& StrCompareNoCase(name, "bricks") == 0;
}

void PlusBrickWalker::GiveBricks(sBrickCreationWrapper* p_set)
{
	p_set->ActiveBricks = NumPieces + 1;
	p_set->VersionNumber = 0x13;
	p_set->ChassisIndex = ChassisIndex;
	p_set->CarMinBound = Vector(-1.6f, 0.0f, -4.5f);
	p_set->CarMaxBound = Vector(1.6f, 4.0f, 4.5f); // longer than it is: the camera's distance comes from it
	for (int i = 0; i < NumPieces; i++) {
		sBrickCreationInfo& info = p_set->BrickData[i];
		info.UniqueID = s_Pieces[i].m_Brick;
		info.UniqueRotation = 0; // the models are turned by us, so the one copy will do
		info.Position = Vector(0.0f, 1.0f, 0.0f); // Load works it out
	}
	sBrickCreationInfo& body = p_set->BrickData[NumPieces];
	body.UniqueID = ChassisBrick;
	body.UniqueRotation = 0;
	body.Position = Vector(0.0f, 0.0f, 0.0f);
}

void PlusBrickWalker::MarkBricks(int* p_mask, int p_count)
{
	for (int i = 0; Chosen() && i < NumFrame; i++) {
		if (s_Frame[i].m_Brick < p_count) {
			p_mask[s_Frame[i].m_Brick] |= 1;
		}
	}
}

void PlusBrickWalker::Load(cLegoCar* p_car)
{
	cLegoRacer* racer = p_car->m_pRacer;
	if (Car || !Chosen() || racer->m_RacerID != 0 || p_car->m_pBricks->ActiveBricks != NumPieces + 1
		|| p_car->m_pBricks->BrickData[0].UniqueID != s_Pieces[0].m_Brick) {
		return;
	}
	PlusWalker::Select("redmech");
	s_Skeleton = new cSkeleton(*PlusWalker::Selected->m_pDesc);
	PlusWalker::Select(0);
	s_Skeleton->GetControl().SetNoAutoDelete(1);
	s_Skeleton->InitialiseObject();
	cObjectControl& control = s_Skeleton->GetControl();
	control.SetPhysicsSleep(1);
	control.SetUpdateSleep(1);
	control.SetRenderSleep(1);
	cCollisionSystem::DisableCollisions(s_Skeleton->cMobilePhysics::GetCollisionObject());
	cAnimMaster* anim = s_Skeleton->m_pAnimMaster;
	anim->GetControl().SetUpdateSleep(1);
	for (int i = 0; i < s_Skeleton->m_numBones; i++) {
		s_RestRot[i].SetConjugate(s_Skeleton->m_pBones[i].m_WorldRot);
		s_RestPos[i] = s_Skeleton->m_pBones[i].m_WorldPos;
	}
	anim->m_Mode = 1;
	s_Walk = anim->FindAnimationID((char*) "WALK_LOOP", 1);
	s_Run = anim->FindAnimationID((char*) "RUN_LOOP", 1);
	anim->InitAnimIDIntoSlot(s_Walk, 0);
	anim->InitAnimIDIntoSlot(s_Run, 1);
	s_Blend = 0.0f;

	cLegoUniqueBlocks* bricks = gTheGameManager.pUniqueBlocksManager;
	Vector origin(0.0f, 0.0f, 0.0f);
	Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	for (int j = 0; j < NumFrame; j++) {
		s_FrameObject[j] = new cRenderObject(p_car, sFileName(""), &origin, &identity, 0);
		s_FrameObject[j]->pModel = bricks->GetUniqueModel(s_Frame[j].m_Brick, 0);
		s_FramePlace[j].m_Pos = origin;
		s_FramePlace[j].m_Rot = identity;
	}
	Car = p_car;
	Update(p_car, 0.0f);

	// The brick set's own places are where the collision box looks for the bricks.
	for (int k = 0; k < NumPieces; k++) {
		sPlace place;
		InCar(s_Pieces[k], place);
		p_car->m_pBricks->BrickData[k].Position = place.m_Pos;
	}
}

void PlusBrickWalker::Unload(cLegoCar* p_car)
{
	if (p_car != Car) {
		return;
	}
	for (int i = 0; i < NumFrame; i++) {
		s_FrameObject[i]->pModel = 0; // the brick list's
		delete s_FrameObject[i];
		s_FrameObject[i] = 0;
	}
	s_Skeleton->ShutDownObject();
	delete s_Skeleton;
	s_Skeleton = 0;
	Car = 0;
}

void PlusBrickWalker::Update(cLegoCar* p_car, float p_time)
{
	if (p_car != Car) {
		return;
	}
	Vector vel = p_car->GetVel();
	Matrix* m = p_car->GetRotationMat();
	Vector ahead;
	m->Column(2, ahead);
	float speed = vel.Dot(ahead);
	float run = (fabsf(speed) - 3.0f) / 12.0f;
	run = run < 0.0f ? 0.0f : run > 1.0f ? 1.0f : run;
	s_Blend += (run - s_Blend) * (p_time * 5.0f < 1.0f ? p_time * 5.0f : 1.0f);
	float walkRate = speed / WalkSpeed;
	if (fabsf(speed) < 0.6f) {
		// No clip stands still: walk on the spot until both feet are down.
		walkRate = fabsf(s_BonePos[FootL].y - s_BonePos[FootR].y) > 0.05f ? 0.8f : 0.0f;
	}
	walkRate = walkRate > 1.6f ? 1.6f : walkRate < -1.6f ? -1.6f : walkRate;
	float runRate = 0.7f + 0.6f * (fabsf(speed) / 45.0f > 1.0f ? 1.0f : fabsf(speed) / 45.0f);
	cAnimMaster* anim = s_Skeleton->m_pAnimMaster;
	anim->SetManualParameters(0, fabsf(walkRate) < 0.0001f ? 0.0001f : walkRate, 1.0f - s_Blend, 0);
	anim->SetManualParameters(1, speed < 0.0f ? -runRate : runRate, s_Blend, 0);
	s_Skeleton->m_SkeletonDisplayOff |= 0x4000; // pose the bones now
	anim->UpdateObject(p_time);
	s_Skeleton->RefreshSkeletonForNewFrame();
	ReadPose();

	for (int i = 0; i < NumFrame; i++) {
		SubFrame::Track(&s_FramePlace[i].m_Pos.x, 3, 5.0f);
		SubFrame::TrackRotation(&s_FramePlace[i].m_Rot.V.x);
		InCar(s_Frame[i], s_FramePlace[i]);
		InWorld(p_car, s_FramePlace[i]);
	}

	// The driver rides in the chest.
	Vector seat = Seat;
	Turn(seat, s_Turn[Chest]);
	seat += s_BonePos[Chest];
	gpRaceData->RacerData[p_car->m_pRacer->m_RacerID].SeatPos = seat;
}

// Tests only. LR2_MECHHIT="tick:damage,...": damage as a car takes it; below 0 a homing missile of that strength hits.
// LR2_MECHMOVE="tick:x,y,z": there at that tick, in the mech or on foot. A line of state every 30 ticks to stderr.
void PlusBrickWalker::Test(cLegoNormalRacer* p_racer)
{
	static const char* hits = getenv("LR2_MECHHIT");
	static const char* moveTo = getenv("LR2_MECHMOVE");
	static int tick = 0;
	if (!Car || Car->m_pRacer != p_racer || (!hits && !moveTo)) {
		return;
	}
	tick++;
	int at;
	float x, y, z;
	if (moveTo && sscanf(moveTo, "%d:%f,%f,%f", &at, &x, &y, &z) == 4 && at == tick) {
		p_racer->SetPosition(Vector(x, y, z), 1);
		Car->RequestKillMotion(0.2f);
	}
	for (const char* hit = hits; hit && *hit; hit = strchr(hit, ',') ? strchr(hit, ',') + 1 : 0) {
		float amount;
		if (sscanf(hit, "%d:%f", &at, &amount) == 2 && at == tick) {
			if (amount < 0.0f) {
				p_racer->HitRacerWithWeapon(tWeaponBloodhound, -amount, 0);
			}
			else {
				Car->DamageCar(amount);
			}
		}
	}
	if (tick % 30 == 0) {
		Vector* pos = p_racer->GetPosition();
		fprintf(stderr, "tick %d health %.2f bricks %d of %d mode %d at %.1f %.1f %.1f\n", tick, Car->m_Health,
			Car->m_pBrickManager->m_numBricksOnCar, NumPieces, p_racer->m_Mode, pos->x, pos->y, pos->z);
	}
}

// Tests only: LR2_MECHCAM="yaw,distance,height" (degrees round the mech, 0 ahead of it).
void PlusBrickWalker::Look(cCamera* p_camera)
{
	static const char* text = getenv("LR2_MECHCAM");
	float yaw, distance, height;
	if (!Car || !text || sscanf(text, "%f,%f,%f", &yaw, &distance, &height) != 3) {
		return;
	}
	yaw *= g_pi / 180.0f;
	Vector eye(sinf(yaw) * distance, height, cosf(yaw) * distance);
	Turn(eye, *Car->GetQuaternion());
	eye += *Car->GetPosition();
	Vector target = *Car->GetPosition();
	target.y += 2.0f;
	p_camera->PointAtThereFromHere(eye, target, Vector(0.0f, 1.0f, 0.0f));
	p_camera->SetPosition(eye);
}

int PlusBrickWalker::Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot)
{
	if (!Car || p_brick->m_pManager->m_pCar != Car) {
		return 0;
	}
	int index = (int) (p_brick->m_pInitPosition - Car->m_pBricks->BrickData);
	if (index < 0 || index >= NumPieces) {
		return 0;
	}
	sPlace place;
	InCar(s_Pieces[index], place);
	InWorld(Car, place);
	p_pos = place.m_Pos;
	p_rot = place.m_Rot;
	return 1;
}

int PlusBrickWalker::Draw(cObject* p_object)
{
	if (p_object == (cObject*) Car) {
		if (Car->IsVisible() != 1) {
			return 0;
		}
		cRenderObject* body = Car->pRenderObject;
		body->RenderShadow(); // the car's own
		for (int i = 0; i < NumFrame; i++) {
			cRenderObject* piece = s_FrameObject[i];
			piece->SetPosition(s_FramePlace[i].m_Pos);
			piece->SetOrientation(s_FramePlace[i].m_Rot);
			// The shield, the tornado and stealth act on the car's own instance: the frame follows it.
			piece->MaterialIndex = body->MaterialIndex;
			piece->TextureBlend = body->TextureBlend;
			piece->RenderProperties = body->RenderProperties;
			piece->OverrideType = body->OverrideType;
			piece->Dist = body->Dist;
			piece->SetFade(Car->m_FadeValue > 0.0f ? Car->m_FadeValue : 0.0f);
			if (Car->m_FadeValue < 1.0f) {
				piece->Render();
			}
		}
		return 1;
	}
	for (int w = 0; w < 4; w++) {
		if (p_object == (cObject*) Car->m_Wheels[w]) {
			return 1;
		}
	}
	return 0;
}
