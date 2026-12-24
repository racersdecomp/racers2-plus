#ifndef PLUS_CHOP_H
#define PLUS_CHOP_H

// PLUS: vehicles cut out of the game's own models (PLUS.md "Chopped vehicles"): the three-wheeler of Mars and its two big
// walkers, and a boulder. Underneath each is an ordinary car, as for the other special vehicles. What differs:
// - At loading the model is cut into chunks (Plus Chop Table.h says where; nothing of the model is in this source). Up to 35
//   of them are the car's bricks: they fall off, lie on the road and come back in the repair lane. The rest is the frame.
// - The walkers' joints move as in the clip of the game's data, the legs further at speed.
// - Where something is low over the road (a tunnel, an arch), a walker shrinks until it fits.
// - The boulder rolls under its driver, who runs on top of it against the roll.
// What a race changes is per car, in this unit's statics, so netplay's snapshots have it. It is made in ticks only.

class cLegoCar;
class cLegoCarBrick;
class cLegoMiniFig;
class cLegoRacer;
class cModel;
class cObject;
class Quaternion;
struct sBrickCreationWrapper;
struct Vector;

namespace PlusChop
{
// The choice.
const char* Name(int p_kind); // /playas
const char* Title(int p_kind);
sBrickCreationWrapper* Set(int p_kind);
int KindOf(const sBrickCreationWrapper& p_set); // -1: none of these
// For the menus: chunk p_index and its place over the ground; 0: no more. The front end's bricks hold and release them.
int Picture(int p_kind, int p_index, cModel*& p_model, Vector& p_pos, Quaternion& p_rot);
void HoldPictures();
void ReleasePictures();

// The race.
extern int Count; // how many cars are vehicles of these
void Load(cLegoCar* p_car);   // at the end of a car's InitialiseObject
void Unload(cLegoCar* p_car); // at the start of its ShutDownObject
int KindOf(const cLegoCar* p_car);
int Engine(const sBrickCreationWrapper& p_set, int p_engine); // cLegoCar::eEngineSound, p_engine for the others
int Hovers(const cLegoCar* p_car); // no tyres to skid on
int Walks(const cLegoCar* p_car); // or rolls: no engine and no wheels
void Update(cLegoCar* p_car, float p_time); // each tick, after the car's own
float Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp); // -> its size; unchanged if it is not one of those
int Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot); // where a brick on the car is, in the world
int Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_turn);    // the driver's, in the car's frame
int RunOnTop(cLegoMiniFig* p_figure, float p_time); // the boulder's driver, in place of his driving. 0: another's
void RollSounds(cLegoCar* p_car, float p_speed); // from cLegoCar::ProcessSounds, in place of the engine's
void StopSounds(cLegoCar* p_car);
void HitFrom(cLegoCar* p_car, const Vector& p_direction); // the world's: bricks on that side go first
void HitAt(const Vector& p_pos);
int NextOff(const cLegoCar* p_car); // -1: not one of these
int NextOn(const cLegoCar* p_car);
int Tall(const sBrickCreationWrapper& p_set); // it needs a tall start gate

// From cGeneralMobileFadable::Render, only while Count is set. 1: the object has been dealt with, do not draw it.
int Draw(cObject* p_object);

// The hidden planes (Plus Plane.h), which are no cars: a plane's chunks, the ones that come off first, their places over the
// ground under its middle, and the pilot's.
enum { c_planeChunks = 67 };
int HoldPlane(int p_plane, cModel** p_models, int& p_numLoose); // how many
void DropPlane(int p_plane, cModel** p_models);
void PosePlane(int p_plane, float p_rotors, Vector* p_at, Quaternion* p_rot, Vector& p_seat);
} // namespace PlusChop

#endif // PLUS_CHOP_H
