#ifndef MOBILEBODY_H
#define MOBILEBODY_H

#include "Engine/Objects/Object Control.h"
#include "Engine/Core/maths.h"

struct sPhysicalSurfaceProps;

// The physical body of moving objects (cGeneralMobile, cCamera ...): a rigid body with mass,
// momentum, velocity and an inverse inertia tensor. Its own functions are in Rigid Physics.cpp
// (unit 0x4a5e60 - 0x4a7230); the virtual slots at 0x42f190 - 0x42f350 are in the camera /
// general mobile units.

// Description passed to the constructor of cMobilePhysics (0x4a6070): PS2 sInitMobilePhysics, the physics
// part of a mobile description (description + 0x34, the argument of cMobilePhysics's constructor
// 0x4a6070); constructor sInitMobilePhysics(const sInitAtomPhysics&, float, const MatDiag&) (PS2 Weapon
// Slizer.cpp). The copy constructor is PS2 Lego Car.cpp. Inline.
// SIZE 0x38
struct sInitMobilePhysics {
	sInitMobilePhysics(const sInitAtomPhysics& p_initAtomPhys, float p_mass, const MatDiag& p_unitInvIBody)
		: InitAtomPhys(p_initAtomPhys), Mass(p_mass), UnitInvIBody(p_unitInvIBody)
	{
	}

	sInitAtomPhysics InitAtomPhys; // 0x00 InitAtomPhys
	float Mass;                 // 0x28 Mass
	MatDiag UnitInvIBody;       // 0x2c UnitInvIBody (the scale)
};

// Physical body derived from cAtomPhysics (constructor 0x4a6070, vtable 0x535398, 0x128 bytes): the
// constructor inlines cAtomPhysics's (stores 0x531c3c, then 0x535398), and the derived vtables keep
// cAtomPhysics's slot 0x0c (0x4a6460). The inline functions are the copies at 0x42f190 - 0x42f350,
// which the camera constructor inlines. cObject::pPhysicsObject of other objects points at bodies like
// this one. A body can be attached to a parent body (pParentPhys, set by LinkToParentPhysics):
// then it has no motion of its own, its position / rotation are relative to the parent and
// GetPosition / GetRotationMat / GetQuaternion compute the world values into function statics.
// SIZE 0x128
// VTABLE: LEGORACERS2 0x535398
class cMobilePhysics : public cAtomPhysics {
public:
	cMobilePhysics(cObject* p_owner, const sInitMobilePhysics* p_desc); // 0x4a6070

	// Tuning constants and the group counter (PS2 cMobilePhysics statics, Rigid Physics.cpp; Rigid Physics.cpp).
	static const float MaxPhysicsSpeed;
	static const float DefaultAccelDueToGravity;
	static const float SleepingMinVelSq;
	static const float DampingMinwSq;
	static const float SleepingMinwSq;
	static const int MobilePhysicsGroupValueMin;
	static const int MobilePhysicsGroupValueMax;
	static int MobilePhysicsGroupValue;
	static float MaxPhysicsAngSpeed;
	static float MaxPhysicsAngSpeedSq;
	static float MaxPhysicsSpeedSq;
	// The gravity (ChangeGravity sets both), the damping derived from it, the integration step and the next body's
	// physics group (PS2 statics, LR2.MAP).
	static float AccelDueToGravity;
	static float PhysicsDampingConst;
	static float DeltaTime;
	static int NextMobileGroup;
	static void ChangeGravity(float p_gravity);  // 0x4a6020 (cWorldProperties, bonus arctic, game flow)
	static void ResetPhysicsValues();            // 0x4a6190
	static void BumpMobilePhysicsValue();        // 0x4a61b0 (PS2 inline; PC out of line, called by InitMobilePhysics)

