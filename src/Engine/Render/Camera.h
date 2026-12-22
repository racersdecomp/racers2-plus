#ifndef CAMERA_H
#define CAMERA_H

#include "Game Code/Load World.h"
#include "Engine/Objects/Object Control.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Core/ClassRegister.h"
#include "Engine/Render/Culling Planes.h"
#include "Engine/Render/Viewport.h"

#include <string.h>

// What GetCameraMode returns: how a camera follows its target (cCamera::UpdatePhysics). UNSURE-NAME (from the
// methods it dispatches to).
enum eCameraMode {
	tCameraModeObjectCentre = 0,
	tCameraModeOnPole = 1,
	tCameraModeBackAbove = 2,
	tCameraModeFly = 3,
	tCameraModeFromHost = 4
};

// Camera game object ("cCamera", 0x4b9a20 - 0x4bb1a8). World files (RC2W) carry cCamera records
// named "Camera 1" .. "Camera 4"; the factory renames the old names "Camera", "Camera (2)" ..
// "Camera (4)" on load.


struct sQuatC : public Quaternion {
	sQuatC(float p_x, float p_y, float p_z, float p_w)
	{
		V.x = p_x;
		V.y = p_y;
		V.z = p_z;
		R = p_w;
	}
};


// cRect: Viewport.h.

// Bits of sInitCamera +0x60.
struct sCameraBits {
	unsigned int m_Camera : 3;
	unsigned int m_b3 : 1;
	unsigned int m_b4 : 1;
	unsigned int m_b56 : 2;
	unsigned int m_b7 : 1;
};

// PS2 sInitCamera (cCamera::cCamera(sInitCamera*) HIGH; its ctor signature is PS2 sInitCamera::sInitCamera(const sInitCObject&,
// cRect, Quaternion, Vector, unsigned int, int, int, unsigned char, int, float)). Also the world-file layout.
// SIZE 0x68
struct sInitCamera : public sInitCObject { // 0x00 head (flags, names) = PS2 sInitCObject
	sInitCamera(const sInitCObject& p_head, cRect p_view, Quaternion p_rot, Vector p_pos, unsigned int p_camera,
		int p_b3, int p_b4, unsigned char p_b56, int p_b7, float p_f)
		: sInitCObject(p_head), m_Viewport(p_view)
	{
		m_Rot = p_rot;
		m_Pos = p_pos;
		m_Bits.m_Camera = p_camera;
		m_Bits.m_b3 = p_b3;
		m_Bits.m_b4 = p_b4;
		m_Bits.m_b56 = p_b56;
		m_Bits.m_b7 = p_b7;
		m_OrthogonalZoom = p_f;
	}

	cRect m_Viewport;       // 0x34
	Quaternion m_Rot;       // 0x44
	Vector m_Pos;           // 0x54
	sCameraBits m_Bits;     // 0x60 bits 0-4 cleared by the factory, bit 7 -> cCamera::m_perspective
	float m_OrthogonalZoom;        // 0x64. UNSURE-NAME
};

// sInitMobilePhysics and the body class cMobilePhysics (vtable 0x535398): Rigid Physics.h.

// The camera frustum planes (camera space 0x1d8, world space 0x270): Culling Planes.h cCullingPlanes.

// SIZE 0x350
// VTABLE: LEGORACERS2 0x536050 cObject
// VTABLE: LEGORACERS2 0x536000 cMobilePhysics
class cCamera : public cObject, public cMobilePhysics {
public:
	cCamera(sInitCamera* p_desc);
	~cCamera();

	// Sphere test against the world-space culling planes.
	// UNSURE-NAME: invented helper name.
	int IsSphereVisible(const Vector* p_pos, float p_radius)
	{
		return TransCullingPlanes.IsSphereInside(p_pos, p_radius);
	}

	void StoreSubFrameState(const Vector& p_pos, const Quaternion& p_rot); // vtable+0x04: set position and rotation
	void InitialiseObject();                     // vtable+0x10
	void ShutDownObject();                     // vtable+0x1c
	int UpdatePhysics();                        // vtable+0x20 (also slot 0x2c of the body)
	// The small virtuals are in-class (PS2 multidef) and in this order in the original: 0x4ba100, 0x4ba110, 0x4ba120,
	// 0x4ba130, then the scalar deleting destructor.
	// FUNCTION: LEGORACERS2 0x4ba100
	virtual int GetObjectSize() { return sizeof(*this); } // 0x50
	// Folds with the inline register VTable0x08s at 0x4ba110, apart from the out-of-line UserFunc_GetFileSysMode 0x49ada0.
	// FUNCTION: LEGORACERS2 0x4ba110 FOLDED
	int GetCameraMode() { return tCameraModeFly; } // VTable0x40: vtable+0x40
	// FUNCTION: LEGORACERS2 0x4ba120
	virtual int GetTargetCameraMode() { return pTarget->GetCameraMode(); } // 0x54
	// FUNCTION: LEGORACERS2 0x4ba130 FOLDED
	virtual float GetTargetInterpolant() const { return 0.0f; } // 0x58
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	virtual Quaternion* GetRequiredQuat() { return 0; }                // 0x5c: 0x403910
	// FUNCTION: LEGORACERS2 0x4ba130 FOLDED
	virtual float GetRequiredQuatInterpolant() { return 0.0f; } // 0x60
	virtual void GetBackAndAboveParams(float* p_back, float* p_up);     // 0x64: offsets for mode 2
	virtual void GetPoleParams(float* p_back, float* p_up);     // 0x68: offsets for mode 1

