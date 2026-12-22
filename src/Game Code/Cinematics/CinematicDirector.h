#ifndef CINEMATICMANAGER_H
#define CINEMATICMANAGER_H

#include "Engine/Render/Camera.h"

class cCinematicCamera;
class cCinematicSpline;

// sCinematicShot::m_kind: the shot kind (the "$shot" tokens, 1 - 9): camera source (fixed / object / path) x look-at
// target (static / object / path). The values index UpdateFuncs (PS2 UpdateShot<Source><Target>; 0 is
// UpdateShotNULL); 7 (PathStatic) is promoted to 8 by cCinematicEvent::Initialise. UNSURE-NAME
enum eShotKind {
	tShotNone = 0,
	tShotFixedStatic,
	tShotFixedObject,
	tShotFixedPath,
	tShotObjectStatic,
	tShotObjectObject,
	tShotObjectPath,
	tShotPathStatic,
	tShotPathObject,
	tShotPathPath
};

// sCinematicShot::m_zoomMode: index into ZoomFuncs, named after the PS2 zoom methods; 0 is also "not chosen
// yet" (SetShotParameters then picks one by range). UNSURE-NAME
enum eShotZoom {
	tZoomNone = 0,
	tZoomDefault,
	tZoomInHold,
	tZoomIn,
	tZoomHoldOut,
	tZoomOut,
	tZoomFixedValue,
	tZoomFixedSize,
	tZoomCustomSize
};

// cCinematicOperator::m_state: who drives a viewport's camera (cRaceManager switches Off / Directed, the event
// scripts use External). UNSURE-NAME
enum eViewportState {
	tViewportOff = 0,
	tViewportDirected,
	tViewportExternal
};

// sCinematicShot::m_startMode (object / static shots): look from the followed car, or start at the "$startrelative"
// offset; the default becomes first person. UNSURE-NAME
enum eShotStart {
	tShotStartFirstPerson = 8,
	tShotStartRelative,
	tShotStartDefault
};

// Result of UpdateShot / TimeCondition: keep the shot, past its minimum duration (a higher priority shot may
// replace it), or it must be replaced. UNSURE-NAME
enum eShotStatus {
	tShotKeep = 0,
	tShotMayChange,
	tShotMustChange
};

struct sCinematicShot;

// Abstract interface the director uses to ask the game about its viewports.
// VTABLE: LEGORACERS2 0x5324a0
class cCinematicGameInterface {
public:
	cCinematicGameInterface() {}
	virtual ~cCinematicGameInterface() {}
	virtual void InitGameInterface() = 0; // VTable0x04
	virtual void ShutdownGameInterface() = 0; // VTable0x08
	virtual int GetNumViewports() = 0;
	virtual cCamera* GetViewportCamera(int p_slot) = 0;
	virtual int BuildShotList(int p_slot, int p_count, sCinematicShot* p_entries) = 0;
};

// The game's implementation (CinematicGameInterfaceLR2.cpp). InitGameInterface and ShutdownGameInterface are empty.
// VTABLE: LEGORACERS2 0x532488
class cCinematicGameInterfaceLR2 : public cCinematicGameInterface {
public:
	cCinematicGameInterfaceLR2();
	virtual ~cCinematicGameInterfaceLR2() {}
	virtual void InitGameInterface(); // VTable0x04: empty (folded)
	virtual void ShutdownGameInterface(); // VTable0x08: empty (folded)
	virtual int GetNumViewports();
	virtual cCamera* GetViewportCamera(int p_slot);
	virtual int BuildShotList(int p_slot, int p_count, sCinematicShot* p_entries);

	int m_ViewportCount; // 0x04 UNSURE-NAME
};

// Set the camera's field of view. The float parameter makes the copy go through the FPU. UNSURE-NAME
inline void SetCameraFov(cCamera* p_camera, float p_value)
{
	p_camera->Zoom = p_value;
}

// A candidate cinematic (0x5c bytes); cCinematicOperator::m_ClearShot is the default value.
struct sCinematicShot {
	sCinematicShot();

	int m_Kind;                  // 0x00 eShotKind
	int m_Priority;              // 0x04
	int m_ZoomMode;              // 0x08 eShotZoom
	float m_ZoomValue;             // 0x0c
	int m_ZoomFlags;               // 0x10 UNSURE-NAME
	cAtomPhysics* m_pLookAtTarget; // 0x14
	int m_StartMode;             // 0x18 eShotStart
	Vector m_StartOffset;             // 0x1c
	Vector m_EndOffset;             // 0x28
	cAtomPhysics* m_pFollowTarget; // 0x34
	float m_TrackingRate;             // 0x38
	Vector m_Offset;             // 0x3c
	cCinematicSpline* m_pSpline;       // 0x48 camera path
	cCinematicSpline* m_pLookAtSpline; // 0x4c look-at path
	cCinematicCamera* m_pCamera;  // 0x50
	float m_minDuration;         // 0x54
	float m_maxDuration;         // 0x58
};


// One of the four cinematic slots, 0x100 bytes (methods in CinematicOperator.cpp).
struct cCinematicOperator {
	static sCinematicShot m_ClearShot;
	static cCinematicGameInterfaceLR2* m_pGame;
	static const float MIN_ZOOM_FACTOR;
	static const float MAX_ZOOM_FACTOR;
	static const float ZOOM_FACTOR_RANGE;
private:
	// Private: only that access letter in the decorated names gives the original .bss order (rule D10, CinematicOperator.cpp).
	static const Vector WORLD_FORWARD_VECTOR;
	static const Vector WORLD_RIGHT_VECTOR;
	static const Vector WORLD_UP_VECTOR;
	static cCinematicCamera* m_pNULLCam;

public:
	static const float INV_INTERPOLATE_TIME; // defined in CinematicOperator.cpp. UNSURE-TYPE
	cCinematicOperator();
	~cCinematicOperator(); // empty

