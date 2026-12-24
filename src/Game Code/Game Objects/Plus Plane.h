#ifndef PLUS_PLANE_H
#define PLUS_PLANE_H

// PLUS: the planes hidden in the free-roam worlds (PLUS.md "Hidden planes"): one in Sandy Bay and in each world's EXPLORE.
// Who drives up to one flies it. The car stays where it stopped, held as in a dialogue, and the plane is no racer: what a
// world starts, counts or collects goes by the car, so that nothing happens from the air and nothing new is in a save.

class cCamera;
class cLegoRacer;
class Quaternion;
struct Vector;

namespace PlusPlane
{
void Load(int p_explore); // when the world's racer is there; not in the original's mode ("/stretch")
void Unload();            // before it goes
int Flying();
float Speed(); // of the plane that is flown, a second
int Camera(cLegoRacer* p_racer, cCamera* p_camera);
int Seat(const cLegoRacer* p_racer, Vector& p_pos, Quaternion& p_rot); // the pilot's, in the world
int State(float* p_state); // 8 words for a test: x, y, z, yaw, pitch, bank, speed, pieces that are off; returns the mode, -1: no plane
} // namespace PlusPlane

#endif // PLUS_PLANE_H
