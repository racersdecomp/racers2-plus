#include "Engine/Core/Speed Conversion.h"
#include "Game Code/Game Objects/Game Statics.h"
#include "Game Code/Game Control/Race Start.h"
#include "Game Code/Game Objects/Walker Skeleton.h"
#include "Engine/Animation/Anim Master.h"

#include "Engine/Core/maths.h"

#include <math.h>

#include "Game Code/Game Control/Game Data.h" // gTheGameManager.m_tools.m_pScreenPrinter
#include "Game Code/Utilities/screenprint.h"
#include "Game Code/AI/Bonusgame AI.h"
#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Collision/scPartitionerStatic.h"
#include "Engine/Collision/Hull Model.h"
#include "Engine/Physics/Physical Surface Properties.h"
#include "Engine/Terrain/Terrain Generic.h"
#include "Engine/Terrain/Terrain.h"
#include "Engine/Sound/PC Sound Engine.h"
// (0x452360 / 0x452370).

static const float k_walkerUnusedOne = 1.0f; // UNSURE-NAME

static const float k_walkerUnusedThree = 3.0f; // UNSURE-NAME

static const float k_walkerUnusedZero = 0.0f; // UNSURE-NAME

static inline Vector Add(Vector p_a, const Vector& p_b)
{
	p_a.x = p_a.x + p_b.x;
	p_a.y = p_a.y + p_b.y;
	p_a.z = p_a.z + p_b.z;
	return p_a;
}

// Adds through the vector's address (the store through the pointer makes the caller reload its members).
static inline void AddTo(Vector* p_v, const Vector& p_o)
{
	*p_v = Add(*p_v, p_o);
}

static inline void Scale(Vector* p_dest, float p_s, const Vector& p_v)
{
	p_dest->x = p_s * p_v.x;
	p_dest->y = p_s * p_v.y;
	p_dest->z = p_s * p_v.z;
}

// FUNCTION: LEGORACERS2 0x452460
cWalkerSkeleton::cWalkerSkeleton(sInitSkeleton& p_desc)
	: cSkeleton(p_desc), m_AlignRotation(1), m_pRacer(0)
{
	m_Footsteps.m_On = 0;
	m_Footsteps.m_Next = 0;
	m_Footsteps.m_Wrapped = 0;
	m_Footsteps.m_numVoices = 0;
}

// FUNCTION: LEGORACERS2 0x4524c0
void cWalkerSkeleton::InitialiseWalkingValues(cLegoRacer* p_owner, int p_a)
{
	// Statement order is load-bearing: the int zero store first gives the original's zero
	// register, and m_targetUpDir is a copy of m_upDir (five vectors, four temporaries).
	m_ContactFlags = 0;
	m_SurfaceNormal = Vector(0.0f, 1.0f, 0.0f);
	m_UpDir = Vector(0.0f, 1.0f, 0.0f);
	m_NoDriveTimer = 0;
	m_BlendTime = 0.0f;
	m_ForwardDir = Vector(0.0f, 0.0f, 0.0f);
	m_Traction = 1.0f;
	m_TargetUpDir = m_UpDir;
	m_pRacer = p_owner;
	m_AlignToGround = p_a;
	m_LastGroundContact = Vector(0.0f, 0.0f, 0.0f);
	m_ContactTimer = 0;
}

// Per-frame update. Rotates the racer's requested movement (m_velocity at 0x1f8) into the body's
// frame, turns it into a force that cancels the part of the velocity change along m_surfaceNormal
// and applies it to the skeleton (not while m_noDriveTimer runs or when the "may drive" bit is
// clear), then turns m_forwardDir towards m_upDir and the body's rotation to match.
// UNSURE-NAME file-local helper: writing the scale out at the site does not reproduce the original.
static inline void ScaleNeg(Vector& p_v, float p_len) // HELPER-FIT
{
	p_v *= -1.0f / p_len;
}

