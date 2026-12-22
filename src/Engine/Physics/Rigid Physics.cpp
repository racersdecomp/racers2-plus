#include "Engine/Core/Speed Conversion.h"
#include "Engine/Core/maths.h"
#include "Game Code/Load World.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Physics/Physical Surface Properties.h"
#include "Engine/Objects/World Properties.h"
#include "Engine/Core/ClassRegister.h"

#include <math.h>

// Unit 0x4a5e60 - 0x4a7230: the rigid body class cMobilePhysics, the physics constants it uses
// and a few cAtomPhysics functions that work on it. cWorldProperties (0x4a7190, which sets the
// gravity) is in worldproperties.cpp.
//
// Compiler-generated: the thunk 0x4a5e60 / initialiser 0x4a5e70 (TWOPI, 0x579120, from
// maths.h) and a thunk + initialiser pair for each dynamically initialised global below
// (0x4a5e80 - 0x4a6000, 0x4a6040 / 0x4a6050); not annotated.

// This unit's own constants (.rdata, right after its copy of pi at 0x535370).
// Names and order: the PS2 build's dead-data list for Rigid Physics.cpp (cMobilePhysics statics).
// The two group-value ints are never read (uses folded); the derived values are dynamically initialised.
// GLOBAL: LEGORACERS2 0x53537c
const float cMobilePhysics::MaxPhysicsSpeed = 331.0f;
// GLOBAL: LEGORACERS2 0x535380
const float cMobilePhysics::DefaultAccelDueToGravity = -9.81f;
// GLOBAL: LEGORACERS2 0x535384
const float cMobilePhysics::SleepingMinVelSq = 0.2f;
// GLOBAL: LEGORACERS2 0x535388
const float cMobilePhysics::DampingMinwSq = 50.0f;
// GLOBAL: LEGORACERS2 0x53538c
const float cMobilePhysics::SleepingMinwSq = 5.0f;
// GLOBAL: LEGORACERS2 0x535390
const int cMobilePhysics::MobilePhysicsGroupValueMin = 100;
// GLOBAL: LEGORACERS2 0x535394
const int cMobilePhysics::MobilePhysicsGroupValueMax = 499;

// GLOBAL: LEGORACERS2 0x549bb0
int cMobilePhysics::MobilePhysicsGroupValue = cMobilePhysics::MobilePhysicsGroupValueMin; // body group counter
// GLOBAL: LEGORACERS2 0x549bb4
int cMobilePhysics::NextMobileGroup = 1; // body serial number
// PS2 cAtomPhysics::UniqueFrameID (Rigid Physics.cpp .data; PC: between 0x549bb4 and 0x549bc0)
// GLOBAL: LEGORACERS2 0x549bb8
unsigned int cAtomPhysics::UniqueFrameID = 0x40000000; // frame counter
// PS2 cAtomPhysics::RewindFrameID: nothing reads it, but the PC keeps the unreferenced .data word
// GLOBAL: LEGORACERS2 0x549bbc
unsigned int cAtomPhysics::RewindFrameID = 0x40000000;

// GLOBAL: LEGORACERS2 0x579140
unsigned int cAtomPhysics::PhysicsFPS = cApplication::GetApp()->GetPhysicsFPS();
// GLOBAL: LEGORACERS2 0x5790d0
float cAtomPhysics::PhysicsDeltaTime = 1.0f / (float) (int) cAtomPhysics::PhysicsFPS; // frame time
// GLOBAL: LEGORACERS2 0x579114
float cAtomPhysics::PhysicsDeltaMS = 1000.0f / (float) (int) cAtomPhysics::PhysicsFPS;
// GLOBAL: LEGORACERS2 0x579128
float cAtomPhysics::Physics30FPSRatio = 30.0f / (float) (int) cAtomPhysics::PhysicsFPS;
// GLOBAL: LEGORACERS2 0x5790d8
float cMobilePhysics::MaxPhysicsAngSpeed = g_pi * 20.0f;
// GLOBAL: LEGORACERS2 0x579124
float cMobilePhysics::MaxPhysicsAngSpeedSq = cMobilePhysics::MaxPhysicsAngSpeed * cMobilePhysics::MaxPhysicsAngSpeed;
// GLOBAL: LEGORACERS2 0x5790dc
float cMobilePhysics::MaxPhysicsSpeedSq = cMobilePhysics::MaxPhysicsSpeed * cMobilePhysics::MaxPhysicsSpeed;
// GLOBAL: LEGORACERS2 0x5790cc
float cMobilePhysics::AccelDueToGravity = cMobilePhysics::DefaultAccelDueToGravity; // gravity
// GLOBAL: LEGORACERS2 0x579118
float cMobilePhysics::PhysicsDampingConst = cMobilePhysics::AccelDueToGravity / cMobilePhysics::MaxPhysicsSpeed; // gravity / 331

