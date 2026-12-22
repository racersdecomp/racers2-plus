#ifndef LEGO_NORMAL_RACER_H
#define LEGO_NORMAL_RACER_H

#include "Engine/Render/Lighting.h"
#include "Game Code/Game Objects/Lego Racer.h"

class cObject;
class cLegoCar;
class cLegoMiniFig;

// Unit 0x447190 - 0x4483b0: cLegoNormalRacer, the AI-controlled racer that owns a mini-figure and a
// car (it registers as "cCarAIObject", or "cBonusAIObject" in a bonus game).
// UNSURE-NAME: the class names in this unit are behaviour guesses.

#ifndef FUN_INLINE_QUAT4
#define FUN_INLINE_QUAT4 // also in Actor Factory.h / Lego Normal Racer.h
#endif

// Base: cLegoRacer (Lego Racer.h), 0x1f4 bytes.

// The weapons manager (cWeaponsManager, Weapons Manager.h) sits behind 0x5544a4.

// SIZE 0x208
// VTABLE: LEGORACERS2 0x53180c
class cLegoNormalRacer : public cLegoRacer {
public:
	static const float m_MaxWheelieAngle; // PS2 cLegoNormalRacer::m_MaxWheelieAngle (0x531800)
	static const float m_MaxWheelieTime; // PS2 cLegoNormalRacer::m_MaxWheelieTime (0x531804)
	static const float m_WheelieUpTime; // PS2 cLegoNormalRacer::m_WheelieUpTime (0x531808)
	static float m_WheelieInvUpTime; // PS2 cLegoNormalRacer::m_WheelieInvUpTime (0x56eb50)
	cLegoNormalRacer(sInitLegoRacer* p_desc);

	virtual void InitialiseObject();
	// FUNCTION: LEGORACERS2 0x4472f0 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); }
	virtual void ShutDownObject();
	virtual int UpdateObject(float p_time); // VTable0x18
	virtual void SetPosition(const Vector& p_pos, int p_copy); // move the car and the mini-figure
	virtual void SetOrientation(const Quaternion& p_rot, int p_copy);
	virtual void RepairRacer();
	virtual void HitThePits(float p_amount);
	virtual void TurboBoost(float p_boost);
	virtual void SetDefaultMode();
	virtual void StopPlayerMoving(int p_on);
	virtual void KillPlayerMotion();
	// VTable0x7c: the same code as cLegoMechRacer's slot.
	virtual void SetIgnorePlayerInputs(int p_flag);
	virtual void HitRacerWithWeapon(int p_kind, float p_scale, void* p_data);
	virtual void LeaveRace(); // PLUS
	virtual void TakeCamera(cLegoRacer* p_from); // PLUS

	void SetModeOnFoot();   // the mini-figure becomes the driven mobile
	void SetModeDriving();
	void SetModeStanding();
	void StartWheelie(float p_time); // sets the wheelie time left
	void DoWheelie(float p_time);    // adds to the wheelie time left
	void UpdateWheelie(float p_dt);
	void SetWeaponFiredTimer();

	cLegoMiniFig* m_pMiniFig; // 0x1f4 the driver's figure (UNSURE-NAME)
	cLegoCar* m_pCar;         // 0x1f8 the car (UNSURE-NAME)
	float m_WheelieTime;      // 0x1fc wheelie time left, counted down by UpdateWheelie (UNSURE-NAME)
	float m_WheelieAmount;    // 0x200 wheelie amount 0..1, scaled by m_MaxWheelieAngle for the tilt (UNSURE-NAME)
	cSpotLight* m_pHeadlight;  // 0x204 headlight (UNSURE-NAME)
	void DumpCarPhysics(); // PS2-only declaration: no PC body, return type assumed
public: // PS2 method names (void: the PS2 body only stores, no v0/f0 result)
};

#endif // LEGO_NORMAL_RACER_H
