#ifndef LEGOBRICK_H
#define LEGOBRICK_H

#include "Engine/Objects/GenMobile.h"
#include "Engine/Core/Misc.h"
#include "Engine/Objects/Object Flags.h"
#include "Game Code/Bricks/Brick Creation.h"

// The bricks that fly off a damaged car. cCarBrickManager, owned by a cLegoCar (m_brickManager), builds one
// cLegoCarBrick per brick of the car's layout, takes them off the car and puts them back. gDetachedBricksManager
// keeps a ring of the most recently detached ones.

class cLegoCar;
class cLegoCarBrick;
struct sInitLegoCarBrick;
class cCarBrickManager;
class cLegoUniqueBlocks;

// Description of a cCarBrickManager. The constructor ignores the head passed in and builds its own.
// SIZE 0x3c
struct sInitCarBrickManager : public sInitCObject {
	sInitCarBrickManager(const sInitCObject& p_unused, sBrickCreationWrapper* p_layout, cLegoCar* p_car)
		: sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), &String24("NoName"), &String24("")), m_pLayout(p_layout),
		  m_pCar(p_car)
	{
	}

	sBrickCreationWrapper* m_pLayout; // 0x34 the racer's brick set
	cLegoCar* m_pCar;        // 0x38
};

// A brick of a car: a cGeneralMobileFadable with a force / velocity override and a state word.
// m_state: bit 0 = on the car, bit 1 = coming back (timer), bit 2 = loose (physics), bit 3 = done,
// bit 4 = dropped from the detached ring, fade now.
// SIZE 0x1c0
// VTABLE: LEGORACERS2 0x53150c cObject
// VTABLE: LEGORACERS2 0x5314bc cMobilePhysics
class cLegoCarBrick : public cGeneralMobileFadable {
public:
	// FUNCTION: LEGORACERS2 0x403910 FOLDED
	int ReInitialisable() { return 0; } // VTable0x14
	cLegoCarBrick(sInitLegoCarBrick& p_desc); // 0x43f870, out of line

	void InitialiseObject();               // slot 4: 0x43f920
	int UpdateObject(float p_time);      // VTable0x18: slot 6: 0x43f9b0
	void ShutDownObject();               // slot 7: 0x43f970
	int UpdatePhysics();                  // slot 8: 0x4401e0 (also cMobilePhysics's slot 0x2c)
	int PreparePhysics();                  // slot 9: 0x43ffc0 (also cMobilePhysics's slot 0x30)
	// FUNCTION: LEGORACERS2 0x43f910
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50
	void CollisionEffectCallBack(cCollisionInfo* p_contact);    // cMobilePhysics slot 4: 0x4402b0 (a spark where the brick hits)

	void ClearOverrides(); // drop the force / velocity override
	void ManageTextureAnimation(int p_flag, cLegoCar* p_car); // tell the car's shell code about the model
	Vector* GetInitPosition() const;                // the layout entry's position
	Quaternion& GetInitOrientation() const; // rotation of the brick placement

	cCarBrickManager* m_pManager; // 0x18c UNSURE-NAME
	sBrickCreationInfo* m_pInitPosition; // 0x190 the layout entry
	Vector m_OverrideForce; // 0x194 UNSURE-NAME: force to apply at the next physics update
	Vector m_OverrideVelocity; // 0x1a0 UNSURE-NAME: velocity to apply at the next physics update
	unsigned int m_OverrideFlags; // 0x1ac UNSURE-NAME: bit 0 force, bit 1 velocity
	unsigned int m_State; // 0x1b0 UNSURE-NAME: bits above
	float m_LooseTime; // 0x1b4 UNSURE-NAME: time since it came loose
	float m_ReturnTime; // 0x1b8 UNSURE-NAME: time left until it is back on the car
	int m_ReturnState;               // 0x1bc UNSURE-NAME
};

// The ring of the last 16 bricks that came loose.
// SIZE 0x44
class cDetachedBricksManager {
public:
	static const float m_SleepTime; // a loose brick starts to fade at this age
	static const float m_FadeTime;  // and is gone at this age

	cDetachedBricksManager();                    // 0x43eab0
	void Clear();                             // 0x43eac0
	void AddBrick(cLegoCarBrick* p_brick);    // 0x43eae0 the brick it replaces fades at once
	void RemoveBrick(cLegoCarBrick* p_brick); // 0x43eb10

	cLegoCarBrick* m_Items[16]; // 0x00
	unsigned int m_Head;     // 0x40
};

// The brick manager of a car.
// SIZE 0x78
// VTABLE: LEGORACERS2 0x531460
class cCarBrickManager : public cObject {
public:
	cCarBrickManager(sInitCarBrickManager* p_desc); // 0x43eb40, out of line

	void InitialiseObject();               // slot 4: 0x43eb90, build the bricks
	int UpdateObject(float p_time);      // VTable0x18: slot 6: 0x43f430, count down the returning bricks
	void ShutDownObject();               // slot 7: 0x43f250, release them

	void DetatchAllBricks(float p_a);      // take off every brick that is on the car
	int DetatchNextBrick(float p_a);       // take off the first brick on the car
	int AttatchNextBrick(float p_a);       // put back the last loose brick
	void DetatchBrickFromCar(int p_index, float p_unused); // take brick p_index off the car
	void AttatchBrickToCar(int p_index, float p_time);   // put brick p_index back (p_time != 0: it comes back over time)
	// FUNCTION: LEGORACERS2 0x43a2a0 FOLDED
	virtual int GetObjectSize() { return sizeof(*this); } // VTable0x50

	cLegoCar* m_pCar; // 0x58 UNSURE-NAME
	sBrickCreationWrapper* m_pLayout; // 0x5c UNSURE-NAME: the last brick is the car body
	int m_numBricks; // 0x60 UNSURE-NAME: the car body is not counted
	cLegoCarBrick** m_ppBricks; // 0x64 UNSURE-NAME: one slot per layout entry
	intptr_t m_CarModel; // 0x68 PORT: a cModel* UNSURE-NAME: the car's own model while the shell model is in use
	int m_ShellModel;              // 0x6c UNSURE-NAME
	int m_numBricksOnCar; // 0x70 UNSURE-NAME
	int m_numBricksReturning;              // 0x74 UNSURE-NAME
};

#endif // LEGOBRICK_H