// FUNCTION: LEGORACERS2 0x4a6020
void cMobilePhysics::ChangeGravity(float p_gravity)
{
	AccelDueToGravity = p_gravity;
	PhysicsDampingConst = p_gravity / MaxPhysicsSpeed;
}

// GLOBAL: LEGORACERS2 0x5790d4
float cMobilePhysics::DeltaTime = 1.0f / (float) (int) cAtomPhysics::PhysicsFPS; // frame time step

// FUNCTION: LEGORACERS2 0x4a6070
cMobilePhysics::cMobilePhysics(cObject* p_owner, const sInitMobilePhysics* p_desc) : cAtomPhysics(p_owner, &p_desc->InitAtomPhys)
{
	DelayedWakeup = 0;
	DelayedSleep = 0;
	PhysicsGroup = NextMobileGroup;
	NextMobileGroup = NextMobileGroup + 1;
	Mass = p_desc->Mass;
	InvMass = 1.0f / Mass;
	InvIBody = p_desc->UnitInvIBody;
	InvIBody *= InvMass;
	pInitDataStore = (sInitMobilePhysics*) p_desc;
	InitMobilePhysics(p_owner);
}

// FUNCTION: LEGORACERS2 0x4a6190
void cMobilePhysics::ResetPhysicsValues()
{
	if (!cApplication::GetApp()->IsEditor()) {
		MobilePhysicsGroupValue = MobilePhysicsGroupValueMin;
	}
}

// FUNCTION: LEGORACERS2 0x4a61b0
void cMobilePhysics::BumpMobilePhysicsValue()
{
	MobilePhysicsGroupValue = MobilePhysicsGroupValue + 1;
	if (MobilePhysicsGroupValue > MobilePhysicsGroupValueMax) {
		MobilePhysicsGroupValue = MobilePhysicsGroupValueMin;
	}
}

// Constant temporaries with inline constructors (the original stores them to the stack and
// copies them; file-local).

// FUNCTION: LEGORACERS2 0x4a61d0
void cMobilePhysics::InitMobilePhysics(cObject* p_owner)
{
	Vector zero(0.0f, 0.0f, 0.0f);
	FoundContact = 0;
	P = zero;
	L = zero;
	Vel = zero;
	w = zero;
	F = zero;
	T = zero;
	StoreCurrentInvI();
	UpdateVelAndw();
	OffsetPos = Vector(0.0f, 0.0f, 0.0f);
	OffsetOri = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
	PhysicsGroup = MobilePhysicsGroupValue;
	OldPhysicsGroup = MobilePhysicsGroupValue;
	pParentPhys = 0;
	BumpMobilePhysicsValue();
	if (pInitDataStore) {
		if (pInitDataStore->Mass > 999999.875f) {
			int fixed = 1;
			if (!IsMobile(0)) {
				fixed = 0;
			}
			PathedMobile = fixed;
		}
		Pos = pInitDataStore->InitAtomPhys.Pos;
		Rot = pInitDataStore->InitAtomPhys.Q;
		m_matrix = Rot;
		DelayedWakeup = 0;
		StoreCurrentInvI();
	}
}

// FUNCTION: LEGORACERS2 0x4a63b0
void cAtomPhysics::SetPosition(const Vector& p_pos)
{
	Pos = p_pos;
	if (pOwner->pRenderObject) {
		pOwner->StoreSubFrameState(Pos, Rot);
	}
}

// FUNCTION: LEGORACERS2 0x4a63f0
void cAtomPhysics::SetOrientation(const Quaternion& p_rot)
{
	Rot = p_rot;
	m_matrix = Rot;
	if (pOwner->pRenderObject) {
		pOwner->StoreSubFrameState(Pos, Rot);
	}
}

