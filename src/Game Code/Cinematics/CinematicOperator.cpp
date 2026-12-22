#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Cinematics/CinematicOperator.h"

#include "Engine/Core/maths.h"
#include "Engine/Collision/scInterface Implementation.h"
#include "Engine/Collision/scShell.h"
#include "Engine/Core/Description Init.h"

#include <math.h>
#include "Game Code/Cinematics/CinematicDirector.h"
#include "Game Code/Cinematics/CinematicCamera.h"
#include "Game Code/Game Control/Game Data.h"
#include "Game Code/Game Objects/cReverbArea.h"

// 0x45c490 (jmp thunk) / 0x45c4a0: dynamic initialiser of this unit's copy of TWOPI, from
// maths.h. Not annotated. The jmp thunk + initialiser pairs that follow (0x45c4b0 ... 0x45c820)
// initialise the globals below, in order.


// GLOBAL: LEGORACERS2 0x5324d0
const float cCinematicOperator::MIN_ZOOM_FACTOR = 6.0f;
// GLOBAL: LEGORACERS2 0x5324d4
const float cCinematicOperator::MAX_ZOOM_FACTOR = 20.0f;
// GLOBAL: LEGORACERS2 0x5324d8
const float cCinematicOperator::ZOOM_FACTOR_RANGE = 14.0f;
// PS2 name; every use folded away or was discarded.
// GLOBAL: LEGORACERS2 0x5324dc
const float cCinematicOperator::INV_INTERPOLATE_TIME = 0.5f;

// GLOBAL: LEGORACERS2 0x56fb18
const Vector cCinematicOperator::WORLD_FORWARD_VECTOR = Vector(0.0f, 0.0f, 1.0f);
// GLOBAL: LEGORACERS2 0x56fa90
const Vector cCinematicOperator::WORLD_RIGHT_VECTOR = Vector(1.0f, 0.0f, 0.0f);
// GLOBAL: LEGORACERS2 0x56fb28
const Vector cCinematicOperator::WORLD_UP_VECTOR = Vector(0.0f, 1.0f, 0.0f);

// GLOBAL: LEGORACERS2 0x56fa28
sCinematicShot cCinematicOperator::m_ClearShot;
// GLOBAL: LEGORACERS2 0x56fa88
cCinematicCamera* cCinematicOperator::m_pNULLCam = (cCinematicCamera*) gpNULLCamera;

// The game's cinematic interface, created in cCinematicDirector::InitialiseObject (CinematicDirector.cpp).
// GLOBAL: LEGORACERS2 0x56fb34
cCinematicGameInterfaceLR2* cCinematicOperator::m_pGame = 0;

// FUNCTION: LEGORACERS2 0x45c660
sCinematicShot::sCinematicShot()
{
	m_Kind = 0;
	m_ZoomMode = 0;
	m_ZoomValue = 0;
	m_pLookAtTarget = 0;
	m_StartMode = tShotStartDefault;
	m_StartOffset.x = 0;
	m_StartOffset.y = 0;
	m_StartOffset.z = 0;
	m_EndOffset.x = 0;
	m_EndOffset.y = 0;
	m_EndOffset.z = 0;
	m_pFollowTarget = 0;
	m_TrackingRate = 16.0f;
	m_Offset.x = 0;
	m_Offset.y = 0;
	m_Offset.z = 0;
	m_pSpline = 0;
	m_pLookAtSpline = 0;
	m_pCamera = 0;
}

// FUNCTION: LEGORACERS2 0x45c6b0
cCinematicOperator::cCinematicOperator() : m_pCamera(0), m_SavedCamera(0)
{
	m_ReplaySpeed = 1.0f;
	m_Forward.Set(0, 0, 1.0f);
	m_TargetForward.x = 0;
	m_TargetForward.y = 0;
	m_TargetForward.z = 1.0f;
}

// The empty destructor is out of line: the shared bare ret 0x479030.
// FUNCTION: LEGORACERS2 0x479030 FOLDED
cCinematicOperator::~cCinematicOperator()
{
}

