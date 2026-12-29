// PLUS: the right stick swings the race camera round the car, and it comes back when let go (flat screen only: a headset
// has a head to look with). The picture alone: nothing of the race reads it.

#ifndef PLUS_ORBIT_H
#define PLUS_ORBIT_H

class cCamera;

namespace Orbit
{
void Apply();                        // each frame, when everything has its place for the picture
int Turned(const cCamera* p_camera); // the camera is off its own place now
} // namespace Orbit

#endif // PLUS_ORBIT_H
