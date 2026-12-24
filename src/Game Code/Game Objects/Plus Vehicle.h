#ifndef PLUS_VEHICLE_H
#define PLUS_VEHICLE_H

// PLUS: Berg, the dinosaurs and the blimp as cars (PLUS.md "Special vehicles"). Underneath each is an ordinary car: physics,
// health, weapons, repair lane and wreck are the car's own. What differs:
// - The brick set is ours (KindOf); so car select, the lobby, split screen and netplay carry it as they carry any car.
// - Models of the game's data are drawn in place of the bricks, the wheels and the seated driver.
// - They lose bricks as a car does: those of the blimp come from within it, those of Berg and the dinosaurs are shards
//   in their colours. The model stays whole and full size.
// All state is per car, in this unit's statics, so netplay's snapshots have it.

class cLegoCar;
class cModel;
class cObject;
class cSkeleton;
class Quaternion;
struct sBrickCreationWrapper;
struct Vector;

namespace PlusVehicle
{
enum eKind { Berg, Blimp, TRex, Stegosaurus, Triceratops, Pteranodon, PolarBear, Albatross, TyreMan, c_kinds };

// The choice.
const char* Title(int p_kind);
sBrickCreationWrapper* Set(int p_kind);
int KindOf(const sBrickCreationWrapper& p_set); // -1: none of these
// For the menus: model p_index and its place over the ground; 0: no more. The front end's bricks hold and release them.
int Picture(int p_kind, int p_index, cModel*& p_model, Vector& p_pos, Quaternion& p_rot);
float PictureSize(int p_kind, float& p_hips); // of its model's own, and a beast's hips over the ground at that size
void HoldPictures();
void ReleasePictures();

// The race.
extern int Count; // how many cars are vehicles of these
void Load(cLegoCar* p_car);   // at the end of a car's InitialiseObject
void Unload(cLegoCar* p_car); // at the start of its ShutDownObject
int KindOf(const cLegoCar* p_car);
void Update(cLegoCar* p_car, float p_time); // each tick, after the car's own
void Wrecked(cLegoCar* p_car);              // the driver goes on on foot: a beast pops into a puff
int IsBeast(const cLegoCar* p_car);         // Berg or a dinosaur: it runs or flies, without an engine
void Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp); // unchanged if it is not one of those

// Their figures; only while there are any (in a race, or for the menus' pictures).
extern int Figures;
float SkinSize(const cSkeleton* p_skeleton); // drawn at this size; 1: not one of ours
unsigned int Lost(const cSkeleton* p_skeleton); // a bit for each of a car's shards that is off it
void Swing(const cSkeleton* p_skeleton, int p_bone, Quaternion& p_turn); // a dinosaur's legs swing further at speed

// From cGeneralMobileFadable::Render, only while Count is set. 1: the object has been dealt with, do not draw it.
int Draw(cObject* p_object);
} // namespace PlusVehicle

#endif // PLUS_VEHICLE_H
