#ifndef PLUS_BRICK_WALKER_H
#define PLUS_BRICK_WALKER_H

// PLUS prototype: /playas bricks, a red mech built of the car builder's bricks. Underneath it is an ordinary car: its
// physics, health, brick manager, repair lane, weapons and wreck are the car's own. Three things differ: the brick set
// is ours (piece numbers and places, below), every brick is carried by a bone of the Martian red mech's skeleton, and
// a few black bricks that cannot come off (the frame) are drawn in place of the chassis and wheels.

class cCamera;
class cLegoCar;
class cLegoCarBrick;
class cLegoNormalRacer;
class cObject;
class Quaternion;
struct sBrickCreationWrapper;
struct Vector;

namespace PlusBrickWalker
{
extern cLegoCar* Car; // the car that is one, or 0

int Chosen();                                    // /playas bricks
void GiveBricks(sBrickCreationWrapper* p_set);   // the racer's brick set, before the wheels are chosen from it
void MarkBricks(int* p_mask, int p_count);       // the frame's pieces, for cLegoUniqueBlocks to load

void Load(cLegoCar* p_car);   // at the end of a car's InitialiseObject
void Unload(cLegoCar* p_car); // at the start of its ShutDownObject
void Update(cLegoCar* p_car, float p_time); // each tick: the walk and every piece's place

void Look(cCamera* p_camera);         // tests: a camera of our own
void Test(cLegoNormalRacer* p_racer); // tests: hits and moves

// Where a brick on the car (or coming back to it) belongs. 0: not one of ours, the car's own place stands.
int Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot);

// From cGeneralMobileFadable::Render, only while Car is set. 1: the object has been dealt with, do not draw it.
int Draw(cObject* p_object);
} // namespace PlusBrickWalker

#endif // PLUS_BRICK_WALKER_H