// FUNCTION: LEGORACERS2 0x4a6440
sPhysicalSurfaceProps* cAtomPhysics::GetSurfaceProps()
{
	cSurfaceManagerBase* manager = cSurfaceManagerBase::pSurfaceManager;
	return manager->GetpSurface(SurfaceIndex);
}

// FUNCTION: LEGORACERS2 0x4a6460
void cAtomPhysics::GetSurfacePropsAtPos(sPhysicalSurfaceProps& p_out, const Vector& p_pos, float p_radius)
{
	p_out = *GetSurfaceProps();
}

// FUNCTION: LEGORACERS2 0x4a6480
void cMobilePhysics::StoreCurrentInvI()
{
	Matrix tmp;
	tmp.TransposedDiagMatMul(InvIBody, m_matrix);
	InvI.GetMatMul(m_matrix, tmp);
}

// FUNCTION: LEGORACERS2 0x4a64c0
void cMobilePhysics::UpdateVelAndw()
{
	float invMass = InvMass;
	Vector& ang = L; // UNSURE-REF: reference local reproduces original order; author intent unverified
	Vector& angVel = w; // UNSURE-REF: reference local reproduces original order; author intent unverified
	Vel.x = invMass * P.x;
	Vel.y = invMass * P.y;
	Vel.z = invMass * P.z;
	angVel = ang;
	angVel *= InvI;

	float speed = Vel.DotXYZ(Vel); // PORT: grouped as the original
	if (speed > MaxPhysicsSpeedSq) {
		float scale = sqrtf(MaxPhysicsSpeedSq / speed);
		P.x = scale * P.x;
		P.y = scale * P.y;
		P.z = scale * P.z;
		Vel.x = scale * Vel.x;
		Vel.y = scale * Vel.y;
		Vel.z = scale * Vel.z;
	}
	float spin = angVel.DotXYZ(angVel); // PORT: grouped as the original
	if (spin > MaxPhysicsAngSpeedSq) {
		float scale = sqrtf(MaxPhysicsAngSpeedSq / spin);
		ang.x = scale * ang.x;
		ang.y = scale * ang.y;
		ang.z = scale * ang.z;
		angVel.x = scale * angVel.x;
		angVel.y = scale * angVel.y;
		angVel.z = scale * angVel.z;
	}
}


