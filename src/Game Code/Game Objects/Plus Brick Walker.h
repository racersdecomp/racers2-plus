#ifndef PLUS_BRICK_WALKER_H
#define PLUS_BRICK_WALKER_H

// PLUS: walkers, the shuttle and the sea plane, built of the car builder's bricks (PLUS.md "Brick-built walkers", "The shuttle" and "Dino Island plane and dinosaurs"). Underneath each is an ordinary car: its
// physics, health, brick manager, repair lane, weapons and wreck are the car's own. What differs:
// - The brick set is ours. A racer whose set is one of ours (KindOf) drives that walker; so car select, the lobby, split
//   screen and netplay carry it as they carry any car.
// - Every brick is carried by a joint of the walker, and the joints are moved by our own legs: a foot on the ground stays
//   where it was put down.
// - The shuttle and the plane are ones without legs: they hover, and have sounds of their own for an engine's.
// - Black bricks that cannot come off (the frame) are drawn in place of the chassis and wheels.
// The walkers themselves are data: Plus Brick Walker Layout.h.
// All state is per car, in this unit's statics, so netplay's snapshots have it. It is made in ticks only.

class cLegoCar;
class cLegoCarBrick;
class cLegoRacer;
class cLegoUniqueBlocks;
class cModel;
class cObject;
class Quaternion;
struct sBrickCreationWrapper;
struct Vector;

namespace PlusBrickWalker
{
// The choice.
int Kinds();                                       // how many there are to choose; none in the original's mode ("/stretch")
const char* Title(int p_kind);                     // "RED MECH"
sBrickCreationWrapper* Set(int p_kind);            // its brick set
int KindOf(const sBrickCreationWrapper& p_set);    // which walker the set is, -1: a car
const char* Name(int p_kind);                      // of /playas
// The bricks to load: the walkers' among p_sets, or all of them (the front end).
void MarkBricks(int* p_mask, int p_count, sBrickCreationWrapper** p_sets, int p_numSets, int p_all);
// Standing still, for a picture in the menus: piece p_index and its place over the ground. 0: there are no more.
int Standing(int p_kind, int p_index, cLegoUniqueBlocks* p_bricks, int& p_brick, Vector& p_pos, Quaternion& p_rot);

// The race.
extern int Count; // how many cars are walkers
void Load(cLegoCar* p_car);   // at the end of a car's InitialiseObject
void Unload(cLegoCar* p_car); // at the start of its ShutDownObject
int Is(const cLegoCar* p_car);
void Update(cLegoCar* p_car, float p_time); // each tick, after the car's own and before its bricks'

void EngineSounds(cLegoCar* p_car, float p_speed);
void StopSounds(cLegoCar* p_car);
void Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp); // unchanged if it is not one of ours

// Where a brick on the car (or coming back to it) belongs. 0: not one of ours, the car's own place stands.
int Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot);
// The driver: the seat in the car's frame, and the turn from the car's.
int Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_turn);
// A hit in the world: the next bricks to go are the ones near it.
void HitAt(const Vector& p_pos);
void HitFrom(cLegoCar* p_car, const Vector& p_direction); // towards what was hit
// The brick to come off next, or to come back next. -1: the car's own order.
int NextOff(const cLegoCar* p_car);
int NextOn(const cLegoCar* p_car);

// From cGeneralMobileFadable::Render, only while Count is set. 1: the object has been dealt with, do not draw it.
int Draw(cObject* p_object);
} // namespace PlusBrickWalker

#endif // PLUS_BRICK_WALKER_H