// FUNCTION: LEGORACERS2 0x4525b0
void cWalkerSkeleton::MoveWalkerSkeleton(float p_time, int p_a)
{
	Vector v = m_Velocity;
	Matrix mat;
	mat = *GetQuaternion();
	v *= mat;
	m_ContactFlags &= 0xfffffff7;
	const Vector& self = v; // UNSURE-REF: reference local reproduces the original x87 term order (100); author intent unverified
	if (v.Dot(self) < 0.001f) {
		m_ContactFlags |= 8;
	}

	v *= p_time;
	v *= m_Traction;
	Vector d = v;
	d -= Vel;
	float dot = d.Dot(m_SurfaceNormal);
	Vector e = d;
	if (dot != 0.0f && e.GetLength() != 0.0f) {
		e.Normalise();
		e *= dot;
		d -= e;
	}

	Vector w = d;
	w *= 1.0f / cMobilePhysics::DeltaTime;
	w *= Mass * 0.4f;
	if (p_a == 0) {
		m_NoDriveTimer = 0;
	}

	if (m_NoDriveTimer > 0.0f || !(m_ContactFlags & 4)) {
		w = Vector(0.0f, 0.0f, 0.0f);
	}

	SetExternalForce(w);
	m_ContactFlags |= 0x10;
	{
	Vector a = m_ForwardDir;
	Vector b = m_UpDir;
	Vector c;
	c.Cross(b, a);
	float len = c.GetLength();
	if (len != 0.0f) {
		ScaleNeg(c, len);
		Vector n;
		n.Cross(b, c);
		float nlen = n.GetLengthSquared(); // one level, so Dot inlines here (the GetLength sites above call it)
		nlen = sqrtf(nlen);
		if (nlen != 0.0f) {
			n /= nlen;
			m_ForwardDir = n;
		}
	}
	}

	if (m_AlignRotation != 0) {
		Vector zero;
		zero.x = 0.0f;
		zero.y = 0.0f;
		zero.z = 0.0f;
		Quaternion q;
		q.CreateLineOfSightOri(m_ForwardDir, zero, m_UpDir, 0);
		SetOrientation(q);
	}

	m_NoDriveTimer -= cMobilePhysics::DeltaTime;
	if (m_NoDriveTimer < 0.0f) {
		m_NoDriveTimer = 0;
	}
}

// FUNCTION: LEGORACERS2 0x452a40
void cWalkerSkeleton::SetForwardDirFromQuat(const Quaternion& p_rot)
{
	Matrix matrix;
	matrix = p_rot;
	float x = matrix.m[0][2];
	m_ForwardDir.x = x;
	float y = matrix.m[1][2];
	m_ForwardDir.y = y;
	float z = matrix.m[2][2];
	m_ForwardDir.z = z;
}

// FUNCTION: LEGORACERS2 0x452a80
void cWalkerSkeleton::SteerWalkerSkeletonByAngle(float p_time)
{
	// the angle in degrees to radians, per frame and halved: pi / 180 * angle * dt * 0.5
	p_time = (((g_pi * 0.0055555557f) * p_time) * cMobilePhysics::DeltaTime) * 0.5f;
	// the angle is reused for its sine; that pins the cosine before it
	float c = cosf(p_time);
	ExtFloat sine = sinf(p_time);
	Vector v = m_UpDir;
	// PORT: by the unrounded sine, as in the original
	v.x = v.x * sine;
	v.y = v.y * sine;
	v.z = v.z * sine;
	Quaternion q;
	q.V = v;
	q.R = c;
	Matrix m;
	m = q;
	m_ForwardDir *= m;
}


// FUNCTION: LEGORACERS2 0x452b30
int cWalkerSkeleton::PreventCollisionImpulse(cCollisionInfo* p_contact)
{
	cAtomPhysics* side = p_contact->m_Objects[0];
	// Compare the contact shape with this object's own physics shape (not with the shape's owner).
	if (side == cObject::pPhysicsObject) {
		side = p_contact->m_Objects[1];
	}
	cObject* other = side->pOwner;
	m_ContactObject = (intptr_t) other; // PORT
	m_ContactFlags |= 1;
	m_SurfaceNormal = Vector(0.0f, 1.0f, 0.0f);
	if (m_pRacer) {
		sPhysicalSurfaceProps* record = &m_pRacer->m_Surface;
		gTheGameManager.Tools.pScreenPrinter->PrintSpec(0, "");
		if (other == gpRaceData->m_pBaseTerrain) {
			Vector pos = *GetPosition();
			Vector out;
			Vector scratch;
			gpRaceData->m_pBaseTerrain->GetSupportPoint(pos, scratch, out);
			m_SurfaceNormal = out;
			m_ContactFlags |= 2;
			if (m_AlignToGround) {
				m_UpDir = m_SurfaceNormal;
			}
			else {
				m_UpDir = Vector(0.0f, 1.0f, 0.0f);
			}
			// the body position, not m_lastGroundContact (it is set further down)
			gpRaceData->m_pBaseTerrain->GetSurfacePropsAtPos(*record, Pos, 2.0f);
		}
		else if (other->pPhysicsObject) {
			sPhysicalSurfaceProps* rec = other->pPhysicsObject->GetSurfaceProps();
			if (rec && rec->m_Type == 100) {
				m_UpDir = p_contact->m_Normal;
				m_SurfaceNormal = p_contact->m_Normal;
				m_ContactFlags |= 2;
				if (m_pRacer) {
					*record = *rec;
				}
			}
		}
	}
	m_LastGroundContact = *GetPosition();
	Vector up;
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;
	if (m_pRacer && (m_pRacer->m_RacerFlags & 4)) {
		up = m_SurfaceNormal;
	}
	float upDot = up.Dot(m_SurfaceNormal);
	if (upDot < 0.2f) {
		// A steep contact starts the 0.5 s no-drive timer; without it a minifig keeps driving
		// after landing on a steep surface.
		m_NoDriveTimer = 0.5f;
		if (upDot < 0.0f) {
			upDot = 0.0f;
		}
	}
	m_Traction = upDot;
	return 0;
}