	void InitShotObjectStatic();
	void InitShotObjectObject();
	void InitShotPathObject();
	void InitializeShot();
	int UpdateShot(float p_dt);
	// The manager passes its argument through unchanged (the same dword).
	int TimeCondition(float p_dt);
	void SetZoom(float p_dist);
	float NoZoom(float p_unused);
	float DefaultZoom(float p_unused);
	float ZoomInHold(float p_dist);
	float ZoomIn(float p_dist);
	float HoldZoomOut(float p_dist);
	float ZoomOut(float p_dist);
	float FixedSizeZoom(float p_dist);
	float CustomSizeZoom(float p_dist);
	float FixedValueZoom(float p_unused);
	int UpdateShotFixedStatic(float p_dt);
	int UpdateShotFixedObject(float p_dt);
	int UpdateShotFixedPath(float p_dt);
	int UpdateShotObjectStatic(float p_dt);
	int UpdateShotObjectObject(float p_dt);
	int UpdateShotObjectPath(float p_dt);
	int UpdateShotNULL(float p_dt);
	int UpdateShotPathStatic(float p_dt);
	int UpdateShotPathObject(float p_dt);
	int UpdateShotPathPath(float p_dt);
	float GetBoundingRadius(const cAtomPhysics* p_target);
	void UpdateCamTargetPosition(float p_dt);
	void InitializeCamTargetPosition();
	void GetObjectBoundCameraPosition(Vector& p_out, float p_dt);
	void DoFirstPersonView();
	int ObjectStaticRayCast(Vector& p_pos);
	void InitShotNULL(); // empty

	int m_State;                  // 0x00 eViewportState
	cCamera* m_pCamera;            // 0x04
	int m_SavedCamera;                // 0x08 UNSURE-NAME
	float m_BaseFov;              // 0x0c restored when the director lets go of the camera
	float m_Fov;                  // 0x10 current field of view
	float m_FollowRadius;              // 0x14
	float m_LookAtRadius;              // 0x18
	sCinematicShot m_Entry;           // 0x1c
	float m_Time;                 // 0x78
	float m_invMinDuration;              // 0x7c
	float m_invMaxDuration;              // 0x80
	float m_HalfMinDuration;              // 0x84
	float m_invHalfMinDuration;              // 0x88
	float m_ReplaySpeed;              // 0x8c
	int m_FirstUpdate;            // 0x90
	Vector m_FollowPos;              // 0x94
	Vector m_SmoothPos;              // 0xa0
	Vector m_LookAtPos;              // 0xac
	float m_SmoothRate;              // 0xb8
	int m_HasOffset;                // 0xbc
	Vector m_CamOffset;              // 0xc0
	Vector m_CamEndOffset;              // 0xcc
	float m_CamOffsetRate;              // 0xd8
	Vector m_Forward;              // 0xdc
	Vector m_TargetForward;              // 0xe8
	float m_PathTargetDist;              // 0xf4
	float m_PathDist;              // 0xf8
	float m_PathLength;              // 0xfc
};

// State of the manager (0xc20 bytes).
struct cCinematicDirectorImp {
	void SelectShot(int p_slot);
	void InitOperators();
	void SortShotList();
	void SelectObjectBoundShot(int p_slot);
	// UNSURE-NAME
	int VerifyProposedShot(int p_slot, sCinematicShot* p_entry);
	cCinematicCamera* FindCameraForShot(sCinematicShot* p_entry);
	void SetShotParameters(sCinematicShot* p_entry);
	int RangeForDistanceSquared(float p_value);

	cCinematicGameInterfaceLR2* m_pGame;       // 0x000
	cCinematicOperator m_Slots[4];              // 0x004
	int m_SlotCount;                   // 0x404
	cCinematicCamera* m_Cameras[0x40]; // 0x408
	int m_CameraCount;                 // 0x508
	char m_pad0x50c[0x610 - 0x50c];    // 0x50c
	sCinematicShot m_Entries[16];          // 0x610
	sCinematicShot* m_Sorted[16];          // 0xbd0
	int m_SortedCount;                 // 0xc10
	int m_OnlyHigherPriority;          // 0xc14 the current shot may only give way to a higher priority one
	int m_TargetRange;                 // 0xc18 RangeForDistanceSquared of the camera to the followed object
	int m_AheadRange;                  // 0xc1c ... and to the look-ahead point
};

// Manager of the race cinematics, 0x5c bytes.
// VTABLE: LEGORACERS2 0x53241c
class cCinematicDirector : public cObject {
public:
	static cCinematicDirector* m_pInstance;
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cCinematicDirector();
	~cCinematicDirector();
	virtual void InitialiseObject();
	virtual void ShutDownObject();

	static cCinematicDirector* Instance();
	static void Delete();
	void RegisterCamera(cCinematicCamera* p_camera);
	void SetViewportState(int p_slot, int p_mode);
	void SetViewportReplaySpeed(int p_slot, float p_value);
	void SetViewportShot(int p_slot, sCinematicShot& p_entry);
	virtual int UpdateObject(float p_time); // VTable0x18
	int GetViewportState(int p_slot) const;

	cCinematicDirectorImp* m_pViewportState; // 0x58
};


#endif // CINEMATICMANAGER_H
