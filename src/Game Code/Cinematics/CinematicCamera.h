#ifndef CINEMATICCAMERA_H
#define CINEMATICCAMERA_H

#include "Engine/Objects/Object Control.h"

// MakeVector: maths.h.

// Camera path follower (cCinematicCamera::SetSpline, cCinematicEvent::MakePath). 0x30 bytes.
class cSpline; // Splines.h
class cAtomPhysics;
class cCinematicSpline {
public:
	cCinematicSpline() : m_IsLastCPAttached(0) {}
	~cCinematicSpline() {}

	Vector* GetPoint(float p_t);
	void SetLastCPPosition();
	void SetSpline(cSpline* p_spline);
	float GetLength();
	void GetPointAtDistance(Vector& p_out, float p_dist, int& p_cp); // 0x45dc70

	cSpline* m_pSpline;       // 0x00
	Vector m_Point;          // 0x04 UNSURE-NAME: the point GetPoint returns
	int m_IsLastCPAttached;  // 0x10 UNSURE-NAME: GetPoint first moves the last control point
	char m_pad0x14[0x20 - 0x14];
	cAtomPhysics* m_pLastCPPhysics;  // 0x20 UNSURE-NAME: the object the last control point trails
	char m_pad0x24[0x30 - 0x24];
	void AttachLastCP(cAtomPhysics* p_physics, Vector& p_offset); // PS2, unreferenced (no PC code)
};

class cSpline; // Splines.h

// Camera used by the race cinematics ("cCinematicCamera"), 0xa4 bytes.
// VTABLE: LEGORACERS2 0x532310
class cCinematicCamera : public cObject {
public:
	static const float MAX_DISTANCE_TO_CAMERA; // PS2 cCinematicCamera::MAX_DISTANCE_TO_CAMERA (0x5322e8)
	static const float MIN_DISTANCE_TO_CAMERA; // PS2 cCinematicCamera::MIN_DISTANCE_TO_CAMERA (0x5322ec)
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cCinematicCamera(struct sInitCinematicCamera* p_desc);
	virtual void InitialiseObject();
	virtual void ShutDownObject();
	virtual int CanFilmPosition(const Vector& p_pos); // in range and in front of the camera
	// FUNCTION: LEGORACERS2 0x45b3c0
	virtual int HasTrackSpline() { return m_pTrackSpline != 0; }

	void SetSpline(cSpline* p_spline);
	cCinematicSpline* GetSpline();
	void SetTrackSpline(const cSpline* p_target);
	float GetTrackPosition(const Vector* p_pos);

	Vector m_Position;              // 0x58 UNSURE-NAME
	Vector m_Direction;             // 0x64 UNSURE-NAME: horizontal facing direction
	Vector m_LookAtPos;             // 0x70 UNSURE-NAME: a point one unit ahead of the camera
	cCinematicSpline* m_pSpline;     // 0x7c
	const cSpline* m_pTrackSpline;   // 0x80
	Vector m_TrackStart;            // 0x84 UNSURE-NAME: first control point of the track spline
	Vector m_TrackDirection;        // 0x90 UNSURE-NAME: second control point minus the first
	float m_TrackInvLengthSq;       // 0x9c UNSURE-NAME
	int m_NoRegister;               // 0xa0 UNSURE-NAME: not registered with the cinematic director
};

// Marker object for a camera or target position ("cCinematicTarget"), 0x64 bytes.
// VTABLE: LEGORACERS2 0x532368
class cCinematicTarget : public cObject {
public:
	cCinematicTarget(sObjectDesc* p_desc);

	Vector m_TrackPosition; // 0x58
};

// Statically constructed camera without a placement (gNULLCamera).
// VTABLE: LEGORACERS2 0x5323b8
class cCinematicNullCamera : public cCinematicCamera {
public:
	cCinematicNullCamera();
	virtual int ReInitialisable() { return 0; } // PS2 repeats cCinematicCamera's answer here; slot 5: 0x403910
	// FUNCTION: LEGORACERS2 0x49a640 FOLDED
	virtual int CanFilmPosition(const Vector& p_pos) { return 1; } // 0x49a640
	virtual int HasTrackSpline() { return 0; }                    // 0x403910
};

extern void* gpNULLCamera;

class cObjectFactory;
extern cObjectFactory* pRegisterCamera;
extern cObjectFactory* pRegisterCameraTarget;

#endif // CINEMATICCAMERA_H