// Out of line and not annotated: the original's copy is folded into the shared function named in the comment
// (an inline body folds into a different shared group in our link).
// The shared empty function 0x479030 (entries of InitFuncs).
// FUNCTION: LEGORACERS2 0x479030 FOLDED
void cCinematicOperator::InitShotNULL()
{
}

// Behaviour tables indexed by the entry's mode (0x1c) and field of view mode (0x24).
typedef void (cCinematicOperator::*tCineInit)();
typedef int (cCinematicOperator::*tCineUpdate)(float);
typedef float (cCinematicOperator::*tCineFov)(float);

// GLOBAL: LEGORACERS2 0x5324e0
const tCineInit InitFuncs[10] = { &cCinematicOperator::InitShotNULL, &cCinematicOperator::InitShotNULL, &cCinematicOperator::InitShotNULL,
	&cCinematicOperator::InitShotNULL, &cCinematicOperator::InitShotObjectStatic, &cCinematicOperator::InitShotObjectObject, &cCinematicOperator::InitShotNULL,
	&cCinematicOperator::InitShotNULL, &cCinematicOperator::InitShotPathObject, &cCinematicOperator::InitShotNULL };
// GLOBAL: LEGORACERS2 0x532508
const tCineUpdate UpdateFuncs[10] = { &cCinematicOperator::UpdateShotNULL, &cCinematicOperator::UpdateShotFixedStatic, &cCinematicOperator::UpdateShotFixedObject,
	&cCinematicOperator::UpdateShotFixedPath, &cCinematicOperator::UpdateShotObjectStatic, &cCinematicOperator::UpdateShotObjectObject, &cCinematicOperator::UpdateShotObjectPath,
	&cCinematicOperator::UpdateShotPathStatic, &cCinematicOperator::UpdateShotPathObject, &cCinematicOperator::UpdateShotPathPath };
// GLOBAL: LEGORACERS2 0x532530
const tCineFov ZoomFuncs[9] = { &cCinematicOperator::NoZoom, &cCinematicOperator::DefaultZoom, &cCinematicOperator::ZoomInHold,
	&cCinematicOperator::ZoomIn, &cCinematicOperator::HoldZoomOut, &cCinematicOperator::ZoomOut, &cCinematicOperator::FixedValueZoom,
	&cCinematicOperator::FixedSizeZoom, &cCinematicOperator::CustomSizeZoom };
// GLOBAL: LEGORACERS2 0x532554
const float c_cineTwo = 2.0f;
// GLOBAL: LEGORACERS2 0x532558
const float c_cineDegrees = 180.0f;

// Eight points on a ring (x, y, z), built by the initialisers 0x45c710 / 0x45c820.
// GLOBAL: LEGORACERS2 0x56f9c0
Vector start_scale[8] = { Vector(0.0f, 2.0f, 8.0f), Vector(8.0f, 2.0f, 8.0f), Vector(8.0f, 2.0f, 0.0f),
	Vector(8.0f, 2.0f, -8.0f), Vector(0.0f, 2.0f, -8.0f), Vector(-8.0f, 2.0f, -8.0f),
	Vector(-8.0f, 2.0f, 0.0f), Vector(-8.0f, 2.0f, 8.0f) };
// GLOBAL: LEGORACERS2 0x56fab8
Vector end_scale[8] = { Vector(0.0f, 1.7f, 5.0f), Vector(-8.0f, 1.7f, 5.0f), Vector(5.0f, 1.7f, 0.0f),
	Vector(-8.0f, 1.7f, -5.0f), Vector(0.0f, 1.7f, -5.0f), Vector(8.0f, 1.7f, -5.0f),
	Vector(-5.0f, 1.7f, 0.0f), Vector(8.0f, 1.7f, 5.0f) };

