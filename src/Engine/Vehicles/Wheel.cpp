#include "Engine/Core/Speed Conversion.h"
#include "Engine/Vehicles/Wheel.h"

#include "Engine/Core/maths.h"
#include "Engine/Objects/Object Flags.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Game Code/AI/Berg AI.h"

#include <math.h>

// Unit 0x4cc800 - 0x4cd7a0. 0x4cc800 (jmp thunk) / 0x4cc810: the maths.h 2 pi initialiser (not
// annotated); 0x4cd720 (jmp thunk) / 0x4cd730 construct gRegisterWheel. 0x4cd780 / 0x4cd790 are
// the cMobilePhysics-slot thunks (sub ecx, 0x58; jmp) of UpdatePhysics / PreparePhysics.


// FUNCTION: LEGORACERS2 0x4cc820
cWheel::cWheel(sInitWheel* p_desc)
	: cGeneralMobileFadable(9, p_desc), m_SteerFactor(p_desc->m_ControlFactors.x), m_BrakeFactor(p_desc->m_ControlFactors.y),
	  m_DriveFactor(p_desc->m_ControlFactors.z), m_SuspensionAxis(p_desc->m_SuspensionAxis),
	  m_AxleAxis(p_desc->m_AxleAxis), m_Radius(p_desc->m_Radius),
	  m_SpringStiffness(-p_desc->m_SpringStiffness), m_Damping(-p_desc->m_Damping),
	  m_RestCompression(p_desc->m_RestCompression), m_Friction(p_desc->m_Friction),
	  m_InverseSpinInertia(p_desc->m_InverseSpinInertia), m_ContactHeightScale(p_desc->m_ContactHeightScale),
	  m_WheelBit(p_desc->m_WheelBit)
{
}

// FUNCTION: LEGORACERS2 0x4cc940
void cWheel::InitialiseObject()
{
	cGeneralMobile::InitialiseObject();
	GetControl().SetAIData(tAIDataIgnored);
	m_ContactNormal = Vector(0, 0, 0);
	m_ContactFrame = 0;
	m_ContactDepth = 0;
	m_RollAngle = 0;
	m_SpinSpeed = 0;
	m_pTouchedObject = 0;
	m_pLinkedParent = 0;
	m_pPartner = 0;
	m_StateFrames = 0;
	m_InContact = 0;
	m_SlipSpeed = 0;
	m_SmoothedCompression = m_RestCompression;
	m_MountPos = Vector(-99999.0f, -99999.0f, -99999.0f);
}

// FUNCTION: LEGORACERS2 0x4cca10
void cWheel::YouveBeenLinked()
{
	m_pLinkedParent = pParent;
	m_MountPos = OffsetPos;
}

// FUNCTION: LEGORACERS2 0x4cca40
void cWheel::YouveBeenUnlinked()
{
	m_pLinkedParent = 0;
}

// FUNCTION: LEGORACERS2 0x4cca50
cCar* cWheel::GetpCar()
{
	return (cCar*) pParent;
}

