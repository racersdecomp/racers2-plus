#ifndef SPLINESKELETON_H
#define SPLINESKELETON_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Core/maths.h"
#include "Engine/Splines/Splines.h"
#include "Engine/Core/ClassRegister.h"

// Spline object referenced by name (Splines.h).
typedef cSpline cSplineObject;

// UNSURE-NAME: invented helper name.
inline void SyncPathedMobile(cAtomPhysics* p_body)
{
	unsigned int on = 1;
	if (!p_body->IsMobile(0)) {
		on = 0;
	}

	p_body->PathedMobile = on;
}

// The moved object (PS2 SetSplineAndSkeleton(cSpline*, cSkeleton*)): skeleton.h.
class cSkeleton;

// Object description of a cSplineSkeleton (PS2 name: cSplineSkeleton(sInitSplineSkeleton*), LR2.MAP; no DWARF):
// two names (a spline and a target object) after the head, then parameters. 0x74 bytes.
// The default constructor is the one cScriptActor::Initialise builds its camera with (PS2 builds the same local and
// passes it straight to the constructor): head temporaries, then two empty names; the parameters are left to the caller.
struct sInitSplineSkeleton : public sInitCObject {
	sInitSplineSkeleton()
		: sInitCObject(cObjectControl(1, 1, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")),
		  m_SplineName(""), m_TargetName("")
	{
	}

	String24 m_SplineName;   // 0x34
	String24 m_TargetName;   // 0x4c
	float m_OffsetX;       // 0x64 UNSURE-NAME: sideways offset from the spline
	float m_OffsetY;       // 0x68 UNSURE-NAME
	float m_StartPercent;  // 0x6c UNSURE-NAME: start position, percent of the length
	float m_RunSpeed;      // 0x70 UNSURE-NAME: copied to cAnimMaster::m_runSpeed
};

// Moves an object along a spline. The names of the spline and of the object to move are in
// the description at 0x34 and 0x4c. The name cSplineSkeleton is from the factory string.
// SIZE 0xc0
// VTABLE: LEGORACERS2 0x536a54
class cSplineSkeleton : public cObject {
public:
	cSplineSkeleton(sInitSplineSkeleton* p_desc); // 0x4d62b0, out of line

	void InitialiseObject();
	int UpdateObject(float p_time); // VTable0x18: 0x4d65d0, not decompiled

	void SetSplineAndSkeleton(cSplineObject* p_spline, cSkeleton* p_target);
	void StartMotion();
	void StopMotion();
	void ResetAnimParams();

	String24 m_Name;           // 0x58
	String24 m_TargetName;     // 0x70
	cSplineObject* m_pSpline;  // 0x88
	cSkeleton* m_pTarget;      // 0x8c
	float m_Length;           // 0x90
	float m_Speed;             // 0x94 UNSURE-NAME: along-spline speed (the target's z velocity)
	float m_Distance;          // 0x98 UNSURE-NAME: distance along the spline
	unsigned int m_Flags;    // 0x9c flags. UNSURE-NAME
	Vector m_Drift;            // 0xa0 UNSURE-NAME: accumulated sideways movement
	float m_OffsetX;           // 0xac UNSURE-NAME
	float m_OffsetY;           // 0xb0 UNSURE-NAME
	float m_StartPercent;      // 0xb4 UNSURE-NAME
	float m_RunSpeed;          // 0xb8 UNSURE-NAME
	int m_AnimResetPending;            // 0xbc UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x536aa4
class cRegisterSplineSkeleton : public cObjectFactory {
public:
	cRegisterSplineSkeleton(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4d6a00
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cSplineSkeleton((sInitSplineSkeleton*) p_desc); }
	int ConvertInitDataToNewFormat(void* p_aV, unsigned int& p_bV, int p_c, unsigned int p_dV);
};

extern cObjectFactory* pRegisterSplineSkeleton;

#endif // SPLINESKELETON_H