// FUNCTION: LEGORACERS2 0x45c920
void cCinematicOperator::InitShotObjectStatic()
{
	m_Entry.m_pCamera = m_pNULLCam;
	m_Entry.m_pFollowTarget = m_Entry.m_pLookAtTarget;
	if (m_Entry.m_StartMode == tShotStartDefault) {
		m_Entry.m_StartMode = tShotStartFirstPerson;
	}
	else if (m_Entry.m_StartMode == tShotStartRelative) {
		m_CamOffset = m_Entry.m_StartOffset;
		m_CamEndOffset = m_Entry.m_EndOffset;
		m_CamOffsetRate = 0.25f;
		return;
	}
	m_CamOffsetRate = 0.25f;
}

// FUNCTION: LEGORACERS2 0x45c990
void cCinematicOperator::InitShotObjectObject()
{
	m_Entry.m_pCamera = m_pNULLCam;
	m_CamOffset = m_Entry.m_StartOffset;
	m_CamEndOffset = m_Entry.m_EndOffset;
	m_CamOffsetRate = 0.25f;
}

// FUNCTION: LEGORACERS2 0x45c9e0
void cCinematicOperator::InitShotPathObject()
{
	if (m_Entry.m_pCamera->HasTrackSpline()) {
		m_PathDist = m_Entry.m_pCamera->GetTrackPosition(m_Entry.m_pFollowTarget->GetPosition());
		m_PathLength = m_Entry.m_pSpline->GetLength();
		m_PathTargetDist = m_PathDist = m_PathLength * m_PathDist;
	}
}

// FUNCTION: LEGORACERS2 0x45ca30
void cCinematicOperator::InitializeShot()
{
	(this->*InitFuncs[m_Entry.m_Kind])();
	m_FollowRadius = GetBoundingRadius(m_Entry.m_pFollowTarget);
	m_LookAtRadius = GetBoundingRadius(m_Entry.m_pLookAtTarget);
	float halfTime = m_Entry.m_minDuration * 0.5f;
	m_Time = 0;
	m_FirstUpdate = 1;
	m_HalfMinDuration = halfTime;
	m_invHalfMinDuration = 1.0f / halfTime;
	m_invMinDuration = 1.0f / m_Entry.m_minDuration;
	m_invMaxDuration = 1.0f / m_Entry.m_maxDuration;
	InitializeCamTargetPosition();
}

// FUNCTION: LEGORACERS2 0x45cab0
int cCinematicOperator::UpdateShot(float p_dt)
{
	p_dt = p_dt * m_ReplaySpeed;
	return (this->*UpdateFuncs[m_Entry.m_Kind])(p_dt);
}

// FUNCTION: LEGORACERS2 0x45cad0
int cCinematicOperator::TimeCondition(float p_dt)
{
	if (m_FirstUpdate != 0) {
		cCamera* object = m_pCamera;
		m_FirstUpdate = 0;
		object->StoreOldPQ();
		object->JustTeleported = 2;
		gTheGameManager.pReverbAreaManager->ListenerHasCutToNewPosition();
	}
	m_pCamera->StoreCamVel();
	if (m_Entry.m_Kind == tShotFixedPath || m_Entry.m_pCamera->CanFilmPosition(m_FollowPos) != 0 || m_Time <= 1.5f) {
		p_dt = p_dt + m_Time;
		m_Time = p_dt;
		if (p_dt < m_Entry.m_minDuration) {
			return tShotKeep;
		}
		if (p_dt < m_Entry.m_maxDuration) {
			return tShotMayChange;
		}
	}
	return tShotMustChange;
}

// FUNCTION: LEGORACERS2 0x45cb70
void cCinematicOperator::SetZoom(float p_dist)
{
	float zoom = (this->*ZoomFuncs[m_Entry.m_ZoomMode])(p_dist);
	if (zoom < 20.0f) {
		zoom = 20.0f;
	}
	else if (zoom > 100.0f) {
		zoom = 100.0f;
	}
	if (m_FirstUpdate == 0) {
		m_Fov = (zoom - m_Fov) * 0.01f + m_Fov;
	}
	else {
		m_Fov = zoom;
	}
	SetCameraFov(m_pCamera, m_Fov);
}

// FUNCTION: LEGORACERS2 0x45cbe0
float cCinematicOperator::NoZoom(float p_unused)
{
	return 0.0f;
}

