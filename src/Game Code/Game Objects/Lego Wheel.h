#ifndef LEGOWHEEL_H
#define LEGOWHEEL_H

#include "Engine/Vehicles/Wheel.h"

// Unit 0x44b260 - 0x44ca50: cLegoWheel, the wheel object of a cLegoCar (four per car, 0x2c8 bytes each).
// It is a cWheel (Wheel.h; constructor 0x4cc820) that overrides the update and the contact handling:
// the update (0x44b3d0) is the cWheel one plus the road-surface lookup and the skid / dust effects.
// The parent object (m_parent) is the cLegoCar. Vtables 0x531a88 (cObject), 0x531a38
// (cMobilePhysics) and 0x531a34 (the 0x18c constraint part, slot 0 = the shared destructor thunk
// 0x44ca40).

class cLegoCar;
class cBGRA;
class cLegoRacer;

// The skid-mark / dust trail state of one wheel (0x18 bytes, at +0x2b0): two handles into the effects
// manager's trail lists (-1 = none) and the tuning values.
// SIZE 0x18
struct cLegoTyreMarks {
	cLegoTyreMarks(float p_skidmarkLife, float p_iceCracksLife, float p_minSpeed, float p_maxSpeed); // 0x44c2d0
	float CalculateIntensity(float p_speed);                        // speed -> 0..1 fade
	void AddSkidding(const Vector& p_pos, const Vector& p_dir, const cBGRA& p_colour, float p_speed); // skid mark (PS2 signature)
	void StopSkidding();                                       // end the skid mark
	void StopIceCracks();                                       // end the dust trail
	void AddIceCracks(const Vector& p_pos, const Vector& p_dir); // dust trail (PS2 signature)

	int m_SkidmarkHandle;  // 0x00 skid mark trail handle, -1 = none UNSURE-NAME
	int m_IceCracksHandle; // 0x04 ice-crack / dust trail handle, -1 = none UNSURE-NAME
	float m_IceCracksLife; // 0x08 base lifetime of the ice-crack particle UNSURE-NAME
	float m_SkidmarkLife;  // 0x0c lifetime passed to StartSkidmark UNSURE-NAME
	float m_minSpeed;      // 0x10 speed at which the effect fades in UNSURE-NAME
	float m_maxSpeed;      // 0x14 speed at which the effect is full UNSURE-NAME
};

// The spark spawner (cLegoCollisionEffects, Minifigs.h): arguments are the point, the strength and an
// 8-byte colour (the four colour bytes and the surface's effect scale).

// SIZE 0x2c8
// VTABLE: LEGORACERS2 0x531a88 cObject
// VTABLE: LEGORACERS2 0x531a38 cMobilePhysics
// VTABLE: LEGORACERS2 0x531a34
class cLegoWheel : public cWheel {
public:
	cLegoWheel(sInitWheel* p_desc); // 0x44b2f0, out of line (PS2 sInitWheel*, HIGH)

	virtual void StoreSubFrameState(const Vector& p_pos, const Quaternion& p_rot);  // slot 1: 0x44bde0
	virtual void InitialiseObject();                      // slot 4: 0x44bdc0
	virtual int UpdatePhysics();                         // slot 8: 0x44b3d0 (+ thunk 0x44ca10 for cMobilePhysics slot 0x2c)
	virtual int PreparePhysics();                         // slot 9: 0x44c050 (+ thunk 0x44ca20 for slot 0x30)
	virtual void ProcessMessage(String24& p_name, void* p_data); // slot 15: 0x44c100
	// FUNCTION: LEGORACERS2 0x44b350
	virtual int GetObjectSize() { return sizeof(*this); } // slot 20
	virtual void CollisionEffectCallBack(cCollisionInfo* p_contact_arg);       // cMobilePhysics slot 0x10: 0x44c630 (dust when a wheel hits)
	virtual int PreventCollisionImpulse(cCollisionInfo* p_contact);      // cMobilePhysics slot 0x34: 0x44c040
	virtual void StoreSpecialContact(cCollisionInfo* p_contact);           // VTable0x38: cMobilePhysics slot 0x38: 0x44bf50

	void MoveTheWheel(float p_compression, float p_torque); // rolling / suspension position

	// Parts of the update, inline members defined in Lego Wheel.cpp. UNSURE-FORM: the original had inline calls here, but
	// how the update was divided is not known.
	inline void ScaleContact(cMaterialPoint* own);
	inline void ReadObjectSurface(cLegoCar* car, sPhysicalSurfaceProps* surface);
	inline void HangFree();
	inline float SpringForce(float p_compression, float p_speed);
	inline void ApplyWheelForce(cLegoCar* car, const Vector& force, const Vector& side);
	inline void SkidMarks(cLegoCar* car, Vector& groundPoint);
	inline void IceCracks(cLegoCar* car, Vector& groundPoint, int rear);
	inline void FlameTrails(cLegoCar* car, cLegoRacer* params, Vector& groundPoint, int rear);

	Vector m_LayoutOffsetAdd;      // 0x294 wheel layout offset added in StoreSubFrameState. UNSURE-NAME
	Vector m_LayoutOffsetSub;      // 0x2a0 wheel layout offset subtracted in StoreSubFrameState. UNSURE-NAME
	int m_SpecialSurfaceFrames; // 0x2ac frames left of the "special surface" state UNSURE-NAME
	cLegoTyreMarks m_TyreMarks; // 0x2b0 UNSURE-NAME
};

#endif // LEGOWHEEL_H