// FUNCTION: LEGORACERS2 0x4cca60
int cWheel::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	if (pParent) {
		p_contact->m_Flags = 0x20;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4cca80
void cWheel::StoreSpecialContact(cCollisionInfo* contact)
{
	if (pParent) {
		cAtomPhysics* shapeA = contact->m_Objects[0];
		cAtomPhysics* shapeB = contact->m_Objects[1];
		if (shapeA->IsMobile(0) && shapeB->IsMobile(0)) {
			return;
		}

		if (m_ContactFrame != cAtomPhysics::UniqueFrameID) {
			SetupContactPoints(contact);
			m_ContactNormal = contact->m_Normal;
			m_ContactDepth = contact->m_Depth;
			float y = m_ContactNormal.y;
			if (0.25f <= y) {
				m_ContactFrame = cAtomPhysics::UniqueFrameID;
			}
		}
	}
}

// FUNCTION: LEGORACERS2 0x4ccb10
int cWheel::PreparePhysics()
{
	if (pParent != m_pLinkedParent) {
		Vector saved = m_MountPos;
		if (pParent) {
			UnlinkFromParent(1);
		}
		LinkToParent(m_pLinkedParent, 1);
		m_MountPos = saved;
	}

	cCar* car = GetpCar();
	if (!pParent) {
		return StandardPreparePhysics();
	}

	if (m_ContactFrame != cAtomPhysics::UniqueFrameID) {
		if (!m_InContact) {
			m_StateFrames++;
			return 0;
		}
		m_InContact = 0;
		m_StateFrames = 0;
		if (car) {
			car->m_ContactWheelBits &= ~m_WheelBit;
		}
	}
	else {
		if (m_InContact) {
			m_StateFrames++;
		}
		else {
			m_InContact = 1;
			m_StateFrames = 0;
			if (car) {
				car->m_ContactWheelBits |= m_WheelBit;
			}
		}
		m_Ends[0].CacheWorldRelPos();
		m_Ends[1].CacheWorldRelPos();
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4ccc40
int cWheel::UpdatePhysics()
{
	if (!pParent) {
		return StandardUpdatePhysics();
	}

	cCar* car = GetpCar();
	if (car->m_KillMotionTime > 0.0f) {
		ZeroKineticEnergy();
	}

	if (!(car->m_ContactWheelBits & m_WheelBit)) {
		MoveTheWheel(m_RestCompression, 0);
		m_pTouchedObject = 0;
		m_SlipSpeed = 0;
		if (car->DetachWheels()) {
			UnlinkFromParent(0);
		}
		return 1;
	}

	cMobilePhysics* body = (cMobilePhysics*) pParent->pPhysicsObject;
	Vector axis = m_SuspensionAxis;
	axis *= *body->GetRotationMat();
	int other = 0;
	if (m_Ends[0].m_pBody == body) {
		other = 1;
	}
	m_pTouchedObject = m_Ends[other].m_pBody->pOwner;

	Vector groundPoint;
	m_Ends[other].GetWorldPos(groundPoint);

	Vector p = m_MountPos;
	p *= *body->GetRotationMat();
	p += *body->GetPosition();
	p -= groundPoint;

	float compression = p.Dot(axis);
	float limit = m_RestCompression + m_RestCompression;
	if (compression > limit) {
		compression = limit;
	}
	if (compression < 0.0f) {
		compression = 0.0f;
	}

	Vector groundVel;
	m_Ends[other].GetWorldVel(groundVel);
	Vector bodyVel;
	GetOffsetFromParentVelWS(m_MountPos, bodyVel);

	Vector relVel = bodyVel;
	relVel -= groundVel;
	// UNSURE-PAREN: one bracket is needed somewhere above the spin axis cross product; its place here is a choice.
	float force = ((compression - m_RestCompression) * m_SpringStiffness + relVel.Dot(axis) * m_Damping);
	if (force < 0.0f) {
		force = 0.0f;
	}
	else if (force > 20000.0f) {
		force = 20000.0f;
	}

	Vector n;
	n.SetScaled(axis, force);
	if (n.Dot(m_ContactNormal) <= 0.0f) {
		n = Vector(0, 0, 0);
		force = 0.0f;
		compression = m_RestCompression;
	}

	float friction = m_Friction;
	Quaternion q;
	GetWheelDirection(q, 0);
	q *= *body->GetQuaternion();
	Matrix m;
	m = q;

	Vector rel;
	GetWorldVelocityDiff(rel);
	rel *= -1.0f;

	Vector spinAxis;
	spinAxis.Cross(m_AxleAxis, m_SuspensionAxis);
	spinAxis *= m;
	m_RollingVelocity = spinAxis;
	m_RollingVelocity *= m_SpinSpeed * m_Radius;
	rel += m_RollingVelocity;

	float normalPart = -rel.Dot(m_ContactNormal);
	rel.AddScaled(m_ContactNormal, normalPart);

	float slip = rel.GetLength();
	m_SlipSpeed = slip;
	Vector sideForce;
	sideForce.Set(0.0f, 0.0f, 0.0f);
	float torque = 0.0f;
	if (slip > 0.0001f) {
		limit = friction * force;		// one variable with the travel limit
		if (slip < 0.25f) {
			limit = (slip * 4.0f) * limit;
		}
		sideForce.SetScaled(rel, limit / slip);
		torque = -(sideForce.Dot(spinAxis) * m_Radius);
	}

	Vector local = m_Ends[1 - other].m_Local;
	local.y = local.y * m_ContactHeightScale;
	m_Ends[1 - other].m_Local = local;
	cMaterialPoint* own = &m_Ends[1 - other];
	own->CacheWorldRelPos();

	other = m_StateFrames;		// one variable with the end index
	if (m_pPartner && m_pPartner->m_InContact) {
		other = (m_pPartner->m_StateFrames + other) >> 1;
	}
	limit = (float) other * (1.0f / 10.0f);		// and again // PORT: times the reciprocal, as VC6 compiled the division
	if (limit > 1.0f) {
		limit = 1.0f;
	}
	sideForce *= limit;

	if (m_InContact) {
		m_Force = n;
		m_Force += sideForce;
		ApplyForce(0);
	}

	MoveTheWheel(compression, torque);
	if (car && car->DetachWheels()) {
		UnlinkFromParent(0);
	}
	return 1;
}

// FUNCTION: LEGORACERS2 0x4cd2d0
void cWheel::GetWheelDirection(Quaternion& p_out, int p_relative)
{
	float angle = 0.0f;
	cCar* car = GetpCar();
	if (car) {
		angle = car->GetSteerAngle(m_SteerFactor);
	}

	if (p_relative) {
		if (m_WheelBit & (tWheelBitFront0 | tWheelBitRear0)) {
			angle = angle + g_pi;
		}
		angle = angle * 0.5f;
		Vector axis;
		axis.x = 0.0f;
		axis.y = F32(sinf(angle)); // PORT: rounded, as in the original
		axis.z = 0.0f;
		Quaternion q;
		q.V = axis;
		q.R = F32(cosf(angle)); // PORT: rounded, as in the original
		p_out = q;
		return;
	}

	angle = angle * 0.5f;
	float s = F32(sinf(angle)); // PORT: rounded, as in the original
	Matrix* m = car->GetRotationMat();
	Vector axis;
	axis.Set(m->m[0][1], m->m[1][1], m->m[2][1]);
	axis *= s;
	Quaternion q;
	q.V = axis;
	q.R = F32(cosf(angle)); // PORT: rounded, as in the original
	p_out = q;
}


// FUNCTION: LEGORACERS2 0x4cd3e0
void cWheel::MoveTheWheel(float p_compression, float p_torque)
{
	float base = 0.0f;
	float drive = 0.0f;
	cCar* car = GetpCar();
	if (car) {
		base = car->GetBrakeTorqueMagnitude(m_BrakeFactor);
	}

	float target = base + AbsBits(m_SpinSpeed) + 100.0f;
	float speed = m_SpinSpeed;
	if (speed < 0.0f) {
		target = -target;
	}
	float error = p_torque - target;

	if (car) {
		drive = -car->GetEngineTorque(m_DriveFactor, speed);
	}

	float slip = cMobilePhysics::DeltaTime * m_InverseSpinInertia * drive + m_SpinSpeed;
	m_SpinSpeed = slip;
	float next = cMobilePhysics::DeltaTime * m_InverseSpinInertia * error + slip;
	if (slip >= 0.001f && next < 0.001f) {
		next = -0.001f;
	}
	if (slip <= -0.001f && next > -0.001f) {
		next = 0.001f;
	}
	m_SpinSpeed = next;

	m_RollAngle = next * cMobilePhysics::DeltaTime + m_RollAngle;
	if (m_RollAngle > g_pi + g_pi) {
		m_RollAngle = m_RollAngle - (g_pi + g_pi);
	}
	if (m_RollAngle < 0.0f) {
		m_RollAngle = g_pi + g_pi + m_RollAngle;
	}

	float angle = m_RollAngle;
	if (m_WheelBit & (tWheelBitFront0 | tWheelBitRear0)) {
		angle = (g_pi + g_pi) - m_RollAngle;
	}

	m_SmoothedCompression = (p_compression - m_SmoothedCompression) * 0.125f + m_SmoothedCompression;
	float offset = -(m_SmoothedCompression - m_Radius);
	Vector v = m_SuspensionAxis;
	v *= offset;
	v += m_MountPos;
	OffsetPos = v;

	// Rolling rotation about the wheel's local x axis (the axle): (sin, 0, 0, cos).
	v.Set(F32(sinf(angle * 0.5f)), 0.0f, 0.0f); // PORT: rounded, as in the original
	Quaternion spinQuat;
	spinQuat.V = v;
	spinQuat.R = F32(cosf(angle * 0.5f)); // PORT: rounded, as in the original

	Quaternion q;
	GetWheelDirection(q, 1);
	q *= spinQuat;
	OffsetOri = q;
}

// FUNCTION: LEGORACERS2 0x4cd6a0
void cWheel::ZeroKineticEnergy()
{
	Vector zero;
	zero.x = 0;
	zero.y = 0;
	zero.z = 0;
	w = zero;
	Vel = zero;
	L = zero;
	P = zero;
	m_SpinSpeed = 0;
}

// GLOBAL: LEGORACERS2 0x67b690
cRegisterWheel gRegisterWheel = cRegisterWheel("cWheel");

// GLOBAL: LEGORACERS2 0x54aa94
cObjectFactory* pRegisterWheel = &gRegisterWheel;