// FUNCTION: LEGORACERS2 0x45cbf0
float cCinematicOperator::DefaultZoom(float p_unused)
{
	return m_BaseFov;
}

inline float RadiansToDegrees(float p_radians)
{
	return p_radians * (c_cineDegrees / g_pi);
}

// FUNCTION: LEGORACERS2 0x45cc00
float cCinematicOperator::ZoomInHold(float p_dist)
{
	float frac;
	if (m_Time > m_HalfMinDuration) {
		frac = 1.0f;
	}
	else {
		frac = m_invHalfMinDuration * m_Time;
	}
	ExtFloat angle = atanf(m_FollowRadius / p_dist); // PORT: not rounded, as in the original
	return RadiansToDegrees(angle * (cCinematicOperator::MAX_ZOOM_FACTOR - cCinematicOperator::ZOOM_FACTOR_RANGE * frac));
}

// FUNCTION: LEGORACERS2 0x45cc50
float cCinematicOperator::ZoomIn(float p_dist)
{
	float frac;
	if (m_Time > m_Entry.m_minDuration) {
		frac = 1.0f;
	}
	else {
		frac = m_invMinDuration * m_Time;
	}
	ExtFloat angle = atanf(m_FollowRadius / p_dist); // PORT: not rounded, as in the original
	return RadiansToDegrees(angle * (cCinematicOperator::MAX_ZOOM_FACTOR - cCinematicOperator::ZOOM_FACTOR_RANGE * frac));
}

// FUNCTION: LEGORACERS2 0x45cca0
float cCinematicOperator::HoldZoomOut(float p_dist)
{
	float frac;
	if (m_Time < m_HalfMinDuration) {
		frac = 1.0f;
	}
	else if (m_Time < m_Entry.m_minDuration) {
		frac = (m_Entry.m_minDuration - m_Time) * m_invHalfMinDuration;
	}
	else {
		frac = 0.0f;
	}
	ExtFloat angle = atanf(m_FollowRadius / p_dist); // PORT: not rounded, as in the original
	return RadiansToDegrees(angle * (cCinematicOperator::MAX_ZOOM_FACTOR - cCinematicOperator::ZOOM_FACTOR_RANGE * frac));
}

// FUNCTION: LEGORACERS2 0x45cd10
float cCinematicOperator::ZoomOut(float p_dist)
{
	float frac;
	if (m_Time < m_Entry.m_minDuration) {
		frac = (m_Entry.m_minDuration - m_Time) * m_invMinDuration;
	}
	else {
		frac = 0.0f;
	}
	ExtFloat angle = atanf(m_FollowRadius / p_dist); // PORT: not rounded, as in the original
	return RadiansToDegrees(angle * (cCinematicOperator::MAX_ZOOM_FACTOR - cCinematicOperator::ZOOM_FACTOR_RANGE * frac));
}

// FUNCTION: LEGORACERS2 0x45cd60
float cCinematicOperator::FixedSizeZoom(float p_dist)
{
	// PORT: the arc tangent is not rounded, as in the original (here and below)
	return (atanf(m_FollowRadius / p_dist) * (c_cineDegrees / g_pi)) * cCinematicOperator::MIN_ZOOM_FACTOR;
}

// FUNCTION: LEGORACERS2 0x45cd90
float cCinematicOperator::CustomSizeZoom(float p_dist)
{
	return (atan(m_FollowRadius / p_dist) * (c_cineDegrees / g_pi)) * m_Entry.m_ZoomValue;
}

// FUNCTION: LEGORACERS2 0x45cdb0
float cCinematicOperator::FixedValueZoom(float p_unused)
{
	return m_Entry.m_ZoomValue;
}

// Folded with UpdateShotPathStatic (the copy the link kept, PS2 source order).
// FUNCTION: LEGORACERS2 0x45d270 FOLDED
int cCinematicOperator::UpdateShotNULL(float p_dt)
{
	return tShotMustChange;
}

