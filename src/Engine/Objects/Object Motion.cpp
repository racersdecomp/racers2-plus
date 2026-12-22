// Part of the compilation unit 0x4e6690 - 0x4e705f: the maths.h 2 pi initialiser (0x4e6690 /
// 0x4e66a0, compiler-generated), the global constraint list ContactController (vtable 0x536c50, 0x665c
// bytes, 0x80 0xcc-byte entries; its dynamic initialiser 0x4e66b0 / 0x4e66c0, size function
// 0x4e6730, scalar deleting destructor 0x4e6740 and atexit destructor 0x4e6780 / 0x4e6790), the
// per-frame movement update 0x4e67c0 and the contact resolution 0x4e6ad0.
#include "Engine/Core/Speed Conversion.h"
#include "Engine/Objects/Object Motion.h"
#include "Engine/Core/Math Macros.h"

#include "Engine/Core/maths.h"

#include "Game Code/Game Objects/Lego Racer.h"
#include "Engine/Physics/Collision Physics.h"
#include "Engine/Physics/Force Objects.h"
#include "Engine/Objects/GenMobile.h"
#include "Engine/Physics/Rigid Physics.h"
#include "Engine/Objects/Object Flags.h"


// GLOBAL: LEGORACERS2 0x67dd40
cContactForceController ContactController;

// FUNCTION: LEGORACERS2 0x4e67c0
void cObjectList::MoveAllObjects(float p_time)
{
	if (m_MotionFrozen) {
		return;
	}

	gTheReplayChecker.DoMobileReplayCheck(GetLoopTimeController()->m_Ticks, 10);
	cAtomPhysics::UniqueFrameID++;
	// The step goes through a local: the original loads and stores it on the x87 stack.
	float step = p_time;
	cMobilePhysics::DeltaTime = step;
	PassPositionInfoToCollisionSystem();
	{
		// Its own block: the original keeps `contacts` in the dead parameter's stack slot.
		cCollisionInfo* contacts;
		int count = RespondToCollisions(contacts);
		ContactController.ClearAll();
		ContactController.AddContacts(contacts, count);
	}

	int i;
	for (i = 0; i < NumPhysicalObjects; i++) {
		cObject* object = ppMainpPhysicalList[i];
		if (!FUN_inline_ObjectFrozen(&object->GetControl())) {
			cMobilePhysics* body = (cMobilePhysics*) object->pPhysicsObject;
			if (body && body->IsMobile(0)) {
				if (body->DelayedSleep) {
					cObjectControl* flags = &body->pOwner->GetControl();
					flags->SetPhysicsSleep(1);
					body->DelayedSleep = 0;
				}
				if (FUN_inline_ObjectFrozen(&object->GetControl())) {
					continue;
				}
				if (body->DelayedWakeup) {
					cObjectControl* flags = &body->pOwner->GetControl();
					flags->SetPhysicsSleep(0);
					body->DelayedWakeup = 0;
				}
			}
			object->PreparePhysics();
		}
	}

	for (i = NumPhysicalObjects - 1; i >= 0; i--) {
		cObject* object = ppMainpPhysicalList[i];
		if (object->GetSpecialType() == 1) {
			break;
		}
		if (!FUN_inline_ObjectFrozen(&object->GetControl())) {
			object->UpdatePhysics();
		}
	}

	int saved = i;
	int pass = 4;
	do {
		for (i = saved; i >= 0; i--) {
			cObject* object = ppMainpPhysicalList[i];
			if (object->GetSpecialType() != 1) {
				break;
			}
			if (!FUN_inline_ObjectFrozen(&object->GetControl())) {
				object->UpdatePhysics();
			}
		}
		pass--;
	} while (pass);

	for (; i >= 0; i--) {
		cObject* object = ppMainpPhysicalList[i];
		if (!FUN_inline_ObjectFrozen(&object->GetControl())) {
			object->UpdatePhysics();
		}
	}

	gTheReplayChecker.DoMobileReplayCheck(GetLoopTimeController()->m_Ticks, 0x14);
}