// FUNCTION: LEGORACERS2 0x452dd0
int cWalkerSkeleton::PreparePhysics()
{
	T = Vector(0.0f, 0.0f, 0.0f);
	w = Vector(0.0f, 0.0f, 0.0f);
	L = Vector(0.0f, 0.0f, 0.0f);
	if (m_ContactFlags & 2) {
		m_SkeletonDisplayOff |= 0x40000;
		return 0;
	}
	cLegoRacer* owner = m_pRacer;
	if (owner == 0 || !(owner->m_RacerFlags & 4)) {
		StandardPreparePhysics();
		return 0;
	}
	F = Vector(0.0f, 0.0f, 0.0f);
	float mass = owner->m_MagnaTrack.m_Fade;
	Scale(&T, cMobilePhysics::PhysicsDampingConst, L);
	Scale(&F, cMobilePhysics::PhysicsDampingConst, P);
	float gravity = cMobilePhysics::AccelDueToGravity * Mass;
	Vector force = m_UpDir;
	force *= gravity * mass;
	F += force;
	F.y = (1.0f - mass) * gravity + F.y;
	return 0;
}

// FUNCTION: LEGORACERS2 0x452fc0
int cWalkerSkeleton::UpdatePhysics()
{
	if (m_SkeletonDisplayOff & 0x40000) {
		m_SkeletonDisplayOff &= ~0x40000;
		F.Set(0.0f, 0.0f, 0.0f);
	}
	if (m_SkeletonDisplayOff & 0x20000) {
		AddTo(&F, m_ExternalForce);
		m_SkeletonDisplayOff &= ~0x20000;
	}
	if ((m_ContactFlags & 8) && Vel.DotXYZ(Vel) < 0.1f) { // PORT: grouped as the original
		Vel = Vector(0.0f, 0.0f, 0.0f);
		Vector& momentum = P; // UNSURE-REF: reference local reproduces original order; author intent unverified
		momentum = Vector(0.0f, 0.0f, 0.0f);
	}
	m_ContactFlags &= ~4;
	if (m_ContactTimer != 0) {
		m_ContactTimer--;
	}
	if (m_ContactFlags & 3) {
		m_ContactTimer = 5;
		m_ContactFlags |= 4;
	}
	m_ContactFlags &= ~3;
	if (m_ContactObject != 0) {
		m_BlendTime = 0.0f;
		m_ContactObject = 0;
		m_TargetUpDir = m_UpDir;
		return StandardUpdatePhysics();
	}
	m_BlendTime = cMobilePhysics::DeltaTime + m_BlendTime;
	float blend = m_BlendTime;
	if (blend > 1.0f) {
		blend = 1.0f;
	}
	m_UpDir.LinearInterpolation(Vector(0.0f, 1.0f, 0.0f), m_TargetUpDir, blend);
	m_ContactObject = 0;
	return StandardUpdatePhysics();
}

// FUNCTION: LEGORACERS2 0x453210
void cWalkerSkeleton::ProcessFootsteps(int p_index)
{
	if (m_Footsteps.m_On != 0) {
		cAnimPlayer* track = m_pAnimMaster->m_Tracks[p_index];
		float time = track->m_Pose.m_Frame;
		float rate;
		if (track->m_pEntry) {
			rate = track->m_pEntry->m_FrameRate;
		}
		else {
			rate = 30.0f;
		}
		float frameTime = (30.0f / rate) * time;
		if (m_Footsteps.m_Wrapped != 0 && frameTime < m_Footsteps.m_LastFrame) {
			m_Footsteps.m_Wrapped = 0;
		}
		sSkelStep* entry = &m_Footsteps.m_Steps[m_Footsteps.m_Next];
		FloatToInt(frameTime);
		if (!(frameTime < entry->m_Frame) && m_Footsteps.m_Wrapped == 0) {
			GetPosition();
			m_Footsteps.m_Next++;
			if (m_Footsteps.m_Next >= m_Footsteps.m_numSteps) {
				m_Footsteps.m_Next = 0;
				m_Footsteps.m_Wrapped = 1;
				m_Footsteps.m_LastFrame = frameTime;
			}
			if (m_ContactTimer != 0) {
				int voice = entry->m_VoiceIndex;
				if (voice >= 0) {
					m_Footsteps.m_Voices[voice]->StartSound();
				}
			}
		}
	}
}

void ForceGameObjectLinking(); // for the stand-ins

// STAND-IN, size fitted: PS2 cWalkerSkeleton::SteerWalkerSkeleton is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 0 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cWalkerSkeleton::SteerWalkerSkeleton(Quaternion&)
{
	volatile int fill;

	fill++; fill++;
}