// FUNCTION: LEGORACERS2 0x45cdc0
int cCinematicOperator::UpdateShotFixedStatic(float p_dt)
{
	Vector up;
	up.x = 0;
	up.y = 1.0f;
	up.z = 0;
	m_pCamera->PointAtThereFromHere(m_Entry.m_pCamera->m_Position, m_Entry.m_pCamera->m_LookAtPos, up);
	SetCameraFov(m_pCamera, m_BaseFov);
	return TimeCondition(p_dt);
}

// Aims the camera from p_from at the shot target (up = +y) and updates the zoom for the distance.
inline void AimAtTarget(cCinematicOperator* p_op, const Vector& p_from)
{
	Vector v;
	v.x = 0;
	v.y = 1.0f;
	v.z = 0;
	p_op->m_pCamera->PointAtThereFromHere(p_from, p_op->m_LookAtPos, v);
	v = p_op->m_LookAtPos;
	float dx = v.x - p_from.x;
	float dy = v.y - p_from.y;
	float dz = v.z - p_from.z;
	v.z = dz;
	p_op->SetZoom(sqrtf((dy * dy + dz * dz) + dx * dx)); // PORT: grouped as the original
}

// FUNCTION: LEGORACERS2 0x45ce20
int cCinematicOperator::UpdateShotFixedObject(float p_dt)
{
	Vector* camPos = &m_Entry.m_pCamera->m_Position;
	UpdateCamTargetPosition(p_dt);
	AimAtTarget(this, *camPos);
	return TimeCondition(p_dt);
}

// FUNCTION: LEGORACERS2 0x45ced0
int cCinematicOperator::UpdateShotFixedPath(float p_dt)
{
	Vector from = m_Entry.m_pCamera->m_Position;
	Vector to = *m_Entry.m_pLookAtSpline->GetPoint(m_invMaxDuration * m_Time);
	m_pCamera->PointAtThereFromHere(from, to, Vector(0.0f, 1.0f, 0.0f));
	SetCameraFov(m_pCamera, m_BaseFov);
	return TimeCondition(p_dt);
}

// FUNCTION: LEGORACERS2 0x45cf70
int cCinematicOperator::UpdateShotObjectStatic(float p_dt)
{
	if (m_Entry.m_StartMode == tShotStartFirstPerson) {
		DoFirstPersonView();
	}
	else {
		UpdateCamTargetPosition(p_dt);
		Vector pos;
		GetObjectBoundCameraPosition(pos, p_dt);
		if (cCinematicDirector::Instance()->GetViewportState(0) == tViewportDirected && ObjectStaticRayCast(pos)) {
			m_Entry.m_maxDuration = m_Entry.m_maxDuration + 2.0f;
			m_Entry.m_StartMode = tShotStartFirstPerson;
			m_FirstUpdate = 1;
			DoFirstPersonView();
		}
		else {
			AimAtTarget(this, pos);
		}
	}
	return TimeCondition(p_dt);
}

// FUNCTION: LEGORACERS2 0x45d0a0
int cCinematicOperator::UpdateShotObjectObject(float p_dt)
{
	UpdateCamTargetPosition(p_dt);
	Vector pos;
	GetObjectBoundCameraPosition(pos, p_dt);
	AimAtTarget(this, pos);
	return TimeCondition(p_dt);
}

// FUNCTION: LEGORACERS2 0x45d160
int cCinematicOperator::UpdateShotObjectPath(float p_dt)
{
	Vector eye = *m_Entry.m_pLookAtTarget->GetPosition();
	Vector target = *m_Entry.m_pLookAtSpline->GetPoint(m_invMaxDuration * m_Time);
	Vector dir = target;
	dir -= eye;
	dir.Normalise();
	float back;
	eye.x += dir.x * (back = m_LookAtRadius);
	eye.y += dir.y * back;
	eye.z += dir.z * back;
	m_pCamera->PointAtThereFromHere(eye, target, Vector(0.0f, 1.0f, 0.0f));
	SetCameraFov(m_pCamera, m_BaseFov);
	return TimeCondition(p_dt);
}

