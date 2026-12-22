#ifndef CONSTRAINT_H
#define CONSTRAINT_H

#include "Engine/Objects/Object Control.h"

#include "Engine/Core/maths.h"
#include "Engine/Physics/Rigid Physics.h"

// Bits 1 and 4 of a body owner's flags: the body is frozen (not integrated). UNSURE-NAME (no PS2 symbol; the
// constraint code's form of the owner-flags sleep test).
// UNSURE-NAME: invented helper name.
inline bool IsPhysicsFrozen(cAtomPhysics* p_body)
{
	cObjectControl& flags = p_body->pOwner->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	return flags.EditorSleepAll | flags.GetPhysicsSleep();
}

// m = diag(d)
// UNSURE-NAME: invented helper name.
inline void SetDiagonal(Matrix* p_m, float p_d)
{
	for (unsigned int i = 0; i < 3; i++) {
		for (unsigned int j = 0; j < 3; j++) {
			if (i == j) {
				p_m->m[i][j] = p_d;
			}
			else {
				p_m->m[i][j] = 0.0f;
			}
		}
	}
}

// A body and a point on it, as passed to cMaterialPoint::InitialiseWR (PS2 sInitMaterialPoint: InitialiseWR(sInitMaterialPoint*,
// int)). Member names are ours (no PS2 debug info).
struct sInitMaterialPoint {
	cAtomPhysics* m_pBody; // 0x00
	Vector m_Point;       // 0x04
};

// One end of a two-body constraint, 0x2c bytes (functions 0x4cdd70 - 0x4ce3a0). The name is
// unknown; it is named after its first function.
struct cMaterialPoint {
	cMaterialPoint() : m_pBody(0), m_Local(0, 0, 0), m_Static(1) {}

	void InitialiseWR(sInitMaterialPoint* p_attach, int p_static); // set
	void Initialise(sInitMaterialPoint* p_attach);               // set, world point if static
	void GetWorldPos(Vector& p_out);                                     // world position of the point
	void CacheWorldRelPos();                                                 // update m_worldRelPos
	void GetWorldVel(Vector& p_out);                                     // velocity of the point
	void CacheAccelVec();                                                 // update m_accelVec
	void GetWorldAcceleration(Vector& p_out);                                     // acceleration of the point
	void GetEffectiveInvMassMatrix(Matrix& p_out);                                 // inverse effective mass

	cMobilePhysics* m_pBody; // 0x00 (UNSURE-TYPE: the members read here are cMobilePhysics's)
	Vector m_Local;         // 0x04 point in body space (world space when m_static)
	Vector m_AccelVec;      // 0x10 velocity-dependent acceleration of the point. UNSURE-NAME
	Vector m_WorldRelPos;   // 0x1c point relative to the body, in world orientation. UNSURE-NAME
	int m_Static;              // 0x28 the body does not move
};

// A constraint between two bodies (functions 0x4cd7c0 - 0x4cdbff), 0x68
// bytes; the second base of cWheel (at +0x18c). Its vtable (0x531adc) has only the destructor
// (0x44b3b0, in the game code). Name: PS2 cPassiveForceObject (Base Force Objects.cpp; ctor, ApplyForce, SetupContactPoints).
// SIZE 0x68
// VTABLE: LEGORACERS2 0x531adc
class cPassiveForceObject {
public:
	cPassiveForceObject();
	virtual ~cPassiveForceObject() {}

	int ForceObjectIsSleeping();                   // both ends fixed or frozen
	void GetWorldPositionDiff(Vector& p_out);      // separation of the two points
	void GetWorldVelocityDiff(Vector& p_out);      // relative velocity
	void ApplyForce(int p_reverse);     // apply m_force as an impulse
	void SetupContactPoints(cCollisionInfo* p_info); // PS2 SetupContactPoints(cCollisionInfo*)

	static const float m_MaxContactDepth;       // 0x5368d8
	static const float m_MaxContactNormalSpeed; // 0x5368dc

	cMaterialPoint m_Ends[2]; // 0x04
	Vector m_Force;      // 0x5c force applied as an impulse by ApplyForce
};

// The constraint with a cached effective mass (functions 0x4cdc10 - 0x4cdd50; name: PS2
// cReactiveForceObject): the intermediate class whose vtable 0x5368e0 (only the destructor, like
// 0x531adc) the force list's initialiser stores between the base's and cForceContact's. The flag
// at 0xbc is this class's: its zero store comes before this vtable store (init-list members precede
// the vptr store in VC6 constructors).
// VTABLE: LEGORACERS2 0x5368e0
class cReactiveForceObject : public cPassiveForceObject {
public:
	cReactiveForceObject() : m_JustPrepared(0) {}
	cReactiveForceObject(cCollisionInfo* p_info); // STAND-IN, Base Force Objects.cpp

	void GetWorldAccelDiff(Vector& p_out);      // relative acceleration
	void GetWorldForceToProduceAccelerationInDirection(Vector& p_out, const Vector& p_target, const Vector& p_dir);
	void CacheMassMatrix(int p_invert);      // build the effective mass matrix

	Matrix m_invMassMatrix;  // 0x68: the points' summed inverse effective mass. UNSURE-NAME
	Matrix m_MassMatrix;    // 0x8c inverse of m_invMassMatrix. UNSURE-NAME
	char m_Accumulated[0x0c]; // 0xb0 UNSURE-NAME
	int m_JustPrepared;     // 0xbc set by PreparePhysics, cleared by the first update after it. UNSURE-NAME
	int GetWorldForceToProduceAcceleration(Vector&, Vector&); // PS2 (no PC body; return type assumed)
};

#endif // CONSTRAINT_H
