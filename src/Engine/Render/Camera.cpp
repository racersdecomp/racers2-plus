#include "Engine/Core/Speed Conversion.h"
#include "port/orbit.h" // PLUS
#include "Engine/Render/Camera.h"

#include "Engine/Core/Description Init.h"
#include "Engine/Render/Display Options.h"
#include "Engine/Render/Screen Shape.h"
#include "Engine/Render/Render Object.h"

#include <math.h>
#include <string.h>

namespace Vr
{
int Wanted(); // gfx/Vr.h
}
#include "Engine/Terrain/Terrain Oclusion.h"
#include "Game Code/Front End/Secondary Controls.h"
#include "Engine/Input/Control Generic.h"

// 0x4b9a20 / 0x4b9a30: TWOPI initialiser from maths.h (compiler-generated).
// 0x4b9a40 / 0x4b9a50: initialiser of RegisterCamera (compiler-generated).
// 0x4b9d40 / 0x4b9d50: initialiser of CamPhysInit (compiler-generated).


// GLOBAL: LEGORACERS2 0x679e98
cRegisterCamera RegisterCamera;

// The camera last made current by Use.
// GLOBAL: LEGORACERS2 0x679ef0
cCamera* gpCurrentCamera = 0;

// PLUS: the model windows, in fractions of the screen, for a resized window.
struct sModelWindow {
	cCamera* m_Camera;
	float m_X;
	float m_Y;
	float m_Width;
	float m_Height;
};
static sModelWindow s_modelWindows[16];

void ScreenShape::Window(cCamera* p_camera, const cRect& p_rect)
{
	p_camera->SetDimensions(Place(p_rect));
	for (int i = 0; i < 16; i++) {
		sModelWindow& window = s_modelWindows[i];
		if (!window.m_Camera) {
			window.m_Camera = p_camera;
			window.m_X = (float) p_rect.X / (float) gpDisplayChars->m_Width;
			window.m_Y = (float) p_rect.Y / (float) gpDisplayChars->m_Height;
			window.m_Width = (float) p_rect.Width / (float) gpDisplayChars->m_Width;
			window.m_Height = (float) p_rect.Height / (float) gpDisplayChars->m_Height;
			return;
		}
	}
}

void ScreenShape::Refit()
{
	float width = (float) gpDisplayChars->m_Width;
	float height = (float) gpDisplayChars->m_Height;
	for (int i = 0; i < 16; i++) {
		sModelWindow window = s_modelWindows[i]; // SetDimensions forgets it
		if (window.m_Camera) {
			window.m_Camera->SetDimensions(Place(cRect((int) (window.m_X * width + 0.5f), (int) (window.m_Y * height + 0.5f),
				(int) (window.m_Width * width + 0.5f), (int) (window.m_Height * height + 0.5f))));
			s_modelWindows[i] = window;
		}
	}
}

void ScreenShape::Forget(cCamera* p_camera)
{
	for (int i = 0; i < 16; i++) {
		if (s_modelWindows[i].m_Camera == p_camera) {
			s_modelWindows[i].m_Camera = 0;
		}
	}
}

// Description of the camera's physical body.
// GLOBAL: LEGORACERS2 0x679eb8
sInitMobilePhysics CamPhysInit = sInitMobilePhysics(sPlacementDesc(Vector(0.0f, 0.0f, 0.0f),
	sDescQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0), 1.0f, MatDiag(1.0f, 1.0f, 1.0f));

