// PLUS: in a headset, the race seen from the driver's seat instead of from behind the car. Left stick click or V turns it
// on and off, and it is remembered. In Plus's special vehicles it stays behind.

#ifndef PORT_COCKPIT_H
#define PORT_COCKPIT_H

class cCamera;
class cLegoRacer;
class cObject;

namespace Cockpit
{
const float c_eyes = 1.35f; // of the figure, over where it sits, in units

void Poll(); // every frame: the toggle
// Before a racer's camera is placed: whoever places it, it is out of the seat until Camera says so.
void Leave(const cCamera* p_camera);
// Puts p_racer's own camera in the seat, if it is wanted there. -> 0: it is the chase camera's
int Camera(cLegoRacer* p_racer, cCamera* p_camera);
int Seated(const cCamera* p_camera); // this view is from the seat
int Hides(const cObject* p_object);  // the head that the view being drawn is inside of
} // namespace Cockpit

#endif // PORT_COCKPIT_H
