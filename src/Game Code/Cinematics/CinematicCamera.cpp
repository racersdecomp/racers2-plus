#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Cinematics/CinematicCamera.h"

#include "Game Code/Cinematics/CinematicDirector.h"
#include "Engine/Core/maths.h"
#include "Engine/Splines/Splines.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// GLOBAL: LEGORACERS2 0x5322e8
const float cCinematicCamera::MAX_DISTANCE_TO_CAMERA = 12000.0f;

// GLOBAL: LEGORACERS2 0x5322ec
const float cCinematicCamera::MIN_DISTANCE_TO_CAMERA = 40.0f;

// VTABLE: LEGORACERS2 0x5322f0
class cRegisterCinematicCamera : public cObjectFactory {
public:
	cRegisterCinematicCamera() : cObjectFactory("cCinematicCamera") {}
	// FUNCTION: LEGORACERS2 0x45b220
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cCinematicCamera((sInitCinematicCamera*) p_desc); }
};

// GLOBAL: LEGORACERS2 0x56f868
cRegisterCinematicCamera register_camera;

// GLOBAL: LEGORACERS2 0x5435bc
cObjectFactory* pRegisterCamera = &register_camera;

// VTABLE: LEGORACERS2 0x532300
class cRegisterCinematicTarget : public cObjectFactory {
public:
	cRegisterCinematicTarget() : cObjectFactory("cCinematicTarget") {}
	// FUNCTION: LEGORACERS2 0x45b280
	virtual cObject* MakeGameObj(int p_unused, void* p_desc) { return new cCinematicTarget((sObjectDesc*) p_desc); }
};

// GLOBAL: LEGORACERS2 0x56f930
cRegisterCinematicTarget register_target;

// GLOBAL: LEGORACERS2 0x5435c0
cObjectFactory* pRegisterCameraTarget = &register_target;

// cCinematicCamera's description (UNSURE-NAME, no PS2 layout): the head, a placement and m_noRegister. The default
// values are the null camera's; the two name temporaries must be arguments of one expression. 0x54 bytes.
struct sInitCinematicCamera : public sInitCObject {
	sInitCinematicCamera(const String24& p_name, const String24& p_parent)
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &p_name, &p_parent)
	{
		m_pos.x = 0;
		m_pos.y = 0;
		m_pos.z = 0;
		m_rot.V = Vector(0.0f, 0.0f, 0.0f);
		m_rot.R = 1.0f;
		m_noRegister = 1;
	}

	sInitCinematicCamera* Get() { return this; }

	Vector m_pos;     // 0x34
	Quaternion m_rot; // 0x40
	int m_noRegister;    // 0x50
};

// FUNCTION: LEGORACERS2 0x45b2b0
cCinematicCamera::cCinematicCamera(sInitCinematicCamera* p_desc)
	: cObject(tGeneral, p_desc, 0), m_pSpline(0), m_pTrackSpline(0), m_NoRegister(p_desc->m_noRegister)
{
	Matrix matrix;
	const Quaternion& rot = p_desc->m_rot; // UNSURE-REF: reference local reproduces original order; author intent unverified
	matrix = rot;
	m_Direction.Set(matrix.m[0][2], matrix.m[1][2], matrix.m[2][2]);
	const Vector& pos = p_desc->m_pos; // UNSURE-REF: reference local reproduces original order; author intent unverified
	m_Position = pos;
	m_LookAtPos = pos;
	m_LookAtPos += m_Direction;
	m_Direction.y = 0;
	m_Direction.Normalise();
	GetControl().SetUpdateSleep(1);
	GetControl().SetRenderSleep(1);
	GetControl().SetPhysicsSleep(1);
}

// FUNCTION: LEGORACERS2 0x45b3d0
void cCinematicCamera::InitialiseObject()
{
	if (!(GetControl().GetMemAlloced())) {
		if (m_NoRegister == 0) {
			cCinematicDirector* manager = cCinematicDirector::Instance();
			manager->RegisterCamera(this);
		}

		char* space = strrchr(Name.Name, ' ');
		int index = space ? atoi(space + 1) : 0;
		char buffer[64];

		sprintf(buffer, "cine_spline%i", index);
		cObject* spline = cObject::GetcObject(String24(buffer), 0, 0);
		if (spline) {
			SetSpline((cSpline*) spline);
		}

		sprintf(buffer, "cine_track%i", index);
		cObject* track = cObject::GetcObject(String24(buffer), 0, 0);
		if (track) {
			SetTrackSpline((cSpline*) track);
		}
	}

	cObject::InitialiseObject();
}

// FUNCTION: LEGORACERS2 0x45b4a0
void cCinematicCamera::ShutDownObject()
{
	cObject::ShutDownObject();
	delete m_pSpline;
}

// FUNCTION: LEGORACERS2 0x45b4c0
int cCinematicCamera::CanFilmPosition(const Vector& p_pos)
{
	Vector delta = p_pos;
	delta -= m_Position;
	float lengthSq = delta.DotXZY(delta); // PORT: grouped as the original
	if (lengthSq <= cCinematicCamera::MAX_DISTANCE_TO_CAMERA && lengthSq >= cCinematicCamera::MIN_DISTANCE_TO_CAMERA) {
		delta.y = 0;
		delta.Normalise();
		if (delta.Dot(m_Direction) >= 0) {
			return 1;
		}
	}

	return 0;
}

// FUNCTION: LEGORACERS2 0x45b580
void cCinematicCamera::SetSpline(cSpline* p_spline)
{
	m_pSpline = new cCinematicSpline;
	m_pSpline->SetSpline(p_spline);
}

// FUNCTION: LEGORACERS2 0x45b5c0
cCinematicSpline* cCinematicCamera::GetSpline()
{
	return m_pSpline;
}

// FUNCTION: LEGORACERS2 0x45b5d0
void cCinematicCamera::SetTrackSpline(const cSpline* p_target)
{
	m_pTrackSpline = p_target;
	m_TrackStart = p_target->m_pPoints[0].m_Pos;
	m_TrackDirection = p_target->m_pPoints[1].m_Pos;
	m_TrackDirection -= m_TrackStart;
	m_TrackInvLengthSq = 1.0f / m_TrackDirection.DotXYZ(m_TrackDirection); // PORT: grouped as the original
}

// FUNCTION: LEGORACERS2 0x45b660
float cCinematicCamera::GetTrackPosition(const Vector* p_pos)
{
	Vector delta = *p_pos;
	delta -= m_TrackStart;
	float t = delta.Dot(m_TrackDirection) * m_TrackInvLengthSq;
	if (t < 0) {
		return 0;
	}

	if (t > 1.0f) {
		return 1.0f;
	}

	return t;
}

// FUNCTION: LEGORACERS2 0x45b6f0
cCinematicTarget::cCinematicTarget(sObjectDesc* p_desc)
	: cObject(tGeneral, p_desc, 0), m_TrackPosition(p_desc->m_Placement.Pos)
{
	GetControl().SetUpdateSleep(1);
	GetControl().SetRenderSleep(1);
	GetControl().SetPhysicsSleep(1);
}


// FUNCTION: LEGORACERS2 0x45b780
cCinematicNullCamera::cCinematicNullCamera()
	: cCinematicCamera(sInitCinematicCamera(String24("NoName"), String24("")).Get())
{
}

// GLOBAL: LEGORACERS2 0x56f888
cCinematicNullCamera gNULLCamera;

// GLOBAL: LEGORACERS2 0x5435c4
void* gpNULLCamera = &gNULLCamera;
