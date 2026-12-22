#ifndef SPLINELINKER_H
#define SPLINELINKER_H

#include "Engine/Objects/GenMobile.h"
#include "Engine/Animation/SplineSkeleton.h"
#include "Engine/Core/ClassRegister.h"

// Description of a cSplineLinker: the object head, the names of the spline and of the object to move, then the
// motion settings.
// SIZE 0x84
struct sInitSplineLinker : public sInitCObject {
	sInitSplineLinker(const sInitCObject& p_head, String24 p_splineName, String24 p_targetName)
		: sInitCObject(p_head), m_SplineName(p_splineName), m_TargetName(p_targetName), m_DistOffset(0.0f), m_OrientToSpline(1),
		  m_Loop(0.0f), m_LookAhead(0.0f), m_OffsetX(0.0f), m_OffsetY(0.0f), m_StartPercent(0.0f), m_KeepOffset(0)
	{
	}

	String24 m_SplineName; // 0x34
	String24 m_TargetName; // 0x4c
	float m_DistOffset;    // 0x64 UNSURE-NAME: cSplineLinker::m_distOffsetReal
	int m_OrientToSpline; // 0x68 UNSURE-NAME: turn the object to face along the spline
	float m_Loop;       // 0x6c UNSURE-NAME
	float m_LookAhead;       // 0x70 UNSURE-NAME
	float m_OffsetX; // 0x74 UNSURE-NAME: sideways offset from the spline
	float m_OffsetY; // 0x78 UNSURE-NAME
	float m_StartPercent; // 0x7c UNSURE-NAME: start position, percent of the length
	int m_KeepOffset; // 0x80 UNSURE-NAME: keep the object's initial offset from the spline start
};

// Moves an object along a spline, like cSplineSkeleton but for a cGeneralMobile instead of a skeleton.
// SIZE 0xc0
// VTABLE: LEGORACERS2 0x536ac0
class cSplineLinker : public cObject {
public:
	cSplineLinker(sInitSplineLinker* p_desc); // 0x4d6b00, out of line

	void InitialiseObject();           // 0x4d6c00
	int UpdateObject(float p_time);  // VTable0x18: 0x4d6e30

	void FollowSpline(cSplineObject* p_spline, cGeneralMobile* p_target, float p_time); // advance along the spline
	void SetDistOffsetReal(float); // PS2, dead-stripped; no PC body
	void StartMotion(cSplineObject* p_spline, cGeneralMobile* p_target, int p_flag, float p_a);
	void StopMotion();

	String24 m_Name;               // 0x58
	String24 m_TargetName;         // 0x70
	cSplineObject* m_pSpline;      // 0x88
	cGeneralMobile* m_pTarget; // 0x8c
	float m_Length;               // 0x90
	float m_DistOffsetReal;              // 0x94
	float m_Distance; // 0x98 UNSURE-NAME: distance along the spline
	unsigned int m_Flags; // 0x9c UNSURE-NAME: 2 m_LoopValue set, 4 face along the spline, 8 m_LookAheadDist set, 0x10 keep offset, 0x80 stopped
	float m_LoopValue;              // 0xa0 UNSURE-NAME
	float m_LookAheadDist;              // 0xa4 UNSURE-NAME
	float m_OffsetX; // 0xa8 UNSURE-NAME: sideways offset from the spline
	float m_OffsetY; // 0xac UNSURE-NAME
	float m_StartPercent; // 0xb0 UNSURE-NAME: start position, percent of the length
	Vector m_InitialOffset; // 0xb4 UNSURE-NAME: object position minus the spline start
	void SetVelocity(float p_speed); // 0x4d7260
};

// VTABLE: LEGORACERS2 0x536b10
class cRegisterSplineLinker : public cObjectFactory {
public:
	cRegisterSplineLinker(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4d7360
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cSplineLinker((sInitSplineLinker*) p_desc); }
	int ConvertInitDataToNewFormat(void* p_aV, unsigned int& p_bV, int p_c, unsigned int p_dV);
};

extern cObjectFactory* pRegisterSplineLinker;

#endif // SPLINELINKER_H
