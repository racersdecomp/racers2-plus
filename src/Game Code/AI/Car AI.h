#ifndef CARAI_H
#define CARAI_H

class cLegoRacer;
class cLegoWeapon;

#include "Game Code/AI/Berg AI.h"

struct sObjectDesc;

// Unit 0x455ae0 - 0x4597b0: an AI-controlled car (the factory name is "cCarAIObject"). PS2 Car AI.cpp: a
// cLegoAIObject (Berg AI.h) like cBonusAIObject; the car it drives is a cLegoCar.

// Data of the "PLAYER DEMANDS WEAPON" message.
struct sCarAIEventRecord {
	cLegoRacer* m_pRacer;  // 0x00 UNSURE-NAME
	int m_WeaponType;     // 0x04 UNSURE-NAME
};

// SIZE 0x32c
// VTABLE: LEGORACERS2 0x532180
class cCarAIObject : public cLegoAIObject {
public:
	cCarAIObject(sObjectDesc* p_desc);
	virtual ~cCarAIObject() { RefCount--; } // 0x455d20 (scalar deleting destructor)

	virtual void InitialiseObject();                 // 0x455d60
	virtual int UpdateObject(float p_time);        // VTable0x18: 0x4560f0
	virtual void ResetObject();                   // 0x455d80
	// FUNCTION: LEGORACERS2 0x455ce0
	virtual int GetObjectSize() { return sizeof(*this); }
	virtual void SwitchingToAIControl();                   // 0x458cf0
	virtual void StartSequenceInitiated();                   // 0x456010
	virtual void PinkMe();                   // 0x4586b0 (puts the car back on the track)
	virtual void BeginCutScene(Vector& p_a, Vector& p_b); // 0x4594f0
	// FUNCTION: LEGORACERS2 0x455cf0
	virtual void EndCutScene()
	{
		m_State = tCarAIStateDriving;
		m_Locked = 0;
	}
	// FUNCTION: LEGORACERS2 0x455d10 FOLDED
	virtual int HasAIReachedTarget() { return m_AiReachedTarget; } // VTable0x6c

	void UpdateLockedState();
	void DoWeaponUsage(cLegoWeapon* p_weapon);
	void UseThunderball(int p_flag);
	void UseSlizer(int p_flag);
	void UseBloodhound(int p_flag);
	void UseCorkscrew(int p_flag);
	void UseStealth(int p_flag);
	void UseNemesis(int p_flag);
	void UseShockwave(int p_flag);
	void StandardProjectileUsage();
	int IsTrackAIIsCrapAt();   // ignores this
	void IAmStuckHelpMe();
	void DoRageUsage();
	void DoMoveToPoint(float p_time);
	int DoObstacleAvoid();
	void DecideWhereToGo(float p_time);
	void UpdateDesiredPathOffset();
	void Recovering();
	void ExaminePerception();
	int DoCarInteraction();
	int DoCheckpointInteraction();
	int DoPowerupCollect();
	void CheckpointTest(float p_time);

	void Following(float p_time);
	void MrHatesHatesYouAll();

	int m_CarNumber;             // 0x2a8 from RefCount; picks the AIProfiles row. UNSURE-NAME
	int m_TakeShortcuts;         // 0x2ac set on foot or on low health; lets the path search take shortcuts. UNSURE-NAME
	int m_Forward;               // 0x2b0 nonzero: driving along the track direction. UNSURE-NAME
	int m_TurnDirection;              // 0x2b4 UNSURE-NAME
	int m_AvoidState;              // 0x2b8 UNSURE-NAME
	int m_UsingRage;             // 0x2bc holds the rage button down. UNSURE-NAME
	float m_StateTimer;          // 0x2c0 countdown of the timed states; time off line while driving. UNSURE-NAME
	float m_FollowDist;          // 0x2c4 Following: distance to the target last update. UNSURE-NAME
	int m_State;                 // 0x2c8 eCarAIState. UNSURE-NAME
	float m_Speed;               // 0x2cc length of the car's velocity. UNSURE-NAME
	float m_WrongWayTime;        // 0x2d0 time the next checkpoint has been behind the car. UNSURE-NAME
	float m_CheckpointTestTime;  // 0x2d4 time since the last CheckpointTest. UNSURE-NAME
	float m_StuckTime;           // 0x2d8 grows while stopped or in one quad; above a limit: back out. UNSURE-NAME
	int m_StuckCount;              // 0x2dc UNSURE-NAME
	float m_StraightTime;        // 0x2e0 time spent steering nearly straight. UNSURE-NAME
	float m_FireTimer;           // 0x2e4 how much longer to hold (or wait to press) fire. UNSURE-NAME
	float m_WeaponHeldTime;      // 0x2e8 time a weapon has been held unused; then fire. UNSURE-NAME
	Vector m_Velocity;           // 0x2ec the car's velocity, normalised when moving. UNSURE-NAME
	Vector m_FallbackPos;        // 0x2f8 respawn position used when the saved one is in a kill sphere. UNSURE-NAME
	int m_FireAfterState;              // 0x304 UNSURE-NAME
	int m_TargetAhead;           // 0x308 an interaction found something ahead; Nemesis fires. UNSURE-NAME
	float m_LateralOffset;       // 0x30c offset from the path, as a fraction of the quad width. UNSURE-NAME
	float m_PathOffset;          // 0x310 wanted offset, eased towards m_targetPathOffset. UNSURE-NAME
	float m_TargetPathOffset;    // 0x314 UNSURE-NAME
	int m_StuckRespawn;          // 0x318 the next PinkMe uses m_savedPos, set by IAmStuckHelpMe. UNSURE-NAME
	float m_DemandTimer;         // 0x31c Dino boss: time since the last weapon demand. UNSURE-NAME
	float m_DemandInterval;      // 0x320 Dino boss: time between weapon demands. UNSURE-NAME
	int m_IsDinoBoss;            // 0x324 UNSURE-NAME
	cGeneralMobile* m_pTargetCar; // 0x328 car the path search heads for. UNSURE-NAME

	static int RefCount; // 0x56f818
	void DumpAIStateToDebug(); // PS2 (no PC body; return type assumed)
};

class cObjectFactory;
extern cObjectFactory* pCarAIObj;

#endif // CARAI_H