// FUNCTION: LEGORACERS2 0x4b9e40
cCamera::cCamera(sInitCamera* p_desc)
	: cObject(tCamera, p_desc, (cAtomPhysics*) (cMobilePhysics*) this), cMobilePhysics(this, &CamPhysInit),
	  pTarget(0), RenderPos(p_desc->m_Pos), RenderOri(p_desc->m_Rot), ViewOverlaysType(0), bViewObjects(1), VariableAspect(1),
	  m_HasListenerAttached(0)
{
	Zoom = 90.0f;
	ZClip = 0.1f;
	ZBackClip = 8192.0f;
	WindowCoords = p_desc->m_Viewport;
	SetPosition(p_desc->m_Pos);
	SetOrientation(p_desc->m_Rot);
	StoreOldPQ();
	CameraIsActive = 1;
	Perspective = p_desc->m_Bits.m_b7;
	OrthogonalZoom = p_desc->m_OrthogonalZoom;
	m_ShakeDelta = Vector(0.0f, 0.0f, 0.0f);
	HostOffset = Vector(0.0f, 0.0f, 0.0f);
	RotAngles = Vector(0.0f, -1.0f, 0.0f);
	MotionSpeed = 0.0f;
}

// 0x4ba140: scalar deleting destructor (compiler-generated).

// SYNTHETIC: LEGORACERS2 0x4ba140
// cCamera::`scalar deleting destructor'

// FUNCTION: LEGORACERS2 0x4ba160
cCamera::~cCamera()
{
	ScreenShape::Forget(this); // PLUS
	if (!(GetControl().GetNeedsIniting())) {
		cRenderer::Instance()->DeleteViewport(Viewport);
	}

	if (gpCurrentCamera == this) {
		gpCurrentCamera = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4ba1c0
void cCamera::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		if (!WindowCoords.Width) {
			WindowCoords.Y = 0;
			WindowCoords.X = 0;
			WindowCoords.Width = gpDisplayChars->m_Width;
			WindowCoords.Height = gpDisplayChars->m_Height;
		}

		Viewport = cRenderer::Instance()->CreateViewport(WindowCoords);
	}

	cObject::InitialiseObject();
	JustTeleported = 0;

	if (CameraIsActive) {
		SetCameraActive();
	}
}

// FUNCTION: LEGORACERS2 0x4ba270 FOLDED
void cCamera::ShutDownObject()
{
	cObject::ShutDownObject();
}

// FUNCTION: LEGORACERS2 0x4ba280
void cCamera::Use()
{
	gpCurrentCamera = this;
	SetCameraActive();

	Matrix matrix;
	matrix = RenderOri;
	Vector pos = RenderPos;
	cRenderer::Instance()->SetViewMatrix(&matrix, &pos);

	float fov;
	if (Perspective) {
		fov = Zoom;
	}
	else {
		fov = OrthogonalZoom;
	}

	cRenderer::Instance()->SetProjectionMatrix(fov, HorizFOV, VertFOV, ZClip, ZBackClip, Perspective);

	if (bViewObjects) {
		if (cOcclusionDeterminer::pOcclusionDeter) {
			cOcclusionDeterminer::pOcclusionDeter->SetViewpoint(*this);
		}

		if (Perspective == 1) {
			fov = 90.0f;
		}
		else {
			fov = Zoom;
		}

		cRenderObject::SetDistanceScalar(fov, 90.0f);
	}
}

// FUNCTION: LEGORACERS2 0x4ba370
float cCamera::GetZOrder(const Vector* p_point)
{
	const Vector* pos = Orbit::Turned(this) ? &RenderPos : GetPosition(); // PLUS: the right stick's
	const float along = (p_point->z - pos->z) * ZDirection.z + (p_point->y - pos->y) * ZDirection.y +
						(p_point->x - pos->x) * ZDirection.x;
	// PLUS: a head turns: what is behind the camera is as far off as it is, not out of sight
	return along < 0.0f && Vr::Wanted() ? -along : along;
}

