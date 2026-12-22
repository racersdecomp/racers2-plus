#include "Engine/Core/Speed Conversion.h"
#include "Engine/Sound/PC Sound Engine.h"
#include "Engine/Objects/Object Control.h"

#include "Game Code/Load World.h"
#include "Engine/Core/maths.h"
#include "Engine/Physics/Rigid Physics.h"

// 0x4f1180 jmp thunk and 0x4f1190 initialiser for TWOPI (0x6e4804): see maths.h

// FUNCTION: LEGORACERS2 0x4f11a0
cObject* cSoundInterface::ObjectGetFromName(String24 p_name)
{
	return cObject::GetcObject(p_name, 1, 0);
}

// FUNCTION: LEGORACERS2 0x4f11c0
int cSoundInterface::ObjectHasPhysics(cObject* p_object)
{
	if (!p_object) {
		return 0;
	}

	return p_object->pPhysicsObject != 0;
}

// FUNCTION: LEGORACERS2 0x4f11e0
void cSoundInterface::ObjectGetPositionVector(cObject* p_object, Vector* p_out)
{
	if (ObjectHasPhysics(p_object)) {
		Vector pos = *p_object->pPhysicsObject->GetPosition();
		p_out->x = pos.x;
		p_out->y = pos.y;
		p_out->z = pos.z;
	}
	else {
		p_out->x = 0;
		p_out->y = 0;
		p_out->z = 0;
	}
}

// FUNCTION: LEGORACERS2 0x4f1240
void cSoundInterface::ObjectGetVelocityVector(cObject* p_object, Vector* p_out)
{
	if (p_object) {
		*p_out = ((cMobilePhysics*) p_object->pPhysicsObject)->GetVel();
	}
}

// FUNCTION: LEGORACERS2 0x4f1270
void cSoundInterface::ObjectGetOrientMat(cObject* p_object, Vector* p_x, Vector* p_y, Vector* p_z)
{
	if (p_object) {
		Matrix m = *p_object->pPhysicsObject->GetRotationMat();
		p_x->x = m.Get(0);
		p_x->y = m.Get(3);
		p_x->z = m.Get(6);
		p_y->x = m.Get(1);
		p_y->y = m.Get(4);
		p_y->z = m.Get(7);
		p_z->x = m.Get(2);
		p_z->y = m.Get(5);
		p_z->z = m.Get(8);
	}
}

// FUNCTION: LEGORACERS2 0x4f12e0
float cSoundInterface::GetSecondsPerFrame()
{
	return 1.0f / cApplication::GetApp()->GetPhysicsFPS();
}
