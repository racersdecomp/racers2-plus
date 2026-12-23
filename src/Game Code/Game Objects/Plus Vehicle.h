#ifndef PLUS_VEHICLE_H
#define PLUS_VEHICLE_H

// PLUS: Berg, the blimp and the shuttle as cars (PLUS.md "Special vehicles"). Underneath each is an ordinary car: physics,
// health, weapons, repair lane and wreck are the car's own. What differs:
// - The brick set is ours (KindOf); so car select, the lobby, split screen and netplay carry it as they carry any car.
// - Models of the game's data are drawn in place of the bricks, the wheels and the seated driver.
// - The blimp and the shuttle lose bricks as a car does. Berg has none: his size is his health, the collision box with it.
// - Berg drops ice spikes, and a weapon that hits him raises the mechs' short shield.
// All state is per car, in this unit's statics, so netplay's snapshots have it.

class cLegoCar;
class cLegoRacer;
class cModel;
class cObject;
class cSkeleton;
class Quaternion;
struct sBrickCreationWrapper;
struct Vector;

namespace PlusVehicle
{
enum eKind { Berg, Blimp, Shuttle, c_kinds };

// The choice.
const char* Name(int p_kind); // /playas
const char* Title(int p_kind);
sBrickCreationWrapper* Set(int p_kind);
int KindOf(const sBrickCreationWrapper& p_set); // -1: none of these
// For the menus: model p_index and its place over the ground; 0: no more. The front end's bricks hold and release them.
int Picture(int p_kind, int p_index, cModel*& p_model, Vector& p_pos, Quaternion& p_rot);
void HoldPictures();
void ReleasePictures();

// The race.
extern int Count; // how many cars are vehicles of these
void NewRacer(int p_racer);   // before a racer is made: is he Berg?
void Load(cLegoCar* p_car);   // at the end of a car's InitialiseObject
void Unload(cLegoCar* p_car); // at the start of its ShutDownObject
int KindOf(const cLegoCar* p_car);
void Update(cLegoCar* p_car, float p_time); // each tick, after the car's own
void Wrecked(cLegoCar* p_car);              // his driver goes on on foot: Berg pops into a puff of snow
float SkinSize(const cSkeleton* p_skeleton); // drawn at this size; 1: not one of ours

// Berg's abilities.
int IsBerg(const cLegoRacer* p_racer);
int BlockHit(cLegoRacer* p_racer, int p_weapon); // a weapon's hit: 1: the shield takes it, else it goes up now
void Fire(cLegoRacer* p_racer);                  // the fire button with no weapon held: an ice spike

// From cGeneralMobileFadable::Render, only while Count is set. 1: the object has been dealt with, do not draw it.
int Draw(cObject* p_object);
} // namespace PlusVehicle

#endif // PLUS_VEHICLE_H