// FUNCTION: LEGORACERS2 0x4ba3b0
void cCamera::SetCameraActive()
{
	CameraIsActive = 1;
	int height = WindowCoords.Height;
	int width = WindowCoords.Width;

	if (ScreenShape::Get() && ScreenShape::Tiles(width)) {
		// PLUS: the angles of this viewport on a 4:3 screen, then the longer side widened to the picture's real shape.
		float x = 0.0f;
		float y = 0.0f;
		float refWidth = (float) width;
		float refHeight = (float) height;
		ScreenShape::Fit(x, y, refWidth, refHeight);
		float zoom = g_pi * Zoom * (1.0f / 180.0f);
		if (refHeight >= refWidth && VariableAspect) {
			VertFOV = zoom;
			HorizFOV = atanf(tanf(zoom * 0.5f) * (refWidth / refHeight)) * 2.0f;
		}
		else {
			HorizFOV = zoom;
			VertFOV = atanf(tanf(zoom * 0.5f) * (refHeight / refWidth)) * 2.0f;
		}
		if (ScreenShape::Get() > 0) {
			HorizFOV = atanf(tanf(VertFOV * 0.5f) * ((float) width / height)) * 2.0f;
		}
		else {
			VertFOV = atanf(tanf(HorizFOV * 0.5f) * ((float) height / width)) * 2.0f;
		}
	}
	else if (height >= width && VariableAspect) {
		VertFOV = g_pi * Zoom * (1.0f / 180.0f);
		HorizFOV = atanf(tanf(VertFOV * 0.5f) * ((float) width / height)) * 2.0f;
	}
	else {
		HorizFOV = g_pi * Zoom * (1.0f / 180.0f);
		VertFOV = atanf(tanf(HorizFOV * 0.5f) * ((float) height / width)) * 2.0f;
	}

	// PLUS: a headset sees further round than the window, so more is drawn and kept from being culled.
	if (Vr::Wanted() && Perspective && ScreenShape::Tiles(width) && ScreenShape::Tall(height)) {
		HorizFOV = VertFOV = 2.2f;
	}

	float halfX = HorizFOV * 0.5f;
	float halfY = VertFOV * 0.5f;
	cRenderer::Instance()->SetCurrentViewport(Viewport);

	Matrix unused;
	unused = RenderOri;

	int i;
	if (Perspective) {
		float c = F32(cosf(halfX)); // PORT: rounded, as in the original
		CullingPlanes.Normals[1] = Vector(c, 0.0f, sinf(halfX));
		CullingPlanes.Normals[2] = Vector(-c, 0.0f, sinf(halfX));
		c = F32(cosf(halfY)); // PORT: rounded, as in the original
		CullingPlanes.Normals[3] = Vector(0.0f, c, sinf(halfY));
		CullingPlanes.Normals[4] = Vector(0.0f, -c, sinf(halfY));

		for (i = 1; i < 5; i++) {
			CullingPlanes.Positions[i] = Vector(0.0f, 0.0f, 0.0f);
		}
	}
	else {
		for (i = 1; i < 5; i++) {
			CullingPlanes.Normals[i] = Vector(0.0f, 0.0f, 1.0f);
			CullingPlanes.Positions[i] = Vector(0.0f, 0.0f, ZClip);
		}
	}

	cCullingPlanes* local = &CullingPlanes;
	local->Normals[0] = Vector(0.0f, 0.0f, 1.0f);
	CullingPlanes.Positions[0] = Vector(0.0f, 0.0f, ZClip);
	Vector& farNormal = CullingPlanes.Normals[5]; // UNSURE-REF: reference local reproduces original order; author intent unverified
	Vector& farPoint = CullingPlanes.Positions[5]; // UNSURE-REF: reference local reproduces original order; author intent unverified
	farNormal = Vector(0.0f, 0.0f, -1.0f);
	farPoint = Vector(0.0f, 0.0f, ZBackClip);

	// PLUS: a head turns: nothing is culled for a headset. Every plane goes far out behind itself.
	if (Vr::Wanted() && Perspective && ScreenShape::Tiles(width) && ScreenShape::Tall(height)) {
		for (i = 0; i < 6; i++) {
			const Vector& normal = CullingPlanes.Normals[i];
			CullingPlanes.Positions[i] = Vector(normal.x * -1000000.0f, normal.y * -1000000.0f, normal.z * -1000000.0f);
		}
	}

	cCullingPlanes* world = &TransCullingPlanes;
	world->pEndNormal = &world->Normals[5];
	world->NumPlanes = 5;

	Matrix matrix;
	matrix = RenderOri;

	for (i = 0; i < world->NumPlanes; i++) {
		Vector normal = local->Normals[i];
		Vector point = local->Positions[i];
		normal *= matrix;
		point *= matrix;
		point.x += RenderPos.x;
		point.y += RenderPos.y;
		point.z += RenderPos.z;
		world->Normals[i] = normal;
		world->Positions[i] = point;
	}
}