	// 0x14 - 0x24: inline, defined after the class (0x42f2b0 - 0x42f350)
	virtual Vector* GetPosition() const;
	virtual Matrix* GetRotationMat() const;
	virtual Quaternion* GetQuaternion() const;
	virtual void SetPosition(const Vector& p_pos);
	virtual void SetOrientation(const Quaternion& p_rot);
	// Inline: the original's slot is 0x496120, the folded copy of `return m_pParentPhys` shared with
	// cGameManager::GetEffectsManager (Bonus Game Pickups.cpp).
	// FUNCTION: LEGORACERS2 0x496120 FOLDED
	virtual cAtomPhysics* GetpParentPhysics() { return pParentPhys; } // 0x28: 0x496120, the parent body
	// FUNCTION: LEGORACERS2 0x42f190
	virtual void StoreOldPQ()                      // 0x40: 0x42f190, store the current state
	{
		OldPosition = *GetPosition();
		OldOrientation = *GetQuaternion();
	}
	// FUNCTION: LEGORACERS2 0x42f1d0
	virtual int GetOldPQ(Vector* p_pos, Quaternion* p_rot)
	{
		*p_pos = OldPosition;
		*p_rot = OldOrientation;
		return 1;
	}
	// FUNCTION: LEGORACERS2 0x42f210
	virtual int IsMobile(int p_a)
	{
		if (!p_a) {
			return 1;
		}
		return !PathedMobile;
	}
	// FUNCTION: LEGORACERS2 0x42f230
	virtual int GetPhysicsGroup()
	{
		return PhysicsGroup;
	}
	// FUNCTION: LEGORACERS2 0x42f240
	virtual void ZeroKineticEnergy()
	{
		Vector zero;
		zero.x = 0.0f;
		zero.y = 0.0f;
		zero.z = 0.0f;
		P = L = Vel = w = zero;
	}
	virtual ~cMobilePhysics() {}                       // 0x48

	void InitMobilePhysics(cObject* p_owner);   // reset the dynamic state, take position / rotation from the description
	void StoreCurrentInvI();                   // m_invI = world inverse inertia from m_matrix and m_invIBody
	void UpdateVelAndw();                   // derive velocities from the momenta, clamp the speeds
	// Momentum from a velocity (momentum = velocity * mass), then the derived velocities. Inline: callers reach it
	// through the owner (`car->SetVelocity(v)`: this = owner + 0x58, no null check) [car2: 0x447e50, fxclients, tbweapon].
	void SetVelocity(const Vector& p_vel)
	{
		P = p_vel;
		P *= Mass;
		UpdateVelAndw();
	}
	// Angular momentum from an angular velocity given in world space, then the derived velocities.
	void SetSpin(const Vector& p_spin)
	{
		L = p_spin;
		Matrix inverse;
		inverse.Invert(InvI);
		L *= inverse;
		UpdateVelAndw();
	}
	int AttachedPreparePhysics();                    // attached body: nothing to do, returns 0 (PS2 name; folded `return 0` 0x473140)
	int StandardPreparePhysics();                    // collect gravity (and clear forces when fixed); returns 0
	void CheckIfObjectCanSleepNow();                   // PS2 name: sleep when resting
	int AttachedUpdatePhysics();                    // attached body: nothing to do, returns 0 (PS2 name; folded `return 0` 0x473140)
	int StandardUpdatePhysics();                    // integrate one step; returns 1 if the body moved
	void LinkToParentPhysics(cAtomPhysics* p_other, int p_flag);
	void TryToSleep();
	void GetRelativeAttachedPos(Vector& p_out);
	void UnlinkFromParentPhysics(int p_flag);
	void GetOffsetFromParentVelWS(Vector& p_rel, Vector& p_out); // velocity of the point p_rel (in this body's frame) of the parent
private:
	const Vector& GetAttachedPos() const;                 // world position of an attached body (static result)
	const Matrix& GetAttachedMat() const;             // world matrix of an attached body (static result)
	const Quaternion& GetAttachedQ() const;                 // world rotation of an attached body (static result)
public:
	void SetAttachedPos(const Vector& p_pos); // set the position of an attached body
	void SetAttachedQ(const Quaternion& p_rot); // set the rotation of an attached body

