#ifndef PLUS_SPECIAL_H
#define PLUS_SPECIAL_H

// PLUS: the special vehicles to choose in car select and the lobby (PLUS.md "Special vehicles"): the brick-built red mech
// and the brick-built shuttle and sea plane (Plus Brick Walker.h), Berg, the dinosaurs and the blimp (Plus Vehicle.h), and the
// ones cut out of the game's models (Plus Chop.h); and the game's brick cars that only computers drive or that are to be
// unlocked. Each is a brick set of its own on an ordinary car, known again by its bricks; so menus, saves, split screen and netplay carry it as they carry any car.

class cLegoCar;
class cLegoCarBrick;
class cLegoRacer;
class cLegoUniqueBlocks;
class cModel;
class cObject;
class Quaternion;
struct sBrickCreationWrapper;
struct Vector;

namespace PlusSpecial
{
enum { Category = 5 }; // beside the five worlds, where cars are chosen
int Kinds();                                    // how many there are to choose; none in the original's mode ("/stretch")
const char* Title(int p_kind);                  // "RED MECH"
sBrickCreationWrapper* Set(int p_kind);         // its brick set
int KindOf(const sBrickCreationWrapper& p_set); // which one the set is, -1: a car
int Chosen(const sBrickCreationWrapper& p_set); // the same, but also for the brick cars offered here, which are cars in all else
int Apart(const sBrickCreationWrapper& p_set);  // not to be had without Plus: it has records of its own
int Switch();                                   // of /playas, -1: none
// The bricks to load: those of the ones among p_sets, or of all (the front end).
void MarkBricks(int* p_mask, int p_count, sBrickCreationWrapper** p_sets, int p_numSets, int p_all);
// Standing still, for a picture in the menus: piece p_index and its place over the ground. 0: there are no more.
int Standing(int p_kind, int p_index, cLegoUniqueBlocks* p_bricks, int& p_brick, cModel*& p_model, Vector& p_pos,
	Quaternion& p_rot);

// The space it takes there, from p_pos of cCarDisplay::SetNewCar.
void Bounds(int p_kind, Vector& p_min, Vector& p_max);

int LeavesNoTracks(const cLegoCar* p_car); // it walks, hovers or flies: no tyre marks, no dust from wheels
int Walks(const cLegoCar* p_car);          // no engine, no start wheelie
float Camera(const cLegoCar* p_car, float& p_lookUp, float& p_eyeUp); // how much higher than a car's it looks and stands, -> closer
int TallGate(); // one of the race's cars does not fit under the usual start lights and banners
const float c_gateRise = 16.6f; // how much higher the tall one's are
void RaiseGates(const cObject* p_start, int p_first); // the banners, their rotors and those of the start lights; again after a restart

// The race, for those whose bricks are not where a car's are (the others: nothing, 0 or -1).
void Load(cLegoCar* p_car);
void Unload(cLegoCar* p_car);
void Update(cLegoCar* p_car, float p_time);
int Place(const cLegoCarBrick* p_brick, Vector& p_pos, Quaternion& p_rot);
int Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_turn);
void HitFrom(cLegoCar* p_car, const Vector& p_direction);
void HitAt(const Vector& p_pos);
int NextOff(const cLegoCar* p_car);
int NextOn(const cLegoCar* p_car);
int Draw(cObject* p_object);
} // namespace PlusSpecial

#endif // PLUS_SPECIAL_H