	void Use();
	float GetZOrder(const Vector* p_point);
	void SetCameraActive();
	void SetDimensions(cRect p_viewport);
	void StoreCamVel();
	int LookFromObjectCentre(cAtomPhysics* p_target);
	int CameraOnPole(cAtomPhysics* p_target);
	int CameraBackAbove(cAtomPhysics* p_target);
	int FlyCamera();
	int PointAtObjectFromHost(cAtomPhysics* p_other, cAtomPhysics* p_target);
	int PointAtThereFromHere(const Vector& p_a, const Vector& p_b, const Vector& p_c);

	cObject* pTarget;        // 0x180 controller / target
	cObject* pHost;        // 0x184
	Vector RenderPos;                // 0x188
	Quaternion RenderOri;                // 0x194
	float Zoom;                // 0x1a4 degrees
	float ZClip;               // 0x1a8
	float ZBackClip;                // 0x1ac
	cRect WindowCoords;       // 0x1b0
	int CameraIsActive;             // 0x1c0 frustum needs updating
	int Viewport;             // 0x1c4 viewport handle
	int ViewOverlaysType;             // 0x1c8
	int bViewObjects;             // 0x1cc
	float HorizFOV;           // 0x1d0 horizontal field of view, radians
	float VertFOV;           // 0x1d4 vertical field of view, radians
	// Arrays of one: the original builds each frustum with the vector constructor iterator for its
	// points (a plain member is expanded to nothing).
	cCullingPlanes CullingPlanes; // 0x1d8 camera space
	cCullingPlanes TransCullingPlanes; // 0x270 world space
	Vector ZDirection;           // 0x308 view direction
	int Perspective;             // 0x314
	int VariableAspect;             // 0x318
	float OrthogonalZoom;           // 0x31c
	float MotionSpeed;           // 0x320 free-fly speed
	Vector RotAngles;           // 0x324 free-fly angles
	Vector m_ShakeDelta;           // 0x330 position offset
	Vector HostOffset;           // 0x33c offset for mode 4
	int JustTeleported;             // 0x348
	int m_HasListenerAttached;             // 0x34c
};

// SIZE 0x1c
// VTABLE: LEGORACERS2 0x535ff0
class cRegisterCamera : public cObjectFactory {
public:
	cRegisterCamera() : cObjectFactory("cCamera") {}

	// FUNCTION: LEGORACERS2 0x4b9a70
	cObject* MakeGameObj(int p_unused, void* p_desc)
	{
		// Set when the first camera has been created outside the editor (PS2: a local static, CamInited).
		// static local at 0x679ef4 (not a reccmp GLOBAL: D8; paired by tools/staticpairs.py)
		// ?CamInited@?1??MakeGameObj@cRegisterCamera@@UAEPAVcObject@@HPAUsObjectDesc@@@Z@4HA
		static int CamInited = 0;
		sInitCamera* desc = (sInitCamera*) p_desc;

		if (!cApplication::GetApp()->IsEditor()) {
			if (CamInited) {
				return 0;
			}

			CamInited = 1;
			desc->m_Viewport = cRect(0, 0, 0, 0);
			desc->m_Bits.m_Camera = 0;
			desc->m_Bits.m_b3 = 0;
			desc->m_Bits.m_b4 = 0;
		}

		return new cCamera(desc);
	}
	// FUNCTION: LEGORACERS2 0x4b9ae0
	int ConvertInitDataToNewFormat(void* p_descV, unsigned int& p_bV, int p_c, unsigned int p_dV)
	{
		intptr_t p_desc = (intptr_t) p_descV; // PORT
		intptr_t p_b = (intptr_t) &p_bV;
		int p_d = (int) p_dV;
		if (p_c) {
			return 0;
		}

		String24* name = &((sInitCamera*) p_desc)->ObjName;

		if (!strcmp(name->Name, "Camera")) {
			*name = String24("Camera 1");
			return 1;
		}

		if (!strcmp(name->Name, "Camera (2)")) {
			*name = String24("Camera 2");
			return 1;
		}

		if (!strcmp(name->Name, "Camera (3)")) {
			*name = String24("Camera 3");
			return 1;
		}

		if (!strcmp(name->Name, "Camera (4)")) {
			*name = String24("Camera 4");
			return 1;
		}

		if (!strcmp(name->Name, "Camera 1") || !strcmp(name->Name, "Camera 2") ||
			!strcmp(name->Name, "Camera 3")) {
			return 1;
		}

		return strcmp(name->Name, "Camera 4") == 0;
	}
};

extern cCamera* gpCurrentCamera;

class cCamera;

#endif // CAMERA_H