// Fills a body record for the impulse solver.
// FUNCTION: LEGORACERS2 0x4e6a00
void cObjectList::StoreOldPQ()
{
	unsigned int count = NumPhysicalObjects;
	cObject** list = ppMainpPhysicalList;

	for (unsigned int i = 0; i < count; i++, list++) {
		if ((*list)->pPhysicsObject) {
			(*list)->pPhysicsObject->StoreOldPQ();
		}
	}
}

// FUNCTION: LEGORACERS2 0x4e6a30
void cObject::UpdateCollObjectPosition()
{
	cAtomPhysics* body = pPhysicsObject;
	int handle;

	if (body->PathedMobile) {
		handle = tPhysicsGroupPathed;
	}
	else if (body->IsMobile(0) && FUN_inline_ObjectFrozen(&body->pOwner->GetControl())) {
		handle = tPhysicsGroupFrozen;
	}
	else {
		handle = body->GetPhysicsGroup();
	}

	body->pCollObject->Update(*body->GetPosition(), *body->GetRotationMat(), handle);
}

// FUNCTION: LEGORACERS2 0x4e6aa0
void cObjectList::PassPositionInfoToCollisionSystem()
{
	cObject** end = ppMainpCollidableList + NumCollidableObjects;

	for (cObject** it = ppMainpCollidableList; it != end; it++) {
		(*it)->UpdateCollObjectPosition();
	}
}

inline void SetBodyRecord(cPhysicsCollInfo* p_r, Vector* p_lin, Vector* p_ang, float p_invMass, Matrix* p_inertia, float p_coR)
{
	p_r->m_pLinearMomentum = p_lin;
	p_r->m_pAngularMomentum = p_ang;
	p_r->m_invMass = p_invMass;
	p_r->m_pInvInertia = p_inertia;
	p_r->m_CoR = p_coR;
}


// The body's veto on the collision (UNSURE-NAME). The if/return body is what the original's temp numbering shows.
inline int PreventsImpulse(cMobilePhysics* p_body, cCollisionInfo* p_contact)
{
	if (p_body->PreventCollisionImpulse(p_contact)) {
		return 1;
	}
	return 0;
}