// FUNCTION: LEGORACERS2 0x4a6620
int cMobilePhysics::StandardPreparePhysics()
{
	if (pParentPhys) {
		return AttachedPreparePhysics();
	}
	T.SetScaled(L, PhysicsDampingConst);
	F.SetScaled(P, PhysicsDampingConst);
	F.y = AccelDueToGravity * Mass + F.y;
	if (PathedMobile) {
		T = Vector(0.0f, 0.0f, 0.0f);
		F = Vector(0.0f, 0.0f, 0.0f);
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4a6710
void cMobilePhysics::CheckIfObjectCanSleepNow()
{
	if (FoundContact && Vel.DotXYZ(Vel) < 0.01f && w.DotXYZ(w) < 0.5f) { // PORT: grouped as the original
		cObjectControl& flags = pOwner->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
		flags.SetPhysicsSleep(1);
	}
	FoundContact = 0;
}



// FUNCTION: LEGORACERS2 0x4a67b0
int cMobilePhysics::StandardUpdatePhysics()
{
	if (pParentPhys) {
		return AttachedUpdatePhysics();
	}
	CheckIfObjectCanSleepNow();
	cObjectControl& ownerFlags = pOwner->GetControl(); // UNSURE-REF: reference local reproduces original order; author intent unverified
	if (ownerFlags.EditorSleepAll | ownerFlags.GetPhysicsSleep()) {
		return 0;
	}
	if (PathedMobile) {
		return 0;
	}

	// Semi-implicit Euler step: position, momenta, then the rotation quaternion.
	Pos.AddScaled(Vel, DeltaTime);
	P.AddScaled(F, DeltaTime);
	L.AddScaled(T, DeltaTime);

	Quaternion spinQuat(w, 0.0f);
	spinQuat *= Rot;
	float half = DeltaTime * 0.5f;
	spinQuat.Scale(half);

	float halfSq = DeltaTime * DeltaTime * 0.5f;
	Pos.AddScaled(F, halfSq * InvMass);

	Vector torque = T;
	torque *= InvI;
	Quaternion torqueQuat(torque, 0.0f);
	torqueQuat *= Rot;
	halfSq = halfSq * 0.5f;
	torqueQuat.Scale(halfSq);

	Rot.Add(torqueQuat);
	Rot.Add(spinQuat);
	Rot.Normalise();
	m_matrix = Rot;
	StoreCurrentInvI();
	UpdateVelAndw();
	return 1;
}

// The cAtomPhysics functions below are called on bodies of this class (cAtomPhysics is the view of a
// body that the object code and the constraint code use).

// FUNCTION: LEGORACERS2 0x4a6a60
void cAtomPhysics::TryToSleep()
{
	cMobilePhysics* self = (cMobilePhysics*) this;
	if (self->CanBePutToSleep()) {
		if (self->Vel.DotXYZ(self->Vel) <= cMobilePhysics::SleepingMinVelSq) { // PORT: grouped as the original
			float spin = self->w.DotXYZ(self->w); // PORT: grouped as the original
			if (spin < cMobilePhysics::SleepingMinwSq) {
				self->FoundContact = 1;
				return;
			}
			if (spin < cMobilePhysics::DampingMinwSq) {
				self->L *= 0.7f;
				self->w *= 0.5f;
				Vector zero = Vector(0.0f, 0.0f, 0.0f);
				self->T = zero;
			}
		}
	}
	self->FoundContact = 0;
}

// FUNCTION: LEGORACERS2 0x4a6bb0
void cAtomPhysics::LinkToParentPhysics(cAtomPhysics* p_other, int p_flag)
{
	cMobilePhysics* self = (cMobilePhysics*) this;
	if (p_flag == 0) {
		self->OffsetPos = *self->GetPosition();
		self->OffsetOri = *self->GetQuaternion();
		self->OldPhysicsGroup = self->PhysicsGroup;
		int id = p_other->GetPhysicsGroup();
		self->pParentPhys = p_other;
		self->PhysicsGroup = id;
		return;
	}
	self->pParentPhys = p_other;
}

// FUNCTION: LEGORACERS2 0x4a6c30
void cAtomPhysics::UnlinkFromParentPhysics(int p_flag)
{
	cMobilePhysics* self = (cMobilePhysics*) this;
	if (p_flag == 0) {
		self->Pos = *self->GetPosition();
		self->Rot = *self->GetQuaternion();
		self->m_matrix = self->Rot;
		Vector zero(0.0f, 0.0f, 0.0f);
		self->T = zero;
		self->F = zero;
		self->PhysicsGroup = self->OldPhysicsGroup;

		Vector velocity;
		self->GetOffsetFromParentVelWS(self->OffsetPos, velocity);
		float scale = self->Mass;
		self->P.SetScaled(velocity, scale);
		self->L = Vector(0.0f, 0.0f, 0.0f);
		self->StoreCurrentInvI();

		cMobilePhysics* source = (cMobilePhysics*) self->GetpParentPhysics();
		if (!source->IsMobile(0)) {
			self->w = Vector(0.0f, 0.0f, 0.0f);
		}
		else {
			self->w = source->w;
		}
		Matrix inverse;
		inverse.Invert(self->InvI);
		self->L = self->w;
		self->L *= inverse;
		self->UpdateVelAndw();
	}

	self->pParentPhys = 0;
}

// FUNCTION: LEGORACERS2 0x4a6e00
const Vector& cMobilePhysics::GetAttachedPos() const
{
	// Statics with a (trivial) destructor: guard bit + atexit stub (0x4a6eb0).
	Vector rel = OffsetPos;
	rel *= *pParentPhys->GetRotationMat();
	Vector* parentPos = pParentPhys->GetPosition();
	rel.x = rel.x + parentPos->x;
	rel.y = rel.y + parentPos->y;
	rel.z = rel.z + parentPos->z;
	static Vector ReturnPos; // original: name from the PS2 build (ReturnPos$, Rigid Physics.cpp)
	ReturnPos = rel;
	return ReturnPos;
}

// FUNCTION: LEGORACERS2 0x4a6ec0
void cAtomPhysics::GetRelativeAttachedPos(Vector& p_out)
{
	cMobilePhysics* self = (cMobilePhysics*) this;
	p_out = self->OffsetPos;
	p_out *= *self->pParentPhys->GetRotationMat();
}

// FUNCTION: LEGORACERS2 0x4a6f00
void cMobilePhysics::GetOffsetFromParentVelWS(Vector& p_rel, Vector& p_out)
{
	Vector r;
	if (!pParentPhys->IsMobile(0)) {
		r.x = 0.0f;
		r.y = 0.0f;
		r.z = 0.0f;
		p_out = r;
		return;
	}
	cMobilePhysics* parent = (cMobilePhysics*) pParentPhys;
	r = p_rel;
	r *= *parent->GetRotationMat();
	// p_out = parent velocity + parent angular velocity x r
	float x = r.z * parent->w.y - r.y * parent->w.z;
	float y = r.x * parent->w.z - r.z * parent->w.x;
	p_out.z = r.y * parent->w.x - r.x * parent->w.y;
	p_out.x = x;
	p_out.y = y;
	p_out.x = p_out.x + parent->Vel.x;
	p_out.y = p_out.y + parent->Vel.y;
	p_out.z = parent->Vel.z + p_out.z;
}

// FUNCTION: LEGORACERS2 0x4a6ff0
const Matrix& cMobilePhysics::GetAttachedMat() const
{
	static Matrix Temp; // original: PS2 name Temp; atexit stub 0x4a7030
	Temp.Matrix::operator=(GetAttachedQ());
	return Temp;
}

// FUNCTION: LEGORACERS2 0x4a7040
const Quaternion& cMobilePhysics::GetAttachedQ() const
{
	static Quaternion Temp; // original: PS2 name Temp; atexit stub 0x4a70b0
	Temp = *pParentPhys->GetQuaternion();
	Temp *= OffsetOri;
	return Temp;
}

// FUNCTION: LEGORACERS2 0x4a70c0
void cMobilePhysics::SetAttachedPos(const Vector& p_pos)
{
	Vector* pos = &OffsetPos;
	*pos = p_pos;
	*pos -= *pParentPhys->GetPosition();
	Matrix parentMatrix;
	parentMatrix = *pParentPhys->GetQuaternion();
	pos->TransposedMatMul(parentMatrix);
}

// FUNCTION: LEGORACERS2 0x4a7130
void cMobilePhysics::SetAttachedQ(const Quaternion& p_rot)
{
	OffsetOri = *pParentPhys->GetQuaternion();
	OffsetOri.SetConjugate(OffsetOri) *= p_rot;
}

// FUNCTION: LEGORACERS2 0x473140 FOLDED
int cMobilePhysics::AttachedUpdatePhysics()
{
	return 0;
}

// An attached body is moved by its parent: these do nothing (PS2 Rigid Physics.cpp names). Their
// `return 0` bodies fold with the shared 0x473140 in the original's link.
// FUNCTION: LEGORACERS2 0x473140 FOLDED
int cMobilePhysics::AttachedPreparePhysics()
{
	return 0;
}

// cWorldProperties and its factory (formerly worldproperties.cpp): the original keeps them at the end of this unit
// (0x4a7190..0x4a7200, .data 0x549bc0 after this unit's 0x549bb4; PS2 Rigid Physics).
// FUNCTION: LEGORACERS2 0x4a7190
cWorldProperties::cWorldProperties(sInitWorldProperties* p_desc) : cObject(tGeneral, p_desc, 0)
{
	cMobilePhysics::ChangeGravity(p_desc->m_Gravity);
}

// Factory registered under the class name; its vtable is at 0x53543c.
// VTABLE: LEGORACERS2 0x53543c
class cRegisterWorldProperties : public cObjectFactory {
public:
	cRegisterWorldProperties() : cObjectFactory("cWorldProperties") {}

	// FUNCTION: LEGORACERS2 0x4a7200
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cWorldProperties((sInitWorldProperties*) p_desc); }
};

// Built by compiler-generated static initialisers at 0x4a71d0 / 0x4a71e0.
// GLOBAL: LEGORACERS2 0x579148
cRegisterWorldProperties gRegisterWorldProperties;

// GLOBAL: LEGORACERS2 0x549bc0
cObjectFactory* g_unk0x549bc0 = &gRegisterWorldProperties;

// STAND-IN, size fitted: PS2 cAtomPhysics::eGetSurfaceIndex is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (64 bytes, 3 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
int cAtomPhysics::eGetSurfaceIndex()
{
	volatile int fill;

	rand(); rand(); rand();
	fill++; fill++; fill++; fill++;

	return 0;
}