// FUNCTION: LEGORACERS2 0x4ba810
void cCamera::SetDimensions(cRect p_viewport)
{
	ScreenShape::Forget(this); // PLUS
	cRenderer::Instance()->SetViewport(Viewport, p_viewport);
	WindowCoords = p_viewport;
}

// FUNCTION: LEGORACERS2 0x4ba870
void cCamera::StoreSubFrameState(const Vector& p_pos, const Quaternion& p_rot)
{
	const Quaternion* rot = &p_rot;
	Vector pos = p_pos;
	pos.x += m_ShakeDelta.x;
	pos.y += m_ShakeDelta.y;
	pos.z += m_ShakeDelta.z;

	Matrix matrix;
	matrix = *rot;
	RenderOri = *rot;
	RenderPos = pos;
	ZDirection.Set(matrix.m[0][2], matrix.m[1][2], matrix.m[2][2]);
}

// FUNCTION: LEGORACERS2 0x4ba930
int cCamera::UpdatePhysics()
{
	if (pTarget) {
		int result = 0;
		if (pTarget->SpecialCameraControl(this, result)) {
			return result;
		}

		cAtomPhysics* target = pTarget->pPhysicsObject;
		if (target) {
			switch (GetTargetCameraMode()) {
			case tCameraModeObjectCentre:
				return LookFromObjectCentre(target);
			case tCameraModeOnPole:
				return CameraOnPole(target);
			case tCameraModeFly:
				return FlyCamera();
			case tCameraModeBackAbove:
				return CameraBackAbove(target);
			case tCameraModeFromHost: {
				cAtomPhysics* other = pHost->pPhysicsObject;
				return PointAtObjectFromHost(other, target);
			}
			}
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x4ba9f0
void cCamera::StoreCamVel()
{
	if (JustTeleported) {
		JustTeleported--;
		return;
	}

	Vector delta = cMobilePhysics::Pos;
	delta -= OldPosition;
	delta *= 1.0f / cMobilePhysics::DeltaTime;
	Vel = delta;
}

// FUNCTION: LEGORACERS2 0x4baa90
int cCamera::LookFromObjectCentre(cAtomPhysics* p_target)
{
	Quaternion* other = GetRequiredQuat();
	Quaternion rot;

	if (other) {
		rot = *GetQuaternion();
		rot.LinearInterpolatation(*other, rot, GetRequiredQuatInterpolant());
	}
	else {
		rot = *p_target->GetQuaternion();
	}

	SetOrientation(rot);
	SetPosition(*p_target->GetPosition());
	return 1;
}

// FUNCTION: LEGORACERS2 0x4bab40
void cCamera::GetPoleParams(float* p_back, float* p_up)
{
	*p_back = -4.0f;
	*p_up = 1.5f;
}

// FUNCTION: LEGORACERS2 0x4bab60
int cCamera::CameraOnPole(cAtomPhysics* p_target)
{
	Matrix* matrix = p_target->GetRotationMat();
	Vector dir(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);
	Vector up(matrix->m[0][1], matrix->m[1][1], matrix->m[2][1]);

	float back;
	float height;
	GetPoleParams(&back, &height);

	// Written per component like the lines below (the Mul helper's three no-code float entries moved the
	// 81-entry scheduling window cut, Q25).
	Vector pos;
	pos.x = dir.x * back;
	pos.y = dir.y * back;
	pos.z = dir.z * back;
	pos.x += up.x * height;
	pos.y += up.y * height;
	pos.z += up.z * height;
	pos += *p_target->GetPosition();
	SetPosition(pos);
	SetOrientation(*p_target->GetQuaternion());
	return 1;
}

// FUNCTION: LEGORACERS2 0x4bac60
void cCamera::GetBackAndAboveParams(float* p_back, float* p_up)
{
	*p_back = -7.0f;
	*p_up = 2.5f;
}


// FUNCTION: LEGORACERS2 0x4bac80
int cCamera::CameraBackAbove(cAtomPhysics* p_target)
{
	Matrix* matrix = p_target->GetRotationMat();
	Vector dir(matrix->m[0][2], matrix->m[1][2], matrix->m[2][2]);

	float back;
	float height;
	GetBackAndAboveParams(&back, &height);

	Vector pos;
	pos.x = dir.x * back;
	pos.y = dir.y * back;
	pos.z = dir.z * back;
	pos.AddScaled(Vector(0.0f, 1.0f, 0.0f), height);
	pos += *p_target->GetPosition();
	SetPosition(pos);

	Vector look = *p_target->GetPosition();
	look.y += 0.8f;
	const Quaternion& current = *GetQuaternion(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	Quaternion rot = current;
	rot.CreateLineOfSightOri(look, *GetPosition(), Vector(0.0f, 1.0f, 0.0f), 0);
	SetOrientation(rot);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4bade0
int cCamera::FlyCamera()
{
	cControlData input;
	gpControlInterface->ReadController(this, input, 0, 0);

	float yaw = input.GetAxis(0) * (1.0f / 64.0f);
	float pitch = input.GetAxis(1) * (1.0f / 64.0f);
	int forward = input.GetLowButton(0);
	int backward = input.GetLowButton(1);

	Matrix* matrix = GetRotationMat();
	Vector dir = matrix->GetColumn(2);

	float speed = 0.0f;
	if (forward) {
		speed = 1.0f;
	}
	if (backward) {
		speed -= 1.0f;
	}

	if (speed != 0.0f) {
		MotionSpeed += 0.002f;
	}
	else {
		MotionSpeed = 0.0f;
	}

	speed *= MotionSpeed;

	Vector pos = *GetPosition();
	pos.AddScaled(dir, speed);
	SetPosition(pos);

	RotAngles.y -= yaw;
	RotAngles.x += pitch;

	Matrix euler;
	euler.RotAnglesToMatrix(RotAngles);
	Matrix transposed;
	transposed.Transpose(euler);
	Quaternion rot;
	rot = transposed;
	SetOrientation(rot);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4baf90
int cCamera::PointAtObjectFromHost(cAtomPhysics* p_other, cAtomPhysics* p_target)
{
	Vector pos = *p_other->GetPosition();
	((cMobilePhysics*) pHost->pPhysicsObject)->GetPosition();

	if (p_other != (cMobilePhysics*) this) {
		Vector offset = HostOffset;
		Matrix matrix;
		matrix = *p_other->GetQuaternion();
		offset *= matrix;
		pos.x = pos.x + offset.x;
		pos.y += offset.y;
		pos.z += offset.z;
	}

	SetPosition(pos);

	Vector look = *p_target->GetPosition();
	Quaternion rot = *GetQuaternion();
	Quaternion current = *GetQuaternion();
	rot.CreateLineOfSightOri(look, pos, Vector(0.0f, 1.0f, 0.0f), 0);
	float t = GetTargetInterpolant();
	rot.LinearInterpolatation(rot, current, t);
	SetOrientation(rot);
	return 1;
}

// FUNCTION: LEGORACERS2 0x4bb120
int cCamera::PointAtThereFromHere(const Vector& p_a, const Vector& p_b, const Vector& p_c)
{
	SetPosition(p_a);
	Quaternion rot = *GetQuaternion();
	rot.CreateLineOfSightOri(p_b, p_a, p_c, 0);
	SetOrientation(rot);
	return 1;
}

// 0x4bb190, 0x4bb1a0: this-adjustor thunks (body slot 0x2c -> UpdatePhysics, slot 0x48 -> deleting
// destructor), compiler-generated.