// FUNCTION: LEGORACERS2 0x45d270 FOLDED
int cCinematicOperator::UpdateShotPathStatic(float p_dt)
{
	return tShotMustChange;
}

// FUNCTION: LEGORACERS2 0x45d280
int cCinematicOperator::UpdateShotPathObject(float p_dt)
{
	UpdateCamTargetPosition(p_dt);
	Vector pos;
	if (m_Entry.m_pCamera->HasTrackSpline() != 0) {
		m_PathTargetDist = m_Entry.m_pCamera->GetTrackPosition(&m_FollowPos) * m_PathLength;
		float param = (m_PathTargetDist - m_PathDist) * p_dt;
		param = param + param + m_PathDist;
		m_PathDist = param;
		int unused;
		m_Entry.m_pSpline->GetPointAtDistance(pos, param, unused);
	}
	else {
		Vector* point = m_Entry.m_pSpline->GetPoint(m_invMaxDuration * m_Time);
		pos = *point;
	}
	m_pCamera->PointAtThereFromHere(pos, m_LookAtPos, Vector(0.0f, 1.0f, 0.0f));
	Vector delta = m_LookAtPos;
	delta -= pos;
	float distSq = delta.GetLengthSquared();
	SetZoom(sqrtf(distSq));
	return TimeCondition(p_dt);
}

// FUNCTION: LEGORACERS2 0x45d3b0
int cCinematicOperator::UpdateShotPathPath(float p_dt)
{
	Vector from = *m_Entry.m_pSpline->GetPoint(m_Time * m_invMaxDuration);
	Vector to = *m_Entry.m_pLookAtSpline->GetPoint(m_Time * m_invMaxDuration);
	m_pCamera->PointAtThereFromHere(from, to, Vector(0.0f, 1.0f, 0.0f));
	SetCameraFov(m_pCamera, m_BaseFov);
	return TimeCondition(p_dt);
}

// FUNCTION: LEGORACERS2 0x45d460
float cCinematicOperator::GetBoundingRadius(const cAtomPhysics* p_target)
{
	if (p_target != 0) {
		return p_target->pOwner->Radius;
	}
	return 0.0f;
}

// FUNCTION: LEGORACERS2 0x45d480
void cCinematicOperator::UpdateCamTargetPosition(float p_dt)
{
	cAtomPhysics* target = m_Entry.m_pFollowTarget;
	Vector* targetPos = target->GetPosition();
	m_FollowPos = *targetPos;
	Vector* smooth = &m_SmoothPos;
	Vector delta = *targetPos;
	delta -= *smooth;
	float rate = m_SmoothRate;
	delta *= rate;
	smooth->x = delta.x * p_dt + smooth->x;
	smooth->y = delta.y * p_dt + smooth->y;
	smooth->z = delta.z * p_dt + smooth->z;
	if (m_HasOffset != 0) {
		Vector offset = m_Entry.m_Offset;
		offset *= *target->GetRotationMat();
		m_LookAtPos = *smooth;
		m_LookAtPos += offset;
	}
	else {
		m_LookAtPos = m_SmoothPos;
	}
}

// FUNCTION: LEGORACERS2 0x45d5c0
void cCinematicOperator::InitializeCamTargetPosition()
{
	if (m_Entry.m_pFollowTarget != 0) {
		m_SmoothPos = *m_Entry.m_pFollowTarget->GetPosition();
		m_SmoothRate = m_Entry.m_TrackingRate;
		m_HasOffset = m_Entry.m_Offset != Vector(0.0f, 0.0f, 0.0f);
	}
}

