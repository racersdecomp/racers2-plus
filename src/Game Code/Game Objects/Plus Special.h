#ifndef PLUS_SPECIAL_H
#define PLUS_SPECIAL_H

// PLUS: the special vehicles to choose in car select and the lobby (PLUS.md "Special vehicles"): the brick-built walkers
// (Plus Brick Walker.h) and after them Berg, the blimp and the shuttle (Plus Vehicle.h). Each is a brick set of its own on an
// ordinary car, known again by its bricks; so menus, saves, split screen and netplay carry it as they carry any car.

class cLegoCar;
class cLegoUniqueBlocks;
class cModel;
class Quaternion;
struct sBrickCreationWrapper;
struct Vector;

namespace PlusSpecial
{
int Kinds();                                    // how many there are to choose; none in the original's mode ("/stretch")
const char* Title(int p_kind);                  // "RED MECH"
sBrickCreationWrapper* Set(int p_kind);         // its brick set
int KindOf(const sBrickCreationWrapper& p_set); // which one the set is, -1: a car
int Switch();                                   // of /playas, -1: none
// The bricks to load: those of the ones among p_sets, or of all (the front end).
void MarkBricks(int* p_mask, int p_count, sBrickCreationWrapper** p_sets, int p_numSets, int p_all);
// Standing still, for a picture in the menus: piece p_index and its place over the ground. 0: there are no more.
int Standing(int p_kind, int p_index, cLegoUniqueBlocks* p_bricks, int& p_brick, cModel*& p_model, Vector& p_pos,
	Quaternion& p_rot);

int LeavesNoTracks(const cLegoCar* p_car); // it walks or hovers: no tyre marks, no dust from wheels
int Walks(const cLegoCar* p_car);          // no engine, no start wheelie
} // namespace PlusSpecial

#endif // PLUS_SPECIAL_H