	// The body itself. Called on an object that derives from cMobilePhysics, it adjusts `this` without the null
	// check a pointer conversion gets.
	// UNSURE-NAME: invented helper names (these one-liners).
	cMobilePhysics* GetMobilePhysics() { return this; }
	Vector& GetForce() { return F; } // the force accumulator (no PS2 name; was mislabelled GetVel)
	// cMobilePhysics::GetVel (PS2 inline, out-of-line copy kept only in Minifigs.cpp: `return this + 0xc0`) [car3: 0x444a00]
	Vector& GetVel() { return Vel; }
	// Mass (PS2 member Mass 0x120). UNSURE-NAME: no PS2 symbol (inline). Read through it by
	// cCollisionPhysics::MoveEmbeddedMobiles: the original loads both masses on the x87 stack (fld / fstp) for the
	// by-value float arguments, the form of an inline float return; derived classes read m_mass directly. [0x4fc580]
	float GetMass() const { return Mass; }
	// UNSURE-NAME: invented helper names (these one-liners).
	Vector* GetPos() { return cMobilePhysics::GetPosition(); }
	Quaternion* GetRot() { return cMobilePhysics::GetQuaternion(); }

	Vector OldPosition;                    // 0x5c position stored by VTable0x40
	Quaternion OldOrientation;                    // 0x68 rotation stored by VTable0x40
	sInitMobilePhysics* pInitDataStore;        // 0x78 the description
	Vector OffsetPos;                    // 0x7c position relative to the parent
	Quaternion OffsetOri;                    // 0x88 rotation relative to the parent
	int OldPhysicsGroup;                      // 0x98 previous parent id
	int PhysicsGroup;                      // 0x9c id (object counter / parent's id)
	unsigned char DelayedWakeup;            // 0xa0
	unsigned char DelayedSleep;            // 0xa1
	unsigned short Pad2;                   // 0xa2 PS2 Pad2 (alignment padding)
	cAtomPhysics* pParentPhys;             // 0xa4 parent body (PS2 pParentPhys is cAtomPhysics*)
	Vector P;                    // 0xa8 linear momentum
	Vector L;                    // 0xb4 angular momentum
	Vector Vel;                    // 0xc0 velocity
	Vector w;                    // 0xcc angular velocity
	Matrix InvI;                // 0xd8 world inverse inertia tensor
	Vector F;                    // 0xfc force
	Vector T;                   // 0x108 torque
	MatDiag InvIBody;                  // 0x114 inverse inertia (body frame diagonal)
	float Mass;                   // 0x120 mass
	float InvMass;                   // 0x124 1 / mass
};

// The slots 0x14 - 0x24 are inline but defined after the class: the original emits them after the in-class
// bodies (0x42f190, 0x42f1d0, 0x42f210, 0x42f230, 0x42f240) in hud's flush, and the camera constructor
// expands them.
// FUNCTION: LEGORACERS2 0x42f2b0
inline Vector* cMobilePhysics::GetPosition() const
{
	if (!pParentPhys) {
		return (Vector*) &Pos;
	}
	return (Vector*) &GetAttachedPos();
}

// FUNCTION: LEGORACERS2 0x42f2d0
inline Matrix* cMobilePhysics::GetRotationMat() const
{
	if (!pParentPhys) {
		return (Matrix*) &m_matrix;
	}
	return (Matrix*) &GetAttachedMat();
}

// FUNCTION: LEGORACERS2 0x42f2f0
inline Quaternion* cMobilePhysics::GetQuaternion() const
{
	if (!pParentPhys) {
		return (Quaternion*) &Rot;
	}
	return (Quaternion*) &GetAttachedQ();
}

// FUNCTION: LEGORACERS2 0x42f310
inline void cMobilePhysics::SetPosition(const Vector& p_pos)
{
	if (!pParentPhys) {
		Pos = p_pos;
	}
	else {
		SetAttachedPos(p_pos);
	}
}

// FUNCTION: LEGORACERS2 0x42f350
inline void cMobilePhysics::SetOrientation(const Quaternion& p_rot)
{
	if (!pParentPhys) {
		Rot = p_rot;
		m_matrix = Rot;
	}
	else {
		SetAttachedQ(p_rot);
	}
}

#endif // MOBILEBODY_H