// FUNCTION: LEGORACERS2 0x45d690
void cCinematicOperator::GetObjectBoundCameraPosition(Vector& p_out, float p_dt)
{
	p_out = *m_Entry.m_pLookAtTarget->GetPosition();
	Matrix* m = m_Entry.m_pLookAtTarget->GetRotationMat();
	Vector fwd(m->Get(2), m->Get(5), m->Get(8));
	if (fwd.y < 0.8f) {
		m_TargetForward = fwd;
	}
	if (m_FirstUpdate != 0) {
		m_Forward = fwd;
		m_TargetForward = fwd;
	}
	m_Forward.x = (m_TargetForward.x - m_Forward.x) * c_cineTwo * p_dt + m_Forward.x;
	m_Forward.y = (m_TargetForward.y - m_Forward.y) * c_cineTwo * p_dt + m_Forward.y;
	m_Forward.z = (m_TargetForward.z - m_Forward.z) * c_cineTwo * p_dt + m_Forward.z;
	m_Forward.Normalise();
	m_CamOffset.x = p_dt * ((m_CamEndOffset.x - m_CamOffset.x) * m_CamOffsetRate) + m_CamOffset.x;
	m_CamOffset.y = p_dt * ((m_CamEndOffset.y - m_CamOffset.y) * m_CamOffsetRate) + m_CamOffset.y;
	m_CamOffset.z = p_dt * ((m_CamEndOffset.z - m_CamOffset.z) * m_CamOffsetRate) + m_CamOffset.z;
	if (gTheGameManager.GetGameState() != tGSBonus) {
		Vector side(m_Forward.z, 0.0f, -m_Forward.x);
		Vector t;
		t.SetScaled(m_Forward, m_CamOffset.z);
		t.AddScaled(side, m_CamOffset.x);
		t.y = m_CamOffset.y;
		p_out += t;
	}
	else {
		Vector side(m->Get(0), m->Get(3), m->Get(6));
		Vector up(m->Get(1), m->Get(4), m->Get(7));
		Vector t;
		t.SetScaled(m_Forward, m_CamOffset.z);
		t.AddScaled(up, m_CamOffset.y);
		t.AddScaled(side, m_CamOffset.x);
		p_out += t;
	}
}

// FUNCTION: LEGORACERS2 0x45d920
void cCinematicOperator::DoFirstPersonView()
{
	cAtomPhysics* target = m_Entry.m_pFollowTarget;
	// The first collision box of the car's shell (scShape::m_boxes): its half length.
	scShape& shape = target->pCollObject->m_pModel->m_Shape; // UNSURE-REF: reference local reproduces original order; author intent unverified
	float len;
	if (shape.m_numBoxes != 0) {
		len = shape.m_pBoxes->m_Half.z;
	}
	else {
		len = 2.0f;
	}
	Vector eye = *target->GetPosition();
	Matrix* mat = m_Entry.m_pLookAtTarget->GetRotationMat();
	Vector fwd(mat->m[0][2], mat->m[1][2], mat->m[2][2]);
	Vector up(mat->m[0][1], mat->m[1][1], mat->m[2][1]);
	eye.x = up.x * 3.0f + eye.x;
	eye.y = up.y * 3.0f + eye.y;
	eye.z = up.z * 3.0f + eye.z;
	len = len * 1.25f;
	eye.x = fwd.x * len + eye.x;
	eye.y = fwd.y * len + eye.y;
	eye.z = fwd.z * len + eye.z;
	Vector lookAt = eye;
	lookAt.x = fwd.x * 10.0f + lookAt.x;
	lookAt.y = fwd.y * 10.0f + lookAt.y;
	lookAt.z = fwd.z * 10.0f + lookAt.z;
	// The world up is eye temporary (PS2: const Vector& parameters); its slot is the dead column's.
	m_pCamera->PointAtThereFromHere(eye, lookAt, Vector(0.0f, 1.0f, 0.0f));
	SetCameraFov(m_pCamera, m_BaseFov);
}

// FUNCTION: LEGORACERS2 0x45da90
int cCinematicOperator::ObjectStaticRayCast(Vector& p_pos)
{
	Vector end = *m_Entry.m_pFollowTarget->GetPosition();
	cCollisionInfo hit;
	ciCollisionSystem* collision = pCollisionSystem;
	if (collision->RayIntersect(p_pos, end, hit) != 0) {
		return hit.m_Objects[0] != m_Entry.m_pFollowTarget;
	}
	return 0;
}
