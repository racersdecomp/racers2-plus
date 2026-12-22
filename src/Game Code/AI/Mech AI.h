#ifndef MECHAI_H
#define MECHAI_H

#include "Game Code/AI/Berg AI.h"

// Unit 0x4597b0 - 0x45b1d0: the AI driver of a Mech ("cMechAIObject", 0x5435ac), 0x2e0 bytes. A sibling of
// cAIController (PS2 cBergAIObject): both derive from cLegoAIObject (Berg AI.h; PS2 vtables). It overrides the
// update (slot 6), ResetObject, GetObjectSize, StartSequenceInitiated and PinkMe (respawn) with variants of
// cAIController's code that use this unit's own constants and do not use weapons. Its InitialiseObject (0x459950) and
// state-7 handler (0x45a4e0) are identical to cAIController's copies, which the linker folded into these.
//
// SIZE 0x2e0
// VTABLE: LEGORACERS2 0x53226c
class cMechAIObject : public cLegoAIObject {
public:
	cMechAIObject(sObjectDesc* p_desc); // 0x459910

	virtual void InitialiseObject();      // slot 4: 0x459950 (cAIController's identical copy is folded into it)
	virtual int UpdateObject(float p_time); // VTable0x18: 0x459ad0
	virtual void ResetObject();           // 0x4599a0
	// FUNCTION: LEGORACERS2 0x459940
	virtual int GetObjectSize() { return sizeof(*this); }
	virtual void StartSequenceInitiated(); // 0x459ab0
	virtual void PinkMe();                // 0x45ae60

	void DecideWhereToGo(float p_time);      // steering decision, writes m_input
	void ExaminePerception();                  // choose the object to steer around
	int DoObstacleAvoid();                   // avoid a car: 1 = a manoeuvre was started
	int DoCheckpointInteraction();                   // avoid a bonus object
	void CheckpointTest(float p_time);      // choose the driving direction along the track
	void Recovering();                  // state 7 handling (cAIController's identical copy is folded into it)

	// The same members as cAIController's (Berg AI.h).
	float m_StateTimer;          // 0x2a8 times the start delay, manoeuvres and time off line. UNSURE-NAME
	int m_ManoeuvreCount;              // 0x2ac UNSURE-NAME
	int m_State;                 // 0x2b0 1 = following the track, 2/5/6 = timed manoeuvre, 7 = recovering
	float m_Speed;               // 0x2b4 length of the car's velocity
	float m_WrongWayTime;        // 0x2b8 time the next checkpoint has been behind the car. UNSURE-NAME
	float m_CheckpointTestTime;  // 0x2bc time since the last CheckpointTest. UNSURE-NAME
	float m_SameQuadTime;        // 0x2c0 time spent in the same quad. UNSURE-NAME
	int m_StuckCount;              // 0x2c4 UNSURE-NAME
	Vector m_Vel;                // 0x2c8 the car's velocity, normalised
	int m_Forward;               // 0x2d4 nonzero: driving along the track direction
	float m_FireTimer;            // 0x2d8. UNSURE-NAME
	float m_WeaponDelay;            // 0x2dc UNSURE-NAME
};

// VTABLE: LEGORACERS2 0x53225c
class cRegisterMechAIObject : public cObjectFactory {
public:
	cRegisterMechAIObject(const char* p_name) : cObjectFactory(p_name) {}

	// FUNCTION: LEGORACERS2 0x4598e0
	cObject* MakeGameObj(int p_unused, void* p_desc) { return new cMechAIObject((sObjectDesc*) p_desc); }
};

extern cObjectFactory* pMechAIObj;

#endif // MECHAI_H