// FUNCTION: LEGORACERS2 0x4e6ad0
int cObjectList::RespondToCollisions(cCollisionInfo*& p_out)
{
	if (!pCollisionSystem) {
		return 0;
	}

	int count = pCollisionSystem->FindCollision(p_out);
	cCollisionInfo* contacts = p_out;
	int i;
	if (count > 0) {
		for (i = count; i != 0; i--, contacts++) {
			cMobilePhysics* a = (cMobilePhysics*) contacts->m_Objects[0];
			cMobilePhysics* b = (cMobilePhysics*) contacts->m_Objects[1];
			if (!a->IsMobile(1)) {
				contacts->SwapObjects(0, a, b);
				b = a;
				a = (cMobilePhysics*) contacts->m_Objects[0];
			}
			contacts->m_PointB = *a->GetPosition();
			// Three separate stages as in the original (the plain statements were forwarded into one
			// regrouped sum: race culprit, 1-ulp player rotation at race frame 30)
			contacts->m_PointB -= *b->GetPosition();
			contacts->m_PointB += contacts->m_PointA;
			contacts->m_PointB.AddScaled(contacts->m_Normal, contacts->m_Depth);
		}
	}

	unsigned int pass;
	for (pass = 0; pass < 2; pass++) {
		int changed = 0;
		contacts = p_out;
		if (count <= 0) {
			break;
		}

		for (i = count; i != 0; i--, contacts++) {
			cMobilePhysics* a = (cMobilePhysics*) contacts->m_Objects[0];
			cMobilePhysics* b = (cMobilePhysics*) contacts->m_Objects[1];

			// velocity of the contact point on a, minus that on b
			contacts->m_RelVel.Cross(a->w, contacts->m_PointA);
			contacts->m_RelVel += a->GetVel();
			if (b->IsMobile(0)) {
				Vector vb;
				vb.Cross(b->w, contacts->m_PointB);
				vb += b->GetVel();
				contacts->m_RelVel -= vb;
			}

			float approach = contacts->m_RelVel.DotXYZ(contacts->m_Normal); // PORT: grouped as the original
			if (approach <= cPassiveForceObject::m_MaxContactNormalSpeed * -0.5f) {
				contacts->m_Flags = 1;
				a->FoundContact = 0;
				b->FoundContact = 0;
			}
			else if (approach >= cPassiveForceObject::m_MaxContactNormalSpeed) {
				contacts->m_Flags = 0x10;
			}
			else {
				contacts->m_Flags = 2;
			}

			int veto = 0;
			if (PreventsImpulse(a, contacts)) {
				veto = 1;
			}
			if (PreventsImpulse(b, contacts)) {
				veto = 1;
			}
			if (veto) {
				contacts->m_Flags &= 0x40;
			}
			else {
				a->CollisionEffectCallBack(contacts);
				b->CollisionEffectCallBack(contacts);
				if (contacts->m_Flags == 1) {
					cPhysicsCollInfo bodyA;
					cPhysicsCollInfo bodyB;
					cPhysicsCollInfo bodyC;
					changed = 1;
					SetBodyRecord(&bodyA, &a->P, &a->L, a->InvMass, &a->InvI, a->CoR);
					if (b->IsMobile(0)) {
						if (b->IsMobile(1)) {
							cCollisionPhysics::MoveEmbeddedMobiles(a, b, *contacts);
							SetBodyRecord(&bodyB, &b->P, &b->L, b->InvMass, &b->InvI, b->CoR);
							cCollisionPhysics::ObjectCollisionImpulse(bodyA, bodyB, *contacts);
							a->CollisionCallBack(contacts, bodyA);
							b->CollisionCallBack(contacts, bodyB);
							b->P += bodyB.m_LinearImpulse;
							b->L += bodyB.m_AngularImpulse;
							b->UpdateVelAndw();
						}
						else {
							cCollisionPhysics::MoveEmbeddedObject(a, *contacts);
							SetBodyRecord(&bodyC, &b->P, &b->L, b->InvMass, &b->InvI, b->CoR);
							cCollisionPhysics::ObjectCollisionImpulse(bodyA, bodyC, *contacts);
							a->CollisionCallBack(contacts, bodyA);
							b->CollisionCallBack(contacts, bodyC);
						}
					}
					else {
						cCollisionPhysics::MoveEmbeddedObject(a, *contacts);
						float coR = b->CoR;
						bodyA.m_CoR *= coR;
						cCollisionPhysics::TrackCollisionImpulse(bodyA, *contacts);
						a->CollisionCallBack(contacts, bodyA);
					}

					a->P += bodyA.m_LinearImpulse;
					a->L += bodyA.m_AngularImpulse;
					a->UpdateVelAndw();

					a->pOwner->GetControl().SetPhysicsSleep(0);
					b->pOwner->GetControl().SetPhysicsSleep(0);
				}
			}
		}

		if (!changed) {
			break;
		}
	}

	return count;
}

// STAND-IN, size fitted: PS2 cObjectList::CalcCollisionVel is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (32 bytes, 5 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cObjectList::CalcCollisionVel(cCollisionInfo* p_info)
{
	rand(); rand(); rand(); rand(); rand();
}

// STAND-IN, size fitted: PS2 cObjectList::GetTotalVel is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (16 bytes, 2 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cObjectList::GetTotalVel(cAtomPhysics* p_physics, const Vector& p_pos, Vector& p_out)
{
	rand(); rand();
}

// STAND-IN, size fitted: PS2 cObjectList::CalcCollisionPointsOnOtherObjects is dead-stripped there and uncalled here, so /OPT:REF discards it.
// Its section (128 bytes, 6 relocations) and its place decide which copy of a folded function survives; both are fitted,
// not evidence (layout rules section 12). Only the name and parameters are PS2's.
void cObjectList::CalcCollisionPointsOnOtherObjects(cCollisionInfo* p_info, int p_count)
{
	volatile int fill;

	rand(); rand(); rand(); rand(); rand(); rand();
	fill++; fill++; fill++; fill++; fill++; fill++;
	fill++; fill++; fill++;
}
